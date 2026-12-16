# Playing D2R Mobile on Android

中文：[ANDROID.zh-CN.md](ANDROID.zh-CN.md)

[D2R Mobile v0.3.1](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases/tag/v0.3.1) updates this guide and reuses the unchanged v0.3.0 APK; no new app build is included. The APK contains no game content: the app prepares the game on your device from your own files. The normal setup does not require a computer, adb or Android Studio.

## Requirements

- An ARM64 device with Android 12 (API 31) or later and Vulkan 1.1.
- Your own Switch `prod.keys` and base game and update `.nsp` files. The supported game is Diablo II: Resurrected with Reign of the Warlock, Switch version 1.0.34.0 or 1.0.35.0. See [GAME_FILES.md](GAME_FILES.md).
- Free space in addition to the files and any existing prepared game. The preparation estimate is **twice the selected package sizes plus 9 GiB and 64 MiB**; actual needs can be higher. A previous prepared generation may also remain on the device.

The 0.3.0 upgrade, re-preparation, startup and selected touch/gamepad settings were checked on one Retroid Pocket Flip 2 with Android 13. This is not a general compatibility or performance guarantee. Android 15/16 and 16 KiB-page devices have not been tested with this release.

## Set up on the device

1. Download `D2RMobile-android.apk` from the [v0.3.1 release](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases/tag/v0.3.1) and install it. This is the unchanged v0.3.0 APK. Allow installation from your chosen source if Android asks.
2. Open the app and choose **Select prod.keys**, then **Select game folder**. Select the folder containing your base and update packages using Android's file picker.
3. Check the detected package selection and the displayed storage estimate, then choose **Prepare the game**. The app extracts and converts the files locally; the screen estimates 15–20 minutes, but time varies by device. Keep the device charged.
4. Follow the progress on the screen or notification. You can cancel there; once preparation completes, choose **Start game**.

The app reads your selected inputs without modifying them. It attempts to delete its temporary private key copy after success, failure or cancellation, and retries cleanup after an interrupted process; flash storage deletion is not guaranteed secure. Keep your original keys and packages safe: you may need them for a later re-preparation. Do not share game files or keys.

## Updates and recovery

Back up saves before updating. An official APK signed with the same key can update the existing app without uninstalling it. A differently signed APK cannot update it; **uninstalling deletes the app's internal saves**.

If existing prepared data is incompatible or incomplete, the app offers **Prepare again**. Select your own keys and packages and check the available space. Cancelling or failing preparation leaves the existing prepared data and saves in place. A successful explicit re-preparation was checked on one device; it is not proof of recovery on every device. Do not uninstall or clear app data to bypass this screen.

## In-game settings and current limitations

The **Custom** section has Graphics, Gameplay, Interface & Controls and General categories with choice pages for touch and gamepad. In 3D mode, **Smoothness first** hides and disables the 3D resolution choice without changing its saved or pending value; **Quality first** reveals it. Apply your changes in the settings menu.

Only the original camera and upscaler are available in the release. Experimental FSR 1 and sharpening controls are hidden, not active. Some long choice labels are truncated; clearer selection highlighting is planned. The visible effect of dynamic resolution still needs reproducible measurement, so no visual or performance benefit is claimed.

## Older computer-side route for developers

### Legacy phone requirements

- ARM64, Android 12 (API 31) or later, a GPU with Vulkan 1.1
- Allow enough space for the game resources, import pack and its internal copy; actual needs vary.

### What you need

