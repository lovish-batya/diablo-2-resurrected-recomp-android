package com.lovish.d2rmobile;

import java.io.File;
import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;

public final class RuntimeImportTest {
    private static void check(boolean value, String message) {
        if (!value) throw new AssertionError(message);
    }
    private static void write(Path path, String value) throws IOException {
        Files.createDirectories(path.getParent());
        Files.writeString(path, value);
    }
    private static String manifest(char ch, String payload) {
        return "DM_OVERLAY_V1 " + String.valueOf(ch).repeat(64) + "\n" + payload + "\n";
    }
    private static String info(Path path) throws IOException {
        return Files.readString(path.resolve("pack_info.txt"));
    }

    private static void generationChecks(Path root) throws Exception {
        Path gen = root.resolve("generation"), source = gen.resolve("android");
        String identity = "a".repeat(64), other = "b".repeat(64);
        Path base = source.resolve("overlay/overlay.manifest");
        Path variant = source.resolve("overlay_variants/item_notes/overlay.manifest");
        write(base, manifest('a', "base"));
        write(variant, manifest('a', "variant"));
        write(gen.resolve("preserved"), "original data");
        check(RuntimeImport.generationOverlay(gen.toFile(), identity) == RuntimeImport.OverlayStatus.COMPATIBLE,
                "compatible base and variant");
        check(RuntimeImport.sourceOverlay(source.toFile(), identity) == RuntimeImport.OverlayStatus.COMPATIBLE,
                "external pack preflight accepts matching source");
        check(RuntimeImport.sourceOverlay(source.toFile(), other) == RuntimeImport.OverlayStatus.INCOMPATIBLE,
                "external pack preflight rejects old source");
        check(RuntimeImport.generationOverlay(gen.toFile(), other) == RuntimeImport.OverlayStatus.INCOMPATIBLE,
                "old generation is incompatible with new APK");
        write(variant, manifest('b', "variant"));
        check(RuntimeImport.generationOverlay(gen.toFile(), identity) == RuntimeImport.OverlayStatus.INCOMPATIBLE,
                "variant identity also matters");
        write(variant, "DM_OVERLAY_V1 broken\n");
        check(RuntimeImport.generationOverlay(gen.toFile(), identity) == RuntimeImport.OverlayStatus.INVALID,
                "malformed variant is not compatible");
        check(RuntimeImport.sourceOverlay(source.toFile(), identity) == RuntimeImport.OverlayStatus.INVALID,
                "external pack preflight rejects malformed source");
        write(variant, manifest('a', "variant"));
        write(base, "DM_OVERLAY_V1 " + identity);
        check(RuntimeImport.generationOverlay(gen.toFile(), identity) == RuntimeImport.OverlayStatus.INVALID,
                "interrupted header is invalid");
        Files.delete(base);
        check(RuntimeImport.generationOverlay(gen.toFile(), identity) == RuntimeImport.OverlayStatus.INVALID,
                "missing base is invalid");
        check(Files.readString(gen.resolve("preserved")).equals("original data"),
                "all generation checks are read only");
        try {
            RuntimeImport.generationOverlay(gen.toFile(), "invalid");
            throw new AssertionError("invalid expected identity accepted");
        } catch (IllegalArgumentException expected) { }
    }

