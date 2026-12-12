package com.lovish.d2rmobile;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.Map;

/** Builds fake generations in a temporary directory only. */
public final class GenerationStoreTest {
    private static int checks;
    private static void check(boolean value, String label) { ++checks; if (!value) throw new AssertionError(label); }

    private static void write(File f, byte[] data) throws IOException {
        f.getParentFile().mkdirs();
        Files.write(f.toPath(), data);
    }

    /** Fills a staging directory with files and a matching manifest. */
    private static void fill(File staged, Map<String, String> files) throws IOException {
        StringBuilder manifest = new StringBuilder();
        for (Map.Entry<String, String> e : files.entrySet()) {
            byte[] data = e.getValue().getBytes(StandardCharsets.UTF_8);
            write(new File(staged, e.getKey()), data);
            manifest.append(GenerationStore.hex(GenerationStore.sha256().digest(data))).append('\t')
                    .append(data.length).append('\t').append(e.getKey()).append('\n');
        }
        write(new File(staged, GenerationStore.MANIFEST), manifest.toString().getBytes(StandardCharsets.UTF_8));
    }

    private static Map<String, String> files(String tag) {
        Map<String, String> m = new LinkedHashMap<>();
        m.put("out/main.bin", "main " + tag);
        m.put("shaders/a/one.bin", "shader " + tag);
        m.put("derived.tsv", "derived " + tag);
        return m;
    }

