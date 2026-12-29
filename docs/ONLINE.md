# 本地与公网联机 / Multiplayer

[返回首页](../README.md) · [中继脚本](../relay/gbr3_relay.py) · [配置模板](../wifi.ini.example) · [Celio 桥接](../celio-bridge/)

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

Wi-Fi starts off. Press L + R + X (Wireless Adapter) or L + R + Y (Virtual Link Cable) to start and repeat after leaving to turn it off. L + R + Select switches local and online modes. [Link Mini v0.6.0](https://github.com/chr5122/GBR3-Link-Mini/tree/v0.6.0) detects the host automatically. The three Switch trade setups were tested on hardware with the v1.5.7 handheld test build.

For nearby play, choose the same adapter on both systems and use the corresponding in-game counter. For online play, launch v1.6 directly, press X, choose Wi-Fi and scan for an open hotspot. Save the SSID, choose a room and run the network test. A successful test confirms relay reachability only. For a custom relay, copy [wifi.ini.example](../wifi.ini.example) to `/_gba/wifi.ini`. Enter each console’s own 2.4 GHz hotspot name and the same numeric relay IPv4 address, UDP port and room number. Use an isolated temporary open hotspot for testing. Set `online=0` to start locally.

From the repository root, run `python3 relay/gbr3_relay.py --port 37373` on a reachable host. Allow inbound UDP on the selected port. Magenta indicates scanning, orange association, yellow DHCP/ARP, white relay handshake, and green or cyan adapter readiness. See [Celio](../celio-bridge/) for connecting to a Celio room.
