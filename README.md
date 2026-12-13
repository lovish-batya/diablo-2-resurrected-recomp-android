# D2R Mobile

> **About this fork.** This repository is an independent, Android-only continuation of the Android line of [jhaizhou-ops/d2r-mobile](https://github.com/jhaizhou-ops/d2r-mobile), **based on that project's 2.3.8 release**. The game engine, the NVN-to-Vulkan graphics layer, the touch controls and nearly all of the gameplay work are the upstream authors' and their contributors' (see [Acknowledgements](#acknowledgements)); this fork keeps that work under the same MIT licence and goes its own way on packaging. Versions restart at **0.1.0** here; the current one is **0.2.0**.
>
> **What this fork changes**
>
> - **The game is prepared on the phone.** You no longer need a computer, Python, .NET, adb or a USB installer. The app asks for your own `prod.keys` and the folder with your base and update `.nsp` files, then extracts, converts and installs the game by itself, in about 15–20 minutes on a Retroid Pocket Flip 2.
> - **Safe by design.** Your keys and packages are only read; the working copy of the keys is wiped when the job ends, and a cancelled or interrupted run leaves nothing behind (a whole-generation install with crash recovery). You can delete the keys and packages from the phone afterwards. Uninstalling the app removes everything it created.
> - **Android only.** The iOS, tvOS, macOS and HarmonyOS ports, their tooling and the old desktop installers were removed to keep the tree small and focused.
> - **New application id, package, icon and setup screen.** `com.lovish.d2rmobile`, so it installs beside the upstream app and does not share its data.
>
> **How to use it** (the full guide is [docs/ANDROID.md](docs/ANDROID.md))
>
> 1. Copy your own `prod.keys` and the base and update `.nsp` files of the Switch game (with Reign of the Warlock, version 1.0.34.0 or 1.0.35.0) to the phone, together with about 28 GB of free space while it works (about 6.3 GB stay used afterwards).
> 2. Install the APK, open it, tap **Select prod.keys** and **Select game folder**, then **Prepare the game**. Keep the phone charged; a notification shows progress and has a Cancel button.
> 3. When it says *The game is ready.*, tap **Start game**. Later launches go straight into the game.
>
> **Status.** 0.2.0 is tested on one device (Retroid Pocket Flip 2, Android 13). It has not been tried on Android 15/16 (where the system limits how long a data-sync service may run, which could stop a very slow preparation) or on 16 KiB-page devices. Release APKs are signed with this fork's own key, so they cannot update the upstream app or a debug build (uninstall first; saves are in the app's storage). The screenshots further down are upstream's. Third-party components are listed in [NOTICE](NOTICE).

**An open-source compatibility layer for Diablo II: Resurrected with the Reign of the Warlock expansion, for Android phones (ARM64) only.** The same game program executes natively on ARM64 Android phones, with the graphics reimplemented on Vulkan. On a Snapdragon 8+ Gen 1 phone the camp and the Den of Evil and Cow Level fights all run at a median 60 fps. This is a mobile version polished for daily play, from your first character all the way through the endgame.

This is not a tech demo that "sort of runs". It is a mobile version polished for daily play, from your first character all the way through the endgame.

Platforms: Android phones (ARM64, Android 12 or later, Vulkan 1.1) · Game version: Switch release with Reign of the Warlock, 1.0.34.0 (corresponds to PC version 3.3.94012) or 1.0.35.0 (PC 3.4.95035) · English / 中文 / Español · License: MIT · **Bring your own game files**

Game version: full support for the latest Switch release **1.0.35.0** (PC version 3.4.95035, Season 16 content); **1.0.34.0** (PC 3.3.94012, Season 15) still works.

中文: [README.zh-CN.md](README.zh-CN.md) · Español: [README.es.md](README.es.md)

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/hero_en.jpg" width="100%" alt="The game filling the whole edge-to-edge screen of an Android phone: Harrogath on Hell, with the red portal to the Greater Rift">
</p>
<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_boss.jpg" width="49%" alt="Touch combat with the boss health bar pinned to the top">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/gameplay.jpg" width="49%" alt="Full screen gameplay on Android">
</p>

