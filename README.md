# GBARunner3 Slot2 Online · v1.6 预发布 / Pre-release

**[主程序 / Download NDS](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6.nds)** · [游戏配置 / Profiles](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) · [版本说明与校验 / Release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.6) · [稳定版 v1.5.8](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8) · [English](#english) · [版本沿革](#版本沿革) · [开发文档](docs/README.md)

本社区分支由 [chr5122](https://github.com/chr5122) 开发和维护，基于 Gericom 的 GBARunner3 和卧看微尘（Wokann）的 Slot-2 项目。支持实体卡带运行时加载补丁、从 SD 卡选游戏，以及通过掌机内置 Wi-Fi 面对面或公网联机。

**v1.6 新增中英文启动菜单。** 直接打开 `.nds` 即可选游戏、备份支持的卡带存档，或在下屏设置显示屏和联机方式。按 SELECT 切换语言，按 X 进入设置。[查看本版改动与测试范围](RELEASE_NOTES.md)

<p align="center">
  <a href="docs/screenshots/v1.6/cart-zh.png"><img src="docs/screenshots/v1.6/cart-zh.png" width="256" height="384" alt="卡带启动菜单和面对面设置"></a>
  <a href="docs/screenshots/v1.6/browser-zh.png"><img src="docs/screenshots/v1.6/browser-zh.png" width="256" height="384" alt="SD 游戏列表、Wi-Fi 设置和联机大厅二维码"></a>
  <a href="docs/screenshots/v1.6/room-zh.png"><img src="docs/screenshots/v1.6/room-zh.png" width="256" height="384" alt="修改默认联机房间号"></a>
</p>

<p align="center"><em>卡带启动 · SD 选游戏与 Wi-Fi 设置 · 修改房间号 · melonDS</em></p>

## 选择启动方式

| 你想做什么 | 如何启动 | 游戏和存档从哪里读取 |
| --- | --- | --- |
| 玩 DS / DS Lite 上的实体卡带 | 插入 Slot-2 卡带，直接运行 `.nds`，按 A | Patch 内核读取卡带和卡带存档。匹配的补丁会在运行时加载 |
| 从 SD 卡选游戏 | 插卡时按 B，无卡时自动打开列表。用方向键选择，按 A 打开 | Save 内核读取 SD 上的 `.gba` 或 `.agb`，无需改名。默认优先使用匹配的卡带存档，否则使用 SD 上的 `.sav` |
| 用 TWiLight Menu++ 直接打开游戏 | 选择 `.gba`，菜单传入路径时会跳过启动器 | 使用 Save 内核，存档规则同上 |

> **先备份存档。** 只想用 SD 存档，请关机取出 GBA 卡带后再启动。卡带菜单按 Y 查看备份选项，备份保存在 `/_gba/backups/`。保存或备份期间请勿断电、拔卡。

### 安装与汉化

1. 将主程序放在存储卡上。自备 16 KiB 的 GBA BIOS，放在 `/_gba/bios.bin`。三代宝可梦常用配置已内置。需要其他配置时，解压[配置包](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip)，将缺少的 JSON 合并到 `/_gba/configs/`。从 v1.5.8 升级可只换主程序。
2. 自备的卡带补丁放到 `/_gba/titles/`，文件名按游戏代码和修订号对应，例如日版红宝石初版用 `AXVJ00.patch`。公开下载不含汉化补丁、游戏、存档或 BIOS。
3. **TWiLight Menu++** 用户先备份原运行器，再将下载的文件改名为 `GBARunner3.nds`，放到 `/_nds/TWiLightMenu/emulators/`。从菜单选择已经准备好的 `.gba`。

制作卡带补丁请看 [桌面工具说明](docs/TOOLS.md) · [macOS Apple 芯片](slot2patch_tool_v2/release/slot2patch工具_mac_arm64.zip?raw=true) · [Windows x64](slot2patch_tool_v2/release/slot2patch工具_windows_x64.zip?raw=true)

## 联机

| 快捷键 | 功能 | 游戏内入口 |
| --- | --- | --- |
| `L + R + X` | 无线适配器 RFU，绿框 | 支持无线适配器的大厅或柜台 |
| `L + R + Y` | 虚拟连接线，青框 | 连接线交换或对战柜台 |
| `L + R + Select` | 本地与公网切换 | 两台掌机选择相同的网络模式 |

- **NDSL 与 Switch**　使用 [Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0) 和本地模式。火红／叶绿用绿框，任一端都能当组长。红宝石／蓝宝石用青框，先让 Switch 火红／叶绿当组长。板子自动识别模式。[首次安装](https://github.com/chr5122/GBR3-Link-Mini/blob/v0.6.0/INSTALL.md) · [配对步骤与实测版本](docs/ONLINE.md#switch)
- **面对面**　两台选择相同的联机方式，再进入游戏内对应的柜台。红宝石和蓝宝石使用虚拟连接线。
- **公网**　选 Wi-Fi，搜索开放热点或填写 SSID，设置相同的中继和房号。可先运行「网络自检」。进入游戏后再用组合键开启联机。首次保存热点会自动创建 `/_gba/wifi.ini`。[设置与自建中继](docs/ONLINE.md)
- **Celio**　通过 [Celio Bridge](celio-bridge/) 接入 Celio 房间。桥接使用虚拟连接线，已有 v1.4 实机交换记录，对战仍在测试。两台 GBR3 直接联机无需额外运行这个桥接程序。

## 版本沿革

本项目以 Gericom 的 GBARunner3 为基础，将卧看微尘（Wokann）的 [Slot-2 Patch / Save 分支](https://github.com/Wokann/GBARunner3) 记为 **v1.0**。此后的社区版由 [chr5122](https://github.com/chr5122) 维护。

| 版本 | 玩家能用到的改进 | 下载与记录 |
| --- | --- | --- |
| **v1.1 · 单机修复** | 减少游玩卡顿和切场景爆音，改善音乐播放，修复窗口显示及软重启异常 | [单机版](releases/v1.1/) · [修复清单](CHANGELOG.md#v11-单机修复) |
| **v1.2 · 本地无线** | 用掌机内置 Wi-Fi 模拟 GBA 无线适配器（RFU），支持面对面联机 | [开发记录与校验值](docs/archive/V1_2_HISTORY.md)，下载并入 v1.3 |
| **v1.3 · 本地双模** | 新增虚拟连接线，《红宝石／蓝宝石》也能联机。保留 RFU 无线模式 | [整合包与配置](releases/v1.3/) |
| **v1.4 · 公网联机** | 通过 UDP 中继远程交换和对战，可切回本地模式。另有 [Celio 桥接](celio-bridge/) 实机交换记录 | [正式版](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.4) · [早期原型](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.4-online-prototype) |
| **v1.5 · 双核合一** | 同一个 `.nds` 自动选择 Patch 或 Save 内核，减少卡带和 SD 存档时的停顿与杂音 | [正式版](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5) |
| **v1.5.4 · 无线联机** | 减少本地与公网 RFU 等待，新增 REL1 本地重传，配套 ESP32-S3 桥接 | [正式版](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.4) · [Link Mini](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.4.0) |
| **v1.5.5 · 联机修复** | 修复连接线配对和误超时，改进无线重发及卡带存档时的画面表现 | [正式版](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.5) |
| **v1.5.8 · 按需启用 Wi-Fi** | 本地无线和连接线自动扫频，适配 Switch 当组长 | [下载](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8) · [Link Mini](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0) |
| **v1.6 · 预发布** | 双语启动菜单、SD 游戏列表、卡带备份、热点搜索和多版本联机识别 | [预发布说明](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.6) |

[逐项改动](docs/CHANGE_INDEX.md) · [完整更新日志](CHANGELOG.md) · [架构](docs/ARCHITECTURE.md) · [编译](docs/BUILD.md) · [反馈问题](https://github.com/chr5122/GBARunner3-Slot2-Online/issues)

## English

**[Download v1.6 pre-release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6.nds)** · [307 game profiles](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) · [Release notes and checksums](RELEASE_NOTES.md#english) · [Stable v1.5.8](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8)

[chr5122](https://github.com/chr5122) develops and maintains this community fork of Gericom’s GBARunner3, building on Wokann’s Slot-2 work. Play from a physical GBA cartridge or an SD card, apply a patch to a cartridge game at runtime, and use the handheld’s built-in Wi-Fi for local or online multiplayer.

**To switch to English, open `GBARunner3_v1.6.nds` directly and press SELECT.** Press X or tap the lower screen to choose the game display and set up multiplayer. The launcher remembers your language. [See what changed and what we tested](RELEASE_NOTES.md#english).

<p align="center">
  <a href="docs/screenshots/v1.6/cart-en.png"><img src="docs/screenshots/v1.6/cart-en.png" width="256" height="384" alt="Slot-2 launcher and local play settings"></a>
  <a href="docs/screenshots/v1.6/browser-en.png"><img src="docs/screenshots/v1.6/browser-en.png" width="256" height="384" alt="SD game browser, Wi-Fi settings and lobby QR code"></a>
  <a href="docs/screenshots/v1.6/room-en.png"><img src="docs/screenshots/v1.6/room-en.png" width="256" height="384" alt="Default room number keypad"></a>
</p>

<p align="center"><em>Slot-2 launcher · SD browser and Wi-Fi · Room keypad · melonDS</em></p>

[Installation](#installation-and-cartridge-patches) · [Launch options](#how-games-and-saves-are-loaded) · [Multiplayer](#multiplayer) · [Version history](#version-history) · [Documentation](docs/README.md#english)

### Installation and cartridge patches

1. **Back up your saves.** If you already use v1.5.8, replace just the `.nds` file. Keep your settings, patches and saves. Keep the old executable too if you want to switch back.
2. **For a new installation**, copy the NDS file to your storage card. Create `/_gba/` at the root and put your own 16 KiB GBA BIOS at `/_gba/bios.bin`. You need it even when playing a cartridge. The public downloads exclude games, BIOS files, saves and translation patches.
3. **Game profiles.** Common profiles for Pokémon Ruby, Sapphire, Emerald, FireRed and LeafGreen are built in. For other games, extract the [profiles ZIP](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) and copy missing JSON files into `/_gba/configs/`. Keep any profiles you have customized.
4. **Optional cartridge patches.** Put your own `.patch` files in `/_gba/titles/`. Match the game code and revision exactly. For example, the original Japanese release of Pokémon Ruby uses `AXVJ00.patch`. These patches apply when you boot the cartridge. To create one, see the [desktop tool guide](docs/TOOLS.md#english) or download the tool for [Apple silicon Macs](slot2patch_tool_v2/release/slot2patch工具_mac_arm64.zip?raw=true) or [Windows x64](slot2patch_tool_v2/release/slot2patch工具_windows_x64.zip?raw=true).
5. **Optional TWiLight Menu++ integration.** Back up the current runner, rename a copy of the new executable to `GBARunner3.nds` and place it in `/_nds/TWiLightMenu/emulators/`. Select a `.gba` file in TWiLight Menu++ to launch it directly. Open the NDS file itself whenever you need the built-in settings.

### How games and saves are loaded

| What you want to play | How to launch it | Where the save goes |
| --- | --- | --- |
| A physical cartridge on DS or DS Lite | Insert the cartridge in Slot-2, open the NDS file and press **A** for **Boot cart**. | The Patch core uses the cartridge save and loads a matching patch at runtime if present. |
| An SD game on DS, DS Lite, DSi or 3DS | Press **B** for **Browse SD** with a cartridge inserted. Otherwise the browser opens automatically. Use the D-pad and **A** to open a `.gba` or `.agb` file. No renaming is required. | The Save core prefers a matching cartridge save if available. Otherwise it uses the SD `.sav` with the same base name as the game. |
| A game selected in TWiLight Menu++ | Select a `.gba` file. Passing the game path skips the built-in launcher. | The same Save core rules apply. |

> **Want to save only to SD?** Power off and remove the GBA cartridge before launching the game. To back up a supported cartridge, press **Y** on the cartridge menu and **A** to confirm. Wait for **Backup verified**. Backups go in `/_gba/backups/`. Keep the system on and the cartridge inserted while saving or backing up.

### Multiplayer

Select **Local** or **Wi-Fi** in the launcher. The link starts off. In game, press the shortcut for the adapter both players want to use. After both players have saved and left the room, repeat the shortcut to turn the link off. A red border confirms it is off.

| Shortcut | Mode | Where to go in the game |
| --- | --- | --- |
| `L + R + X` | Wireless Adapter (RFU), green border | Wireless Club or Union Room in a supported game |
| `L + R + Y` | Virtual Link Cable, cyan border | Cable Club trade or battle counter |
| `L + R + SELECT` | Switch between local and online play | Choose the same network mode on both handhelds. When the link is off, this changes the next mode. |

- **Two nearby handhelds.** Choose Local and use the same adapter on both systems. No hotspot, relay or additional board is needed. Ruby and Sapphire use the Virtual Link Cable.
- **Two handhelds online.** Select Wi-Fi, scan for an open hotspot or enter the SSID, then save. The launcher creates `/_gba/wifi.ini`. Choose the same relay and room on both systems. Run **Test Wi-Fi** before entering the game. [Online setup, troubleshooting and self-hosting](docs/ONLINE.md#online-setup).
- **DS Lite and Switch.** Use Local with [GBR3 Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0). For FireRed and LeafGreen, use the green border and let either side host. For Ruby and Sapphire, use the cyan border and let FireRed or LeafGreen on Switch host. The board detects the mode automatically. [First-time setup](https://github.com/chr5122/GBR3-Link-Mini/blob/v0.6.0/INSTALL.md#english) · [Pairing steps and tested versions](docs/ONLINE.md#ds-lite-and-switch).
- **Celio.** Use the Virtual Link Cable with [Celio Bridge](celio-bridge/) to join a Celio room. Hardware trades were verified with v1.4. Battles remain experimental. Two GBARunner3 handhelds can connect directly without this bridge.

### Version history

This project uses **v1.0** for [Wokann’s Slot-2 Patch and Save branch](https://github.com/Wokann/GBARunner3) of Gericom’s GBARunner3. [chr5122](https://github.com/chr5122) maintains the community releases below.

| Version | What changed for players | Downloads and records |
| --- | --- | --- |
| **v1.1** | Reduced stuttering and audio pops during scene changes, improved music playback, and fixed window rendering and soft resets. | [Single-player builds](releases/v1.1/) · [Fix list](CHANGELOG.md#v11-单机修复) |
| **v1.2** | Added local Wireless Adapter emulation over the handheld’s Wi-Fi. | [Development records and checksums](docs/archive/V1_2_HISTORY.md) · Included in v1.3 |
| **v1.3** | Added the Virtual Link Cable for games such as Ruby and Sapphire while retaining wireless play. | [Builds and profiles](releases/v1.3/) |
| **v1.4** | Added remote trades and battles over a UDP relay, switching back to local play, and [Celio trade tests](celio-bridge/). | [Release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.4) · [Prototype](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.4-online-prototype) |
| **v1.5** | Combined the Patch and Save cores in one NDS file. Reduced pauses and audio glitches during cartridge and SD saves. | [Release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5) |
| **v1.5.4** | Reduced wireless wait times locally and online, added REL1 local retries and supported ESP32-S3 bridging. | [Release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.4) · [Link Mini v0.4.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.4.0) |
| **v1.5.5** | Fixed cable pairing and premature timeouts, improved wireless retries and reduced display glitches during cartridge saves. | [Release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.5) |
| **v1.5.8** | Enabled Wi-Fi on demand and added channel scanning in both local modes so Switch can host. | [Stable release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8) · [Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0) |
| **v1.6** | Added a bilingual launcher, SD browser, cartridge save backups, hotspot scanning and link detection across more game revisions. | [Pre-release](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.6) |

[v1.5 boot and save notes](docs/archive/RELEASE_NOTES_v1.5.md) · [v1.5.8 Wi-Fi and hardware tests](docs/archive/RELEASE_NOTES_v1.5.8.md)

[Change index](docs/CHANGE_INDEX.md) · [Full changelog](CHANGELOG.md) · [Architecture](docs/ARCHITECTURE.md) · [Build instructions](docs/BUILD.md) · [Report an issue](https://github.com/chr5122/GBARunner3-Slot2-Online/issues)

## 致谢 / Credits

[Gericom / GBARunner3](https://github.com/Gericom/GBARunner3) · [卧看微尘 Wokann / Slot-2](https://github.com/Wokann/GBARunner3) · [PatchToolForGbaR3](https://github.com/Wokann/PatchToolForGbaR3) · [BlocksDS DSWifi / MIT](patch/code/core/arm7/source/Wireless/LICENSE_DSWIFI.txt) · [来源和授权说明 / Notices](NOTICE.md)

[Shinygati / 多版本指纹识别与扫描 · Fingerprint scanner](https://github.com/ColtinDS/GBARunner-3-Celio/commit/b0125966) · [GB-Link / Switch 桥接上游 · Switch bridge](https://github.com/GB-Link/GB-Link-Switch-LDN)

感谢 Coltin 使用 GBA 和 GB-Link 协助跨平台交换实测。感谢所有参与测试和反馈问题的玩家。

Thanks to Coltin for testing cross-platform trades with GBA and GB-Link hardware, and to everyone who tested the project and reported issues.
