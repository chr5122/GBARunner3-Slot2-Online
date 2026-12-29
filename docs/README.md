# GBARunner3 文档导航

[返回首页](../README.md) · [v1.6 预发布说明](../RELEASE_NOTES.md) · [版本下载](../releases/README.md) · [English](#english)

## 使用与排查

| 要解决的问题 | 入口 |
| --- | --- |
| 应当点 `.nds` 还是 `.gba`？会写到哪份存档？ | [启动方式与存档位置](../README.md#选择启动方式) |
| 怎么给实体卡带制作汉化补丁？ | [工具下载与说明](TOOLS.md) · [操作截图](../slot2patch_tool_v2/) |
| 如何本地联机、设置热点或自建中继？ | [联机指南](ONLINE.md) · [配置模板](../wifi.ini.example) |
| 如何用 NDSL 和 Switch 交换？ | [ESP32-S3 与本地无线](ONLINE.md#switch) |
| 怎样加入 Celio 房间？ | [Celio Bridge 0.2.0](../celio-bridge/) |
| 某个改动从哪个版本开始？ | [更新索引](CHANGE_INDEX.md) · [完整更新日志](../CHANGELOG.md) |

## 开发与维护

- [核心架构](ARCHITECTURE.md) 和 [编译步骤](BUILD.md) 介绍 v1.6 单文件版，后半部分保留 v1.3 双版本的资料。
- [目录与发布规则](FILE_ORGANIZATION.md) 说明哪些文件随版本更新，哪些工具与历史记录应当保留。
- [作者审阅](REVIEW.md) · [上游 PR 记录](UPSTREAM_PRS.md) · [来源和许可](../NOTICE.md)

## 历史资料

以下文档保留当时的版本和测试结论。早期的「当前」「测试中」均指记录撰写时的状态。

[单机 Patch](PATCH.md) · [单机 Save](SAVE.md) · [D2 记录](HISTORY_D2_README.md) · [早期发布准备](RELEASE_PREPARATION.md) · [v1.2 无线阶段](archive/V1_2_HISTORY.md) · [旧版校验值](archive/VERSIONS.md) · [早期实验和验证](archive/early-review/)

## English

[Home](../README.md#english) · [v1.6 release notes](../RELEASE_NOTES.md#english) · [Version history and downloads](../README.md#version-history)

### Playing and troubleshooting

| Question | Where to look |
| --- | --- |
| Should I open the NDS file or a GBA game? Where will it save? | [Launch options and save locations](../README.md#how-games-and-saves-are-loaded) |
| How do I make a cartridge translation patch? | [Desktop tools](TOOLS.md#english) · [Screenshots](../slot2patch_tool_v2/) |
| How do I play nearby or online, or host my own relay? | [Multiplayer guide](ONLINE.md#english) · [Configuration template](../wifi.ini.example) |
| How do I trade between a DS Lite and Switch? | [Link Mini setup and pairing](ONLINE.md#ds-lite-and-switch) |
| How do I join a Celio room? | [Celio Bridge](../celio-bridge/) |
| Which version introduced a feature or fix? | [Version history](../README.md#version-history) · [Change index](CHANGE_INDEX.md) · [Full changelog](../CHANGELOG.md) |

### Development and archives

Most of the technical references and older reports below are in Chinese. The test results in each report apply to the version named there.

- [Architecture](ARCHITECTURE.md) and [build instructions](BUILD.md) cover the single-file v1.6 build, followed by the older v1.3 workflow.
- [Repository layout and release process](FILE_ORGANIZATION.md) explains which source files, tools and historical records to preserve.
- [Contributor review](REVIEW.md) · [Upstream pull requests](UPSTREAM_PRS.md) · [Source and license notices](../NOTICE.md)
- [Patch core](PATCH.md) · [Save core](SAVE.md) · [D2 notes](HISTORY_D2_README.md) · [Early release preparation](RELEASE_PREPARATION.md)
- [v1.2 wireless development](archive/V1_2_HISTORY.md) · [Earlier checksums](archive/VERSIONS.md) · [Early experiments](archive/early-review/)
