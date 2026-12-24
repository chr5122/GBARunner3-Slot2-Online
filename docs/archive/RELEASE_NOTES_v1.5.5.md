# GBARunner3 v1.5.5 · 修复 v1.5.4 联机问题 / Link fixes for v1.5.4

**[下载掌机程序 · Download GBARunner3_v1.5.5.nds](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.5.5/GBARunner3_v1.5.5.nds)** · [校验值 · SHA-256](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.5.5/SHA256SUMS.txt) · [v1.5.4](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.4)

## 从 v1.5.4 升级

感谢玩家反馈。若你在《红宝石／蓝宝石》联机时搜不到对方、在柜台等了一会儿再确认就报通信错误，建议两台掌机一起升级。

- **虚拟连接线（L + R + Y）**　修复从 SD 启动时配对状态可能写不进去、过早判定组长和确认后误超时的问题。恢复取消和断线通知，避免对方离开后一直等待。两端都支持新版协议时，本地模式可提前发送下一轮，并减少重复补发。
- **本地无线（L + R + X）**　发送拥堵时按顺序暂存数据，优先发送游戏数据。所有缓冲区都满时会报告失败，重发仍使用最后一条已接受的数据。
- **Slot-2 卡带存档**　改善保存时暗洞光圈跳动或画面撕裂的问题。读取和校验 Flash 时，如果中途处理了游戏中断，会重新选择原存储区。

**安装**　先备份存档和旧版程序，再替换 `.nds`。TWiLight Menu++ 用户沿用 `/_nds/TWiLightMenu/emulators/GBARunner3.nds`。实体卡和 SD 版共用同一个文件。原有配置和公网中继可继续使用。使用 SD 游戏时，插着游戏代码匹配的卡带仍可能写入卡带存档。

**验证范围**　双 melonDS 复测了红宝石配对后延迟确认、注入一次丢包后在交换房走动，以及火红无线大厅和模拟 SD 存档。两个内核的队列、补发和模拟 Flash 切区测试通过。本轮未验证实卡暗洞显示、完整交换、Switch 桥接或公网联机。

## English

If Ruby or Sapphire could not find a partner in v1.5.4, or waiting at the counter caused a communication error, update both handhelds.

- **Virtual Link Cable (L + R + Y)** fixes pairing from SD, early host selection and a timeout after delayed confirmation. Cancelling or losing a partner now signals the game. Two updated devices can send the next round early and avoid redundant retries.
- **Local Wireless Adapter (L + R + X)** queues game data in order under load. If all buffers fill up, a failed send leaves the last accepted packet available for retry.
- **Slot-2 saves** improve interrupt handling to reduce flicker in dark areas. Flash reads and verification restore the selected bank after servicing a game interrupt.

Back up saves and the old runner, then replace the NDS file. TWiLight Menu++ uses `/_nds/TWiLightMenu/emulators/GBARunner3.nds`. A matching Slot-2 cartridge can receive saves even when the game runs from SD. Existing relay and Wi-Fi settings still apply.

Dual melonDS tests covered delayed pairing and movement after one injected packet loss in Ruby, plus the FireRed wireless lobby and emulated SD saves. Both cores passed host tests for queueing, retries and simulated Flash bank changes. Physical cartridge visuals, full trades, Switch bridging and internet play were not retested for this build.

[安装与使用 / Setup](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.5.5/README.md) · [联机指南 / Multiplayer](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.5.5/docs/ONLINE.md)

`GBARunner3_v1.5.5.nds` · 402,432 bytes · SHA-256 `190b744f341ff376b9d663da539de05c7ad2140e45302e43ddc3aa0d32b981d0`
