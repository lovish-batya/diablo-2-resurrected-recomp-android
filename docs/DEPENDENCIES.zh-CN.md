# 依赖一览

构建需要的东西都在这一页：每一项是什么、用来做什么、去哪里拿、怎么装。表里的版本是我们实际构建用过的版本；更新的版本一般也能用，出问题时先换回表里的版本。

English: [DEPENDENCIES.md](DEPENDENCIES.md)

## 你自己要准备的

| 需要什么 | 用来做什么 | 说明 |
|---|---|---|
| 你自己的游戏文件 | 主程序与全部游戏资源 | 本仓库不含任何游戏文件。需要 Switch 版 1.0.34.0 或 1.0.35.0的程序文件（ExeFS）与更新包资源（RomFS），从你自己购买并拥有的游戏导出，见 [GAME_FILES.zh-CN.md](GAME_FILES.zh-CN.md) |
| 一台电脑 | 准备导入包供安卓手机使用 | Windows、Linux 或 macOS 均可运行 Python 工具 |

## 构建工具

| 工具 | 版本 | 用来做什么 | 官方地址 | 安装 |
|---|---|---|---|---|
| .NET SDK | 10.0 | 编译着色器翻译工具 | <https://dotnet.microsoft.com/download> | 从官网下载或用系统包管理器 |
| Python 3 | 3.14 | 运行生成与验证脚本 | <https://www.python.org/downloads/> | 从官网下载或用系统包管理器 |

## Python 包

| 包 | 版本 | 用来做什么 | 地址 |
|---|---|---|---|
| Pillow | 12.1.1 | 由游戏文件生成界面图 | <https://pypi.org/project/pillow/> |
| numpy | 2.4.4 | 同上 | <https://pypi.org/project/numpy/> |
| lz4 | 4.4.5 | 解开主程序文件 | <https://pypi.org/project/lz4/> |
| capstone | 5.0.9 | 反汇编，用于改写主程序与验证 | <https://pypi.org/project/capstone/> |
| unicorn | 2.1.4 | 逐处核对改写前后行为等价 | <https://pypi.org/project/unicorn/> |

一次装齐：`python3 -m pip install pillow numpy lz4 capstone unicorn`

## 安卓版另外需要

玩家装安卓版不用构建：装发布页的 APK，再用 `dm/tools/d2rm_android.py` 做导入包（它要 Python 包、.NET SDK 和 Vulkan SDK 里的 `spirv-opt` / `spirv-val` / `glslc`，见该脚本开头）。要自己编 APK 才需要下面这些工具，版本与 [dm/android/README.zh-CN.md](../dm/android/README.zh-CN.md) 一致；Linux / WSL 上也可以直接用 `dm/android/docker/` 里版本都钉死的构建环境，就不用自己装下面这些。

| 工具 | 版本 | 用来做什么 | 官方地址 |
|---|---|---|---|
| JDK | 17 或更新 | 跑 Gradle | <https://adoptium.net> |
| Gradle | 9.8.1 | 构建 APK | <https://gradle.org> |
| Android SDK | 36 | 编译与打包 | <https://developer.android.com/studio> |
| Android NDK | 29.0.14206865 | 编译宿主与 Vulkan 图形层 | <https://developer.android.com/ndk> |
| CMake | 3.31.6 | 原生代码的构建脚本 | <https://cmake.org> |
| adb | 随 Android SDK | 开发调试时看日志、推文件（玩家不需要） | <https://developer.android.com/tools/adb> |
| Docker（可选） | — | 用 `dm/android/docker/` 的现成构建环境 | <https://www.docker.com> |

## 可选

| 工具 | 用来做什么 | 官方地址 |
|---|---|---|
| hactool | 用 `dm/tools/extract_game.sh` 从你的游戏包取文件时要用；游戏文件已经用别的办法备好时不用装。我们实测用的是上游提交 `1d64a83` | <https://github.com/SciresM/hactool> |

## 可选的验证工具

| 工具 | 用来做什么 | 安装 |
|---|---|---|
| llvm-objdump、llvm-objcopy | 改写等价核对里反汇编与取段 | 可从 LLVM 官网或系统包管理器安装 |

## 随仓库的第三方代码

这些已经在仓库里，不用另外下载；各自的许可证在对应目录。

| 位置 | 内容 | 许可证 | 上游 |
|---|---|---|---|
| `dm/third_party/bcdec` | BC 贴图解压 | MIT 或 Unlicense（任选） | <https://github.com/iOrange/bcdec> |
| `dm/third_party/flip` | 画面差异度量 | BSD 3-Clause | <https://github.com/NVlabs/flip> |
| `dm/third_party/libdeflate` | 解压 | MIT | <https://github.com/ebiggers/libdeflate> |
| `dm/gfx/vulkan/engine/third_party/bcdec` | 安卓 Vulkan 图形层里解压 BC 贴图（与上面的 bcdec 同源，单独固定了版本） | MIT 或 Unlicense（任选） | <https://github.com/iOrange/bcdec> |
| `dm/gfx/vulkan/engine/third_party/pillow_reference` | Pillow 的 BC6 解码参考表，只用于 Vulkan 图形层的测试 | HPND（Pillow 的许可证） | <https://github.com/python-pillow/Pillow> |
| `dm/third_party/spirv-tools` | SPIRV-Tools 的优化器库和它引用的 SPIR-V 头文件，编进安卓包，用来在 Adreno 750 这一族上内联着色器的辅助函数 | Apache 2.0（SPIR-V 头文件：Khronos 的 MIT 式许可） | <https://github.com/KhronosGroup/SPIRV-Tools>、<https://github.com/KhronosGroup/SPIRV-Headers> |
| `dm/third_party/ryujinx` | Ryujinx 1.3.2 的着色器翻译库（三个项目，未修改），把 Switch 原版着色器翻译成 SPIR-V | MIT | <https://github.com/Ryubing> |
| `dm/gfx/nvn/include/nvn.h` | 图形接口声明 | MIT | 文件头注明作者 |
| `dm/gfx/nvn/nvn_tex.c` 中的排布尺寸算法 | 移植自 deko3d | zlib | <https://github.com/devkitPro/deko3d> |
| `dm/tools/patch_nso.py` 里让游戏离线运行的 7 处改写 | 取自社区的离线修复补丁（LFS Mod Offline Fix） | 未知 | 首发处与作者我们没有确切记录，知道的请开 Issue，见 [DERIVED.zh-CN.md](DERIVED.zh-CN.md) |