- The files of the game you bought: `ExeFS` and `RomFS` of the Switch version 1.0.34.0 or 1.0.35.0; see [GAME_FILES.md](GAME_FILES.md)
- The source of this repository **from the same release as the APK** (the App checks and tells you if they differ)
- Python 3.9 or later with these packages: `python3 -m pip install pillow numpy lz4 capstone` (`unicorn` from DEPENDENCIES.md is only for developers' checks of rewritten code; making the pack doesn't use it)
- The .NET SDK (to build the shader translation tool): <https://dotnet.microsoft.com/download>.
- `clang`, to build a small texture library the art scripts need (on Windows: LLVM plus Visual Studio's C++ tools).
- `spirv-opt`, `spirv-val` and `glslc` from the Vulkan SDK: the [LunarG Vulkan SDK](https://vulkan.lunarg.com/) on Windows / Linux, `brew install spirv-tools shaderc` on macOS. `spirv-opt` must be new enough to support `--trim-capabilities` (the tool checks); the copy that ships with the Android NDK is too old, so do not let it come first on `PATH`. `glslc` from the Android NDK works too
- Free disk space for caches and intermediate products (in `DM_ROOT`, default `~/dm-work`) and the generated import pack; requirements vary.

Generated UI assets stay under `DM_ROOT/build/cache/dm/android-assets` by
default. `DM_GEN_ASSETS` and `DM_NATIVE_ART_DIR` can override the asset and
native-art directories; keep these game-derived files private.

The tool lists anything missing at the start and says where to get it.

Overlay generator or project-owned socket artwork changes, including the shared
code moves, change the APK's source fingerprint. Regenerate and reimport the
complete matching pack, including its variants; older overlays are rejected.
Back up saves before changing builds, and do not uninstall to bypass a signing mismatch.

An on-device generation takes precedence over archives and legacy folders.
For a computer-generated `d2r-data.zip`, an incompatible or damaged overlay
requires a complete archive regenerated with the same release's tools; replace
the archive yourself only after preserving your originals and saves. The app
does not automatically modify that input. Legacy folder packs similarly need a
complete matching pack. Direct developer-pushed runtime workspaces have no
supported automatic upgrade path. Import compares metadata and overlay
manifests, not every cached payload: if metadata remains unchanged, corruption
in a cached file may not trigger a reimport. Native validation still stops an
invalid overlay rather than starting the host; do not forge manifests to bypass it.

### Step 1: make the import pack on a computer

From the repository root:

```
python3 dm/tools/d2rm_android.py <game files directory> <output directory>
```

The optional `--shell` route can use a compatible tools ZIP from the same release instead of building some tools:

```
python3 dm/tools/d2rm_android.py --shell <path to D2RMobile-shell-build-input.zip> <game files directory> <output directory>
```

The v0.3.1 documentation release publishes only the unchanged APK, **not** `D2RMobile-shell-build-input.zip`. Do not substitute a ZIP from another release. If you have a compatible matching bundle, the tool uses its prebuilt shader translator and texture library where available; otherwise build the required tools.

`--shell` also accepts an Android-only tools bundle with the same asset name.
Legacy iOS shell ZIPs remain supported. The Android-only format checks its
product, source fingerprints, inventory and file hashes; these checks do not
authenticate a locally supplied ZIP. Release downloads are separately checked
against the selected release's asset digest.

### Building an Android-only tools bundle

This producer is experimental and its complete third-party license/notice
closure must be reviewed before distribution. Build the matching NativeAOT
translator on each host (`dotnet publish dm/gfx/tools/dmsh_xlate -c Release
-r osx-arm64 -p:PublishAot=true -p:StripSymbols=true
-warnaserror:NU1900,NU1903,NU1904 -o <mac-dir>`, and on Windows use
`-r win-x64` and `<win-dir>`). Use a supported, patched SDK and do not disable
NuGet vulnerability auditing. The warning policy fails the build if the audit
service cannot be reached or reports a high- or critical-severity advisory; it
does not replace a provenance and dependency review. An isolated build with
ILCompiler 10.0.5 reported GHSA-p3jp-9v83-76w9; 10.0.14 restored and built
without that advisory. This does not establish the version or safety of
existing binaries. On an Apple silicon Mac, build both
texture libraries with `bash dm/tools/deswizzle_build.sh <deswizzle-dir>`;
it requires LLVM with `lld-link` and replaces that output directory. Choose an
empty, disposable directory. Then run on macOS arm64 or Windows x64:

```
python3 dm/tools/android_tools_bundle.py --mac-translator <mac-dir>/dmsh_xlate --win-translator <win-dir>/dmsh_xlate.exe --deswizzle-dir <deswizzle-dir> D2RMobile-shell-build-input.zip
```

The producer checks the local translator by running it, checks embedded
source in both binaries and checks the deswizzle source stamp. Run the Windows
translator's `--source-sha` on Windows independently before distributing it.
The translator fingerprint covers `Program.cs` and its project file, not its
transitive dependencies; use trusted binaries from the matching source build.
The fingerprinted source files require LF line endings; a fresh Git checkout
applies the repository's attributes even when `core.autocrlf` is enabled. Use a
fresh checkout if an older Windows working tree still has CRLF in those files.
The producer refuses to overwrite an existing output. Keep game files, keys,
saves and signing material out of these inputs and the bundle.

`<game files directory>` is the extracted `Update` directory (with `ExeFS` and `RomFS` in it) for a supported game version. See [GAME_FILES.md](GAME_FILES.md); its historical workspace directory name `3.3.94012` is also used for the other supported version. The tool rewrites the game program for Android, translates shaders, generates the touch overlay and tables, and writes `<output directory>/android/`:

```
android/out/          the rewritten game program and its tables
android/shaders/      Vulkan shader bundles
android/overlay/      touch overlay and UI art
android/overlay_variants/  the overlay used while "item notes and old names" is on (Custom page, after a restart)
android/derived.tsv   a few data tables generated from the game files
android/pack_info.txt which release this import pack is for
```

Steps already done are skipped on the next run. This folder contains game content; keep it to yourself and do not distribute it.

**Optional: a warm-up seed.** The phone builds GPU pipelines as needed, which can cause stutters. A seed (`vk-pipeline-list.seed`) can move some pipeline creation to startup. If you have a compatible seed, add it when making the pack:

```
python3 dm/tools/d2rm_android.py --warm-seed <seed file> <game files directory> <output directory>
```

Keep the seed file outside the repository. It is used when the app has no recorded list of its own; its effect on stutter and startup time has not been measured for this release.

### Step 2: copy the files to the phone

Connect the phone by USB (choose "File transfer" on the phone) and, in the phone's `Download`, create `S2X/D2R Mobile/` holding two things:

```
Download/S2X/D2R Mobile/android/   the android folder from step 1, copied whole
Download/S2X/D2R Mobile/data/      game resources: the 18 .data archives and .build.config from your game files' RomFS/data
```

The 18 archives are listed in [GAME_FILES.md](GAME_FILES.md) in the section The "game resource folder" that goes on the phone; do not forget `.build.config` as well (a hidden file starting with a dot that computers often do not show; `build.config` without the dot is accepted too). Copy any `.data.holes` files along with them if you have them; they are optional.

### Step 3: install the APK and open it

1. Download `D2RMobile-android.apk` from the [release page](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases), copy it to the phone and tap it in the file manager to install. The phone may first ask you to allow "install unknown apps" or show a security check; confirm as it asks.
2. Before opening the app, grant it "All files access" in Android's app settings so it can find the legacy pack and resources under `Download`. Without that permission the app may open on-device setup instead.
3. If there is no on-device generation or private bundle taking precedence, open the app. It finds the `android` import pack and imports it into internal storage with a progress screen, then starts the game. The import time varies.

After the import you can delete the `android` folder on the phone; keep the `data` folder, the game reads its resources from there.

## Updating a legacy computer-generated pack

When the APK and a legacy pack are incompatible, regenerate the complete pack and its variants with the matching release source. Preserve the old inputs and saves before replacing the `android` folder. This is separate from the on-device **Prepare again** flow above.

If the APK and the import pack are from different releases, the App says "This import pack does not match this version of the app"; redo the import pack as it says.

## Saves and uninstalling

Saves live in the App's internal storage. **Uninstalling the App deletes the saves with it.** In these cases you have to uninstall before you can install our APK, so find a way to back up your saves first:

- the phone has an earlier build signed by the port's authors (same package name, different signature)
- you built the APK yourself from source (signed with the key on your computer)

Official same-signature updates normally retain app data, but keep independent backups; an update or re-preparation is not a substitute for one.

### Backing up and moving saves

Both take effect when the app starts, so close it fully first (swipe it away from recent apps). Use the correct folder for your installation:

- **On-device preparation or private bundle:** `Android/data/com.lovish.d2rmobile/files/`.
- **Legacy shared-folder import:** `Download/S2X/D2R Mobile/`.

Android or a file manager may restrict access to `Android/data`; use a file-transfer method permitted by your device. Verify that the backup is accessible and copy it somewhere outside app-specific storage before uninstalling.

- **Back up:** put an empty file named `export` in the game folder and open the App. Your saves are copied to `save-export/<date-time>/` there, and the `export` file is deleted. Copy that folder somewhere safe.
- **Restore or move from another phone:** put the saves in a folder named `save-import` in the game folder and open the App. The folder can be one of your `save-export/<date-time>/` folders, renamed, or the saves inside it: one folder per character holding `<name>.d2s` and its companion files. The characters in it are **added**; nothing on the phone is replaced. A character with the same name as one already on the phone is not imported, and the game settings are only imported when the phone has none yet. The shared stash is copied in if the phone has none; if it has one, the two are **merged** in game: the next time you open the stash, the backup's items that the phone's stash does not have are put into your inventory (drag them into the stash; if the inventory fills up, open the stash again later for the rest), and the backup's gold is added to the shared stash. The softcore and hardcore shared stashes are merged separately, each the next time a character of that kind opens the stash. The same backup stash is only merged once, and a backup made on this same phone is not merged back into its stash at all: that would add its gold again and duplicate the items you have taken out of the stash since. Only a stash from another phone is merged. The items stored in the Chronicle live in a file next to the character folders, `<stash name>.swvault`, and it goes along with the shared stash: it is copied in if the phone has none; otherwise it is merged the same way, so the backup's Chronicle items that the phone doesn't have come back to your inventory. If an earlier import lost your Chronicle items, put just that file from your old export (`ModernSharedStashSoftCoreV2.swvault`, or `ModernSharedStashHardCoreV2.swvault` for hardcore) into an empty `save-import` folder and open the App; it is copied in if the phone doesn't have one. Elysium characters stay Elysium: the list of Elysium characters (`sw_elysium.txt`, next to the character folders) is carried over for the characters that are imported, and no other character on the phone changes. Afterwards `save-import` is renamed to `save-import.done-<date-time>` so it is not imported again.

A short message says what was imported and skipped. If no saves are found, the folder is renamed to `save-import.rejected-<date-time>`; a folder containing only `Settings/` also counts. On failure, rollback is attempted; a partial-import message can report entries that could not be rolled back. Check the message and your independent backup before retrying. To replace an existing character, first back it up separately; same-name characters are skipped, not overwritten.

## When something goes wrong

| Message | What to do |
|---|---|
| Game preparation needed | Back up saves, choose **Prepare again**, and select your original keys and packages. |
| Not enough free storage | Check the displayed estimate and free space without deleting your originals or saves; actual needs can be higher. |
| Selected file size unavailable or changed | Choose accessible local files with readable sizes; select them again if they changed. |
| Keys or packages cannot be read | Check the selected file and folder permissions and that the owned base and supported update are present. |
| Legacy import pack or archive does not match | Regenerate the complete matching pack or archive; see the computer-side route above. |
| Legacy shared-folder route opens setup instead | Confirm the complete pack is in the legacy folder and all-files access was granted in Android's app settings before launch. A prepared generation takes precedence. |

To report a problem from in game, use **Share Diagnostics** in the pause menu. Review the generated diagnostic file for private information before sharing it; do not post keys, game files, saves or raw logs publicly.

To build the APK yourself from source, or for the layout of the Android source, see [dm/android/README.md](../dm/android/README.md).
