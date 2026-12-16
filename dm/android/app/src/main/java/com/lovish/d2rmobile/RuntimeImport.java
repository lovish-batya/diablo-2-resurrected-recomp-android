// Identity and crash-retry policy for the normal Android runtime import.
// Plain Java so the same copy/commit path can be tested without a device.
package com.lovish.d2rmobile;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Map;
import java.util.TreeMap;

final class RuntimeImport {
    interface Progress { void percent(int percent); }
    private interface Copied { void bytes(long n); }

    private static final String PENDING = "import.pending";
    private static final int MAX_MANIFEST = 4 * 1024 * 1024;
    private static final int MAX_PACK_INFO = 64 * 1024;
    private static final String[] REQUIRED = {"out", "shaders", "overlay", "derived.tsv", "pack_info.txt"};

    private static final class IncompatibleOverlay extends IOException {}

    private static byte[] manifest(File file, String expected) throws IOException {
        if (Files.isSymbolicLink(file.toPath()) || !file.isFile()) throw new IOException("missing overlay manifest");
        MessageDigest digest;
        try { digest = MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException error) { throw new AssertionError(error); }
        try (FileInputStream in = new FileInputStream(file); ByteArrayOutputStream header = new ByteArrayOutputStream()) {
            byte[] buf = new byte[8192];
            int total = 0;
            boolean newline = false;
            for (int n; (n = in.read(buf)) != -1;) {
                total += n;
                if (total > MAX_MANIFEST) throw new IOException("oversized overlay manifest");
                digest.update(buf, 0, n);
                for (int i = 0; i < n && !newline; ++i) {
                    if (buf[i] == '\n') newline = true;
                    else {
                        if (header.size() >= 128) throw new IOException("invalid overlay manifest");
                        header.write(buf[i]);
                    }

                }
            }
            String first = new String(header.toByteArray(), StandardCharsets.US_ASCII);
            if (!newline || !first.matches("DM_OVERLAY_V1 [0-9a-f]{64}"))
                throw new IOException("invalid overlay manifest");
            if (expected != null && !first.equals("DM_OVERLAY_V1 " + expected))
                throw new IncompatibleOverlay();
            return digest.digest();
        }
    }

    static byte[] packInfo(File file) throws IOException {
        try (FileInputStream in = new FileInputStream(file); ByteArrayOutputStream out = new ByteArrayOutputStream()) {
            byte[] buf = new byte[4096];
            for (int n; (n = in.read(buf)) != -1;) {
                if (out.size() + n > MAX_PACK_INFO) throw new IOException("oversized pack info");
                out.write(buf, 0, n);
            }
            return out.toByteArray();
        }
    }

    private static Map<String, byte[]> identities(File root, String expected) throws IOException {
        Map<String, byte[]> result = new TreeMap<>();
        File overlay = new File(root, "overlay");
        if (Files.isSymbolicLink(overlay.toPath()) || !overlay.isDirectory())
            throw new IOException("invalid overlay directory");
        result.put("overlay", manifest(new File(overlay, "overlay.manifest"), expected));
        File variants = new File(root, "overlay_variants");
        if (Files.isSymbolicLink(variants.toPath())) throw new IOException("invalid overlay variants");
        if (!variants.exists()) return result;
        File[] entries = variants.listFiles();
        if (!variants.isDirectory() || entries == null || entries.length > 64)
            throw new IOException("invalid overlay variants");
        for (File entry : entries) {
            if (Files.isSymbolicLink(entry.toPath()) || !entry.isDirectory()
                    || !entry.getName().matches("[A-Za-z0-9_.+-]+")
                    || entry.getName().equals(".") || entry.getName().equals(".."))
                throw new IOException("invalid overlay variant");
            result.put("overlay_variants/" + entry.getName(), manifest(new File(entry, "overlay.manifest"), expected));
        }
        return result;
    }

    enum OverlayStatus { COMPATIBLE, INCOMPATIBLE, INVALID }

    /** Read-only generation preflight. Native startup still validates every payload. */
    static OverlayStatus generationOverlay(File generation, String expected) {
        return sourceOverlay(new File(generation, "android"), expected);
    }

    /** Read-only external pack preflight; does not modify user-provided inputs. */
    static OverlayStatus sourceOverlay(File source, String expected) {
        if (expected == null || !expected.matches("[0-9a-f]{64}"))
            throw new IllegalArgumentException("invalid expected overlay identity");
        try {
            identities(source, expected);
            return OverlayStatus.COMPATIBLE;
        } catch (IncompatibleOverlay mismatch) {
            return OverlayStatus.INCOMPATIBLE;
        } catch (IOException | SecurityException invalid) {
            return OverlayStatus.INVALID;
        }
    }

    private static boolean same(Map<String, byte[]> a, Map<String, byte[]> b) {
        if (!a.keySet().equals(b.keySet())) return false;
        for (String key : a.keySet()) if (!Arrays.equals(a.get(key), b.get(key))) return false;
        return true;
    }

