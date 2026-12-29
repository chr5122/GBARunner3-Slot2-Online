# GBARunner3 v1.5.8 · 按需启用 Wi-Fi 与 Link Mini v0.6.0 / On-demand Wi-Fi and Link Mini

**[下载 / Download GBARunner3_v1.5.8.nds](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.5.8/GBARunner3_v1.5.8.nds)** · [校验表 / Checksums](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.5.8/SHA256SUMS.txt) · [上一版 / v1.5.5](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.5)

## 从 v1.5.5 升级

**进入游戏时默认关闭联机。** 单机游玩无需操作。联机前按一次对应组合键，正常退房后再按一次，红框表示关闭。已有的 `wifi.ini` 可以保留，`online=1` 只预选公网模式，开启联机时才连接。

| 掌机按键 | 功能 | 配合 Switch 交换时 |
| --- | --- | --- |
| L + R + X | 绿框，模拟无线适配器 | 火红／叶绿，任一端都能当组长 |
| L + R + Y | 青框，虚拟连接线 | 红宝石／蓝宝石，先让 Switch 火红／叶绿当组长 |
| L + R + Select | 配置好热点和中继后切换本地／公网 | 与 Switch 联机请选择本地模式 |

与 Switch 交换需要另行安装 [GBR3 Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0)。板子会自动识别模式，配对时无需按 BOOT。两台掌机直接联机无需开发板。

- 合并 v1.5.6 和 v1.5.7 的自动扫频功能。本地无线搜索和虚拟连接线配对会轮询信道 11、1、6，收到对端消息后锁定信道。
- Wi-Fi 随联机模式启用和关闭。若退出消息持续堵在队列中，等待五帧后停止等待并关闭无线。保留 v1.5.5 的本地重发修复，队列拒绝的数据不会覆盖最后一次成功入队的数据。
- 先备份旧程序和存档，再替换 `.nds`。TWiLight Menu++ 使用 `/_nds/TWiLightMenu/emulators/GBARunner3.nds`。从 SD 启动游戏时，插着匹配的实体卡仍可能写入卡带存档。

**验证范围**　v1.5.8 完成双 melonDS 无线开关、红宝石连接线丢包、火红无线互动及模拟 SD 存档检查。两种内核均通过队列、关电超时和模拟 Flash 检查。三种 Switch 交换的实机记录来自 v1.5.7 测试版与 Link Mini v0.6.0。本版尚未复测实机交换、实体卡写入或公网联机，也没有测量续航提升。

## English

**Multiplayer starts off.** Press L + R + X for Wireless Adapter (green) or L + R + Y for Virtual Link Cable (cyan). After leaving the room, repeat the shortcut to turn Wi-Fi off (red). Keep your existing `wifi.ini`. The `online=1` setting selects online mode. The connection starts when you enable multiplayer. With a configured hotspot and relay, L + R + Select switches between local and online play.

- Local pairing scans channels 11, 1 and 6. For Switch trades use local mode and [Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0). Either side can host FireRed / LeafGreen with X. For Ruby / Sapphire, open a FireRed / LeafGreen room on Switch first, then use Y on DS. Use the full shortcuts above. Pairing is automatic.
- Shutdown stops waiting for blocked outgoing messages after five frames. Local retries retain the last accepted packet when the queue is full.
- Back up saves and the previous runner before replacing the NDS file. TWiLight Menu++ uses `/_nds/TWiLightMenu/emulators/GBARunner3.nds`. A matching Slot-2 cartridge can receive saves even when launching a game from SD.

Dual melonDS tests covered radio toggling, Ruby cable play with injected loss, FireRed wireless interaction and emulated SD saves. Both cores passed host checks for queue behavior, shutdown timeout and simulated Flash access. Hardware Switch trades used the v1.5.7 test build with Mini v0.6.0. Hardware trades, cartridge writes, battery life and internet play have not been verified on v1.5.8.

[使用说明 / Setup](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.5.8/README.md) · [联机 / Multiplayer](https://github.com/chr5122/GBARunner3-Slot2-Online/blob/v1.5.8/docs/ONLINE.md)

`GBARunner3_v1.5.8.nds` · 400,896 bytes · SHA-256 `9ccd6c346517ba5ffc698e49b5d04dd37c328a3e5cea797e16ac9f2a7fefdf38`