| 100% | 60 fps | about 1 s | about 3.8 W |
|:---:|:---:|:---:|:---:|
| The original gameplay, because it is the original program | Steady, with no drops once the device warms up | From the main menu into a game | Whole-device power draw at 60 fps |

## What it is, and what it is not

**It is:**

- The game's own aarch64 program, **executing directly on the device**, with no emulated CPU. Android phones and the Switch use the same class of processor; the game's program runs natively, with every byte exactly as shipped. Every class, every Runeword, Terror Zones, bosses, drop rules and quest flow are identical to the original.
- The platform services the game expects — system calls, the file system, the graphics API, audio, input — provided by a small host written for Android. The graphics API is reimplemented on Vulkan with no emulation layer in between, and the shaders are translated offline from the game's originals.
- A port built for phones, and taken all the way: a complete touch control scheme, fullscreen display, controller support, a power saver mode, save sync, six languages (English, Chinese, Spanish, Russian, Korean and Portuguese), and a whole set of endgame modes and quality-of-life features the original never had.

**It is not:**

- An emulator, cloud gaming, or streaming.
- **A source of game content. It contains none and distributes none.** There is no game program, art, text, data table or shader in this repository; all of that is generated on your own machine from your own files (see [docs/GAME_FILES.md](docs/GAME_FILES.md)). What the repository does carry is the interface information we recorded to make the port work — shader interface descriptions, the graphics API function table, addresses inside the program and the like — listed item by item in [docs/DERIVED.md](docs/DERIVED.md).
- Online. There is no multiplayer; the game runs fully offline and needs no online account.

## Fast, smooth, and easy on the battery

Measured on a real Android device (Redmi K50 Ultra, Snapdragon 8+ Gen 1, Adreno 730, Android 15):

| Item | Reading |
|---|---|
| In-game frame rate | **60 fps**, steady |
| Whole-device power, 60 fps | About 14–15 ms per frame |

## Gameplay on Android phones

Finishing the original game is only the beginning. Without touching the original rules, we added a full set of endgame content that keeps you farming.

### Greater Rift

Enter through the red portal in Harrogath after completing Hell. There are 100 levels, and the monsters grow stronger with each one; fill the progress bar and slay the Rift Guardian within 15 minutes to clear a level. Every 2 levels cleared grants +1 Skill Point and +5 Stat Points, and the skill level cap rises from 20 to 40. Every 10 levels has a first-clear reward, and clearing level 10 unlocks six new equipment slots for your mercenary.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_panel.jpg" width="40%" alt="The Greater Rift level select panel">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_game.jpg" width="58%" alt="Combat inside a Greater Rift">
</p>

### Endgame Boss Rush, Elysium mode, and the Kill Board

- **Endgame Boss Rush**: unlocks after completing Hell, with 12 stages; stage 11 is Diablo Clone, and stage 12 is the three Uber bosses.
- **Elysium mode** (chosen at character creation): Unique ×5, Set ×3, Runes ×5; the "no drop" chance is cut to a tenth, and bosses always drop as on a first kill.
- **Kill Board**: for every boss, the number of kills, the time of the first kill, how many Unique and Set items it has dropped, and your best and average kill times.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_killboard.jpg" width="49%" alt="The Kill Board">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_mode_select.jpg" width="49%" alt="Choosing Elysium mode at character creation">
</p>

### Storage: a collector's paradise

