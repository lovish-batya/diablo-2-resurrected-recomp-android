# Playing on an Android phone

The Android version works like the iOS shell: the app is an **APK that contains no game content**, and it prepares the game on the phone from your own files. No adb, no Android Studio. For developers, an older computer-side import-pack route is still available (see below).

中文：[ANDROID.zh-CN.md](ANDROID.zh-CN.md)

## Set up on the phone

Install the APK, open it, and the setup screen will ask you to pick:
- your `prod.keys` file from your phone's storage
- the folder containing your base and update `.nsp` files

Tap the Prepare button. The app runs a foreground service with a progress notification to extract and convert your game files locally. The free-space estimate is twice the selected package sizes plus 9 GiB and 64 MiB; actual needs can vary. You can cancel from the notification. Once setup finishes, the next time you open the app it goes straight into the game.

After an update, incompatible prepared data may require selecting your original files and preparing again. The recovery flow retains existing data if preparation is cancelled or fails; do not uninstall the app to bypass recovery.

The app only *reads* your keys and packages, never modifies them. After the setup, the key copy on the phone is wiped. You can delete the keys and packages from your phone afterwards to free up space.

APK builds are made from source with `dm/android/tools/shell_apk.py` (see [../dm/android/device/README.md](../dm/android/device/README.md) for details). The [releases](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases) include signed APKs. Locally built APKs are development builds; they use a different signing key and cannot update the released app.

**Where it stands:**

| Step | Status |
|---|---|
| Making the import pack on a computer | Works on a Mac: about 5 minutes from scratch (on an Apple silicon Mac; translating the shaders is more than half of it), an import pack of about 670 MB. Not yet tried on Windows / Linux; please open an Issue and tell us how it goes |
| Shaders in the import pack | The 6,927 game shader bundles are byte-for-byte identical to the set the port's authors tested on their phones |
| Installing the APK, importing, playing | Works on a vivo X200 Ultra (Android 16): permission, import, character creation, playing, panels, NPC dialogs |
| Frame rate | Measured by the port's authors: median 60 fps in the camp and in fights on a Redmi K50 Ultra (Snapdragon 8+ Gen 1); playable on a OnePlus 13 |

## Older computer-side route for developers

### Phone requirements

- ARM64, Android 12 (API 31) or later, a GPU with Vulkan 1.1
- About 7 GB free: about 5.6 GB of game resources plus about 0.7 GB of imported content (after the import you can delete the import pack on the phone and get 0.7 GB back)

### What you need

