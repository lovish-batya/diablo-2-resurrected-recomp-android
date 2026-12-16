// One game-preparation job: stages the player's inputs, runs the preparation steps in a private work directory, installs the
// result through GenerationStore and always removes the temporary key copy. Plain Java without Android classes, testable on the
// host (dm/android/tests/PreparationJobTest.java). The job owns no Activity; callers observe it through a Listener.
//
// Secrets: the player's keys are copied only into work/job/secret/, are never logged, and are deleted on success, failure and
// cancellation. After a process death recover() deletes anything left over. Deleted flash data is not securely erased:
// the zero overwrite before deletion is best effort.
package com.lovish.d2rmobile;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.io.RandomAccessFile;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.nio.file.StandardOpenOption;
import java.nio.file.attribute.PosixFilePermissions;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.concurrent.atomic.AtomicBoolean;

final class PreparationJob {
    enum State { STAGING, RUNNING, INSTALLING, DONE, FAILED, CANCELLED }

    interface Opener {
        InputStream open() throws IOException;
        /** File name for staging; the extension decides how a package is read. */
        default String name() { return "package.nsp"; }
        /** Size in bytes when known, else -1. */
        default long length() { return -1; }
    }
    interface Listener { void onState(State state, String step, int percent); }

    interface Step {
        String name();
        void run(Context context) throws Exception;
    }

    /** A failure whose message is written for the player and contains no secret. */
    static final class UserException extends Exception {
        private static final long serialVersionUID = 1L;
        UserException(String message) { super(message); }
    }

    static final class Cancelled extends RuntimeException {
        private static final long serialVersionUID = 1L;
        Cancelled() { super("cancelled", null, false, false); }
    }

    static final class Inputs {
        final Opener keys;
        final Opener titleKeys;
        final List<Opener> packages;
        Inputs(Opener keys, Opener titleKeys, List<Opener> packages) {
            this.keys = keys;
            this.titleKeys = titleKeys;
            this.packages = new ArrayList<>(packages);
        }
    }

    static final class Options {
        final long requiredBytes;
        final boolean keepTools;
        Options(long requiredBytes, boolean keepTools) { this.requiredBytes = requiredBytes; this.keepTools = keepTools; }
    }

    static final class Outcome {
        final State state;
        final String message;
        final File generation;
        /** False when the work directory could not be fully removed; recover() retries at the next start. */
        final boolean cleanedUp;
        Outcome(State state, String message, File generation, boolean cleanedUp) {
            this.state = state; this.message = message; this.generation = generation; this.cleanedUp = cleanedUp;
        }
    }

    final class Context {
        private final File work, output, keys, titleKeys;
        private final List<Opener> packages;
        private Context(File work, File output, File keys, File titleKeys, List<Opener> packages) {
            this.work = work; this.output = output; this.keys = keys; this.titleKeys = titleKeys; this.packages = packages;
        }
        /** Staging directory that becomes the installed generation. */
        File output() { return output; }
        /** The job's private work directory; removed when the job ends. */
        File work() { return work; }
        File tools() { return new File(work, "tools"); }
        File temporary() { return new File(work, "tmp"); }
        /** Previously kept tools, or null. Only tools are ever kept, never keys. */
        File keptTools() { File f = retainedTools(); return f.isDirectory() ? f : null; }
        File keys() { return keys; }
        /** Null when the player gave no title-key file. */
        File titleKeys() { return titleKeys; }
        List<Opener> packages() { return packages; }
        void checkCancelled() { if (cancelled.get() || Thread.currentThread().isInterrupted()) throw new Cancelled(); }
        void progress(int percent) { notifyState(State.RUNNING, currentStep, Math.max(0, Math.min(100, percent))); }
    }

    private static final long KEY_LIMIT = 1L << 20;
    private static final long SPACE_MARGIN = 64L << 20;

    static long requiredFreeSpace(long requiredBytes) {
        return requiredBytes < 0 || requiredBytes > Long.MAX_VALUE - SPACE_MARGIN
                ? Long.MAX_VALUE : requiredBytes + SPACE_MARGIN;
    }
    private static final Set<String> ACTIVE = new HashSet<>();

    private final File root;
    private final GenerationStore store;
    private final List<Step> steps;
    private final Inputs inputs;
    private final Options options;
    private final Listener listener;
    private final AtomicBoolean cancelled = new AtomicBoolean();
    private volatile String currentStep = "";
    private volatile Outcome outcome;
    private Thread worker;

    PreparationJob(File root, GenerationStore store, List<Step> steps, Inputs inputs, Options options, Listener listener) {
        this.root = root;
        this.store = store;
        this.steps = new ArrayList<>(steps);
        this.inputs = inputs;
        this.options = options;
        this.listener = listener;
    }

    private File workRoot() { return new File(root, "work"); }
    private File retainedTools() { return new File(root, "retained/tools"); }

    /** Run at start-up: removes the work left by a killed process (the only place a key copy can survive). */
    static void recover(File root) throws IOException { GenerationStore.deleteTree(new File(root, "work")); }

    /** Deletes tools kept by an earlier job. */
    static void clearRetained(File root) throws IOException { GenerationStore.deleteTree(new File(root, "retained")); }

    synchronized void start() {
        if (worker != null) throw new IllegalStateException("already started");
        synchronized (ACTIVE) {
            if (!ACTIVE.add(root.getAbsolutePath())) throw new IllegalStateException("another job is running");
        }
        worker = new Thread(() -> {
            try { outcome = run(); }
            finally { synchronized (ACTIVE) { ACTIVE.remove(root.getAbsolutePath()); } }
            synchronized (this) { notifyAll(); }
            notifyState(outcome.state, currentStep, outcome.state == State.DONE ? 100 : 0);
        }, "dm-prepare");
        worker.start();
    }

