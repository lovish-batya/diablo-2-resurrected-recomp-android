# Dependencies

Everything the build needs is on this page: what each item is, what it is for, where to get it and how to install it. The versions listed are the ones we actually build with; newer versions usually work, and if something breaks, go back to the listed version first.

中文：[DEPENDENCIES.zh-CN.md](DEPENDENCIES.zh-CN.md)

## What you bring yourself

| What | Used for | Notes |
|---|---|---|
| Your own game files | The game program and all game data | This repository contains no game files. You need the program files (ExeFS) and the update data (RomFS) of the Switch release 1.0.34.0 or 1.0.35.0, dumped from a copy you bought and own. See [GAME_FILES.md](GAME_FILES.md) |
| A computer to run the packaging tool | Preparing your import pack for Android | Windows, Linux, or macOS can all run the Python tool |

## Tools you need to run the packaging tool

| Tool | Version | Used for | Official site | Install |
|---|---|---|---|---|
| Python 3 | 3.14 | Running the packaging and verification scripts | <https://www.python.org/downloads/> | Download from the official site or use your system's package manager |
| .NET SDK | 10.0 | Building the shader translation tool | <https://dotnet.microsoft.com/download> | Download from the official site |

## Python packages

| Package | Version | Used for | Link |
|---|---|---|---|
| Pillow | 12.1.1 | Generating interface art from the game files | <https://pypi.org/project/pillow/> |
| numpy | 2.4.4 | Same | <https://pypi.org/project/numpy/> |
| lz4 | 4.4.5 | Unpacking the program files | <https://pypi.org/project/lz4/> |
| capstone | 5.0.9 | Disassembly, for rewriting the program and for verification | <https://pypi.org/project/capstone/> |
| unicorn | 2.1.4 | Checking, site by site, that rewritten code behaves the same | <https://pypi.org/project/unicorn/> |

All at once: `python3 -m pip install pillow numpy lz4 capstone unicorn`

## For building the Android APK

Players do not build the Android version: they install the APK from the release page. Building the APK yourself needs the tools and versions listed in [dm/android/README.md](../dm/android/README.md); on Linux / WSL you can use the build environment in `dm/android/docker/`, which pins every version and skips installing the tools below.

| Tool | Version | What it is for | Official site |
|---|---|---|---|
| JDK | 17 or later | Running Gradle | <https://adoptium.net> |
| Gradle | 9.8.1 | Building the APK | <https://gradle.org> |
| Android SDK | 36 | Compiling and packaging | <https://developer.android.com/studio> |
| Android NDK | 29.0.14206865 | Compiling the host and the Vulkan graphics layer | <https://developer.android.com/ndk> |
| CMake | 3.31.6 | Build scripts for the native code | <https://cmake.org> |
| adb | Ships with the Android SDK | Logs and pushing files while developing (players do not need it) | <https://developer.android.com/tools/adb> |
| Docker (optional) | — | Using the ready-made build environment in `dm/android/docker/` | <https://www.docker.com> |

## Optional

| Tool | Used for | Official site |
|---|---|---|
| hactool | Needed by `dm/tools/extract_game.sh` to extract files from your game package; not needed if your game files are already prepared some other way. We tested with upstream commit `1d64a83` | <https://github.com/SciresM/hactool> |
| spirv-opt, spirv-val, glslc | Shader optimization and validation for the import pack. These are part of the Vulkan SDK | <https://www.lunarg.com/vulkan-sdk/> |

## Third-party code in this repository

These are already in the repository; nothing to download. Each keeps its license in its own directory.

| Path | What | License | Upstream |
|---|---|---|---|
| `dm/third_party/bcdec` | BC texture decompression | MIT or Unlicense (your choice) | <https://github.com/iOrange/bcdec> |
| `dm/third_party/flip` | Image difference metric | BSD 3-Clause | <https://github.com/NVlabs/flip> |
| `dm/third_party/libdeflate` | Decompression | MIT | <https://github.com/ebiggers/libdeflate> |
| `dm/gfx/vulkan/engine/third_party/bcdec` | BC texture decompression in the Android Vulkan graphics layer (same project as the bcdec above, pinned separately) | MIT or Unlicense (your choice) | <https://github.com/iOrange/bcdec> |
| `dm/gfx/vulkan/engine/third_party/pillow_reference` | Pillow's BC6 decoding reference tables, used only by the Vulkan graphics layer's tests | HPND (Pillow's license) | <https://github.com/python-pillow/Pillow> |
| `dm/third_party/spirv-tools` | SPIRV-Tools optimizer library and the SPIR-V headers it includes, built into the Android package to inline shader helpers on the Adreno 750 family | Apache 2.0 (SPIR-V headers: Khronos MIT-style) | <https://github.com/KhronosGroup/SPIRV-Tools>, <https://github.com/KhronosGroup/SPIRV-Headers> |
| `dm/third_party/ryujinx` | The shader translator from Ryujinx 1.3.2 (three projects, unmodified), which translates the original Switch shaders to SPIR-V | MIT | <https://github.com/Ryubing> |
| `dm/gfx/nvn/include/nvn.h` | Graphics interface declarations | MIT | Author named in the file header |
| Layout size algorithm in `dm/gfx/nvn/nvn_tex.c` | Ported from deko3d | zlib | <https://github.com/devkitPro/deko3d> |
| The 7 rewrites in `dm/tools/patch_nso.py` that let the game run offline | Taken from a community offline fix (LFS Mod Offline Fix) | Unknown | We have no reliable record of where it was first published or by whom; if you know, please open an issue, see [DERIVED.md](DERIVED.md) |
