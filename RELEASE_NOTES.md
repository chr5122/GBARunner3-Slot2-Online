# GBARunner3 v1.6 · 双语启动菜单与 Wi-Fi 设置 / Launcher and Wi-Fi setup

**[下载主程序 / Download NDS](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6.nds)** · [307 份游戏配置 / Game profiles](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) · [SHA-256](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/SHA256SUMS.txt) · [稳定版 / Stable v1.5.8](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8) · [English](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/main/RELEASE_NOTES.md#english)

## 中文

**预发布版，先备份存档。** 从 v1.5.8 升级可只换 `.nds`。保留原有配置、补丁和存档。需要回退时重新打开旧程序。

<p align="center">
  <a href="docs/screenshots/v1.6/cart-zh.png"><img src="docs/screenshots/v1.6/cart-zh.png" width="256" height="384" alt="卡带启动菜单和面对面设置"></a>
  <a href="docs/screenshots/v1.6/browser-zh.png"><img src="docs/screenshots/v1.6/browser-zh.png" width="256" height="384" alt="SD 游戏列表、Wi-Fi 设置和联机大厅二维码"></a>
  <a href="docs/screenshots/v1.6/room-zh.png"><img src="docs/screenshots/v1.6/room-zh.png" width="256" height="384" alt="修改默认联机房间号"></a>
</p>

<p align="center"><em>卡带启动 · SD 选游戏与 Wi-Fi 设置 · 修改房间号 · melonDS</em></p>

1. 首次使用请自备 16 KiB 的 GBA BIOS，放在 `/_gba/bios.bin`。如需其他游戏配置，将配置包中的 `_gba` 合并到存储卡根目录。仅补齐缺少的文件。公开附件不含游戏、BIOS、存档或汉化补丁。
2. 直接打开 `GBARunner3_v1.6.nds`。有卡带时按 A 启动卡带，按 B 选 SD 游戏，按 Y 查看支持的存档备份选项。无卡时直接选游戏。按 SELECT 切换中英文。TWiLight Menu++ 仍支持直接传入游戏路径。
3. 点下屏或按 X 设置显示屏和联机方式。选择 Wi-Fi 后可搜索热点、修改 SSID、设置房号、网络自检及扫码进入公益大厅。面对面联机无需热点。进游戏按 L + R + X 启用无线适配器，或 L + R + Y 启用虚拟连接线。

**存档提醒**　从 SD 启动时仍可能使用匹配的实体卡带存档。只想写入 SD 时请关机取出卡带。保存或备份时请勿断电。

**兼容性与验证**　虚拟连接线的指纹识别覆盖三代宝可梦 47 个零售版本，无线扫描覆盖其中 21 个。尚未逐版实测。双机模拟已验证进房、连接线单包丢失后的同步及部分 v1.5.8 混连场景。无线测试进入了联盟房间，未确认训练家卡互动。完整交换、实卡写入、真实公网和 Link Mini 仍待本版复测。独立中继已支持不占房的网络自检。v1.6 掌机端仍按双人联机使用。

[使用指南](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/main/README.md) · [联机与中继](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/main/docs/ONLINE.md)

## English

**v1.6 is a pre-release. Back up your saves first.** Upgrading from v1.5.8? Replace only the [NDS file](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6.nds). Keep your profiles, patches, saves and previous executable. To roll back, launch the previous build.

<p align="center">
  <a href="docs/screenshots/v1.6/cart-en.png"><img src="docs/screenshots/v1.6/cart-en.png" width="256" height="384" alt="Slot-2 launcher and local play settings"></a>
  <a href="docs/screenshots/v1.6/browser-en.png"><img src="docs/screenshots/v1.6/browser-en.png" width="256" height="384" alt="SD game browser, Wi-Fi settings and lobby QR code"></a>
  <a href="docs/screenshots/v1.6/room-en.png"><img src="docs/screenshots/v1.6/room-en.png" width="256" height="384" alt="Default room number keypad"></a>
</p>

<p align="center"><em>Slot-2 launcher · SD browser and Wi-Fi · Room keypad · melonDS</em></p>

1. **Install.** Copy the NDS file to your storage card. Supply your own 16 KiB GBA BIOS at `/_gba/bios.bin`. For other game profiles, extract the [optional ZIP](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) and merge its `_gba` folder into the root of the card. Copy only missing files. The public downloads exclude games, BIOS files, saves and translation patches.
2. **Choose a game.** Open `GBARunner3_v1.6.nds` directly and press SELECT to switch between Chinese and English. With a cartridge inserted, press A to play it, B to browse SD games or Y for backup options on supported cartridges. Without a cartridge, the SD browser opens automatically. TWiLight Menu++ can still pass a game path directly.
3. **Set up multiplayer.** Tap the lower screen or press X to choose a display and network mode. Local play needs no hotspot. In Wi-Fi mode you can scan for networks, edit the SSID, choose a room, run a network test and scan the QR code to open the community lobby. In game, press `L + R + X` for the Wireless Adapter or `L + R + Y` for the Virtual Link Cable.

**Where saves go.** An SD game can still read and write the save on a matching physical cartridge. To use only the SD save, turn the console off and remove the cartridge before starting. Keep the system powered on and the cartridge inserted during saves and backups.

**Compatibility and testing**

- The Virtual Link Cable scanner targets 47 retail versions of the five Generation III Pokémon games. The Wireless Adapter scanner covers 21 of those versions. Hardware testing across all revisions is still pending.
- Dual melonDS tests covered room entry, recovery from a dropped cable packet and selected pairings with v1.5.8. Wireless tests reached the Union Room. We have yet to confirm Trainer Card interaction, complete trades, cartridge writes, internet play and Link Mini trades on this build.
- The updated standalone relay responds to network tests without occupying a room. The v1.6 handheld build supports two players.

[English setup guide](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/main/README.md#english) · [Multiplayer and relay setup](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/main/docs/ONLINE.md#english)

### 致谢 / Credits

感谢 Shinygati 贡献[指令指纹表和扫描方法](https://github.com/ColtinDS/GBARunner-3-Celio/commit/b0125966)，感谢 Coltin 协助使用 GBA 与 GB-Link 进行跨平台交换实测，以及所有反馈问题的玩家。

Thanks to Shinygati for the fingerprint tables and scanner, to Coltin for helping test cross-platform trades with GBA and GB-Link hardware, and to everyone who reported issues.

`GBARunner3_v1.6.nds` · 589,824 bytes · SHA-256 `e05bdd6f4c407e0b985c7f014fed237bbc9e628536fe68ace0c9ebccb27b8a3c`
