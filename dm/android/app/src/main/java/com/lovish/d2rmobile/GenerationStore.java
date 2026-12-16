// Versioned, verified installation of prepared game data with an atomic switch between whole generations.
// Plain Java without Android classes, testable on the host (dm/android/tests/GenerationStoreTest.java).
//
// Layout under the root: generations/g<N>/ (complete, with MANIFEST.tsv), staging/s<N>/ (in progress) and
// the pointer file "current" ("g<N>\t<sha256 of that generation's MANIFEST.tsv>"). The pointer is replaced with one
// rename, so a reader sees either the old generation or the new one, never a mixture. Saves live outside the root
// and are never touched here. Callers must run one job at a time and call recover() at start-up.
package com.lovish.d2rmobile;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;
import java.nio.file.FileVisitResult;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.NoSuchFileException;
import java.nio.file.Path;
import java.nio.file.SimpleFileVisitor;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.BasicFileAttributes;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Locale;
import java.util.Map;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

final class GenerationStore {
    /** Test hook: throwing here models a process death at that boundary. */
    interface Hook { void at(String point) throws IOException; }
    interface Warning { void warn(String message); }

    static final String MANIFEST = "MANIFEST.tsv";
    private static final long MANIFEST_LIMIT = 4L * 1024 * 1024;
    private static final int MAX_FILES = 200_000;
    private static final int MAX_DEPTH = 16;
    private static final int MAX_NAME = 255;
    private static final Pattern LINE = Pattern.compile("([0-9a-f]{64})\t(\\d{1,15})\t(.+)");
    private static final Pattern POINTER = Pattern.compile("g(\\d{1,9})\t([0-9a-f]{64})\n?");

    private final File root;
    private final Hook hook;
    private final Warning warning;

    GenerationStore(File root, Hook hook) {
        this(root, hook, null);
    }

    GenerationStore(File root, Hook hook, Warning warning) {
        this.root = root;
        this.hook = hook == null ? point -> { } : hook;
        this.warning = warning == null ? message -> System.err.println("dm-generation: " + message) : warning;
    }

    private File generations() { return new File(root, "generations"); }
    private File staging() { return new File(root, "staging"); }
    private File pointer() { return new File(root, "current"); }

