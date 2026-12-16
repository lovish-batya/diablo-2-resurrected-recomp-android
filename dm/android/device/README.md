# On-device game preparation

The app prepares the game on the phone from the player's own files: a Switch keys file (`prod.keys`) and the
`.nsp` packages. Nothing is downloaded and nothing leaves the device.

## Flow

`DmActivity` checks for an installed generation (`PrepareService.store(...).current(false)`, see `GenerationStore`).
With none (and no earlier import pack), it opens `SetupActivity`:
An incompatible or damaged existing generation instead offers an explicit
repreparation action before import or native startup. Cancelling leaves the
existing generation and saves in place.

1. The player picks `prod.keys` (`ACTION_OPEN_DOCUMENT`) and the package folder (`ACTION_OPEN_DOCUMENT_TREE`).
   Packages are listed recursively (to a small depth) and the Diablo II: Resurrected title ids are preselected.
2. `PrepareService` (a data-sync foreground service with a notification, a Cancel action and a wake lock) runs one
   `PreparationJob`: the key copy lives only in the job's private `secret/` directory and is removed on every exit.
3. Steps (`PrepareSteps`): **stage** (copy the chosen packages into private storage; hactool needs real paths),
   **extract** (`device_extract.py` -> `dm/tools/extract_game.py`), **pack** (`dm/tools/d2rm_android.py`, with
   `DM_STAGE_MARKS=1` for progress), **assemble** (`device_assemble.py` moves the pack and the needed game
   archives into the bundle layout `android/` + `data/`), then the job writes a manifest and `GenerationStore`
   switches to the new generation atomically. The runtime reads the generation exactly like a private bundle.
4. The free-space gate is `2 × selected package bytes + 9 GiB + 64 MiB`,
   in addition to storage already occupied by the existing generation and inputs.
   The setup screen displays it, and the service checks again at runtime before
   preparation and after preparing its tools. Preparation cannot start with
   unknown reported file sizes; changed sizes abort staging. This is a conservative
   estimate, not a guarantee: actual extraction and other apps may need more.
   The immediately previous committed generation is retained for recovery.
   After a later successful upgrade, only a previous generation recorded by
   this app may be reclaimed; unknown/interrupted generations are not deleted.
   Retained generations continue to use storage and there is no cleanup UI.
   Failure to update the recovery pointer or remove an older recorded generation
   emits a sanitized warning and does not undo a successful switch.

## Tools

Every tool runs as a subprocess from the app's native library directory (the only place app-supplied
executables may run from), so the APK uses legacy (extracted) JNI packaging:

| File | What |
|---|---|
| `libpython_exec.so` | launcher for the embedded CPython 3.14 (`native/python_launcher.c`); leads its own process group and writes `DM_PIDFILE` so cancel stops every tool it started |
| `libhactool_exec.so` | Android build of hactool (BKTR bucket repacking uses `memmove`) |
| `libdmsh_xlate_exec.so` + `libtranslator.so`, `libcrypto.so`, `libssl.so` | wrapper for the NativeAOT shader translator (invariant globalization) |
| `libspirv_opt_exec.so`, `libspirv_val_exec.so` | thin `spirv-opt --trim-capabilities` / `spirv-val` CLIs over the vendored SPIRV-Tools |
| `libdeswizzle.so` | texture deswizzle library for the art scripts |
| Python modules, NumPy, Pillow, lz4, Capstone | `assets/` archives and `lib*.so` extension modules, symlinked at job start |
| `assets/query-spv.zip` | the four query kernels, precompiled from `builtin_queries.comp` (verified by source hash; no glslc on the phone) |
| `assets/dm-src.zip` | the scripts of this build (`zipDeviceScripts` Gradle task) |

## Building

```sh
# native helpers (needs the NDK 29.0.14206865 and CMake in $ANDROID_HOME)
dm/android/device/build_native.sh <out> <cpython android prefix>
# precompiled query kernels (any machine with glslc)
python3 dm/gfx/tools/pack_builtin_queries.py --glslc <glslc> --write-prebuilt <spv dir>
# assemble and validate the tools directory (arm64, 16 KiB alignment, hashes; scrubs build-machine paths)
python3 dm/android/device/assemble_tools.py --output <tools> --native <out> --runtime <runtime dir> --query-spv <spv dir>
# build the APK with the tools
python3 dm/android/tools/shell_apk.py --tools-dir <tools> <extracted RomFS> <workspace>
```

`--runtime` is the prepared third-party runtime (`jniLibs/arm64-v8a` and `assets/`): CPython and its extension
modules, NumPy, Pillow/FreeType, lz4, Capstone, hactool, the translator library and OpenSSL. Their complete
license and provenance audit is still open; the assembler scrubs developer-machine paths embedded in prebuilt
binaries until they are rebuilt with `-ffile-prefix-map`.

## Tests

Host tests: `dm/android/tests/{GenerationStoreTest,PreparationJobTest,PrepareStepsTest}.java` (see
`dm/android/README.md` for the `javac` commands) and `dm/tools/tests/test_{device_extract,device_assemble,assemble_tools,prebuilt_queries}.py`.
Debug builds accept `--ez debugStart true --es debugKeys <file> --esa debugPackages <file,file>` on the launch
intent so device tests need no document picker.

## Setup screen look

`SetupActivity` follows the game's own menu style (gold small-caps headings, dark stone panels with bronze frames,
stone-grey buttons); `SetupTheme` draws all of it in code, so the APK carries no game art. The background picture
`res/drawable-nodpi/setup_background.jpg` is an original AI-generated dark-gothic ruin scene (no text, characters or
third-party artwork), made for this project. Debug builds can open the screen over an installed game with
`--ez debugSetup true` on the launch intent.
