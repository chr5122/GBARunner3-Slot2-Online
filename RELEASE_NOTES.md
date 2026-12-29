# GBARunner3 v1.6 · 双语启动菜单与 Wi-Fi 设置 / Launcher and Wi-Fi setup

**[下载主程序 / Download NDS](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6.nds)** · [307 份游戏配置 / Game profiles](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/GBARunner3_v1.6_configs.zip) · [SHA-256](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/SHA256SUMS.txt) · [稳定版 / Stable v1.5.8](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8)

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

## English

**Pre-release. Back up your saves first.** Upgrading from v1.5.8 only requires the NDS file. Keep your existing settings, patches and saves. To roll back, launch the previous build.

<p align="center">
  <a href="docs/screenshots/v1.6/cart-en.png"><img src="docs/screenshots/v1.6/cart-en.png" width="256" height="384" alt="Slot-2 launcher and local play settings"></a>
  <a href="docs/screenshots/v1.6/browser-en.png"><img src="docs/screenshots/v1.6/browser-en.png" width="256" height="384" alt="SD game browser, Wi-Fi settings and lobby QR code"></a>
  <a href="docs/screenshots/v1.6/room-en.png"><img src="docs/screenshots/v1.6/room-en.png" width="256" height="384" alt="Default room number keypad"></a>
</p>

<p align="center"><em>Slot-2 launcher · SD browser and Wi-Fi · Room keypad · melonDS</em></p>

- Supply your own 16 KiB GBA BIOS at `/_gba/bios.bin`. Merge missing profiles from the optional ZIP into `/_gba/configs/`. No games, BIOS, saves or translation patches are included.
- Launch the NDS file directly. Press SELECT for English. With a cartridge inserted, press A to play it, B to browse SD games or Y for backup options on supported cartridges. With no cartridge the browser opens automatically. An SD game can still write to a matching cartridge. Power off and remove it first to use only the SD save.
- Touch the lower screen or press X to choose a display, select local play or set up Wi-Fi. Online settings include hotspot scanning, a connection test and a room selector. In game use L + R + X for Wireless Adapter or L + R + Y for Virtual Link Cable.
- The scanner targets 47 retail Gen III revisions for cable play and 21 for wireless. Individual hardware tests are pending. Dual melonDS tests covered room entry, cable recovery from a dropped packet and selected v1.5.8 pairings. Wireless tests reached the Union Room. Trainer Card interaction, complete trades, cartridge writes, internet play and Link Mini still need verification on this build.

[使用指南 / Setup](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.6/README.md) · [联机与中继 / Multiplayer](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.6/docs/ONLINE.md)

### 致谢 / Credits

感谢 Shinygati 贡献[指令指纹表和扫描方法](https://github.com/ColtinDS/GBARunner-3-Celio/commit/b0125966)，感谢 Coltin 协助使用 GBA 与 GB-Link 进行跨平台交换实测，以及所有反馈问题的玩家。

Thanks to Shinygati for the fingerprint tables and scanner, to Coltin for helping test cross-platform trades with GBA and GB-Link hardware, and to everyone who reported issues.

`GBARunner3_v1.6.nds` · 589,824 bytes · SHA-256 `e05bdd6f4c407e0b985c7f014fed237bbc9e628536fe68ace0c9ebccb27b8a3c`
