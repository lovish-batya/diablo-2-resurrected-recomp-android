package com.lovish.d2rmobile;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.stream.Stream;

/** Uses dummy key text and fake steps in a temporary directory only. */
public final class PreparationJobTest {
    private static int checks;
    private static final String KEY = "dummy_header_key = 00112233445566778899aabbccddeeff";
    private static void check(boolean value, String label) { ++checks; if (!value) throw new AssertionError(label); }

    private static PreparationJob.Opener bytes(String text) {
        return () -> new ByteArrayInputStream(text.getBytes(StandardCharsets.UTF_8));
    }

    private static PreparationJob.Inputs inputs() {
        return new PreparationJob.Inputs(bytes(KEY), null, Arrays.asList(bytes("package")));
    }

    private interface Body { void run(PreparationJob.Context c) throws Exception; }

    private static PreparationJob.Step step(String name, Body body) {
        return new PreparationJob.Step() {
            @Override public String name() { return name; }
            @Override public void run(PreparationJob.Context c) throws Exception { body.run(c); }
        };
    }

    private static final PreparationJob.Step WRITE = step("write", c -> {
        Files.createDirectories(new File(c.output(), "out").toPath());
        Files.write(new File(c.output(), "out/main.bin").toPath(), "main".getBytes(StandardCharsets.UTF_8));
    });

    private static PreparationJob job(File root, List<PreparationJob.Step> steps, PreparationJob.Inputs in,
                                      PreparationJob.Options options, List<String> log) {
        return new PreparationJob(root, new GenerationStore(new File(root, "gen"), null), steps, in, options,
                (state, step, percent) -> { if (log != null) synchronized (log) { log.add(state + ":" + step); } });
    }

    private static PreparationJob.Outcome run(PreparationJob j) throws InterruptedException {
        j.start();
        PreparationJob.Outcome o = j.await(20_000);
        check(o != null, "job finished");
        return o;
    }

    private static boolean containsSecret(File root, String secret) throws IOException {
        byte[] needle = secret.getBytes(StandardCharsets.UTF_8);
        try (Stream<Path> all = Files.walk(root.toPath())) {
            for (Path p : (Iterable<Path>) all::iterator) {
                if (!Files.isRegularFile(p)) continue;
                byte[] data = Files.readAllBytes(p);
                for (int i = 0; i + needle.length <= data.length; i++) {
                    if (Arrays.equals(Arrays.copyOfRange(data, i, i + needle.length), needle)) return true;
                }
            }
        }
        return false;
    }

    private static File install(File root, String tag) throws Exception {
        GenerationStore store = new GenerationStore(new File(root, "gen"), null);
        File s = store.begin();
        Files.write(new File(s, "out.bin").toPath(), tag.getBytes(StandardCharsets.UTF_8));
        GenerationStore.writeManifest(s);
        return store.commit(s);
    }

    private static String activeBody(File root) throws IOException {
        File g = new GenerationStore(new File(root, "gen"), null).current(true);
        return g == null ? null : new String(Files.readAllBytes(new File(g, "out.bin").toPath()), StandardCharsets.UTF_8);
    }

    private static File fresh(File base, String name) throws Exception {
        File d = new File(base, name);
        Files.createDirectories(d.toPath());
        return d;
    }

    private static void success(File base) throws Exception {
        File root = fresh(base, "success");
        List<String> log = Collections.synchronizedList(new ArrayList<>());
        boolean[] sawKey = {false};
        PreparationJob.Step reads = step("extract", c -> {
            sawKey[0] = new String(Files.readAllBytes(c.keys().toPath()), StandardCharsets.UTF_8).equals(KEY);
            if (java.nio.file.FileSystems.getDefault().supportedFileAttributeViews().contains("posix"))
                check(Files.getPosixFilePermissions(c.keys().toPath()).size() == 2, "key copy is owner-only");
            check(c.titleKeys() == null && c.packages().size() == 1, "inputs passed");
            c.progress(50);
        });
        PreparationJob j = job(root, Arrays.asList(reads, WRITE), inputs(), new PreparationJob.Options(0, false), log);
        PreparationJob.Outcome o = run(j);
        check(o.state == PreparationJob.State.DONE && o.message == null && o.cleanedUp, "success outcome");
        check(sawKey[0], "step saw the key copy");
        check(!new File(root, "work").exists(), "work directory removed after success");
        check(!containsSecret(root, KEY), "no key text anywhere under the root after success");
        check(new GenerationStore(new File(root, "gen"), null).current(true) != null, "generation installed");
        check(log.get(0).equals("STAGING:inputs") && log.contains("RUNNING:extract") && log.contains("RUNNING:write")
                && log.get(log.size() - 2).equals("INSTALLING:install") && log.get(log.size() - 1).startsWith("DONE"), "state order: " + log);
        check(o.generation != null && new File(o.generation, GenerationStore.MANIFEST).isFile(), "manifest written by the job");
    }