    public static void main(String[] args) throws Exception {
        Path root = Files.createTempDirectory("runtime-import-test");
        generationChecks(root);
        Path source = root.resolve("source"), runtime = root.resolve("files/dm");
        String oldBase = manifest('a', "old"), newBase = manifest('b', "new");
        String oldVariant = manifest('c', "old variant"), newVariant = manifest('d', "new variant");
        for (Path dir : new Path[]{source, runtime}) {
            write(dir.resolve("pack_info.txt"), "PRODUCT=test\nMADE=same\n");
            write(dir.resolve("out/main"), "program");
            write(dir.resolve("shaders/shader"), "shader");
            write(dir.resolve("derived.tsv"), "data");
            write(dir.resolve("overlay/overlay.manifest"), oldBase);
            write(dir.resolve("overlay_variants/item_notes/overlay.manifest"), oldVariant);
        }
        write(runtime.resolve("env"), "keep settings");
        write(runtime.resolve("sw_custom.txt"), "keep custom");
        write(runtime.resolve("gfx-vcache-budget"), "128");
        write(runtime.resolve("unrelated"), "keep unrelated");
        write(root.resolve("files/save/hero"), "keep save");
        write(root.resolve("files/save.work/hero"), "keep working save");
        File src = source.toFile(), dst = runtime.toFile();
        check(!RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "unchanged pack");
        write(source.resolve("overlay/overlay.manifest"), newBase);
        write(source.resolve("overlay_variants/item_notes/overlay.manifest"), newVariant);
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "same pack changed overlay");
        RuntimeImport.importPack(src, dst, percent -> {});
        check(Files.readString(runtime.resolve("overlay/overlay.manifest")).equals(newBase), "base copied");
        check(Files.readString(runtime.resolve("overlay_variants/item_notes/overlay.manifest")).equals(newVariant), "variant copied");
        check(!RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "unchanged after import");
        check(!Files.exists(runtime.resolve("import.pending")), "marker cleared");
        check(Files.readString(runtime.resolve("env")).equals("keep settings"), "settings preserved");
        check(Files.readString(runtime.resolve("sw_custom.txt")).equals("keep custom"), "custom preserved");
        check(Files.readString(runtime.resolve("gfx-vcache-budget")).equals("128"), "budget preserved");
        check(Files.readString(runtime.resolve("unrelated")).equals("keep unrelated"), "unrelated preserved");
        check(Files.readString(root.resolve("files/save/hero")).equals("keep save"), "save preserved");
        check(Files.readString(root.resolve("files/save.work/hero")).equals("keep working save"), "working save preserved");

        write(source.resolve("overlay_variants/item_notes/overlay.manifest"), oldVariant);
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "variant-only change");
        RuntimeImport.importPack(src, dst, percent -> {});
        Files.delete(source.resolve("overlay_variants/item_notes/overlay.manifest"));
        Files.delete(source.resolve("overlay_variants/item_notes"));
        Files.delete(source.resolve("overlay_variants"));
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "removed variant");
        RuntimeImport.importPack(src, dst, percent -> {});
        check(!Files.exists(runtime.resolve("overlay_variants")), "old variant removed");
        write(source.resolve("overlay_variants/item_notes/overlay.manifest"), oldVariant);
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "added variant");
        RuntimeImport.importPack(src, dst, percent -> {});
        Files.delete(runtime.resolve("overlay/overlay.manifest"));
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "missing runtime repaired");
        RuntimeImport.importPack(src, dst, percent -> {});

        // Simulate process death after the persistent marker has been synced.
        try {
            RuntimeImport.importPack(src, dst, percent -> { throw new RuntimeException("interrupt"); });
            throw new AssertionError("expected interruption");
        } catch (RuntimeException expected) { check(expected.getMessage().equals("interrupt"), "interruption"); }
        check(Files.exists(runtime.resolve("import.pending")), "pending marker retained");
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "same identity retries interrupted import");
        try {
            RuntimeImport.needsImport(src, dst, null, info(runtime), false);
            throw new AssertionError("missing source with pending import");
        } catch (IOException expected) { /* fail closed */ }
        RuntimeImport.importPack(src, dst, percent -> {});
        check(!RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "retry complete");
        write(runtime.resolve("import.pending"), "1");
        write(runtime.resolve("out/main"), "partial commit");
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "partial commit retried");
        RuntimeImport.importPack(src, dst, percent -> {});
        check(Files.readString(runtime.resolve("out/main")).equals("program"), "partial commit repaired");
        write(runtime.resolve("import.part/leftover"), "interrupted legacy import");
        check(RuntimeImport.needsImport(src, dst, info(source), info(runtime), true), "legacy partial import retried");
        RuntimeImport.importPack(src, dst, percent -> {});

        Files.delete(source.resolve("overlay/overlay.manifest"));
        try {
            RuntimeImport.needsImport(src, dst, info(source), info(runtime), true);
            throw new AssertionError("missing source accepted");
        } catch (IOException expected) { /* fail closed */ }
        write(source.resolve("overlay/overlay.manifest"), "bad");
        try {
            RuntimeImport.needsImport(src, dst, info(source), info(runtime), true);
            throw new AssertionError("invalid source accepted");
        } catch (IOException expected) { /* never silently use old overlay */ }
        check(!RuntimeImport.needsImport(src, dst, null, info(runtime), false), "legacy workspace without source");
        try {
            RuntimeImport.needsImport(src, dst, null, info(runtime), true);
            throw new AssertionError("packaged source missing metadata accepted");
        } catch (IOException expected) { /* packaged imports must fail closed */ }
        System.out.println("PASS same-pack overlay changes, variants, retries and preserved data");
    }
}
