# 本地与公网联机 / Multiplayer

[返回首页](../README.md) · [中继脚本](../relay/gbr3_relay.py) · [配置模板](../wifi.ini.example) · [Celio 桥接](../celio-bridge/) · [English](#english)

## Switch

使用一块完成[首次安装](https://github.com/chr5122/GBR3-Link-Mini/blob/v0.6.0/INSTALL.md)的 [GBR3 Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0)。配置后只需 USB 供电。掌机选本地模式，Switch 运行《火红》或《叶绿》。附近只开一个双人交换房间，板子自动识别，正常配对无需按 BOOT。

| 掌机游戏 | 谁先建房 | 掌机操作 |
| --- | --- | --- |
| 火红／叶绿 | NDSL | L + R + X 绿框，在无线俱乐部当组长，Switch 加入 |
| 火红／叶绿 | Switch | L + R + X 绿框，在无线俱乐部加入对方 |
| 红宝石／蓝宝石 | Switch | L + R + Y 青框，去连接线柜台，进房后在交换桌旁坐下 |

三种组合的实机交换记录来自 **GBARunner3 v1.5.7 测试版 + Link Mini v0.6.0**。v1.6 的 Switch 实机交换尚待复测。请先备份，再核对双方队伍。等双方保存完毕、正常退房后再关闭联机。对战尚未实机验证。

搜不到时请确认掌机没有选中公网模式。板子串口的 `NATIVE_AUTO idle` 表示正在等待房间，`auto->fwd` 表示掌机组长，`auto->rev` 表示 Switch 组长，`rev->cable` 表示识别到虚拟连接线。

## 两台掌机直接联机

如果 v1.5.4 在红蓝宝石的连接线柜台搜不到对方，或等待后确认就断开，请双方升级至 v1.5.8，再按 L + R + Y 重新配对。

请先备份双方存档，确认两款游戏、语言版本和修订号支持所选功能。两端使用同一版固件，选择相同的联机模式。

| 操作 | 按键 | 如何确认 |
| --- | --- | --- |
| 模拟 GBA 无线适配器 | `L + R + X` | 绿框，进入游戏的无线大厅或无线柜台 |
| 模拟 GBA 连接线 | `L + R + Y` | 青框，进入连接线柜台 |
| 在本地与公网之间切换 | `L + R + Select` | 联机已开启时切换网络，关闭时只改变预选模式 |

启动时联机默认关闭。进入柜台前按所需组合键一次，结束后再按同一组合键关闭（红框）。

**本地面对面**直接使用掌机 Wi-Fi，无需中继。**公网**需要双方都能连到同一个 UDP 中继。建议先完成联网，再在游戏内建组或加入。两个模式均需游戏适配。红宝石和蓝宝石使用连接线柜台。

## 公网配置

v1.6 直接打开主程序，按 X 或点下屏，选择 Wi-Fi。搜索开放热点或手动输入 SSID。首次保存会创建 `/_gba/wifi.ini`，默认使用公益中继。按 R 或点「网络自检」检查热点、地址、网关和中继。自检成功仅表示中继可达。双方约好房间号，选择「修改房间」后按 START 保存。使用公益中继时可扫描二维码进入大厅。选择面对面时，这些控件会变灰。

自建中继可将 [wifi.ini.example](../wifi.ini.example) 另存为 `/_gba/wifi.ini` 并替换示例值。v1.6 支持等号两侧的空格，文件上限 8191 字节，注释用井号或分号另起一行。端口范围为 1–65535，房号范围为 1–999999。v1.5.8 及更早的版本建议将关键设置保留在前 255 字节。

```ini
online=1
ssid=YourHotspotName
server=YOUR_RELAY_IP
port=37373
room=1234
```

- `ssid` 填各自的 2.4 GHz 热点名，最多 32 字节。当前模板没有密码字段。测试可使用隔离的临时开放热点，用完后关闭。
- `server` 替换成中继的数字 IPv4 地址。双方的 `server`、`port` 和 `room` 必须相同。请自行选择房号，示例中的 1234 仅用于演示。
- `online=1` 预选公网，`online=0` 预选本地。按 L + R + X 或 L + R + Y 开启联机后才会连接。请勿把个人的 `wifi.ini` 提交到仓库。

**连接停在哪一步？** 粉框时检查 SSID 和频段，橙框时检查热点认证，黄框时检查 DHCP / ARP，白框时检查中继地址、端口和服务器状态。进入绿框或青框后，仍需在游戏里完成组队。

## 自建中继

在可被两端访问的主机上使用 Python 3。从仓库根目录运行以下命令，并允许对应 UDP 端口的入站流量。

```sh
python3 relay/gbr3_relay.py --host 0.0.0.0 --port 37373
```

单独下载发布附件时，在脚本目录运行 `python3 gbr3_relay.py --port 37373`。临时排查可加 `-v`，分享日志前请遮盖网络地址和房间号。

此处提供独立 UDP 中继。v1.6 自检包通过限速检查后直接回显，不会创建房间。旧版中继需要单独升级才能获得此行为。网页大厅需另行部署。RS4 多人聚合仅为中继端功能，当前发布的掌机端仍按双人使用。

## 验证范围

v1.6 的本地和模拟公网测试覆盖了进房及虚拟连接线单包丢失后的同步。无线模式尚未验证完整互动和交换。详见[本次测试说明](../RELEASE_NOTES.md)。

[v1.4](https://github.com/chr5122/GBARunner3-slot2patch-review/releases/tag/v1.4) 记录了 NDSL 与 3DS 跨网交换。[v1.5](archive/RELEASE_NOTES_v1.5.md) 延续这套联机功能，发布记录重点验证 NDSL 双内核启动和存档。[Celio](../celio-bridge/README.md) 另有 v1.4 实机测试记录，使用 `L + R + Y`。报告问题时请写明固件、主机、游戏修订号、联机方式、主客顺序和双方最后正常的画面。

## English

[Home](../README.md#english) · [Two handhelds](#two-handhelds) · [Online setup](#online-setup) · [Troubleshooting](#troubleshooting) · [Run your own relay](#run-your-own-relay) · [Celio Bridge](../celio-bridge/)

### DS Lite and Switch

Follow the [first-time installation guide](https://github.com/chr5122/GBR3-Link-Mini/blob/v0.6.0/INSTALL.md#english) for [GBR3 Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/releases/tag/v0.6.0). Once configured, the board only needs USB power. Select **Local** on the DS Lite and start **FireRed or LeafGreen** on Switch. Keep just one two-player trade room open nearby. The board detects the mode automatically. Leave the BOOT button alone during normal pairing.

| Game on DS Lite | Who hosts? | What to do on DS Lite |
| --- | --- | --- |
| FireRed or LeafGreen | DS Lite | Press `L + R + X` for the green border. Lead a group at the Wireless Club and have Switch join. |
| FireRed or LeafGreen | Switch | Press `L + R + X` for the green border. Join the Switch player’s group at the Wireless Club. |
| Ruby or Sapphire | Switch | Press `L + R + Y` for the cyan border. Use the Cable Club counter, enter the room and sit at the trade table. |

All three setups completed trades on hardware with **GBARunner3 v1.5.7 test build and Link Mini v0.6.0**. Switch trades still need a fresh test with v1.6. Switch battles have not been verified on hardware. Back up both saves, check both parties after trading, let both games finish saving and leave the room before disabling the link.

If you cannot find the room, check that the handheld is set to **Local**. If you have a serial monitor connected, these messages show what the board detected.

| Serial message | Meaning |
| --- | --- |
| `NATIVE_AUTO idle` | Waiting for a room |
| `auto->fwd` | DS Lite is hosting |
| `auto->rev` | Switch is hosting |
| `rev->cable` | The board detected Virtual Link Cable mode |

### Two handhelds

Back up both saves and check that the games, languages and revisions support the activity you want. Use the same GBARunner3 version and adapter on both systems. If Ruby or Sapphire on v1.5.4 cannot find the other player or disconnects on confirmation, upgrade both systems to [stable v1.5.8](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.5.8) and pair again with `L + R + Y`.

| Shortcut | What it does | What to look for |
| --- | --- | --- |
| `L + R + X` | Emulates the GBA Wireless Adapter | Green border. Use the Wireless Club or Union Room. |
| `L + R + Y` | Emulates the GBA Link Cable | Cyan border. Use the Cable Club counter. Ruby and Sapphire require this mode. |
| `L + R + SELECT` | Switches between Local and Wi-Fi | With the link active, the network changes immediately. With it off, this selects the network for next time. |

The link starts off. Press the desired shortcut once before approaching the counter. For **Local**, the handhelds communicate directly over Wi-Fi without a hotspot or relay. For **Wi-Fi**, wait until both handhelds reach the same UDP relay before creating or joining an in-game group. Once both players have saved and left the room, press the same adapter shortcut again. A red border means the link is off.

### Online setup

1. Open `GBARunner3_v1.6.nds` directly. Press SELECT for English, then tap the lower screen or press X and choose **Wi-Fi**. The online controls are greyed out in **Local** mode.
2. Choose **Find Wi-Fi** or enter the hotspot name under **SSID**. Each player can use a different open 2.4 GHz hotspot. Use an isolated temporary guest network and turn it off after playing. Save the network to create `/_gba/wifi.ini`. The launcher selects the community relay by default.
3. Tap **Test Wi-Fi** or press R while the settings panel is active. The test checks network discovery, association, IP assignment, the gateway and the relay. **A successful test means the relay responded.** Your partner still has to connect and join you in the game.
4. Agree on a room number with your partner. Choose **Edit room**, enter the number and press START to save. When using the community relay, tap the **Lobby** QR code to enlarge it and scan it with your phone.
5. Launch the game and press the same adapter shortcut on both systems. Enter the corresponding counter and have one player create a group and the other join.

#### Manual configuration

For a custom relay, copy [wifi.ini.example](../wifi.ini.example) to `/_gba/wifi.ini`. Replace the example hotspot name and relay address before starting the game.

```ini
online=1
ssid=YourHotspotName
server=YOUR_RELAY_IP
port=37373
room=1234
```

| Setting | What to enter |
| --- | --- |
| `online` | `1` preselects Wi-Fi and `0` preselects Local. In game the link starts only when you press the X or Y shortcut. |
| `ssid` | Your own 2.4 GHz hotspot name, up to 32 bytes. There is no password field. |
| `server` | The relay’s numeric IPv4 address. Use the same address on both systems. |
| `port` | The same UDP port on both systems, from 1 to 65535. The default is `37373`. |
| `room` | The same room number on both systems, from 1 to 999999. Pick your own number to avoid other groups using the example room. |

v1.6 accepts spaces around `=` and files up to 8,191 bytes. Put comments on separate lines starting with `#` or `;`. For v1.5.8 and earlier, keep the key settings in the first 255 bytes. Keep your personal `wifi.ini` out of public repositories and issue reports.

### Troubleshooting

| Border or test stage | What to check |
| --- | --- |
| Magenta · Find network | Confirm the SSID and the 2.4 GHz band. |
| Orange · Join network | Check that the temporary hotspot is open and accepting clients. |
| Yellow · Get IP or Gateway | Check DHCP address assignment and gateway reachability (ARP). |
| White · Relay RTT | Confirm the numeric relay IP, UDP port, server status and inbound firewall rule. |
| Green or cyan | The adapter is ready. Check that both players chose the same mode, room and in-game counter, then create or join a group. |

### Run your own relay

Use Python 3 on a host both players can reach. Allow inbound UDP on the selected port. From the repository root, run

```sh
python3 relay/gbr3_relay.py --host 0.0.0.0 --port 37373
```

If you downloaded just [gbr3_relay.py](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/download/v1.6/gbr3_relay.py), open its directory and run `python3 gbr3_relay.py --port 37373`. Add `-v` for temporary diagnostics. Remove network addresses and room numbers before sharing logs.

The standalone relay applies its rate limits and answers v1.6 network tests without creating a room. Upgrade older relays separately to get this behavior. The web lobby requires a separate deployment. RS4 aggregation is currently a server feature. **Use two players with the v1.6 handheld build.**

### Test coverage and bug reports

With v1.6, dual melonDS tests covered room entry and synchronization after a dropped Virtual Link Cable packet, both locally and over a simulated relay. Wireless tests reached the Union Room. Trainer Card interaction and complete trades still need verification. See the [v1.6 test notes](../RELEASE_NOTES.md#english).

Earlier hardware tests covered a DS Lite and 3DS trading over the internet with [v1.4](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/v1.4), and [Celio Bridge](../celio-bridge/README.md) trades using `L + R + Y`. The [v1.5 tests](archive/RELEASE_NOTES_v1.5.md) focused on launching both cores and saving on DS Lite.

When [reporting a problem](https://github.com/chr5122/GBARunner3-Slot2-Online/issues), include both handheld models, software versions, game languages and revisions, network and adapter modes, who hosted, the order of events and the last working screen on each system.