    private static void failures(File base) throws Exception {
        File root = fresh(base, "failure");
        install(root, "old");
        PreparationJob.Step leaky = step("extract", c -> { throw new IOException("bad key " + KEY); });
        PreparationJob.Outcome o = run(job(root, Arrays.asList(WRITE, leaky), inputs(), new PreparationJob.Options(0, false), null));
        check(o.state == PreparationJob.State.FAILED, "failed state");
        check(!o.message.contains("00112233") && o.message.contains("extract") && o.message.contains("IOException"), "sanitized message: " + o.message);
        check(activeBody(root).equals("old"), "old generation survives a failed job");
        check(!new File(root, "work").exists() && !containsSecret(root, KEY), "no key left after failure");
        String[] staged = new File(root, "gen/staging").list();
        check(staged == null || staged.length == 0, "staging aborted after failure");

        o = run(job(root, Arrays.asList(step("verify", c -> { throw new PreparationJob.UserException("Unsupported game version."); })),
                inputs(), new PreparationJob.Options(0, false), null));
        check(o.state == PreparationJob.State.FAILED && o.message.equals("Unsupported game version."), "user-facing message passes through");

        PreparationJob.Step symlink = step("write", c -> Files.createSymbolicLink(new File(c.output(), "x").toPath(), new File("/etc/hosts").toPath()));
        o = run(job(root, Arrays.asList(symlink), inputs(), new PreparationJob.Options(0, false), null));
        check(o.state == PreparationJob.State.FAILED && activeBody(root).equals("old"), "non-regular output is refused");

        GenerationStore crashing = new GenerationStore(new File(root, "gen"), p -> { if (p.equals("pointer-written")) throw new IOException("injected"); });
        o = run(new PreparationJob(root, crashing, Arrays.asList(WRITE), inputs(), new PreparationJob.Options(0, false), (s, n, p) -> { }));
        check(o.state == PreparationJob.State.FAILED && !new File(root, "work").exists() && !containsSecret(root, KEY),
                "a crash inside the install still wipes the key copy");
        new GenerationStore(new File(root, "gen"), null).recover();
        check(activeBody(root).equals("old"), "recovery restores a whole generation");
    }

    private static void inputChecks(File base) throws Exception {
        File root = fresh(base, "inputs");
        PreparationJob.Options none = new PreparationJob.Options(0, false);
        PreparationJob.Outcome o = run(job(root, Arrays.asList(WRITE), new PreparationJob.Inputs(bytes(""), null, Arrays.asList(bytes("p"))), none, null));
        check(o.state == PreparationJob.State.FAILED && o.message.contains("empty"), "empty keys rejected");
        PreparationJob.Opener huge = () -> new InputStream() {
            long left = (1L << 20) + 1;
            @Override public int read() { return left-- > 0 ? 'a' : -1; }
            @Override public int read(byte[] b, int off, int len) { int n = (int) Math.min(len, Math.max(left, 0)); Arrays.fill(b, off, off + n, (byte) 'a'); left -= n; return n == 0 ? -1 : n; }
        };
        o = run(job(root, Arrays.asList(WRITE), new PreparationJob.Inputs(huge, null, Arrays.asList(bytes("p"))), none, null));
        check(o.state == PreparationJob.State.FAILED && o.message.contains("too large") && !new File(root, "work").exists(), "oversized keys rejected and removed");
        o = run(job(root, Arrays.asList(WRITE), new PreparationJob.Inputs(bytes(KEY), null, new ArrayList<>()), none, null));
        check(o.state == PreparationJob.State.FAILED && o.message.contains("folder") && !containsSecret(root, KEY), "no packages rejected, key removed");
        o = run(job(root, Arrays.asList(WRITE), inputs(), new PreparationJob.Options(Long.MAX_VALUE / 2, false), null));
        check(o.state == PreparationJob.State.FAILED && o.message.contains("storage") && !new File(root, "work").exists(), "storage preflight");
        o = run(job(root, Arrays.asList(WRITE), inputs(), new PreparationJob.Options(Long.MAX_VALUE, false), null));
        check(o.state == PreparationJob.State.FAILED && o.message.contains("storage") && !new File(root, "work").exists(),
                "overflowing storage requirement fails closed");
        PreparationJob.Opener broken = () -> { throw new IOException("revoked " + KEY); };
        o = run(job(root, Arrays.asList(WRITE), new PreparationJob.Inputs(broken, null, Arrays.asList(bytes("p"))), none, null));
        check(o.state == PreparationJob.State.FAILED && !o.message.contains("00112233") && !containsSecret(root, KEY), "unreadable input is sanitized");
        String titleText = "dummy_title = 11223344556677889900aabbccddeeff";
        boolean[] saw = {false};
        o = run(job(root, Arrays.asList(step("extract", c -> saw[0] = new String(Files.readAllBytes(c.titleKeys().toPath()), StandardCharsets.UTF_8).equals(titleText)), WRITE),
                new PreparationJob.Inputs(bytes(KEY), bytes(titleText), Arrays.asList(bytes("p"))), none, null));
        check(o.state == PreparationJob.State.DONE && saw[0] && !containsSecret(root, "11223344") && !containsSecret(root, KEY), "optional title keys used then removed");
    }

