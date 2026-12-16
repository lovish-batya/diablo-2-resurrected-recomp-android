// The preparation steps of one game-preparation job, as PreparationJob.Steps: stage the selected packages, extract them,
// generate the pack, and assemble the installed layout. Each tool step runs a packaged tool through ToolProcess.
// Plain Java without Android classes (the Android parts come in through DeviceTools); testable on the host
// (dm/android/tests/PrepareStepsTest.java).
package com.lovish.d2rmobile;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

final class PrepareSteps {
    static final String SIZE_UNKNOWN = "Game package size is unavailable or too large.";
    static final String SIZE_CHANGED = "Game package size changed.";
    /** What the steps need from the platform: how to start the embedded Python and the tools it uses. */
    interface DeviceTools {
        /** Command line that runs a script with the embedded Python. */
        List<String> python(File script, String... arguments);
        /** Environment of every tool run (module paths, tool locations, temporary directory); DM_PIDFILE is set by the steps. */
        Map<String, String> environment(File work);
        ToolProcess.Killer killer(File pidFile);
        /** dm/android/device/scripts and dm/tools of the extracted script tree. */
        File deviceScripts();
        File dmTools();
    }

    /** Percent ranges of the pack stages, from the stage markers d2rm_android.py prints; weights follow measured timings. */
    static final String[] PACK_STAGES = {"patch", "assets", "overlay", "shader-packs", "translate", "finish"};
    static final int[] PACK_START = {0, 4, 11, 29, 50, 97};

    /** Peak working storage: the staged packages, the extracted content and the output, plus margin for caches. */
    static long addPackageBytes(long total, long size) {
        if (total < 0 || size < 0) return -1;
        return total > Long.MAX_VALUE - size ? Long.MAX_VALUE : total + size;
    }

    static long requiredBytes(long packageBytes) {
        long base = 9L << 30;
        if (packageBytes < 0 || packageBytes > (Long.MAX_VALUE - base) / 2) return Long.MAX_VALUE;
        return 2 * packageBytes + base;
    }

    private PrepareSteps() { }

    static List<PreparationJob.Step> create(DeviceTools tools, String expectedOverlay) {
        List<PreparationJob.Step> steps = new ArrayList<>();
        steps.add(new Stage());
        steps.add(new Extract(tools));
        steps.add(new Pack(tools));
        steps.add(new Assemble(tools, expectedOverlay));
        return steps;
    }

    static File gameDir(PreparationJob.Context c) { return new File(c.work(), "game"); }

    private static String extensionOf(String name) throws PreparationJob.UserException {
        String lower = name.toLowerCase(Locale.ROOT);
        if (lower.endsWith(".nsp")) return ".nsp";
        if (lower.endsWith(".xci")) return ".xci";
        throw new PreparationJob.UserException("Only .nsp and .xci game packages are supported.");
    }

    private abstract static class ToolStep implements PreparationJob.Step {
        final DeviceTools tools;
        ToolStep(DeviceTools tools) { this.tools = tools; }

        /** Runs a tool; stage and error lines are handled by the callback; returns the exit code. */
        int run(PreparationJob.Context c, List<String> command, Map<String, String> extra, ToolProcess.Lines lines)
                throws IOException, InterruptedException {
            File pid = new File(c.temporary(), "tool.pid");
            Map<String, String> env = new LinkedHashMap<>(tools.environment(c.work()));
            env.put("DM_PIDFILE", pid.getAbsolutePath());
            env.putAll(extra);
            return ToolProcess.run(command, env, c.work(), new File(c.temporary(), name() + ".log"), lines,
                    () -> Thread.currentThread().isInterrupted() || cancelled(c), tools.killer(pid));
        }

        private static boolean cancelled(PreparationJob.Context c) {
            try { c.checkCancelled(); return false; } catch (PreparationJob.Cancelled e) { return true; }
        }
    }

    /** Copies the selected packages into private storage; the extraction tool needs real file paths. */
    static final class Stage implements PreparationJob.Step {
        @Override public String name() { return "stage"; }

        @Override public void run(PreparationJob.Context c) throws Exception {
            File in = new File(c.work(), "in");
            Files.createDirectories(in.toPath());
            long total = 0;
            for (PreparationJob.Opener opener : c.packages()) total = addPackageBytes(total, opener.length());
            if (total < 0 || total == Long.MAX_VALUE)
                throw new PreparationJob.UserException(SIZE_UNKNOWN);
            long done = 0;
            int index = 0;
            byte[] buffer = new byte[1 << 20];
            for (PreparationJob.Opener opener : c.packages()) {
                long expected = opener.length();
                if (expected < 0) throw new PreparationJob.UserException(SIZE_UNKNOWN);
                File target = new File(in, String.format(Locale.ROOT, "pkg%02d%s", index++, extensionOf(opener.name())));
                try (InputStream source = opener.open(); OutputStream out = Files.newOutputStream(target.toPath())) {
                    int n;
                    long copied = 0;
                    while ((n = source.read(buffer)) > 0) {
                        if (n > expected - copied) throw new PreparationJob.UserException(SIZE_CHANGED);
                        out.write(buffer, 0, n);
                        copied += n;
                        done += n;
                        c.checkCancelled();
                        if (total > 0) c.progress((int) (done * 100 / total));
                    }
                    if (copied != expected) throw new PreparationJob.UserException(SIZE_CHANGED);
                }
            }
        }
    }