    private static String readPointer(File file) throws IOException {
        BasicFileAttributes attributes = Files.readAttributes(
                file.toPath(), BasicFileAttributes.class, LinkOption.NOFOLLOW_LINKS);
        if (!attributes.isRegularFile() || attributes.size() > 128)
            throw new IOException("invalid generation pointer");
        return new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8);
    }

    /** Removes unfinished work, but never discards a previously committed generation. */
    void recover() throws IOException {
        deleteTree(staging());
        deleteTree(new File(root, "current.tmp"));
        deleteTree(new File(root, "previous.tmp"));
    }

    /** Existing or interrupted preparation must not be mistaken for a fresh install. */
    boolean hasRecoveryData() {
        if (Files.exists(pointer().toPath(), LinkOption.NOFOLLOW_LINKS)
                || Files.exists(new File(root, "current.tmp").toPath(), LinkOption.NOFOLLOW_LINKS))
            return true;
        for (File dir : new File[] {generations(), staging()}) {
            if (!Files.exists(dir.toPath(), LinkOption.NOFOLLOW_LINKS)) continue;
            if (!Files.isDirectory(dir.toPath(), LinkOption.NOFOLLOW_LINKS)) return true;
            File[] files = dir.listFiles();
            if (files == null || files.length != 0) return true;
        }
        return false;
    }

    /** The active generation if it is intact (all manifest files present with the right size; deep also re-hashes). */
    File current(boolean deep) {
        try {
            String text = readPointer(pointer());
            Matcher m = POINTER.matcher(text);
            if (!m.matches()) return null;
            File dir = new File(generations(), "g" + Long.parseLong(m.group(1)));
            if (!Files.isDirectory(dir.toPath(), LinkOption.NOFOLLOW_LINKS)) return null;
            byte[] manifest = readManifest(new File(dir, MANIFEST));
            if (!hex(sha256().digest(manifest)).equals(m.group(2))) return null;
            verify(dir, parse(manifest), deep);
            return dir;
        } catch (IOException | SecurityException e) {
            return null;
        }
    }

    /** Creates an empty exclusive staging directory; the caller fills it and writes MANIFEST.tsv. */
    File begin() throws IOException {
        deleteTree(staging());
        Files.createDirectories(staging().toPath());
        Files.createDirectories(generations().toPath());
        long next = 1;
        File[] all = generations().listFiles();
        if (all != null) for (File g : all) next = Math.max(next, idOf(g.getName()) + 1);
        File active = current(false);
        if (active != null) next = Math.max(next, idOf(active.getName()) + 1);
        File dir = new File(staging(), "s" + next);
        Files.createDirectory(dir.toPath());
        return dir;
    }

    /** Discards a staging directory after a failure or cancellation. */
    void abort(File staged) throws IOException { deleteTree(staged); }

    /** Writes MANIFEST.tsv for every regular file in the staged tree; anything else in the tree is refused. */
    static void writeManifest(File staged) throws IOException {
        Path base = staged.toPath();
        java.util.TreeMap<String, String> lines = new java.util.TreeMap<>();
        Files.walkFileTree(base, new SimpleFileVisitor<Path>() {
            @Override public FileVisitResult visitFile(Path file, BasicFileAttributes a) throws IOException {
                if (!a.isRegularFile()) throw new IOException("unexpected file type");
                String rel = base.relativize(file).toString().replace(File.separatorChar, '/');
                if (rel.equals(MANIFEST)) throw new IOException("manifest already present");
                lines.put(rel, hex(digest(file)) + "\t" + a.size() + "\t" + rel + "\n");
                return FileVisitResult.CONTINUE;
            }
        });
        StringBuilder text = new StringBuilder();
        for (String line : lines.values()) text.append(line);
        Files.write(new File(staged, MANIFEST).toPath(), text.toString().getBytes(StandardCharsets.UTF_8),
                StandardOpenOption.CREATE_NEW, StandardOpenOption.WRITE);
    }

    /** Verifies the staged tree against its manifest, then switches to it atomically. */
    File commit(File staged) throws IOException {
        File oldActive = current(false);
        File oldPrevious = recordedPrevious();
        long id = idOf(staged.getName());
        byte[] manifest = readManifest(new File(staged, MANIFEST));
        verify(staged, parse(manifest), true);
        hook.at("verified");
        File target = new File(generations(), "g" + id);
        if (target.exists()) throw new IOException("generation exists");
        Files.move(staged.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE);
        syncDirectory(generations(), "Could not sync generation directory.");
        hook.at("moved");
        File temporary = new File(root, "current.tmp");
        try (FileChannel out = FileChannel.open(temporary.toPath(), StandardOpenOption.CREATE,
                StandardOpenOption.TRUNCATE_EXISTING, StandardOpenOption.WRITE)) {
            out.write(java.nio.ByteBuffer.wrap(("g" + id + "\t" + hex(sha256().digest(manifest)) + "\n")
                    .getBytes(StandardCharsets.UTF_8)));
            out.force(true);
        }
        hook.at("pointer-written");
        Files.move(temporary.toPath(), pointer().toPath(), StandardCopyOption.ATOMIC_MOVE);
        syncDirectory(root, "Could not sync current generation pointer.");
        hook.at("switched");
        // Keep the immediate previous generation for recovery. Only a
        // previously recorded recovery generation may be reclaimed; unknown
        // or interrupted generations are never guessed to be disposable.
        if (oldActive != null) {
            try {
                hook.at("previous-pointer");
                byte[] previousManifest = readManifest(new File(oldActive, MANIFEST));
                File previousTemporary = new File(root, "previous.tmp");
                try (FileChannel out = FileChannel.open(previousTemporary.toPath(),
                        StandardOpenOption.CREATE, StandardOpenOption.TRUNCATE_EXISTING, StandardOpenOption.WRITE)) {
                    out.write(java.nio.ByteBuffer.wrap((oldActive.getName() + "\t"
                            + hex(sha256().digest(previousManifest)) + "\n").getBytes(StandardCharsets.UTF_8)));
                    out.force(true);
                }
                Files.move(previousTemporary.toPath(), new File(root, "previous").toPath(),
                        StandardCopyOption.ATOMIC_MOVE, StandardCopyOption.REPLACE_EXISTING);
                hook.at("previous-sync");
                if (!syncDirectory(root, "Could not sync previous generation pointer; older data was retained."))
                    return target;
            } catch (IOException | SecurityException e) {
                warning.warn("Could not record previous generation; older data was retained.");
                return target;
            }
            if (oldPrevious != null && !oldPrevious.equals(oldActive) && !oldPrevious.equals(target)) {
                try {
                    hook.at("previous-cleanup");
                    deleteTree(oldPrevious);
                } catch (IOException | SecurityException e) {
                    warning.warn("Could not finish older generation cleanup; some data may remain.");
                }
            }
        }
        return target;
    }

    private File recordedPrevious() {
        final String text;
        try {
            text = readPointer(new File(root, "previous"));
        } catch (NoSuchFileException absent) {
            return null;
        } catch (IOException | SecurityException e) {
            warning.warn("Previous generation pointer is unreadable; older data was retained.");
            return null;
        }
        try {
            Matcher m = POINTER.matcher(text);
            if (!m.matches()) throw new IOException("invalid pointer");
            File dir = new File(generations(), "g" + Long.parseLong(m.group(1)));
            if (!Files.isDirectory(dir.toPath(), LinkOption.NOFOLLOW_LINKS)) throw new IOException("missing generation");
            byte[] manifest = readManifest(new File(dir, MANIFEST));
            if (!hex(sha256().digest(manifest)).equals(m.group(2))) throw new IOException("invalid manifest");
            verify(dir, parse(manifest), false);
            return dir;
        } catch (IOException | SecurityException e) {
            warning.warn("Previous generation pointer is invalid; older data was retained.");
            return null;
        }
    }

    private static long idOf(String name) throws IOException {
        Matcher m = Pattern.compile("[gs](\\d{1,9})").matcher(name);
        if (!m.matches()) throw new IOException("unexpected name " + name);
        return Long.parseLong(m.group(1));
    }

    private static byte[] readManifest(File file) throws IOException {
        BasicFileAttributes a = Files.readAttributes(file.toPath(), BasicFileAttributes.class, LinkOption.NOFOLLOW_LINKS);
        if (!a.isRegularFile() || a.size() < 1 || a.size() > MANIFEST_LIMIT) throw new IOException("bad manifest");
        return Files.readAllBytes(file.toPath());
    }

    private static final class Entry {
        final String hash; final long size;
        Entry(String hash, long size) { this.hash = hash; this.size = size; }
    }

    private static Map<String, Entry> parse(byte[] manifest) throws IOException {
        String text = new String(manifest, StandardCharsets.UTF_8);
        if (!text.endsWith("\n") || text.indexOf('\r') >= 0) throw new IOException("bad manifest");
        Map<String, Entry> entries = new HashMap<>();
        Set<String> folded = new HashSet<>();
        for (String line : text.substring(0, text.length() - 1).split("\n", -1)) {
            Matcher m = LINE.matcher(line);
            if (!m.matches()) throw new IOException("bad manifest line");
            String path = m.group(3);
            checkPath(path);
            if (entries.size() >= MAX_FILES || !folded.add(path.toLowerCase(Locale.ROOT)))
                throw new IOException("too many or duplicate manifest paths");
            entries.put(path, new Entry(m.group(1), Long.parseLong(m.group(2))));
        }
        if (entries.isEmpty()) throw new IOException("empty manifest");
        return entries;
    }

    private static void checkPath(String path) throws IOException {
        String[] parts = path.split("/", -1);
        if (parts.length > MAX_DEPTH || path.equals(MANIFEST)) throw new IOException("bad path");
        for (String part : parts) {
            if (part.isEmpty() || part.equals(".") || part.equals("..") || part.length() > MAX_NAME)
                throw new IOException("bad path");
            for (int i = 0; i < part.length(); i++) {
                char c = part.charAt(i);
                if (c < 0x20 || c == 0x7f || c == '\\' || c == ':') throw new IOException("bad path");
            }
        }
    }

    /** Every manifest file exists with its size (and hash when deep), and nothing else is in the tree. */
    private static void verify(File dir, Map<String, Entry> entries, boolean deep) throws IOException {
        Path base = dir.toPath();
        Set<String> seen = new HashSet<>();
        Files.walkFileTree(base, new SimpleFileVisitor<Path>() {
            @Override public FileVisitResult visitFile(Path file, BasicFileAttributes a) throws IOException {
                String rel = base.relativize(file).toString().replace(File.separatorChar, '/');
                if (rel.equals(MANIFEST) && a.isRegularFile()) return FileVisitResult.CONTINUE;
                Entry e = entries.get(rel);
                if (!a.isRegularFile() || e == null || a.size() != e.size) throw new IOException("unexpected file");
                if (deep && !hex(digest(file)).equals(e.hash)) throw new IOException("hash mismatch");
                seen.add(rel);
                return FileVisitResult.CONTINUE;
            }
        });
        if (seen.size() != entries.size()) throw new IOException("missing files");
    }

    private static byte[] digest(Path file) throws IOException {
        MessageDigest d = sha256();
        try (InputStream in = Files.newInputStream(file, LinkOption.NOFOLLOW_LINKS)) {
            byte[] buffer = new byte[1 << 16];
            for (int n; (n = in.read(buffer)) > 0; ) d.update(buffer, 0, n);
        }
        return d.digest();
    }

    static MessageDigest sha256() {
        try { return MessageDigest.getInstance("SHA-256"); }
        catch (NoSuchAlgorithmException e) { throw new AssertionError(e); }
    }

    static String hex(byte[] bytes) {
        StringBuilder text = new StringBuilder(bytes.length * 2);
        for (byte b : bytes) text.append(String.format(Locale.ROOT, "%02x", b & 255));
        return text.toString();
    }

    // Best effort: not every filesystem lets a directory be opened for sync.
    private boolean syncDirectory(File dir, String message) {
        try (FileChannel channel = FileChannel.open(dir.toPath(), StandardOpenOption.READ)) {
            channel.force(true);
            return true;
        } catch (IOException | SecurityException | UnsupportedOperationException e) {
            warning.warn(message);
            return false;
        }
    }

    /** Deletes a tree without following symbolic links. */
    static void deleteTree(File file) throws IOException {
        Path path = file.toPath();
        if (!Files.exists(path, LinkOption.NOFOLLOW_LINKS)) return;
        Files.walkFileTree(path, new SimpleFileVisitor<Path>() {
            @Override public FileVisitResult visitFile(Path f, BasicFileAttributes a) throws IOException {
                Files.delete(f);
                return FileVisitResult.CONTINUE;
            }
            @Override public FileVisitResult postVisitDirectory(Path d, IOException e) throws IOException {
                if (e != null) throw e;
                Files.delete(d);
                return FileVisitResult.CONTINUE;
            }
        });
    }
}
