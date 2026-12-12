package com.lovish.d2rmobile;

import android.content.Context;
import android.system.ErrnoException;
import android.system.Os;
import android.system.OsConstants;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/**
 * The embedded Python and the helper executables of the on-device preparation. Everything runs from the app's native
 * library directory (the only place app-supplied executables may run from); the interpreter's modules and the
 * preparation scripts are unpacked from assets into a private directory each time a job starts.
 */
final class DeviceRuntime implements PrepareSteps.DeviceTools {
    /** Assets and libraries a build must carry; absent in a build made without the device tools. */
    private static final String[] REQUIRED_ASSETS = {"stdlib.zip", "site-packages.zip", "mappings.json", "dm-src.zip"};
    private static final String[] REQUIRED_LIBS = {"libpython_exec.so", "libpython3.14.so", "libhactool_exec.so",
        "libdmsh_xlate_exec.so", "libtranslator.so", "libspirv_opt_exec.so", "libspirv_val_exec.so", "libdeswizzle.so"};
    private static final String SUFFIX = ".cpython-314-aarch64-linux-android.so";

    private final Context context;
    private final File root;
    private final String libDir;
    private Map<String, String> base;

    DeviceRuntime(Context context) {
        this.context = context.getApplicationContext();
        this.root = new File(this.context.getFilesDir(), "pyrt");
        this.libDir = this.context.getApplicationInfo().nativeLibraryDir;
    }

    /** Whether this build carries the preparation tools. */
    boolean available() {
        try {
            for (String asset : REQUIRED_ASSETS) context.getAssets().open(asset).close();
        } catch (IOException e) {
            return false;
        }
        for (String lib : REQUIRED_LIBS) if (!new File(libDir, lib).isFile()) return false;
        return true;
    }

    /** Unpacks the interpreter's modules and the script tree; call before each job. */
    void prepare() throws IOException {
        GenerationStore.deleteTree(root);
        File stdlib = new File(root, "stdlib.zip");
        copyAsset("stdlib.zip", stdlib);
        File modules = new File(root, "native-modules");
        File packages = new File(root, "packages");
        try {
            JSONObject mappings = new JSONObject(readAsset("mappings.json"));
            JSONArray std = mappings.getJSONArray("stdlib");
            for (int i = 0; i < std.length(); i++) link(new File(modules, std.getString(i)), "lib" + std.getString(i));
            unzip("site-packages.zip", packages);
            if (hasAsset("extra-packages.zip")) unzip("extra-packages.zip", packages);
            JSONArray extensions = mappings.getJSONArray("extensions");
            for (int i = 0; i < extensions.length(); i++) {
                JSONArray mapping = extensions.getJSONArray(i);
                link(new File(packages, mapping.getString(0)), mapping.getString(1));
            }
        } catch (JSONException e) {
            throw new IOException("invalid tool mappings", e);
        }
        link(new File(packages, "lz4/_version" + SUFFIX), "lib_lz4_version.so");
        link(new File(packages, "lz4/block/_block" + SUFFIX), "lib_lz4_block.so");
        File src = new File(root, "src");
        unzip("dm-src.zip", src);
        if (hasAsset("query-spv.zip")) unzip("query-spv.zip", new File(root, "query-spv"));
        for (String dir : new String[] {"tmp", "home", "bin"}) Files.createDirectories(new File(root, dir).toPath());
        link(new File(root, "bin/spirv-opt"), "libspirv_opt_exec.so");
        link(new File(root, "bin/spirv-val"), "libspirv_val_exec.so");
        Map<String, String> env = new LinkedHashMap<>();
        env.put("DM_PYPATH", stdlib.getAbsolutePath() + ":" + modules.getAbsolutePath() + ":" + packages.getAbsolutePath());
        env.put("LD_LIBRARY_PATH", libDir);
        env.put("LIBCAPSTONE_PATH", libDir);
        env.put("PATH", new File(root, "bin").getAbsolutePath() + ":/system/bin");
        env.put("TMPDIR", new File(root, "tmp").getAbsolutePath());
        env.put("HOME", new File(root, "home").getAbsolutePath());
        env.put("PYTHONUTF8", "1");
        env.put("DM_HACTOOL", libDir + "/libhactool_exec.so");
        env.put("DM_XLATE_EXE", libDir + "/libdmsh_xlate_exec.so");
        env.put("DM_DESWIZZLE_LIB", libDir + "/libdeswizzle.so");
        env.put("SPIRV_OPT", libDir + "/libspirv_opt_exec.so");
        env.put("SPIRV_VAL", libDir + "/libspirv_val_exec.so");
        env.put("DM_QUERY_SPV_DIR", new File(root, "query-spv").getAbsolutePath());
        base = env;
    }