    static final class Extract extends ToolStep {
        Extract(DeviceTools tools) { super(tools); }
        @Override public String name() { return "extract"; }

        @Override public void run(PreparationJob.Context c) throws Exception {
            File game = gameDir(c);
            List<String> arguments = new ArrayList<>();
            arguments.add("--keys");
            arguments.add(c.keys().getAbsolutePath());
            if (c.titleKeys() != null) {
                arguments.add("--title-keys");
                arguments.add(c.titleKeys().getAbsolutePath());
            }
            arguments.add("--output");
            arguments.add(game.getAbsolutePath());
            arguments.add("--workspace");
            arguments.add(new File(c.work(), "extract-work").getAbsolutePath());
            File[] packages = new File(c.work(), "in").listFiles();
            if (packages == null || packages.length == 0) throw new PreparationJob.UserException("No game packages were staged.");
            java.util.Arrays.sort(packages);
            for (File p : packages) arguments.add(p.getAbsolutePath());
            String[] error = {null};
            int code = run(c, tools.python(new File(tools.deviceScripts(), "device_extract.py"), arguments.toArray(new String[0])),
                    Map.of(), line -> { if (line.startsWith("DMERROR\t")) error[0] = line.substring(8); });
            if (code != 0) {
                if (error[0] != null) throw new PreparationJob.UserException(error[0]);
                throw new IOException("extraction exited with " + code);
            }
            // The package copies and extraction leftovers are no longer needed; free the space before the next step.
            GenerationStore.deleteTree(new File(c.work(), "in"));
            GenerationStore.deleteTree(new File(c.work(), "extract-work"));
        }
    }

    static final class Pack extends ToolStep {
        Pack(DeviceTools tools) { super(tools); }
        @Override public String name() { return "pack"; }

        @Override public void run(PreparationJob.Context c) throws Exception {
            File out = new File(c.work(), "pack-out");
            File root = new File(c.work(), "dmroot");
            Files.createDirectories(root.toPath());
            Map<String, String> extra = new LinkedHashMap<>();
            extra.put("DM_ROOT", root.getAbsolutePath());
            extra.put("DM_STAGE_MARKS", "1");
            int[] last = {-1};
            int code = run(c, tools.python(new File(tools.dmTools(), "d2rm_android.py"),
                    gameDir(c).getAbsolutePath(), out.getAbsolutePath()), extra, line -> {
                if (!line.startsWith("DMSTAGE\t")) return;
                String stage = line.substring(8);
                for (int i = 0; i < PACK_STAGES.length; i++) {
                    if (PACK_STAGES[i].equals(stage)) { last[0] = PACK_START[i]; c.progress(PACK_START[i]); }
                }
            });
            if (code != 0) throw new IOException("pack generation exited with " + code + " after progress " + last[0]);
            GenerationStore.deleteTree(root);
        }
    }

    static final class Assemble extends ToolStep {
        private final String expectedOverlay;
        Assemble(DeviceTools tools, String expectedOverlay) {
            super(tools);
            this.expectedOverlay = expectedOverlay;
        }
        @Override public String name() { return "assemble"; }

        @Override public void run(PreparationJob.Context c) throws Exception {
            String[] error = {null};
            int code = run(c, tools.python(new File(tools.deviceScripts(), "device_assemble.py"),
                    "--game", gameDir(c).getAbsolutePath(), "--pack", new File(c.work(), "pack-out/android").getAbsolutePath(),
                    "--output", c.output().getAbsolutePath()), Map.of(),
                    line -> { if (line.startsWith("DMERROR\t")) error[0] = line.substring(8); });
            if (code != 0) {
                if (error[0] != null) throw new PreparationJob.UserException(error[0]);
                throw new IOException("assembly exited with " + code);
            }
            // Never switch away from the previous generation to an output
            // whose generated overlay does not match this APK.
            if (RuntimeImport.generationOverlay(c.output(), expectedOverlay) != RuntimeImport.OverlayStatus.COMPATIBLE)
                throw new IOException("prepared overlay identity mismatch");
            // What is left of the extracted game is not part of the installation.
            GenerationStore.deleteTree(gameDir(c));
            GenerationStore.deleteTree(new File(c.work(), "pack-out"));
        }
    }
}
