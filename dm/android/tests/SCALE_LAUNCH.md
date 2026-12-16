# Opt-in, in-memory fixed-scale launch (no device validation yet)

This is an experimental **Debug + exact testprobe package + explicit opt-in**
control. It is not enabled by ordinary Debug or Release builds. No installation
or device use is part of its offline implementation/validation.

## Build and reversal

Source-build the JNI library with:

```
gradle --offline --no-daemon :app:assembleDebug \
  -PdmAppId=com.lovish.d2rmobile.testprobe -PdmScaleProbe=1 \
  -PdmGenDir=/absolute/path/to/shell-only/generated/inputs
```

Use an isolated source/output tree. `dmPrebuiltJni` is rejected with this opt-in:
an old native library must not silently omit the handoff. Wrong app IDs are
rejected at Gradle configuration. Both Java control activities and their
manifest declarations belong to an opt-in Debug source set. Release explicitly
passes `DM_TESTPROBE_LAUNCH=OFF`; direct CMake `ON` with non-Debug is an error.
Ordinary Debug explicitly passes `OFF` to avoid stale native-cache enablement.
Omitting `dmScaleProbe` removes the control. No renderer source changes,
settings serialization, debug-env creation/removal, new settings key, or
persistent system setting is involved.

## Protected two-step protocol (instructions only; not run)

Both activities are explicit-only and protected by the framework's
`android.permission.DUMP`. Ordinary unprivileged apps cannot launch them.
This is **not shell-only authentication**: other privileged or explicitly
permission-granted holders can launch them. Whether the target shell holds
this permission, and what flags the target framework adds, remain unverified.
Do not grant extra permissions or weaken validation to get past a denial.

The original one-extra cold launch could not rule out an Android process-death
Intent replay. Therefore the implemented protocol adds a mandatory, one-use
process-memory challenge:

1. Establish exclusive access and a fresh disposable testprobe process. Do not
   act on the release package. Future installation, launch, normal save/cache
   effects and process stopping require their own authorization/preflight.
2. Explicitly launch `.DebugScalePrepareActivity`, action
   `com.lovish.d2rmobile.testprobe.PREPARE_SCALE`, no extras.
   It does not load JNI, open game files, prepare resources, or start gameplay.
   It emits a local log with PID, process start uptime and a 32-lowercase-hex
   challenge, then finishes. It refuses saved state, a used process, wrong
   package or malformed envelope. Challenges cannot be reissued in that process.
3. Explicitly launch `.DebugScaleActivity`, action
   `com.lovish.d2rmobile.testprobe.PROFILE_SCALE`, exactly two string extras:
   `dmProfileScale` = `0.60` or `0.75`, and `dmProfileToken` = the challenge.
   No URI, MIME, ClipData, selector, bounds, identifier, categories, file
   descriptors, extra keys or flags other than `NEW_TASK` are accepted.
4. The challenge must still exist in the same process and is consumed once.
   A cold scale launch, duplicate launch, or replay after process death cannot
   start gameplay. A controller must still record PID/start uptime and abort
   measurement on process changes.
5. A new Intent during the experiment or experiment destruction terminates
   that disposable process; configuration changes listed in the manifest
   behave as before, while actual recreation is not a continuation of a run.
   Rejected requests do not kill an already ordinary-owned process.
   Do not use Activity restart as an in-process A/B scale switch.

There are no arbitrary env, path, capture, data-export or shell-command extras.
The ordinary exported launcher does not consume these extras. Process ownership
prevents mixing an ordinary activity and the experiment in the same process.

## Startup and precedence

Only already imported **internal** `files/dm/out/main.patched.bin` workspaces
are accepted. Existing prepared generations or the already authorized legacy
data location may supply resources. An archive needing extraction, missing
access, mismatched pack info or other unprepared state fails without starting
Setup, import, extraction, permission dialogs or SaveTransfer.

After library loading, but before surface/overlay/host setup, `nativeArm`:

* independently reads `/proc/self/cmdline` and requires the exact testprobe
  process name (not a caller-supplied process name);
* requires `files/dm/android-debug.env` absent with `lstat`; files, directories,
  symlinks (including dangling ones) and non-ENOENT errors reject;
* loads the existing general runtime `env` once, with its ordinary semantics;
* overrides only process memory with `DM_3D_SCALE=<requested>`,
  `DM_3D_SCALE_DYN=0`, `DM_3D_SCALE_GPU=0` and verifies readback.

It does not rewrite either env file. Native `nativeStart` serializes against
arming, rechecks debug-env absence and all three values, skips both the
dedicated debug-env loader and the already-loaded general env on this path,
and refuses repeated/failed starts. The actual engine's cached `s3_cfg()`
already gives `DM_3D_SCALE` priority over the user's configured scale; frontend
default selection also leaves an explicit scale alone. No engine code changed.
Partial apply, native entry failure and readback mismatch cannot continue into
gameplay; a fresh process is required. Ordinary startup keeps its existing
loaders, SaveTransfer, preparation and JNI signature.