    static boolean needsImport(File source, File runtime, String want, String have, boolean requireInfo) throws IOException {
        File pending = new File(runtime, PENDING);
        if (Files.isSymbolicLink(pending.toPath())) throw new IOException("invalid import marker");
        if (want == null) {
            if (requireInfo || pending.exists() || new File(runtime, "import.part").exists())
                throw new IOException("import source unavailable");
            return false; // Preserve directly installed legacy workspaces.
        }
        Map<String, byte[]> sourceIds = identities(source, null); // Invalid source must never silently fall back.
        if (pending.exists() || new File(runtime, "import.part").exists() || !want.equals(have)) return true;
        try { return !same(sourceIds, identities(runtime, null)); }
        catch (IOException invalidRuntime) { return true; }
    }

    static void importPack(File source, File runtime, Progress progress) throws IOException {
        for (String item : REQUIRED) if (!new File(source, item).exists()) throw new IOException("missing " + item);
        Map<String, byte[]> sourceIds = identities(source, null);
        if (!runtime.isDirectory() && !runtime.mkdirs()) throw new IOException("cannot create runtime");
        File pending = new File(runtime, PENDING);
        if (Files.isSymbolicLink(pending.toPath()) || (pending.exists() && !pending.isFile()))
            throw new IOException("invalid import marker");
        // Persist before touching import.part or any installed item. A crash at
        // any point forces a retry even when pack_info and manifests match.
        try (FileOutputStream out = new FileOutputStream(pending)) {
            out.write(1);
            out.getFD().sync();
        }
        ArrayList<String> items = new ArrayList<>(Arrays.asList(REQUIRED));
        if (new File(source, "overlay_variants").isDirectory()) items.add("overlay_variants");
        File part = new File(runtime, "import.part");
        deleteTree(part);
        long total = 0;
        for (String item : items) total += treeSize(new File(source, item));
        final long sum = total;
        long[] done = {0};
        int[] shown = {-1};
        byte[] buffer = new byte[1 << 20];
        for (String item : items) copyTree(new File(source, item), new File(part, item), buffer, n -> {
            done[0] += n;
            int percent = (int)(done[0] * 100 / Math.max(1, sum));
            if (percent != shown[0]) { shown[0] = percent; progress.percent(percent); }
        });
        if (!same(sourceIds, identities(part, null)) || !same(sourceIds, identities(source, null))
                || !Arrays.equals(packInfo(new File(source, "pack_info.txt")),
                                  packInfo(new File(part, "pack_info.txt"))))
            throw new IOException("import source changed");
        // Commit pack_info last; PENDING additionally protects same-pack
        // overlay-only updates if interrupted during any individual rename.
        for (String item : items) if (!item.equals("pack_info.txt")) replace(part, runtime, item);
        if (!items.contains("overlay_variants")) deleteTree(new File(runtime, "overlay_variants"));
        replace(part, runtime, "pack_info.txt");
        deleteTree(part);
        if (!pending.delete()) throw new IOException("cannot clear import marker");
    }

    private static void replace(File part, File runtime, String item) throws IOException {
        File from = new File(part, item), to = new File(runtime, item);
        deleteTree(to);
        if (!from.renameTo(to)) throw new IOException("rename " + item);
    }

    private static long treeSize(File f) throws IOException {
        if (Files.isSymbolicLink(f.toPath())) throw new IOException("symlink in import");
        if (!f.isDirectory()) return f.length();
        File[] entries = f.listFiles();
        if (entries == null) throw new IOException("list " + f.getName());
        long n = 0;
        for (File child : entries) n += treeSize(child);
        return n;
    }

    private static void copyTree(File from, File to, byte[] buffer, Copied copied) throws IOException {
        if (Files.isSymbolicLink(from.toPath())) throw new IOException("symlink in import");
        if (from.isDirectory()) {
            if (!to.isDirectory() && !to.mkdirs()) throw new IOException("mkdir " + to.getName());
            File[] entries = from.listFiles();
            if (entries == null) throw new IOException("list " + from.getName());
            for (File child : entries) copyTree(child, new File(to, child.getName()), buffer, copied);
            return;
        }
        File parent = to.getParentFile();
        if (parent != null && !parent.isDirectory() && !parent.mkdirs()) throw new IOException("mkdir " + parent.getName());
        try (FileInputStream in = new FileInputStream(from); FileOutputStream out = new FileOutputStream(to)) {
            for (int n; (n = in.read(buffer)) > 0;) { out.write(buffer, 0, n); copied.bytes(n); }
        }
    }

    private static void deleteTree(File f) throws IOException {
        if (Files.isSymbolicLink(f.toPath())) { Files.delete(f.toPath()); return; }
        File[] entries = f.isDirectory() ? f.listFiles() : null;
        if (entries != null) for (File child : entries) deleteTree(child);
        if (f.exists() && !f.delete()) throw new IOException("delete " + f.getName());
    }
}
