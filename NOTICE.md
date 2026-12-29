# 来源与授权说明

这些源码差异来自 Wokann/GBARunner3 的固定提交及本地实验修改，原始版权/许可证头部均保留。
保留的原文件声明（包括 Mozilla Public License 2.0）不因放入本审核仓库而改变。
本仓库不是将整个 GBARunner3 或其依赖重新许可；未包含游戏 ROM、BIOS、存档或其授权。
新增实验代码/说明的正式合并授权方式可在作者审核后单独明确，不把本审核材料称为已满足所有上游合并要求的正式 PR。

上游：https://github.com/Wokann/GBARunner3
提交：f8ac25cc8c79ec5a4c624cbd94eeed9e2d1842c9

## v1.6

- 虚拟连接线的指令指纹表和重定位扫描方法改编自 Shinygati 的[原始提交 b0125966](https://github.com/ColtinDS/GBARunner-3-Celio/commit/b0125966)。两个内核均保留来源注释。
- 启动菜单使用 ChaN 的 [FatFs R0.13c](patch/code/bootstrap/arm9/source/fat/ff.c)。原始版权与许可声明保留在源文件中。
- 掌机无线初始化参考 [BlocksDS DSWifi](patch/code/core/arm7/source/Wireless/LICENSE_DSWIFI.txt)。