    @Override public List<String> python(File script, String... arguments) {
        List<String> command = new ArrayList<>();
        command.add(libDir + "/libpython_exec.so");
        command.add(script.getAbsolutePath());
        command.addAll(Arrays.asList(arguments));
        return command;
    }

    @Override public Map<String, String> environment(File work) {
        if (base == null) throw new IllegalStateException("prepare() was not called");
        Map<String, String> env = new LinkedHashMap<>(base);
        env.put("DM_WORK", work.getAbsolutePath());
        return env;
    }

    /** Stops the launcher together with every tool it started: the launcher leads its own process group. */
    @Override public ToolProcess.Killer killer(File pidFile) {
        return process -> {
            try {
                int pid = Integer.parseInt(new String(Files.readAllBytes(pidFile.toPath()), StandardCharsets.US_ASCII).trim());
                if (pid > 1) Os.kill(-pid, OsConstants.SIGKILL);
            } catch (IOException | NumberFormatException | ErrnoException ignored) {
                // no process group to signal yet; the direct kill below still applies
            }
            process.destroyForcibly();
        };
    }

    @Override public File deviceScripts() { return new File(root, "src/dm/android/device/scripts"); }

    @Override public File dmTools() { return new File(root, "src/dm/tools"); }

    private boolean hasAsset(String name) {
        try { context.getAssets().open(name).close(); return true; }
        catch (IOException e) { return false; }
    }

    private String readAsset(String name) throws IOException {
        try (InputStream in = context.getAssets().open(name)) { return new String(in.readAllBytes(), StandardCharsets.UTF_8); }
    }

    private void copyAsset(String asset, File destination) throws IOException {
        Files.createDirectories(destination.getParentFile().toPath());
        try (InputStream in = context.getAssets().open(asset); FileOutputStream out = new FileOutputStream(destination)) {
            byte[] buffer = new byte[1 << 16];
            int n;
            while ((n = in.read(buffer)) != -1) out.write(buffer, 0, n);
        }
    }

    private void link(File destination, String target) throws IOException {
        File source = new File(libDir, target);
        if (!source.isFile()) throw new IOException("missing tool library " + target);
        if (Files.exists(destination.toPath(), LinkOption.NOFOLLOW_LINKS)) Files.delete(destination.toPath());
        Files.createDirectories(destination.getParentFile().toPath());
        try { Os.symlink(source.getAbsolutePath(), destination.getAbsolutePath()); }
        catch (ErrnoException e) { throw new IOException("cannot link " + target, e); }
    }

    private void unzip(String asset, File destination) throws IOException {
        Files.createDirectories(destination.toPath());
        String prefix = destination.getCanonicalPath() + File.separator;
        try (ZipInputStream input = new ZipInputStream(context.getAssets().open(asset))) {
            ZipEntry entry;
            byte[] buffer = new byte[1 << 16];
            while ((entry = input.getNextEntry()) != null) {
                File target = new File(destination, entry.getName());
                if (!target.getCanonicalPath().startsWith(prefix)) throw new IOException("unsafe archive entry");
                if (entry.isDirectory()) { Files.createDirectories(target.toPath()); continue; }
                Files.createDirectories(target.getParentFile().toPath());
                try (FileOutputStream output = new FileOutputStream(target)) {
                    int n;
                    while ((n = input.read(buffer)) != -1) output.write(buffer, 0, n);
                }
            }
        }
    }
}
