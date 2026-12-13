# D2R Mobile

> **关于此分支。** 本仓库是 [jhaizhou-ops/d2r-mobile](https://github.com/jhaizhou-ops/d2r-mobile) 安卓分支的独立延续，**基于该项目的 2.3.8 版本**。游戏引擎、NVN 转 Vulkan 图形层、触屏操作和几乎所有的游戏内容都来自上游作者及其贡献者（见[致谢](#致谢)）；本分支在保持该工作 MIT 许可证的基础上，在打包方式上走自己的路。版本号在此重新开始为 **0.1.0**；当前版本是 **0.2.0**。
>
> **此分支的改动**
>
> - **游戏在手机上准备。** 你不再需要电脑、Python、.NET、adb 或 USB 安装器。应用程序询问你自己的 `prod.keys` 和包含基础及更新 `.nsp` 文件的文件夹，然后自己提取、转换并安装游戏，在 Retroid Pocket Flip 2 上约需 15–20 分钟。
> - **设计安全。** 你的密钥和包只被读取；工作副本的密钥在工作结束时被擦除，取消或中断的运行不会留下任何痕迹（整代安装并配有崩溃恢复）。之后你可以从手机中删除密钥和包。卸载应用程序会删除它创建的所有内容。
> - **仅限安卓。** iOS、tvOS、macOS 和 HarmonyOS 移植版、它们的工具和旧的桌面安装器都已删除，以保持代码库精简集中。
> - **新的应用 ID、包名、图标和设置屏幕。** `com.lovish.d2rmobile`，所以它安装在上游应用旁边，不共享数据。
>
> **使用方法**（完整指南见 [docs/ANDROID.md](docs/ANDROID.md)）
>
> 1. 将你自己的 `prod.keys` 和 Switch 游戏的基础和更新 `.nsp` 文件（包含术士君临，版本 1.0.34.0 或 1.0.35.0）复制到手机上，同时准留约 28 GB 的空闲空间供工作使用（之后约 6.3 GB 会被占用）。
> 2. 安装 APK，打开它，点击**选择 prod.keys** 和**选择游戏文件夹**，然后**准备游戏**。保持手机充电；通知会显示进度并有取消按钮。
> 3. 当显示*游戏已就绪*时，点击**开始游戏**。之后启动直接进入游戏。
>
> **状态。** 0.2.0 在一台设备上测试（Retroid Pocket Flip 2，Android 13）。尚未在 Android 15/16 上试用（系统限制数据同步服务的运行时间，可能中断很慢的准备过程）或 16 KiB 页面设备上试用。发布版 APK 用此分支自己的密钥签名，所以不能更新上游应用或调试版本（先卸载；存档在应用存储中）。下面的截图来自上游。第三方组件列在 [NOTICE](NOTICE)。

**开源的《暗黑破坏神 II：狱火重生》术士君临兼容层，仅支持安卓手机（ARM64）。** 同一份游戏程序在 ARM64 安卓手机上原生执行，图形在 Vulkan 上重新实现；骁龙 8+ 一代的手机上，营地、邪恶洞穴和奶牛关的战斗都是中位 60 帧。这是一个打磨到可以天天玩、从开荒一路玩到终局的移动版。

平台：安卓手机（ARM64，Android 12 起，Vulkan 1.1） · 游戏版本：Switch 版「术士君临」1.0.34.0（对应 PC 版 3.3.94012）或 1.0.35.0（PC 3.4.95035） · 中文 / English / Español · 许可证：MIT · **需要自备游戏文件**

游戏版本：全面支持 Switch 最新版 **1.0.35.0**（对应 PC 版 3.4.95035，第十六赛季内容）；**1.0.34.0**（PC 版 3.3.94012，第十五赛季）照样能用，工具按你的游戏文件自动认版本。

English: [README.md](README.md) · Español: [README.es.md](README.es.md)

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/hero_en.jpg" width="100%" alt="安卓手机全屏显示游戏：地狱难度的哈洛加斯，红门通往秘境">
</p>
<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_boss.jpg" width="49%" alt="触屏战斗，首领血条置顶">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/gameplay.jpg" width="49%" alt="安卓手机全屏游戏">
</p>

| 100% | 60 帧 | 约 1 秒 | 约 3.8 W |
|:---:|:---:|:---:|:---:|
| 原版玩法，跑的就是原版程序 | 稳定，热机不掉帧 | 从主菜单进到局里 | 60 帧时的整机功耗 |

## 这是什么，不是什么

**是：**

- 游戏自己的 aarch64 程序**直接在设备上执行**，没有模拟 CPU。安卓手机和 Switch 是同一类处理器，程序里逐字节保持原样，完全原生执行。所有职业、全部符文之语、恐怖地带、首领、掉落规则、任务流程，都和原版一模一样。
- 游戏需要的平台服务——系统调用、文件系统、图形接口、音频、输入——由一个为安卓平台写的小型宿主提供；图形接口完全重新实现，用 Vulkan——中间不经过任何模拟层，着色器由游戏原版离线翻译。
- 一次真正为手机做的移植，而且做到了底：整套触屏操作、全屏显示、手柄支持、省电模式、存档同步、中英西俄韩葡六种语言，以及一整套原版没有的终局玩法与便利功能。

**不是：**

- 不是模拟器，也不是云游戏或串流。
- **不含、也不分发任何游戏内容。** 仓库里没有游戏程序、美术、文字、数据表或着色器，这些都在你自己的机器上、用你自己的文件现做出来（见 [docs/GAME_FILES.zh-CN.md](docs/GAME_FILES.zh-CN.md)）。仓库里带着的是我们为适配而记录的接口信息——着色器的接口描述、图形接口的函数表、程序内的地址等——逐项列在 [docs/DERIVED.zh-CN.md](docs/DERIVED.zh-CN.md)。
- 不支持联机，游戏完全离线运行，不需要任何联网账号。

## 经过实战检验

内测的 **44 台** 安卓手机——**全部顺利完成了普通、噩梦、地狱三个难度的多角色通关**，体验极佳。从 Redmi K50 Ultra 到 OnePlus 13，没有一台掉队。

| | 机型 |
|---|---|
| 安卓手机 | Redmi K50 Ultra、OnePlus 13、vivo X200 Ultra 等 |
| 最低实测机型 | **Redmi K50 Ultra（Snapdragon 8+ Gen 1）：中位 60 帧** |

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act1.jpg" width="19%" alt="第一幕">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act2.jpg" width="19%" alt="第二幕">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act3.jpg" width="19%" alt="第三幕">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act4.jpg" width="19%" alt="第四幕">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act5.jpg" width="19%" alt="第五幕">
</p>

## 极速、流畅、省电

真机实测（Redmi K50 Ultra，Snapdragon 8+ Gen 1，Adreno 730，Android 15）：

| 项 | 读数 |
|---|---|
| 局内帧率 | **60 帧**，稳定 |
| 整机功耗，60 帧 | 约 14–15 ms 每帧 |

## 为手指重新设计

这不是把手柄按键贴到屏幕上。每一个面板、每一种操作都按手指重新做过，设计原则只有一条：**沿用原版的界面语言，靠手势而不是往屏幕上加按钮**；字号和点击范围按手指大小重新设计。上手就会，玩久了也顺。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/touch_game.jpg" width="49%" alt="触屏界面：摇杆与技能键">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/belt.jpg" width="49%" alt="腰带与药水">
</p>

- **走**：摇杆移动，斜推方向精准；点 NPC、点地面自动寻路；门、传送门、洞口整扇都能点中。
- **打**：技能按钮按下就放、按住连放、**拖动朝任意角度瞄准**，附近有怪自动锁定。两组技能；副手技能一键放——自动换武器、放技能、换回来，按钮上显示剩余次数。
- **首领血条**固定在屏幕顶部，显示剩余百分比。
- **物品**：单击、双击、长按、拖放全部跟手。双击装备直接穿上或卸下，拖到商人面板任意位置就能卖；成叠物品双击取 1 个、长按取 3 个；长按背包空格一键整理。
- **文字**：用系统键盘输入，角色名可以用中文，留空随机取名。
- **屏幕**：安卓手机全屏显示，3D 画面可加亮。

### 手柄

接上手柄、按任意键，界面自动换成原版手柄布局，每个面板底部带按键提示；碰一下屏幕，立刻回到触屏界面。物品栏、储藏箱、技能树、编年史、设置页全程手柄可操作，键位与 Switch 一致。接的是 Xbox 手柄时会自动换成 PC / Xbox 版的键位（下确认、右返回），按键提示也换成 Xbox 的图标，不用去设置里开。接的是 PlayStation 手柄（DualSense 或 DualShock 4）时，按键提示自动换成游戏原版的 PS 图标（✕ 确认、○ 返回），由 [@Ti800](https://github.com/Ti800) 贡献（[#119](https://github.com/jhaizhou-ops/d2r-mobile/pull/119)）。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/pad_game.jpg" width="49%" alt="接手柄时的界面">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/pad_inv.jpg" width="49%" alt="手柄操作物品栏，底部有按键提示">
</p>

## 原版之上的新玩法

原版通关只是开始。我们在不动原版规则的前提下，加了一整套让人刷得停不下来的终局内容。

### 秘境

通关地狱后从哈洛加斯的红门进入。共 100 层，怪物逐层变强；15 分钟内攒满进度、打倒守护者即过关。每过 2 层 +1 技能点、+5 属性点，技能等级上限从 20 提到 40；每 10 层有首通奖励；打通 10 层解锁佣兵的六个新装备位。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_panel_zh.jpg" width="40%" alt="秘境选层面板">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_game.jpg" width="58%" alt="秘境里的战斗">
</p>

### 终局首领连战、极乐世界、刷怪积分牌

- **终局首领连战**：地狱难度通关后开启，共 12 关；第 11 关是暗黑克隆，第 12 关是超级三首领。
- **极乐世界模式**（建角时勾选）：暗金 ×5、套装 ×3、符文 ×5，「不掉落」的概率缩小十倍，首领每次都按首杀掉落。
- **刷怪积分牌**：每个首领的击杀次数、首杀时间、出了多少暗金与套装、最快和平均用时。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/score.jpg" width="49%" alt="刷怪积分牌">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/ely.jpg" width="49%" alt="建角时选择极乐世界模式">
</p>

### 仓库：装备党的收纳天堂

- **编年史仓库**：每件已鉴定的暗金、套装各有固定一格，所有角色共用，可搜索、存取；「存放」按钮一键把背包和魔盒里的暗金、套装收进去。
- **储藏箱**加宽到 14 列，个人仓库 5 页，共享仓库 5 页。
- **珍宝匣**：宝石、符文、材料三页合成一页，中间就是魔盒的合成格，找东西、做合成不用来回翻页。往个人页或共享页里存的符文、宝石、材料会自动归进来。
- **百宝囊**：扩展背包。野外的符文、宝石自动收进来，不占背包格。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/trove.jpg" width="49%" alt="珍宝匣：宝石、符文、材料与合成格合在一页">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/vault.jpg" width="49%" alt="编年史仓库">
</p>

### 省心刷宝

| | |
|---|---|
| 增益技能自动补 | 学了的增益技能不用摆在技能栏上：身上的增益没了，站定的那一刻自动补放；副手武器带的增益（如战争召唤）自动换手、补上、再换回 |
| 药水与腰带 | 自动喝药分两档：生命低于 50% 喝红药，低于 30% 喝紫药；**佣兵同样自动喂药**。腰带有空位自动捡起地上的药水；双击腰带空格一键补满 |
| 掉落过滤 | 进噩梦起自动启用原版的战利品过滤器，把杂物藏起来：噩梦轻筛，地狱重筛 |
| 自动拾取 | 低号符文和宝石自动收进百宝囊，高号的留给你亲手捡 |
| 高价值掉落提醒 | 高级符文和暗金冒光柱、换一个落地音，手机按价值震动轻、中、重三档 |
| 符文之语助手 | 长按带孔底材，列出能做的符文之语和属性；符文齐了一键镶嵌 |
| 小地图指引 | 每张地图标出小站和出入口，并写上传送点和入口通向的区域名；所有任务终点上图；目标在画面外时贴着屏幕边写名字 |
| 省掉的琐事 | 鉴定免费、回城免费、进局直接落在传送小站旁、一键重开、商人货架可刷新、找阿卡拉洗点免费且不限次数 |
| 存档 | 切后台、划掉、退出都立刻存盘 |
| 娱乐模式（实验） | 越肩视角与第一人称：右半屏拖动看四周、画面外怪物指针、地图上的人物朝向指针（[说明](docs/over-the-shoulder-camera.zh-CN.md)；与 [@yyan160](https://github.com/yyan160) 合作，[#165](https://github.com/jhaizhou-ops/d2r-mobile/pull/165)） |

多数功能能在游戏里「选项 → 自定义」页逐项开关。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rw.jpg" width="32%" alt="符文之语助手">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/tomb.jpg" width="33%" alt="小地图标出任务终点">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/map.jpg" width="33%" alt="全屏地图">
</p>

### 中文、英文、西班牙语、俄语、韩语与葡萄牙语

整个游戏可在「选项 → 自定义」里切换中文、英文、西班牙语、俄语、韩语或葡萄牙语（六项、两行三列），重启后界面就是所选语言；第一次打开时跟随设备语言（西班牙的西语用原版 esES 文字，其他地区的西语用拉美 esMX 文字；葡语用原版 ptBR 文字）。英文、西语、俄语、韩语和葡语下，物品、技能、怪物名沿用原版译名，我们新增的内容——秘境、编年史、设置页、手势提示、地图名牌——也全部配了对应语言（物品注释只有中文与西语）。语音：中文界面配中文语音；俄语、韩语、葡语界面在你的游戏文件里带对应配音时（用完整游戏数据出的包都带）配原版俄语、韩语、葡语语音，否则配英文；其余配英文语音。韩语由 [@soulsakura](https://github.com/soulsakura) 贡献（[#118](https://github.com/jhaizhou-ops/d2r-mobile/pull/118)）。

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_game.jpg" width="58%" alt="英文界面下的游戏画面">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_panel.jpg" width="40%" alt="英文的秘境面板">
</p>

## 怎么做到的

```mermaid
flowchart LR
    G["你的游戏文件<br/>（程序 + 资源）"] --> P["改写器<br/>只改少数指令"]
    G --> S["着色器翻译<br/>原版 → Vulkan"]
    P --> H["宿主<br/>系统服务"]
    S --> X["图形层<br/>Vulkan 上的图形接口"]
    H --> A["安卓 App<br/>触屏与界面"]
    X --> A
```

| 部分 | 位置 | 做什么 |
|---|---|---|
| 程序改写器 | `dm/tools/patch_nso.py` | 只改写在安卓下不能原样执行的少数指令，程序其余部分逐字节保持原样 |
| 宿主 | `dm/host` | 装载改写后的程序，提供它调用的平台服务 |
| Vulkan 图形层 | `dm/gfx/vulkan` | 在 Vulkan 上实现游戏用的图形接口；着色器由游戏原版离线翻译 |
| 安卓 App | `dm/android` | 安卓外壳、触屏覆盖层、Vulkan 呈现 |
| 验证 | `dm/verify` | 核对改写后的代码与原版行为完全一致，以及每次改动都要过的回归闸门 |

**为什么可信：** 稳定不是靠运气。测试与验证工具是项目的一部分——宿主与图形层的单元测试、对每一处改写指令的等价核对、触摸界面的脚本化走查回归、真机冒烟。从 `make -C dm/host/tests run`、`make -C dm/gfx/tests run` 与 `dm/verify/regress.sh` 开始（都在下面第 2 步准备的 Python 环境里跑；`regress.sh` 另需 `brew install llvm`）。怎么参与见 [CONTRIBUTING.zh-CN.md](CONTRIBUTING.zh-CN.md)。

## 安卓版

安卓手机和 Switch 一样是 ARM64 处理器，所以游戏自己的程序直接在手机上执行，没有模拟 CPU。这一版把整套宿主——系统调用、文件系统、音频、输入、存档——原样带到了安卓上，图形层换成 Vulkan：NVN→Vulkan 的回放引擎来自 [@biglawine](https://github.com/biglawine) 的鸿蒙移植，安卓 App、触屏、Vulkan 呈现和一整轮在真机上逐项测量的性能优化由 [@yyan160](https://github.com/yyan160) 完成（[#113](https://github.com/jhaizhou-ops/d2r-mobile/pull/113)）。

合作者的真机实测（产品缺省设置：3D 渲染比例上限 0.85，按掉帧动态调低）：

| 手机 | 读数 |
|---|---|
| Redmi K50 Ultra（骁龙 8+ 一代，Adreno 730，Android 15） | 营地、邪恶洞穴战斗、奶牛关战斗：**中位 60 帧**，GPU 每帧约 14–15 ms |
| OnePlus 13（Adreno 830） | 能玩；营地里有一种光效出现时，偶尔会闪过一瞬的小黑块，正在查 |

最低要求：ARM64，Android 12（API 31）及以上，显卡支持 Vulkan 1.1。

**现在怎么用**：装 APK（不含任何游戏内容；从源码编译，见 [dm/android/README.zh-CN.md](dm/android/README.zh-CN.md)），打开后选你自己的 `prod.keys` 副本和放着你的 `.nsp` 底包与更新包的文件夹，敲 **Prepare the game**。App 在手机上提取和转换游戏（大约 15–20 分钟，有进度条和取消按钮），然后启动游戏；之后可以把秘钥和包删掉。不用电脑，不用 adb。完整步骤见 [docs/ANDROID.zh-CN.md](docs/ANDROID.zh-CN.md)。

开发进度、每一轮的实测记录与待办在 [docs/android-notes/](docs/android-notes/)。

## 支持哪些设备

最低要求：**ARM64，Android 12（API 31）及以上，显卡支持 Vulkan 1.1**。

| 设备 | 能不能玩 | 怎么做 | 把握程度 |
|---|---|---|---|
| **安卓手机**（ARM64，Android 12 起，Vulkan 1.1） | 可以玩 | 装 APK，在手机上用自己的 `prod.keys` 和 `.nsp` 文件配置游戏，见 [docs/ANDROID.zh-CN.md](docs/ANDROID.zh-CN.md) | 合作者实测：Redmi K50 Ultra 中位 60 帧；OnePlus 13 能玩，偶有一瞬的小黑块；vivo X200 Ultra 上试玩过 |

## 开始使用

你自己购买的游戏的文件是必须的：Switch 版《暗黑破坏神 II：狱火重生》本体加「术士君临」资料片，更新到 1.0.34.0 或 1.0.35.0。怎么准备见 [docs/GAME_FILES.zh-CN.md](docs/GAME_FILES.zh-CN.md)。

> 本项目只提供工具与不含任何游戏内容的安装壳。我们不提供、不认可、也不对任何第三方分发游戏资源、游戏主程序或含游戏内容的安装包的行为负责。请只使用你自己合法拥有的游戏文件。

本项目基于 Switch 版 1.0.34.0（对应 PC 版的 3.3.94012）实现，也支持 1.0.35.0（PC 版 3.4.95035）。

### 安卓：装 App 配置游戏

不需要编译工具、不需要 Mac、不需要电脑、不需要 adb 也能玩。完整步骤与出错时怎么办在 [docs/ANDROID.zh-CN.md](docs/ANDROID.zh-CN.md)。

1. 把你自己的 `prod.keys` 和游戏的 `.nsp` 底包与更新包放在手机里（任何文件夹；见 [docs/GAME_FILES.zh-CN.md](docs/GAME_FILES.zh-CN.md)）。配置游戏时需要空闲大约 2× 包大小加 9 GB；配置后大约保留 6.3 GB。
2. 装上 APK 打开。敲 **Select prod.keys** 和 **Select game folder**，再敲 **Prepare the game**。
3. 保持手机充电，等待（大约 15–20 分钟）。有个通知条显示进度，还有个取消按钮；取消或中断了也不会留下垃圾。
4. 玩。之后每次启动都直接进游戏，可以把秘钥和包删掉。

换版本时装新 APK 覆盖旧的就行，存档不动。要自己从源码编 APK 见 [dm/android/README.zh-CN.md](dm/android/README.zh-CN.md)。开发者也可以在电脑上做导入包（见 [docs/ANDROID.zh-CN.md](docs/ANDROID.zh-CN.md)）。
## 已知限制

| 项 | 现状 |
|---|---|
| 联机 | 不在范围内，完全离线 |

## 参与与反馈

- 遇到问题请开 Issue（有模板）；能附上暂停菜单里「分享诊断日志」导出的文件最好。
- 没验过的那几项，走通或走不通都值得告诉我们。
- 想改代码：先跑通上面的测试入口，每次改动都要过回归闸门。

**往别的游戏走：** 已经有人拿同一份宿主去试别的 Switch 游戏。宿主里有一些「安卓上缺省就开」的行为是为这一个游戏写的，换游戏会先撞到它们，动手前先关掉或挪走：

- `dm/host/hle_oe.c`：三维渲染比例在手机上缺省 0.75（安卓 App 设成 0.85），`scale3d_tick` 按这个游戏渲染器里的偏移去改写——换一个游戏，那就是个野指针。
- `dm/host/hle_fs.c`：首次启动预置共享仓库（`DM_STASH_SEED`）与触屏版缺省设置（`DM_TOUCH_DEFAULTS`），安卓上缺省开。
- `dm/host/main.c`：存档落盘节流改的是游戏程序里一个固定地址上的常数；`argv[0]` 写死成 `"D2R"`。
- `dm/host/hle_time.c`：固定时刻的测试开关认的是游戏程序里的一个固定地址。
- `dm/host/dm_cloudsync.c`：按 `.d2s` 认角色目录。
- `dm/host/dm_cursor.c`、`dm/host/dm_world.c`：整个文件都是这个游戏专属的。

更干净的做法是把这些缺省值挪进各游戏自己的配置，宿主里不带游戏专属的缺省；欢迎朝这个方向提合并请求。

## 各部分的说明

| 说明 | 讲什么 |
|---|---|
| [dm/README.zh-CN.md](dm/README.zh-CN.md) | 整套东西怎么工作、目录、常用命令、宿主各文件 |
| `dm/gfx/vulkan/INTEGRATION.md` | Vulkan 图形层与着色器翻译链（Android） |
| [dm/android/README.zh-CN.md](dm/android/README.zh-CN.md) | 安卓版：源码结构、构建、要放进手机的文件、验收清单 |
| [dm/verify/README.zh-CN.md](dm/verify/README.zh-CN.md) | 验证工具各自验什么、需要什么前提 |
| [docs/GAME_FILES.zh-CN.md](docs/GAME_FILES.zh-CN.md) | 游戏文件：要哪些、怎么从自己的主机取、放到哪 |
| [docs/DEPENDENCIES.zh-CN.md](docs/DEPENDENCIES.zh-CN.md) | 依赖清单与第三方许可证 |
| [docs/DERIVED.zh-CN.md](docs/DERIVED.zh-CN.md) | 仓库里与游戏有关的东西：有什么、没有什么、为什么 |
| [docs/ANDROID.zh-CN.md](docs/ANDROID.zh-CN.md) | 在安卓手机上玩：装 APK、在手机上准备游戏、换新版本、出错时怎么办 |
| [docs/qa-rift-pet-life.zh-CN.md](docs/qa-rift-pet-life.zh-CN.md) | 大秘境随从生命的回归清单（哪些跑过、哪些还没人跑，欢迎补） |
| [docs/ANDROID_COLLABORATION.md](docs/ANDROID_COLLABORATION.md) | 安卓开发协作：谁在做什么、怎么参加、实测现状和待办；每一轮的记录在 [docs/android-notes/](docs/android-notes/) |

## 声明

**你必须拥有正版游戏，包括「术士君临」资料片。** 这是一个独立的非商业项目，与暴雪娱乐、任天堂没有关联，也未获其认可或赞助。Diablo 与 Blizzard Entertainment 是暴雪娱乐的商标，Nintendo Switch 是任天堂的商标。请只配合你自己拥有的游戏使用。

## 致谢

**v2.0 的安卓版来自三位社区作者，特别感谢：**

- **[@yyan160](https://github.com/yyan160)**（Yuechuan Yang）：安卓移植本身（[#113](https://github.com/jhaizhou-ops/d2r-mobile/pull/113)）——安卓 App、JNI 宿主、触屏覆盖层、Vulkan 呈现、在真机上逐项测量的一整轮性能优化（Redmi K50 Ultra 的营地从 7.7 帧做到中位 60 帧），以及让共用宿主在苹果和安卓上都能编译运行的那批改动。审查里提的每个问题都在分支上逐条改好了。
- **[@biglawine](https://github.com/biglawine)**：鸿蒙移植（[#114](https://github.com/jhaizhou-ops/d2r-mobile/pull/114)）和它的 NVN→Vulkan 回放引擎——安卓版的图形层就是从这里来的；还搭起了安卓 / 鸿蒙两端合作开发用的仓库，并为真机验证生成了着色器包。
- **[@vickwv](https://github.com/vickwv)**：另一条独立的安卓移植（[#112](https://github.com/jhaizhou-ops/d2r-mobile/pull/112)）。它的思路在安卓版上逐项实测过，其中 3D 画面加亮的做法被采纳。

这个项目建立在下面这些开源工作之上，谢谢各位作者和维护者。

- **Ryujinx**（Ryubing 1.3.2，MIT）：`dm/third_party/ryujinx` 原样内置了它的着色器翻译库（Ryujinx.Graphics.Shader、Spv.Generator、Ryujinx.Common 三个项目，未修改），用来把 Switch 原版着色器翻译成 SPIR-V。开发过程中，我们还用打了补丁的 Ryujinx 跑原版游戏，作为画面和游戏状态的对照参考（做法见 [dm/verify/README.zh-CN.md](dm/verify/README.zh-CN.md)；构建和驱动它的脚本不在本仓库里）。
- **deko3d**（devkitPro，zlib）：`dm/gfx/nvn/nvn_tex.c` 里的贴图排布尺寸算法移植自它。
- **nvn.h**（h1k421，MIT）：图形接口声明 `dm/gfx/nvn/include/nvn.h`。
- **libdeflate**（Eric Biggers，MIT）：解压游戏数据。
- **bcdec**（iOrange，MIT 或 Unlicense）：在不支持 BC 贴图格式的设备上解压 BC 贴图。
- **FLIP**（NVIDIA，BSD 3-Clause）：画质验证里的画面差异度量。
- **离线修复补丁**（LFS Mod Offline Fix）：`dm/tools/patch_nso.py` 里让游戏离线运行的 7 处改写取自这个社区补丁。它的首发处和作者我们没有确切记录，知道的请开 Issue 告诉我们。
- 构建与验证用到的工具：SPIRV-Cross（把 SPIR-V 转成 Vulkan GLSL）、.NET、Capstone 和 Unicorn（改写前后的反汇编与等价核对）、Pillow、numpy、lz4、hactool（从游戏包取文件）、LLVM。版本和地址见 [docs/DEPENDENCIES.zh-CN.md](docs/DEPENDENCIES.zh-CN.md)。
- 社区贡献：Joe Hu 报告并定位了多处秘境问题，还提出了验证矩阵；seedds 在另一款游戏的移植中发现并定位了渲染目标视图格式的问题（#36）。他们在相应提交里署名为共同作者。

## 许可证

MIT，见 [LICENSE](LICENSE)。第三方代码各自的许可证在其目录内，见 [docs/DEPENDENCIES.zh-CN.md](docs/DEPENDENCIES.zh-CN.md)。
