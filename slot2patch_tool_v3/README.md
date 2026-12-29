# slot2patch 补丁打包工具 v3

基于卧看（Wokann）PatchTool 的 slot2patch 补丁打包工具 v3。差分格式与 PatchTool 作者为 **卧看微尘（Wokann）**，原仓库：[Wokann/PatchToolForGbaR3](https://github.com/Wokann/PatchToolForGbaR3)。打出的补丁供 [Wokann/GBARunner3](https://github.com/Wokann/GBARunner3) 的 slot2patch 使用。本目录在上述工具上做封装、**Display-Only 纯显示层净化**、LR 返回地址扫描与打包。

**本文件夹供卧看审核。** 放在本材料仓库中，供作者查看，不代表上游已经采纳。

## v3 新增：仅改显示层（保护正版卡带存档）

勾选界面上的 **「仅改显示层」**（或命令行加 `--display-only`）后，针对传统美版汉化 ROM 自动执行纯显示层净化（`src/display_only.py`，纯 Python 零外部依赖）：

- **支持游戏**：美版火红 (`BPRE00`)、美版叶绿 (`BPGE00`)、美版绿宝石 (`BPEE00`)、美版红宝石 1.2 (`AXVE02`)、美版蓝宝石 1.2 (`AXPE02`)；日版及其他未收录 ROM 自动跳过，完整兼容 v2 与 Rev 1 卡带。
- **零汉字写入卡带存档**：
  - 还原所有写存档源表：`gSpeciesNames`（物种名）、`sInGameTrades`（NPC 交换昵称与 OT 名）、预设主角/劲敌名、PC 14 个盒子默认名（`gText_Box` 指针与原串）。
  - 捕获/孵蛋/进化/脱壳忍者、名人堂（HOF）、培育屋邮件、对战塔、TV 节目、改名/起名/比较全部走原版英文 Raw (`0x82`) 路径。
  - 屏幕显示通过 ARM7TDMI Thumb-1 Hook（`GetBoxMonData` 零 LR 依赖，`GetSpeciesName` 内置 GBR3 `0x02200000/0x05E00000` LR 归一化）动态显示中文；自定义英文昵称原样保留。
  - 已通过 `libmgba` 真实 SaveBlock 字节级审计（`TOTAL NON-EN BYTES IN SAVE: 0`）。

## LR 深度扫描功能

在界面点 **「生成」** 时，会先自动深度扫描 LR（返回地址）地址问题，并按 **高 / 中 / 低** 风险分级：

- 没有高风险或中风险：直接生成 slot2patch ZIP。
- 有高风险或中风险：弹出列表窗口，列出风险、地址和说明。可选择 **修复**、**不修复（直接生成）** 或 **取消**。
- 选择修复后，再生成 slot2patch ZIP。
- 可选同时导出 BPS 和报告（含修复后 ROM，仅本地自测；请分发 BPS / ZIP）。
- 生成的 ZIP 默认不再带 `_gba/configs`。只有显式给出 `--configs` 时才会加进去。

更细的操作、命令行和已知限制见 [src/使用说明.md](src/使用说明.md)，打包参数见 [src/README.md](src/README.md)。

## 界面截图

有高 / 中风险时弹出的选择窗口：

![发现返回地址问题，可选择修复、不修复或取消](merge3_dialog.png)

不修复、直接生成后的主界面：

![已生成（未修复）](merge3_direct.png)

修复后生成的主界面：

![已生成（修复了 7 处）](merge3_fixdone.png)

## 目录

| 路径 | 内容 |
|---|---|
| `src/` | v3 源码（含 `display_only.py`）、界面脚本、卧看 PatchTool 源码与 Windows 差分工具 `PatchToolForGbaR3.exe`、`_gba/configs/` |
| `release/slot2patch工具_mac_arm64.zip` | Mac arm64 独立 `.app`（`slot2patch工具.app`），压缩包原样存放 |
| `release/slot2patch工具_windows_x64.zip` | Windows x64 免安装程序（`slot2patch工具.exe` 与 `_internal/`），由 GitHub Actions 在 `windows-latest` 上用 PyInstaller 打出 |
| `merge3_*.png` | 上面三张界面截图 |
| `SHA256SUMS.txt` | 上面两个压缩包的 SHA256 |

Mac 与 Windows 压缩包 SHA256（已核对，与 `SHA256SUMS.txt` 一致）：

```
d59d1e9d3bbd55bbe56ac8b28a8ece7f27ea0c0da560e7a3a9b8ba45eba6a487  slot2patch工具_mac_arm64.zip
6dff1c6fbfe5561ac583445594557dfb411bacb4569078826b6139488003ec96  slot2patch工具_windows_x64.zip
```

Windows 压缩包大小：12,725,704 字节；Mac 压缩包大小：13,007,999 字节。
也可在 [Releases (`slot2patch-v3`)](https://github.com/chr5122/GBARunner3-Slot2-Online/releases/tag/slot2patch-v3) 直接下载。

## 使用与限制

- **Mac 版**内置 Python 3.12 和 Tk 9，不需要另行安装 Python。解压 ZIP 后打开 `slot2patch工具.app`。
- **Windows 版**（x64）内置 Python 3.12.10 和 Tk 8.6，不需要另行安装 Python。解压 `release/slot2patch工具_windows_x64.zip` 后双击 `slot2patch工具.exe`。exe 必须和旁边的 `_internal` 文件夹放在一起。
- **Windows 包未经代码签名。** 首次打开可能触发 SmartScreen（“Windows 已保护你的电脑”）。请点“更多信息”→“仍要运行”。
- **未经 Apple 公证。** Mac 版首次打开若被系统拦截，请在 Finder 中对 `slot2patch工具.app` 右键 → 打开。
- **未经充分实机验证。** Windows 包已在 GitHub 的 `windows-latest` 上通过启动与 `--display-only` / Rev0 / Rev1 冒烟测试；Mac 版与五作美版净化逻辑已通过 `libmgba` 实测，但实机首次使用前仍请先备份正版卡带存档。
- **不提供 ROM、BIOS、NDS**，也不含完整 GBR3 教程。游戏 ROM 请自备。公开完整实机教程前请先征得卧看同意。