    private static void cancellation(File base) throws Exception {
        File root = fresh(base, "cancel");
        install(root, "old");
        for (boolean sleeping : new boolean[] {false, true}) {
            CountDownLatch started = new CountDownLatch(1);
            PreparationJob.Step slow = step("extract", c -> {
                started.countDown();
                while (true) {
                    c.checkCancelled();
                    if (sleeping) Thread.sleep(50);
                }
            });
            PreparationJob j = job(root, Arrays.asList(WRITE, slow), inputs(), new PreparationJob.Options(0, false), null);
            j.start();
            check(started.await(10, TimeUnit.SECONDS), "step started");
            check(!containsSecret(root, KEY) == false, "key copy exists while the step runs");
            try { job(root, Arrays.asList(WRITE), inputs(), new PreparationJob.Options(0, false), null).start(); check(false, "second job refused"); }
            catch (IllegalStateException expected) { }
            j.cancel();
            PreparationJob.Outcome o = j.await(20_000);
            check(o != null && o.state == PreparationJob.State.CANCELLED && o.message == null, "cancelled outcome, sleeping=" + sleeping);
            check(activeBody(root).equals("old") && !new File(root, "work").exists() && !containsSecret(root, KEY), "cancel keeps the old generation and removes the key");
            String[] staged = new File(root, "gen/staging").list();
            check(staged == null || staged.length == 0, "staging removed after cancel");
        }
        // After the first job ends, a new one may start again.
        check(run(job(root, Arrays.asList(WRITE), inputs(), new PreparationJob.Options(0, false), null)).state == PreparationJob.State.DONE, "a later job runs");
        PreparationJob listenerThrows = new PreparationJob(root, new GenerationStore(new File(root, "gen"), null), Arrays.asList(WRITE), inputs(),
                new PreparationJob.Options(0, false), (s, n, p) -> { throw new IllegalStateException("listener"); });
        check(run(listenerThrows).state == PreparationJob.State.DONE, "a failing listener does not break the job");
    }

    private static void recoveryAndRetention(File base) throws Exception {
        File root = fresh(base, "recover");
        File leftover = new File(root, "work/job/secret/prod.keys");
        leftover.getParentFile().mkdirs();
        Files.write(leftover.toPath(), KEY.getBytes(StandardCharsets.UTF_8));
        File retained = new File(root, "retained/tools/t.bin");
        retained.getParentFile().mkdirs();
        Files.write(retained.toPath(), "tool".getBytes(StandardCharsets.UTF_8));
        PreparationJob.recover(root);
        check(!new File(root, "work").exists() && !containsSecret(root, KEY), "recovery removes a key left by a killed process");
        check(retained.isFile(), "recovery keeps intentionally retained tools");

        PreparationJob.Step tools = step("tools", c -> {
            check(c.keptTools() != null && new File(c.keptTools(), "t.bin").isFile(), "earlier kept tools are offered");
            Files.write(new File(c.tools(), "new.bin").toPath(), "newtool".getBytes(StandardCharsets.UTF_8));
        });
        PreparationJob.Outcome o = run(job(root, Arrays.asList(tools, WRITE), inputs(), new PreparationJob.Options(0, true), null));
        check(o.state == PreparationJob.State.DONE && new File(root, "retained/tools/new.bin").isFile() && !retained.exists(), "tools kept when asked");
        check(!containsSecret(root, KEY) && !new File(root, "work").exists(), "keys are not kept with the tools");

        PreparationJob.Step badTools = step("tools", c -> Files.write(new File(c.tools(), "copy.keys").toPath(), KEY.getBytes(StandardCharsets.UTF_8)));
        o = run(job(root, Arrays.asList(badTools, WRITE), inputs(), new PreparationJob.Options(0, true), null));
        check(o.state == PreparationJob.State.DONE && !containsSecret(root, KEY), "a tools directory holding key material is never kept");

        PreparationJob.Step failTools = step("tools", c -> { Files.write(new File(c.tools(), "keep.bin").toPath(), new byte[] {1}); throw new IOException("x"); });
        o = run(job(root, Arrays.asList(failTools), inputs(), new PreparationJob.Options(0, true), null));
        check(o.state == PreparationJob.State.FAILED && new File(root, "retained/tools/keep.bin").isFile(), "tools kept after failure on request");
        PreparationJob.clearRetained(root);
        check(!new File(root, "retained").exists(), "kept tools can be cleared");
    }

    public static void main(String[] args) throws Exception {
        File base = Files.createTempDirectory("dm-job-test").toFile();
        try {
            success(base);
            failures(base);
            inputChecks(base);
            cancellation(base);
            recoveryAndRetention(base);
        } finally {
            GenerationStore.deleteTree(base);
        }
        System.out.println("PreparationJobTest ok, " + checks + " checks");
    }
}
