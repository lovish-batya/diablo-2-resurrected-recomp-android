package com.lovish.d2rmobile;

import java.io.ByteArrayInputStream;
import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.concurrent.TimeUnit;

/** Fake tool scripts and dummy key text in a temporary directory only. */
public final class PrepareStepsTest {
    private static int checks;
    private static final String KEY = "dummy_header_key = 00112233445566778899aabbccddeeff";
    private static final String OVERLAY = "a".repeat(64);
    private static void check(boolean value, String label) { ++checks; if (!value) throw new AssertionError(label); }

    private static void script(File dir, String name, String body) throws IOException {
        dir.mkdirs();
        Files.write(new File(dir, name).toPath(), ("#!/bin/sh\n" + body).getBytes(StandardCharsets.UTF_8));
    }

    private static PreparationJob.Opener pkg(String name, String content) {
        byte[] data = content.getBytes(StandardCharsets.UTF_8);
        return new PreparationJob.Opener() {
            @Override public java.io.InputStream open() { return new ByteArrayInputStream(data); }
            @Override public String name() { return name; }
            @Override public long length() { return data.length; }
        };
    }

    private static PreparationJob.Opener keyOpener() {
        return () -> new ByteArrayInputStream(KEY.getBytes(StandardCharsets.UTF_8));
    }

    private static final class Fake implements PrepareSteps.DeviceTools {
        final File scripts, tools, marks;
        Fake(File base) { scripts = new File(base, "scripts"); tools = new File(base, "tools"); marks = new File(base, "marks"); marks.mkdirs(); }
        @Override public List<String> python(File script, String... arguments) {
            List<String> command = new ArrayList<>(Arrays.asList("/bin/sh", script.getAbsolutePath()));
            command.addAll(Arrays.asList(arguments));
            return command;
        }
        @Override public Map<String, String> environment(File work) {
            Map<String, String> env = new LinkedHashMap<>();
            env.put("MARKS", marks.getAbsolutePath());
            return env;
        }
        @Override public ToolProcess.Killer killer(File pidFile) { return Process::destroyForcibly; }
        @Override public File deviceScripts() { return scripts; }
        @Override public File dmTools() { return tools; }
    }

    private static final String EXTRACT = String.join("\n",
        "keys=; out=; pk=0",
        "while [ $# -gt 0 ]; do case $1 in --keys) keys=$2; shift 2;; --output) out=$2; shift 2;; --title-keys|--workspace) shift 2;; *) pk=$((pk+1)); shift;; esac; done",
        "[ \"$(cat \"$keys\")\" = \"" + KEY + "\" ] || { echo DMERROR\tkeys missing; exit 2; }",
        "echo $pk > \"$MARKS/packages\"",
        "printf 'DMSTAGE\\textract\\n'",
        "mkdir -p \"$out/ExeFS\" \"$out/RomFS/data\"",
        "echo main > \"$out/ExeFS/main\"; echo config > \"$out/RomFS/data/.build.config\"",
        "exit 0", "");

    private static final String PACK = String.join("\n",
        "game=$1; out=$2",
        "[ \"$DM_STAGE_MARKS\" = 1 ] && [ -d \"$DM_ROOT\" ] || exit 9",
        "[ -f \"$game/ExeFS/main\" ] || exit 8",
        "ls \"$game/../in\" > \"$MARKS/in-after-extract\" 2>&1",
        "printf 'DMSTAGE\\tpatch\\nDMSTAGE\\tassets\\nDMSTAGE\\toverlay\\n'",
        "mkdir -p \"$out/android/out\" \"$out/android/overlay\"; echo p > \"$out/android/out/main\"; echo PRODUCT=t > \"$out/android/pack_info.txt\"",
        "printf 'DM_OVERLAY_V1 " + OVERLAY + "\\n' > \"$out/android/overlay/overlay.manifest\"",
        "printf 'DMSTAGE\\ttranslate\\nDMSTAGE\\tfinish\\n'",
        "exit 0", "");

    private static final String ASSEMBLE = String.join("\n",
        "while [ $# -gt 0 ]; do case $1 in --game) game=$2;; --pack) pack=$2;; --output) out=$2;; esac; shift 2; done",
        "mkdir -p \"$out/data\" \"$out/android\"",
        "mv \"$game/RomFS/data/.build.config\" \"$out/data/\"; mv \"$pack\"/* \"$out/android/\"",
        "exit 0", "");