    private static String read(File f) throws IOException { return new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8); }

    private static boolean fails(GenerationStore store, File staged) {
        try { store.commit(staged); return false; } catch (IOException e) { return true; }
    }

    @SuppressWarnings("serial")
    private static class Crash extends IOException { Crash(String point) { super("crash at " + point); } }

    private static void tamperCases(File base) throws IOException {
        GenerationStore store = new GenerationStore(new File(base, "tamper"), null);
        File first = store.begin();
        fill(first, files("one"));
        File active = store.commit(first);
        check(store.current(true) != null && store.current(true).equals(active), "first generation is current");
        check(read(new File(active, "derived.tsv")).equals("derived one"), "payload installed");

        String[] kinds = {"changed", "extra", "missing", "symlink", "traversal", "absolute", "duplicate", "case", "empty", "dotdot", "self"};
        for (String kind : kinds) {
            File staged = store.begin();
            Map<String, String> f = files("two");
            fill(staged, f);
            File manifestFile = new File(staged, GenerationStore.MANIFEST);
            String manifest = read(manifestFile);
            switch (kind) {
                case "changed" -> write(new File(staged, "derived.tsv"), "derived TWO".getBytes(StandardCharsets.UTF_8));
                case "extra" -> write(new File(staged, "extra.bin"), new byte[] {1});
                case "missing" -> Files.delete(new File(staged, "derived.tsv").toPath());
                case "symlink" -> {
                    Files.delete(new File(staged, "derived.tsv").toPath());
                    Files.createSymbolicLink(new File(staged, "derived.tsv").toPath(), new File(base, "outside").toPath());
                }
                case "traversal" -> write(manifestFile, manifest.replace("out/main.bin", "../main.bin").getBytes(StandardCharsets.UTF_8));
                case "absolute" -> write(manifestFile, manifest.replace("out/main.bin", "/main.bin").getBytes(StandardCharsets.UTF_8));
                case "duplicate" -> write(manifestFile, (manifest + manifest.split("\n")[0] + "\n").getBytes(StandardCharsets.UTF_8));
                case "case" -> write(manifestFile, (manifest + manifest.split("\n")[2].replace("derived.tsv", "DERIVED.tsv") + "\n").getBytes(StandardCharsets.UTF_8));
                case "empty" -> write(manifestFile, new byte[0]);
                case "dotdot" -> write(manifestFile, manifest.replace("shaders/a/one.bin", "shaders/./one.bin").getBytes(StandardCharsets.UTF_8));
                default -> write(manifestFile, manifest.replace("derived.tsv", GenerationStore.MANIFEST).getBytes(StandardCharsets.UTF_8));
            }
            check(fails(store, staged), "rejected: " + kind);
            check(store.current(true) != null && read(new File(store.current(true), "derived.tsv")).equals("derived one"),
                    "old generation intact after " + kind);
            store.abort(staged);
        }
        // Damage to the installed generation is detected: cheap checks see size, deep sees content.
        File same = new File(active, "derived.tsv");
        write(same, "derived ONE".getBytes(StandardCharsets.UTF_8));
        check(store.current(false) != null, "same-size change passes the cheap check");
        check(store.current(true) == null, "same-size change fails the deep check");
        write(same, "derived one".getBytes(StandardCharsets.UTF_8));
        check(store.current(true) != null, "restored content passes again");
        Files.delete(same.toPath());
        check(store.current(false) == null, "missing file fails the cheap check");
        write(same, "derived one".getBytes(StandardCharsets.UTF_8));
        write(new File(base, "tamper/current"), "g1\t0000\n".getBytes(StandardCharsets.UTF_8));
        check(store.current(false) == null, "malformed pointer is not current");
        write(new File(base, "tamper/current"), ("g1\t" + "0".repeat(64) + "\n").getBytes(StandardCharsets.UTF_8));
        check(store.current(false) == null, "wrong manifest hash is not current");
    }

    private static void crashCases(File base) throws IOException {
        String[] points = {"verified", "moved", "pointer-written", "switched", "old-deleted"};
        for (String point : points) {
            File root = new File(base, "crash-" + point);
            GenerationStore good = new GenerationStore(root, null);
            File one = good.begin();
            fill(one, files("one"));
            good.commit(one);
            File saves = new File(base, "saves-" + point + "/slot.d2s");
            write(saves, "save".getBytes(StandardCharsets.UTF_8));

            GenerationStore crashing = new GenerationStore(root, p -> { if (p.equals(point)) throw new Crash(p); });
            File two = crashing.begin();
            fill(two, files("two"));
            try { crashing.commit(two); check(false, "crash was injected at " + point); } catch (Crash expected) { }

            // A restarted process sees only what is on disk.
            GenerationStore restarted = new GenerationStore(root, null);
            File before = restarted.current(true);
            check(before != null, "a valid generation exists after a crash at " + point);
            String body = read(new File(before, "out/main.bin"));
            boolean switched = point.equals("switched") || point.equals("old-deleted");
            check(body.equals(switched ? "main two" : "main one"), "crash at " + point + " leaves exactly one whole generation: " + body);
            restarted.recover();
            File after = restarted.current(true);
            check(after != null && after.equals(before) && read(new File(after, "shaders/a/one.bin")).equals(switched ? "shader two" : "shader one"),
                    "recovery keeps the same whole generation after " + point);
            check(new File(root, "generations").list().length == 1, "recovery leaves one generation after " + point);
            check(!new File(root, "staging").exists() || new File(root, "staging").list().length == 0, "no staging left after " + point);
            check(!new File(root, "current.tmp").exists(), "no temporary pointer left after " + point);
            check(read(saves).equals("save"), "saves untouched after " + point);

            // And the next preparation can proceed and installs normally.
            File three = restarted.begin();
            fill(three, files("three"));
            File installed = restarted.commit(three);
            check(read(new File(installed, "derived.tsv")).equals("derived three") && restarted.current(true).equals(installed),
                    "later preparation installs after " + point);
            check(new File(root, "generations").list().length == 1, "old generations removed after later install at " + point);
        }
    }

    private static void emptyAndCancelCases(File base) throws IOException {
        File root = new File(base, "fresh");
        GenerationStore store = new GenerationStore(root, null);
        check(store.current(true) == null, "nothing installed on a fresh root");
        store.recover();
        File staged = store.begin();
        fill(staged, files("one"));
        store.abort(staged);
        check(!staged.exists() && store.current(true) == null, "a cancelled job installs nothing");
        File again = store.begin();
        check(!staged.equals(again) || !staged.exists() || staged.list().length == 0, "staging directory is fresh");
        fill(again, files("one"));
        check(store.commit(again).exists(), "install after cancel");
        // A job that fails before commit leaves the active generation alone.
        File failed = store.begin();
        fill(failed, files("two"));
        write(new File(failed, "out/main.bin"), "broken".getBytes(StandardCharsets.UTF_8));
        check(fails(store, failed), "corrupted staging is rejected");
        check(read(new File(store.current(true), "out/main.bin")).equals("main one"), "active generation survives a failed job");
        store.recover();
        check(Arrays.asList(store.current(true).getParentFile().list()).size() == 1, "recovery drops the failed job");
    }

    public static void main(String[] args) throws IOException {
        File base = Files.createTempDirectory("dm-generation-test").toFile();
        try {
            tamperCases(base);
            crashCases(base);
            emptyAndCancelCases(base);
        } finally {
            GenerationStore.deleteTree(base);
        }
        System.out.println("GenerationStoreTest ok, " + checks + " checks");
    }
}