This is **not a filesystem sandbox or a no-save mode**. Normal native startup
still links romfs, initializes logs/temp directories and caches, and the game
still uses its ordinary testprobe saves/settings. The control does not edit or
redirect them, and skipping SaveTransfer prevents marker-driven import/export,
but does not make normal gameplay read-only. Exclusive access and read-only
inspection of general env/incompatible instrumentation markers are still
required before any authorized launch. Do not run raw capture.

## Offline tests and remaining validation

```
python3 dm/android/tests/test_scale_launch.py -v
```

Tests compile/run the production policy, ownership, session challenge and Intent
adapter against host stubs; run native production helpers with real and injected
environment operations; reject present/symlinked/invalid-parent debug-env paths;
exercise malformed envelopes, token replay, process ownership, recreation,
override precedence, set/readback failures and all four native compile gates.
Wiring assertions check the real startup path, loader skipping and permission
declarations. These are **not Android lifecycle/permission instrumentation tests**.

An integrated arm64 APK build and inspection can verify Java/JNI descriptors,
exported native symbols, the merged permission declarations and ordinary/Release
exclusion; it cannot establish that the target shell can launch, the framework's
flags pass validation, or applied game scale/output dimensions are correct.

Before any later ABBA (0.60/0.75/0.75/0.60) comparison, verify actual scale,
3D target, game output and swapchain separately; use vendor High Performance
mode for benchmarking and restore Standard mode with the screen off afterward;
record build, cap, supported display refresh/pacing, actual presentation
timestamps, thermal/loading/cache state and settings without silently changing
them. Keep cap/scene/quality equivalent. Use four 90-second gameplay holds only
after READY and explicit movement coordination. Separate-process restarts and
diagnostic overhead limit attribution; no performance result is established here.

## Recorded offline validation — 2026-12-15

* Base: `9af1ffcd730817ce370bf32cb465ea22259da3b6` on `main`, plus the
  pre-existing dirty working tree and this change. This is not a clean-baseline
  renderer build. No shared renderer files were edited for this control.
* Source snapshot/build root: `/tmp/flip2-scale-build-20261215-0147`.
  Copied tracked/nonignored `dm` sources to `tree`; copied existing generated
  inputs to `gen`, then ran `dm/tools/shell_stubs.py stubs-gen` on that **copy**.
  No game program, shaders, overlay, derived data or assets were packaged.
* Existing local toolchain: JDK 17.0.21.1+2, Gradle 9.8.1, AGP 9.4.1,
  SDK 36, NDK 29.0.14206865, CMake 3.31.6. Gradle used `--offline`,
  `--no-daemon`, `--console=plain`, `--max-workers=4` and a build-root-local
  project cache. No software installation or device command was used.
* Opt-in tasks: `:app:assembleDebug :app:compileReleaseJavaWithJavac
  :app:processReleaseManifestForPackage`, with `dmScaleProbe=1`, exact testprobe
  app ID and the isolated `dmGenDir`: **passed**.
* Exclusion tasks: `:app:assembleDebug :app:assembleRelease`, omitting
  `dmScaleProbe` and unsetting `DM_ANDROID_KEYSTORE`: **passed**. Both ordinary
  Debug and unsigned Release APKs contain neither control activity in manifest
  or dex, nor the native arm export. Release's native variant used
  `RelWithDebInfo` with the feature explicitly `OFF`.
* `test_scale_launch.py -v`: **4 test groups passed**, including **79 Java
  assertions**, actual separate-JVM cold-token replay rejection, native
  production-helper tests with real/injected environment operations, and all
  four compile-gate combinations. Existing `test_debug_env.c` also passed
  (`cc -std=gnu17 -Wall -Wextra -Werror`).
* Separate Gradle fixtures reject wrong-package and prebuilt-JNI opt-ins.
  Actual Android CMake configuration rejects `DM_TESTPROBE_LAUNCH=ON` in
  `Release` with `DM_TESTPROBE_LAUNCH requires Debug`.
* `verify_scale_apk.py` passed on all three APKs. The enabled APK has both
  explicit DUMP-protected activities and both actual JNI entry exports.
  `javap -p -s` confirms the native arm descriptor
  `(Ljava/lang/String;Ljava/lang/String;I)Z`. No `/Users/` path is embedded in
  their native libraries. The testprobe Debug APK's v2 signature verifies.
* The opt-in APK was 13,838,411 bytes, SHA-256:
  `b327fbbbc2719ff3c4bf9ea27c06ba71232d1b81d9bfa7653813b7642236114c`.
* `git diff --check`: passed. Existing unrelated changes and recovery journals
  were left intact. No device access, install, launch, system-state change,
  real env/settings write, save modification or capture was performed.

Remaining unverified: target Android permission enforcement/shell permission,
actual framework launch flags, lifecycle callbacks, JNI invocation in ART,
native startup effects on the installed workspace, and actual applied
scale/output/presentation cadence. Compilation, host tests and symbol/manifest
inspection are not substitutes for those runtime checks. The device's last
reported Standard/screen-off state was not queried or altered during this work.