    private static PreparationJob job(File root, Fake tools, PreparationJob.Inputs inputs, List<String> log) {
        return new PreparationJob(root, new GenerationStore(new File(root, "gen"), null), PrepareSteps.create(tools, OVERLAY), inputs,
                new PreparationJob.Options(0, false), (state, step, percent) -> log.add(state + ":" + step + ":" + percent));
    }

    private static PreparationJob.Outcome finish(PreparationJob j) throws InterruptedException {
        j.start();
        PreparationJob.Outcome o = j.await(60_000);
        check(o != null, "job finished");
        return o;
    }

    private static String read(File f) throws IOException { return new String(Files.readAllBytes(f.toPath()), StandardCharsets.UTF_8).trim(); }

    public static void main(String[] args) throws Exception {
        check(PrepareSteps.requiredBytes(100) == (9L << 30) + 200, "estimate uses twice selected package bytes");
        check(PreparationJob.requiredFreeSpace(PrepareSteps.requiredBytes(100)) == (9L << 30) + 200 + (64L << 20), "estimate includes runtime margin");
        check(PrepareSteps.addPackageBytes(5, -1) == -1, "unknown package size is not treated as zero");
        check(PrepareSteps.addPackageBytes(Long.MAX_VALUE, 1) == Long.MAX_VALUE, "package size sum saturates");
        check(PrepareSteps.requiredBytes(Long.MAX_VALUE) == Long.MAX_VALUE, "package estimate cannot overflow");
        check(PreparationJob.requiredFreeSpace(Long.MAX_VALUE) == Long.MAX_VALUE, "margin cannot overflow");
        File base = Files.createTempDirectory("dm-steps-test").toFile();
        try {
            File root = new File(base, "ok");
            Fake tools = new Fake(root);
            script(tools.scripts, "device_extract.py", EXTRACT);
            script(tools.tools, "d2rm_android.py", PACK);
            script(tools.scripts, "device_assemble.py", ASSEMBLE);
            List<String> log = Collections.synchronizedList(new ArrayList<>());
            PreparationJob.Inputs inputs = new PreparationJob.Inputs(keyOpener(), null,
                    Arrays.asList(pkg("Base Game [v0].NSP", "base"), pkg("update.nsp", "update")));
            PreparationJob.Outcome o = finish(job(root, tools, inputs, log));
            check(o.state == PreparationJob.State.DONE && o.cleanedUp, "full job succeeds: " + o.state + " " + o.message);
            check(read(new File(tools.marks, "packages")).equals("2"), "both packages were staged for the extractor");
            check(read(new File(tools.marks, "in-after-extract")).contains("No such file"), "staged package copies are removed once extracted");
            check(new File(o.generation, "data/.build.config").isFile() && new File(o.generation, "android/out/main").isFile()
                    && new File(o.generation, GenerationStore.MANIFEST).isFile(), "installed layout has data/ and android/ and a manifest");
            check(!new File(root, "work").exists(), "work directory removed");
            check(log.contains("RUNNING:pack:11") && log.contains("RUNNING:pack:50") && log.contains("RUNNING:pack:97"), "pack stage markers become progress: " + log);
            check(new GenerationStore(new File(root, "gen"), null).current(true) != null, "installed generation verifies");
            File original = o.generation;
            script(tools.tools, "d2rm_android.py", PACK.replace(OVERLAY, "b".repeat(64)));
            o = finish(job(root, tools, inputs, new ArrayList<>()));
            check(o.state == PreparationJob.State.FAILED, "mismatched prepared overlay rejected before commit");
            check(original.equals(new GenerationStore(new File(root, "gen"), null).current(true))
                    && original.isDirectory(), "mismatched output leaves old generation active");
            script(tools.tools, "d2rm_android.py", PACK.replace("DM_OVERLAY_V1", "INVALID"));
            o = finish(job(root, tools, inputs, new ArrayList<>()));
            check(o.state == PreparationJob.State.FAILED, "malformed prepared overlay rejected before commit");
            check(original.equals(new GenerationStore(new File(root, "gen"), null).current(true)),
                    "malformed output leaves old generation active");

            for (long reported : new long[] {-1, 2, 8}) {
                PreparationJob.Opener changed = new PreparationJob.Opener() {
                    @Override public java.io.InputStream open() { return new ByteArrayInputStream(new byte[4]); }
                    @Override public String name() { return "game.nsp"; }
                    @Override public long length() { return reported; }
                };
                o = finish(job(root, tools, new PreparationJob.Inputs(keyOpener(), null, Arrays.asList(changed)), new ArrayList<>()));
                check(o.state == PreparationJob.State.FAILED
                        && o.message.equals(reported < 0 ? PrepareSteps.SIZE_UNKNOWN : PrepareSteps.SIZE_CHANGED),
                        "unknown or inaccurate package size rejected: " + reported);
                check(original.equals(new GenerationStore(new File(root, "gen"), null).current(true)),
                        "old generation survives package size failure");
            }

            // A tool-reported player message becomes the job's message; a bare failure is generic.
            File failRoot = new File(base, "fail");
            Fake failing = new Fake(failRoot);
            script(failing.scripts, "device_extract.py", "echo 'DMERROR\tNo supported update found'; exit 2\n");
            script(failing.tools, "d2rm_android.py", "exit 0\n");
            script(failing.scripts, "device_assemble.py", "exit 0\n");
            o = finish(job(failRoot, failing, inputs, new ArrayList<>()));
            check(o.state == PreparationJob.State.FAILED && o.message.equals("No supported update found"), "tool message passes through: " + o.message);
            check(!new File(failRoot, "work").exists(), "work removed after a tool failure");

            File bareRoot = new File(base, "bare");
            Fake bare = new Fake(bareRoot);
            script(bare.scripts, "device_extract.py", "echo " + KEY.replace(" ", "_") + "; exit 1\n");
            script(bare.tools, "d2rm_android.py", "exit 0\n");
            script(bare.scripts, "device_assemble.py", "exit 0\n");
            o = finish(job(bareRoot, bare, inputs, new ArrayList<>()));
            check(o.state == PreparationJob.State.FAILED && !o.message.contains("0011") && o.message.contains("extract"), "unreported failure is generic and leaks nothing: " + o.message);

            // Unsupported package types are refused before extraction.
            File typeRoot = new File(base, "type");
            Fake type = new Fake(typeRoot);
            script(type.scripts, "device_extract.py", "exit 0\n");
            script(type.tools, "d2rm_android.py", "exit 0\n");
            script(type.scripts, "device_assemble.py", "exit 0\n");
            o = finish(job(typeRoot, type, new PreparationJob.Inputs(keyOpener(), null, Arrays.asList(pkg("game.zip", "x"))), new ArrayList<>()));
            check(o.state == PreparationJob.State.FAILED && o.message.contains(".nsp"), "unsupported package type refused: " + o.message);

            // Cancelling while a tool runs kills the tool and ends CANCELLED with the work removed.
            File cancelRoot = new File(base, "cancel");
            Fake cancel = new Fake(cancelRoot);
            script(cancel.scripts, "device_extract.py", EXTRACT);
            script(cancel.tools, "d2rm_android.py", "echo $$ > \"$MARKS/pack.pid\"\nexec sleep 120\n");
            script(cancel.scripts, "device_assemble.py", "exit 0\n");
            PreparationJob j = job(cancelRoot, cancel, inputs, new ArrayList<>());
            j.start();
            File pidFile = new File(cancel.marks, "pack.pid");
            for (int i = 0; i < 300 && !pidFile.exists(); i++) Thread.sleep(50);
            check(pidFile.exists(), "pack tool started");
            long pid = Long.parseLong(read(pidFile));
            j.cancel();
            o = j.await(30_000);
            check(o != null && o.state == PreparationJob.State.CANCELLED, "cancelled outcome");
            Process probe = new ProcessBuilder("kill", "-0", Long.toString(pid)).start();
            check(probe.waitFor(5, TimeUnit.SECONDS) && probe.exitValue() != 0, "the tool process was killed");
            check(!new File(cancelRoot, "work").exists() && new GenerationStore(new File(cancelRoot, "gen"), null).current(true) == null,
                    "nothing installed and work removed after cancel");
        } finally {
            GenerationStore.deleteTree(base);
        }
        System.out.println("PrepareStepsTest ok, " + checks + " checks");
    }
}