- **Chronicle stash**: every identified Unique and Set item has its own fixed slot, shared by all characters, searchable, with deposit and withdraw; the Deposit button sends the Unique and Set items in your inventory and Horadric Cube there in one tap.
- **Stash**: widened to 14 columns, with 5 personal pages and 5 shared pages.
- **Trove**: the gem, rune and material pages merged into one, with the Horadric Cube's crafting grid in the middle, so finding things and crafting no longer means flipping between pages. Runes, gems and materials you put into the personal or shared pages are filed here automatically.
- **Pouch**: an extended inventory. Runes and gems found in the field go into it automatically and take up no inventory space.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_trove.jpg" width="49%" alt="The Trove: gems, runes, materials and the crafting grid on one page">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_chronicle.jpg" width="49%" alt="The Chronicle stash">
</p>

### Effortless farming

| | |
|---|---|
| Auto-recast buffs | Buff skills you have learned do not need a slot on the skill bar: when a buff runs out, it is recast the moment you stand still; buffs that come from your secondary weapons (such as Battle Orders from Call to Arms) swap weapons, recast and swap back on their own |
| Potions and belt | Auto-drink has two tiers: a healing potion below 50% Life, a rejuvenation potion below 30%; **your mercenary is fed automatically by the same rule**. Potions on the ground are picked up automatically when the belt has room; double-tap an empty belt slot to refill the whole belt |
| Loot filter | From Nightmare on, the original loot filter is switched on automatically to hide clutter: light filtering in Nightmare, heavy in Hell |
| Auto-pickup | Low runes and gems go straight into the Pouch; the high ones are left for you to pick up yourself |
| Valuable drop alerts | High runes and Unique items raise a light beam and land with a different drop sound; the phone vibrates at one of three strengths — light, medium or heavy — according to value |
| Runeword helper | Long-press a socketed base to list the Runewords it can make and their stats; once you have the runes, socket them all in one tap |
| Minimap guidance | Every map marks its Waypoint and exits, labelled "Waypoint" and with the name of the area each entrance leads to; every quest goal is on the map; when a target is off screen, its name is written along the screen edge |
| Chores removed | Free identification, free Town Portal with no scrolls needed, spawning right beside the Waypoint, Quick Restart, refreshable vendor stock, free and unlimited respecs at Akara |
| Saves | Saved immediately when you switch apps, swipe the app away or quit |
| Entertainment mode (experimental) | Over-the-shoulder and first-person camera: drag the right half to look around, arrows for monsters off the picture, a facing pointer on the map ([details](docs/over-the-shoulder-camera.md); contributed with [@yyan160](https://github.com/yyan160), [#165](https://github.com/jhaizhou-ops/d2r-mobile/pull/165)) |

Most features can be toggled one by one in game under Options → Custom.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_runeword.jpg" width="32%" alt="The Runeword helper">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_map_goal.jpg" width="33%" alt="The quest goal named under the area name, next to the minimap">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_map.jpg" width="33%" alt="The full-screen map">
</p>

### English, Chinese, Spanish, Russian, Korean and Portuguese

The whole game switches between English, Chinese, Spanish, Russian, Korean and Portuguese under Options → Custom (six options in two rows of three); after a restart, the interface is in the language you chose. On first launch it follows your device language (Spanish from Spain uses the game's esES text, other Spanish regions use the Latin American esMX text; Portuguese uses the game's ptBR text). In English, Spanish, Russian, Korean and Portuguese, items, skills and monsters use the original Diablo II wording, and everything we added — Greater Rift, Chronicle, the settings page, gesture prompts, map name plates — is translated too (item notes are translated for Chinese and Spanish only). Russian is the game's single ruRU text, Korean its koKR text and Portuguese its ptBR (Brazilian) text, with no regional variants. Voice acting: Chinese UI gets Chinese voices; Russian, Korean and Portuguese get the original voices when your game files include them (a package built from the complete game data does), otherwise English; everything else is English. Korean was contributed by [@soulsakura](https://github.com/soulsakura) ([#118](https://github.com/jhaizhou-ops/d2r-mobile/pull/118)).

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_game.jpg" width="58%" alt="Gameplay with the English interface">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_panel_zh.jpg" width="40%" alt="The same Greater Rift panel in Chinese">
</p>

## How it works

```mermaid
flowchart LR
    G["Your game files<br/>(program + resources)"] --> P["Rewriter<br/>changes only a few instructions"]
    G --> S["Shader translation<br/>original → Vulkan SPIR-V"]
    P --> H["Host<br/>system services"]
    S --> X["Graphics layer<br/>the graphics API on Vulkan"]
    H --> A["Android app<br/>touch and interface"]
    X --> A
```

| Part | Where | What it does |
|---|---|---|
| Program rewriter | `dm/tools/patch_nso.py` | Rewrites only the few instructions that cannot run unchanged under Android's kernel (thread-pointer registers, system calls, timers) and leaves the rest of the program byte-for-byte as shipped |
| Host | `dm/host` | Loads the rewritten program and provides the platform services it calls |
| Graphics | `dm/gfx/vulkan` | Implements the game's graphics API on Vulkan; shaders are translated offline from the game's originals |
| Android app | `dm/android` | The Android shell, touch overlay and Vulkan presentation |
| Verification | `dm/verify` | Checks that the rewritten code behaves exactly like the original, plus the regression gates every change goes through |

**Why you can trust it:** the stability is not luck. The test and verification tooling is part of the project — unit tests for the host and graphics layers, an equivalence check for every rewritten instruction, scripted walkthrough regression for the touch interface, and on-device smoke tests. Start with `make -C dm/host/tests run`, `dm/verify/regress.sh` and `dm/android/tests` (run them inside the Python environment prepared in step 2 below; `regress.sh` also needs `llvm-objdump` and `llvm-objcopy`). How to contribute is in [CONTRIBUTING.md](CONTRIBUTING.md).

## Android

Android phones use ARM64 processors just like the Switch, so the game's own program executes directly on the phone with no CPU emulation. This version brings the whole host — system calls, file system, audio, input, saves — to Android and uses Vulkan for graphics: the NVN-to-Vulkan replay engine comes from [@biglawine](https://github.com/biglawine)'s work, and the Android app, touch controls, Vulkan presentation and a full round of performance work, each step measured on a phone, are by [@yyan160](https://github.com/yyan160) ([#113](https://github.com/jhaizhou-ops/d2r-mobile/pull/113)).

Measured by the port's authors on their phones (product defaults: 3D render scale capped at 0.85 and lowered dynamically when frames drop):

| Phone | Result |
|---|---|
| Redmi K50 Ultra (Snapdragon 8+ Gen 1, Adreno 730, Android 15) | Camp, Den of Evil fight, Cow Level fight: **median 60 fps**, GPU about 14–15 ms a frame |
| OnePlus 13 (Adreno 830) | Playable; when one particular light effect appears in the camp, small black squares occasionally flash for an instant (under investigation) |

Minimum: ARM64, Android 12 (API 31) or later, and a GPU with Vulkan 1.1.

**How to use it today**: install the APK (it contains no game content; this fork has no published release yet, so build it from source, see [dm/android/README.md](dm/android/README.md)), open it, pick your own `prod.keys` and the folder with your base and update `.nsp` files, and tap **Prepare the game**. The app extracts and converts the game on the phone (about 15–20 minutes, with a progress notification and a Cancel button) and then starts it; afterwards you can delete the keys and packages from the phone. No computer, no adb. The full steps are in [docs/ANDROID.md](docs/ANDROID.md). The touch controls feature button sockets, skill silhouettes, joystick, and no virtual pad buttons cover open panels.

Progress, the measurements from every round and the remaining work are in [docs/ANDROID_COLLABORATION.md](docs/ANDROID_COLLABORATION.md) and [docs/android-notes/](docs/android-notes/).

## Which devices are supported

Minimum: **ARM64 processor, Android 12 (API 31) or later, and a GPU with Vulkan 1.1.**

| Device | Playable? | How | How sure we are |
|---|---|---|---|
| **Android phones (ARM64, Android 12+, Vulkan 1.1)** | Yes | Install the APK, then set up the game on the phone from your own `prod.keys` and `.nsp` files, see [docs/ANDROID.md](docs/ANDROID.md) | Measured by the port's authors: Redmi K50 Ultra median 60 fps; OnePlus 13 playable, with occasional black squares flashing for an instant; played on a vivo X200 Ultra |

## Getting started

You start with **the files of the game you bought**: the Switch release of Diablo II: Resurrected plus the Reign of the Warlock expansion, updated to 1.0.34.0 or 1.0.35.0 (the version the console shows; they correspond to PC versions 3.3.94012 and 3.4.95035). How to prepare them is in [docs/GAME_FILES.md](docs/GAME_FILES.md).

> This project provides only tools and an install shell that contains no game content. We do not distribute or endorse, and are not responsible for, any third party distributing game assets, game executables or install packages that contain game content. Please use only game files you legally own.

This project is implemented on the Switch release 1.0.34.0 (which corresponds to PC version 3.3.94012) and also supports 1.0.35.0 (PC 3.4.95035): the tools recognise the version from the main program's build ID and translate every fixed address to the same place in 1.0.35.0 (`dm/tools/port_map.py`). Other versions are refused. Community users have reported adapting other versions on their own by following the structure of this repository, and running them successfully. The rule tables are grouped by game version (in `dm/tools/patch_nso.py`, keyed by the build ID of the main program); you are welcome to contribute the version you adapted.

### Android: install the app and set up your game

No build tools, no Mac, no computer and no adb needed to play. The full steps and what to do when something goes wrong are in [docs/ANDROID.md](docs/ANDROID.md).

1. Put your own `prod.keys` and the base and update `.nsp` files of the game on the phone (any folder; see [docs/GAME_FILES.md](docs/GAME_FILES.md)). About 2× the package size plus 9 GB must be free while the game is prepared; about 6.3 GB stay used afterwards.
2. Install the APK and open it. Tap **Select prod.keys** and **Select game folder**, then **Prepare the game**.
3. Keep the phone charged and wait (about 15–20 minutes). A notification shows progress and has a Cancel button; a cancelled or interrupted run leaves nothing behind.
4. Play. The next launches go straight into the game, and you can delete the keys and packages from the phone.

For a new release install the new APK over the old one; your saves stay. To build the APK yourself from source, see [dm/android/README.md](dm/android/README.md). Developers can still make an import pack on a computer (see [docs/ANDROID.md](docs/ANDROID.md)).

## Known limitations

| Item | Status |
|---|---|
| Online play | Out of scope; fully offline |
| Some touch UI details | Empty-skill-slot menu, stat-point overlay, the item image that follows your finger while dragging in a shop — these are unfinished; under investigation |

**Taking it to other games:** someone has already tried other Switch games on the same host. The host has some behaviour written for this one game; another game runs into these first, so turn them off or move them out before you start:

- `dm/host/hle_oe.c`: the 3D render scale defaults to 0.75 on phones (the Android app sets 0.85), and `scale3d_tick` rewrites it at offsets inside this game's renderer — with another game that is a wild pointer.
- `dm/host/hle_fs.c`: seeding the shared stash on first launch (`DM_STASH_SEED`) and the touch-layout default settings (`DM_TOUCH_DEFAULTS`) are on by default.
- `dm/host/main.c`: the save-flush throttle patches a constant at a fixed address in the game program; `argv[0]` is hard-coded to `"D2R"`.
- `dm/host/hle_time.c`: the fixed-time test switch recognises a fixed address in the game program.
- `dm/host/dm_cloudsync.c`: character directories are recognised by `.d2s`.
- `dm/host/dm_cursor.c` and `dm/host/dm_world.c`: the whole files are specific to this game.

The cleaner arrangement is to move these defaults into per-game configuration and keep the host free of game-specific defaults; pull requests in that direction are welcome.

## Documentation

| Document | Covers |
|---|---|
| [dm/README.md](dm/README.md) | How the whole thing works, directory layout, common commands, the host's source files |
| `dm/gfx/vulkan/INTEGRATION.md` | The Vulkan graphics layer and the shader translation chain for Android |
| [dm/android/README.md](dm/android/README.md) | The Android shell, building the APK, the files to put on the phone, the acceptance checklist |
| [dm/verify/README.md](dm/verify/README.md) | What each verification tool checks and what it needs |
| [docs/GAME_FILES.md](docs/GAME_FILES.md) | Game files: which ones you need, how to get them from your own console, where to put them |
| [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) | Dependencies and third-party licenses |
| [docs/DERIVED.md](docs/DERIVED.md) | Game-related material in this repository: what is here, what is not, and why |
| [docs/ANDROID.md](docs/ANDROID.md) | Playing on an Android phone: installing the APK, setting up the game on the phone, new releases, troubleshooting |
| [docs/qa-rift-pet-life.md](docs/qa-rift-pet-life.md) | Regression checklist for minion life in Greater Rifts (what has been run and what has not; additions welcome) |
| [docs/ANDROID_COLLABORATION.md](docs/ANDROID_COLLABORATION.md) | Android development collaboration: who works where, how to take part, measured status and remaining work; the notes from every round are in [docs/android-notes/](docs/android-notes/) |

## Legal

**You must own the game, including the Reign of the Warlock expansion.** This is an independent, non-commercial project. It is not affiliated with, endorsed by, or sponsored by Blizzard Entertainment or Nintendo. Diablo and Blizzard Entertainment are trademarks of Blizzard Entertainment, Inc.; Nintendo Switch is a trademark of Nintendo. Use it only with a copy of the game that you own.

## Acknowledgements

**The Android version comes from community authors. Special thanks to:**

- **[@yyan160](https://github.com/yyan160)** (Yuechuan Yang): the Android port — the Android app, the JNI host, the touch overlay, Vulkan presentation, and performance work measured on a phone. The changes that let the shared host build and run on both platforms.
- **[@biglawine](https://github.com/biglawine)**: the NVN-to-Vulkan replay engine used by the Android graphics layer.

This project stands on the open-source work below. Thank you to its authors and maintainers.

- **Ryujinx** (Ryubing 1.3.2, MIT): `dm/third_party/ryujinx` bundles its shader translator unchanged (the Ryujinx.Graphics.Shader, Spv.Generator and Ryujinx.Common projects), which translates the Switch game's shaders to SPIR-V. During development we also ran the original game in a patched Ryujinx as the reference for comparing pictures and game state (see [dm/verify/README.md](dm/verify/README.md); the scripts that build and drive it are not in this repository).
- **deko3d** (devkitPro, zlib): the texture layout size algorithm in `dm/gfx/nvn/nvn_tex.c` is ported from it.
- **nvn.h** (h1k421, MIT): the graphics API declarations in `dm/gfx/nvn/include/nvn.h`.
- **libdeflate** (Eric Biggers, MIT): decompressing game data.
- **bcdec** (iOrange, MIT or Unlicense): decoding BC textures on devices that do not support the BC formats.
- **FLIP** (NVIDIA, BSD 3-Clause): the image difference metric used in image-quality checks.
- **Offline fix patch** (LFS Mod Offline Fix): the 7 rewrites in `dm/tools/patch_nso.py` that let the game run offline come from this community patch. We have no reliable record of where it was first published or who wrote it; if you know, please open an Issue.
- Tools used to build and verify: .NET, Capstone and Unicorn (disassembly and equivalence checks of the rewrites), Pillow, numpy, lz4, hactool (extracting files from a game package), and others. Versions and links are in [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).
- Community contributions: Joe Hu reported and diagnosed several Greater Rift issues and proposed a verification matrix; seedds found and diagnosed the render-target view format issue on another port (#36). Both are credited as co-authors on the corresponding commits.

## License

MIT, see [LICENSE](LICENSE). Third-party code keeps its own license in its own directory; see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).