- The files of the game you bought: `ExeFS` and `RomFS` of the Switch version 1.0.34.0 or 1.0.35.0; see [GAME_FILES.md](GAME_FILES.md)
- The source of this repository **from the same release as the APK** (the App checks and tells you if they differ)
- Python 3.9 or later with these packages: `python3 -m pip install pillow numpy lz4 capstone` (`unicorn` from DEPENDENCIES.md is only for developers' checks of rewritten code; making the pack doesn't use it)
- The .NET SDK (to build the shader translation tool): <https://dotnet.microsoft.com/download>. **Not needed on Windows or an Apple silicon Mac** if you also download `D2RMobile-shell-build-input.zip` from the **same** release and pass it with `--shell` (see step 1): the tool then uses the prebuilt translator inside it.
- `clang`, to build a small texture library the art scripts need (on Windows: LLVM plus Visual Studio's C++ tools). **Also not needed with `--shell`** on Windows or an Apple silicon Mac: the tool uses the prebuilt library in the zip.
- `spirv-opt`, `spirv-val` and `glslc` from the Vulkan SDK: the [LunarG Vulkan SDK](https://vulkan.lunarg.com/) on Windows / Linux, `brew install spirv-tools shaderc` on macOS. `spirv-opt` must be new enough to support `--trim-capabilities` (the tool checks); the copy that ships with the Android NDK is too old, so do not let it come first on `PATH`. `glslc` from the Android NDK works too
- About 2 GB of disk space: about 0.9 GB of caches and intermediate products (in `DM_ROOT`, default `~/dm-work`) and about 0.7 GB for the import pack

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

Without the .NET SDK (Windows or an Apple silicon Mac), add the release's shell zip:

```
python3 dm/tools/d2rm_android.py --shell <path to D2RMobile-shell-build-input.zip> <game files directory> <output directory>
```

The tool only takes the prebuilt shader translator and texture library from that zip's `Tools/` folder, so neither the .NET SDK nor clang is needed; the zip must come from the same release as the source (the tool stops if their product codes differ).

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

`<game files directory>` is the `Update` directory of the Switch version 3.3.94012 (with `ExeFS` and `RomFS` in it). The tool rewrites the game program for Android, extracts and translates every shader, generates the touch overlay and a few data tables, and writes `<output directory>/android/`:

```
android/out/          the rewritten game program and its tables
android/shaders/      Vulkan shader bundles (6,931)
android/overlay/      touch overlay and UI art
android/overlay_variants/  the overlay used while "item notes and old names" is on (Custom page, after a restart)
android/derived.tsv   a few data tables generated from the game files
android/pack_info.txt which release this import pack is for
```

Steps already done are skipped on the next run. This folder contains game content; keep it to yourself and do not distribute it.

**Optional: a warm-up seed.** The first time the game reaches a place, the phone builds the GPU pipelines that place needs, and the first fight stutters while it does. A seed (`vk-pipeline-list.seed`, a list of the pipelines other phones have already seen) lets the App build them during start-up instead. If you have one, add it when making the pack:

```
python3 dm/tools/d2rm_android.py --warm-seed <seed file> <game files directory> <output directory>
```

Keep the seed file outside the repository. It is only read on the App's first launch, so it helps a fresh install; a phone that has already played keeps the list it records itself, even after a new import.

### Step 2: copy the files to the phone

Connect the phone by USB (choose "File transfer" on the phone) and, in the phone's `Download`, create `S2X/D2R Mobile/` holding two things:

```
Download/S2X/D2R Mobile/android/   the android folder from step 1, copied whole
Download/S2X/D2R Mobile/data/      game resources: the 18 .data archives and .build.config from your game files' RomFS/data
```

The 18 archives are listed in [GAME_FILES.md](GAME_FILES.md) in the section The "game resource folder" that goes on the phone; do not forget `.build.config` as well (a hidden file starting with a dot that computers often do not show; `build.config` without the dot is accepted too). Copy any `.data.holes` files along with them if you have them; they are optional.

### Step 3: install the APK and open it

1. Download `D2RMobile-android.apk` from the [release page](https://github.com/lovish-batya/diablo-2-resurrected-recomp-android/releases), copy it to the phone and tap it in the file manager to install. The phone may first ask you to allow "install unknown apps" or show a security check; confirm as it asks.
2. Open the App. It needs "All files access" to read the game resources in `Download`: tap the screen to open the system setting, turn it on and come back.
3. The App finds the `android` import pack and imports it into its internal storage with a progress screen (a minute or two the first time; stay on that screen), then starts the game.

After the import you can delete the `android` folder on the phone; keep the `data` folder, the game reads its resources from there.

## Moving to a new release

Each new release needs both: **download the new APK**, and **redo step 1 with the source of the same release**, copying the new `android` folder over the old one. The new APK installs over the old one and keeps your saves; when opened, the App finds the new import pack and imports it again. The `data` folder stays as it is.

If the APK and the import pack are from different releases, the App says "This import pack does not match this version of the app"; redo the import pack as it says.

## Saves and uninstalling

Saves live in the App's internal storage. **Uninstalling the App deletes the saves with it.** In these cases you have to uninstall before you can install our APK, so find a way to back up your saves first:

- the phone has an earlier build signed by the port's authors (same package name, different signature)
- you built the APK yourself from source (signed with the key on your computer)

The other way round holds too: as long as you upgrade with our released APK, your saves stay.

### Backing up and moving saves

Both work through the game folder `Download/S2X/D2R Mobile/` and take effect when the App starts, so close it fully first (swipe it away from recent apps):

- **Back up:** put an empty file named `export` in the game folder and open the App. Your saves are copied to `save-export/<date-time>/` there, and the `export` file is deleted. Copy that folder somewhere safe.
- **Restore or move from another phone:** put the saves in a folder named `save-import` in the game folder and open the App. The folder can be one of your `save-export/<date-time>/` folders, renamed, or the saves inside it: one folder per character holding `<name>.d2s` and its companion files. The characters in it are **added**; nothing on the phone is replaced. A character with the same name as one already on the phone is not imported, and the game settings are only imported when the phone has none yet. The shared stash is copied in if the phone has none; if it has one, the two are **merged** in game: the next time you open the stash, the backup's items that the phone's stash does not have are put into your inventory (drag them into the stash; if the inventory fills up, open the stash again later for the rest), and the backup's gold is added to the shared stash. The softcore and hardcore shared stashes are merged separately, each the next time a character of that kind opens the stash. The same backup stash is only merged once, and a backup made on this same phone is not merged back into its stash at all: that would add its gold again and duplicate the items you have taken out of the stash since. Only a stash from another phone is merged. The items stored in the Chronicle live in a file next to the character folders, `<stash name>.swvault`, and it goes along with the shared stash: it is copied in if the phone has none; otherwise it is merged the same way, so the backup's Chronicle items that the phone doesn't have come back to your inventory. If an earlier import lost your Chronicle items, put just that file from your old export (`ModernSharedStashSoftCoreV2.swvault`, or `ModernSharedStashHardCoreV2.swvault` for hardcore) into an empty `save-import` folder and open the App; it is copied in if the phone doesn't have one. Elysium characters stay Elysium: the list of Elysium characters (`sw_elysium.txt`, next to the character folders) is carried over for the characters that are imported, and no other character on the phone changes. Afterwards `save-import` is renamed to `save-import.done-<date-time>` so it is not imported again.

A short message on the screen says what was imported and what was skipped. If no saves are found in `save-import`, nothing changes and the folder is renamed to `save-import.rejected-<date-time>`; a folder with only `Settings/` in it does count (the settings are imported if the phone has none yet). If an import stops halfway, for example because the phone runs out of space, the characters it had already added are removed again, so the saves are exactly as before, and `save-import` keeps its name so the next start tries again. To replace a character you already have with another copy, delete the one on the phone in the game first, then import.

## When something goes wrong

| Message | What to do |
|---|---|
| Needs "All files access" | Tap the screen, turn it on in Settings, come back to the App |
| Game resources were not found | The `data` folder is not at `Download/S2X/D2R Mobile/data`, or has no `.data` archives |
| The .build.config file is missing | Copy `.build.config` from your game files' `RomFS/data` into `data` too |
| Game content has not been imported yet | The `android` folder is not at `Download/S2X/D2R Mobile/android`, or was not copied completely |
| This import pack does not match this version of the app | Redo step 1 with the source of the same release as the APK |
| The import did not finish | Usually not enough free space; free about 1 GB and open the App again |

To report a problem from in game, open the pause menu and tap **Share Diagnostics**: the App writes one text file with the phone model, Android version, App version and the game's log of this run and the previous one, and opens Android's share sheet so you can send it or save it. The file holds no saves, account or location. Look it over before you post it.

To build the APK yourself from source, or for the layout of the Android source, see [dm/android/README.md](../dm/android/README.md).