    void cancel() {
        cancelled.set(true);
        Thread t = worker;
        if (t != null) t.interrupt();
    }

    /** Waits for the terminal outcome; null on timeout. */
    synchronized Outcome await(long millis) throws InterruptedException {
        long end = System.currentTimeMillis() + millis;
        while (outcome == null) {
            long left = end - System.currentTimeMillis();
            if (left <= 0) return null;
            wait(left);
        }
        return outcome;
    }

    private void notifyState(State state, String step, int percent) {
        try { listener.onState(state, step, percent); } catch (RuntimeException ignored) { }
    }

    private Outcome run() {
        State end = State.FAILED;
        String message = "Preparation failed.";
        File generation = null, staged = null;
        File job = new File(workRoot(), "job");
        try {
            notifyState(State.STAGING, "inputs", 0);
            Files.createDirectories(root.toPath());
            long required = requiredFreeSpace(options.requiredBytes);
            if (required == Long.MAX_VALUE || root.getUsableSpace() < required)
                throw new UserException("Not enough free storage.");
            GenerationStore.deleteTree(workRoot());
            Files.createDirectories(job.toPath());
            File secret = new File(job, "secret");
            Files.createDirectory(secret.toPath());
            restrict(secret, "rwx------");
            for (String dir : new String[] {"tools", "tmp"}) Files.createDirectory(new File(job, dir).toPath());
            File keys = copyLimited(inputs.keys, new File(secret, "prod.keys"), "keys");
            File titleKeys = inputs.titleKeys == null ? null : copyLimited(inputs.titleKeys, new File(secret, "title.keys"), "title keys");
            if (inputs.packages.isEmpty()) throw new UserException("Select the folder with your game packages.");
            staged = store.begin();
            Context context = new Context(job, staged, keys, titleKeys, inputs.packages);
            for (Step step : steps) {
                context.checkCancelled();
                currentStep = step.name();
                notifyState(State.RUNNING, currentStep, 0);
                step.run(context);
            }
            context.checkCancelled();
            currentStep = "install";
            notifyState(State.INSTALLING, currentStep, 0);
            // Once the switch starts it is atomic and no longer cancellable.
            GenerationStore.writeManifest(staged);
            File toCommit = staged;
            staged = null;
            generation = store.commit(toCommit);
            end = State.DONE;
            message = null;
        } catch (Cancelled | InterruptedException e) {
            end = State.CANCELLED;
            message = null;
        } catch (UserException e) {
            message = e.getMessage();
        } catch (Throwable t) {
            if (cancelled.get() && (t instanceof java.nio.channels.ClosedByInterruptException || t instanceof java.io.InterruptedIOException)) {
                end = State.CANCELLED;
                message = null;
            } else {
                // The exception text is dropped on purpose: it may contain key material or file contents.
                message = "Step \"" + currentStep + "\" failed (" + t.getClass().getSimpleName() + ").";
            }
        } finally {
            Thread.interrupted();   // a pending cancel interrupt must not break the cleanup below
            if (staged != null) try { store.abort(staged); } catch (IOException ignored) { }
        }
        boolean clean = cleanup(job);
        return new Outcome(end, message, generation, clean);
    }

    private static void restrict(File file, String mode) {
        try { Files.setPosixFilePermissions(file.toPath(), PosixFilePermissions.fromString(mode)); }
        catch (IOException | UnsupportedOperationException ignored) { }
    }

    private static File copyLimited(Opener opener, File target, String what) throws IOException, UserException {
        long total = 0;
        try (InputStream in = opener.open();
             OutputStream out = Files.newOutputStream(target.toPath(), StandardOpenOption.CREATE_NEW, StandardOpenOption.WRITE)) {
            restrict(target, "rw-------");
            byte[] buffer = new byte[8192];
            for (int n; (n = in.read(buffer)) > 0; ) {
                total += n;
                if (total > KEY_LIMIT) throw new UserException("The " + what + " file is too large.");
                out.write(buffer, 0, n);
            }
        }
        if (total == 0) throw new UserException("The " + what + " file is empty.");
        return target;
    }

    private boolean cleanup(File job) {
        boolean clean = true;
        File secret = new File(job, "secret");
        File[] secrets = secret.listFiles();
        if (secrets != null) for (File f : secrets) overwrite(f);
        File tools = new File(job, "tools");
        try {
            if (options.keepTools && tools.isDirectory() && keepable(tools)) {
                GenerationStore.deleteTree(new File(root, "retained"));
                Files.createDirectories(new File(root, "retained").toPath());
                Files.move(tools.toPath(), retainedTools().toPath(), StandardCopyOption.ATOMIC_MOVE);
            }
        } catch (IOException e) { clean = false; }
        try { GenerationStore.deleteTree(workRoot()); } catch (IOException e) { clean = false; }
        return clean;
    }

    // Tools only: refuse to keep a directory that holds a file named like key material.
    private static boolean keepable(File tools) {
        File[] all = tools.listFiles();
        if (all == null) return true;
        for (File f : all) {
            String name = f.getName().toLowerCase(java.util.Locale.ROOT);
            if (name.endsWith(".keys") || (f.isDirectory() && !keepable(f))) return false;
        }
        return true;
    }

    private static void overwrite(File file) {
        try (RandomAccessFile f = new RandomAccessFile(file, "rw")) {
            long length = f.length();
            byte[] zeros = new byte[8192];
            for (long done = 0; done < length; done += zeros.length) f.write(zeros, 0, (int) Math.min(zeros.length, length - done));
            f.getFD().sync();
        } catch (IOException ignored) { }
    }
}
