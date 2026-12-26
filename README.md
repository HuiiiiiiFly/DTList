<a href="https://huiiiiiifly.github.io/DTList/"><img src="docs/assets/cover.png" alt="DT清单 · 把待办放在桌面一角。Windows x64 单文件，121.5 KiB，支持离线使用。" width="100%"></a>

<p align="center">
  <strong><a href="https://github.com/HuiiiiiiFly/DTList/releases/download/v1.2.0/DTList-v1.2.0-windows-x64.exe">下载 Windows x64 程序</a></strong>
  · <a href="https://huiiiiiifly.github.io/DTList/">预览四种主题</a>
  · <a href="GUIDE.md">使用指南</a>
  · <a href="https://github.com/HuiiiiiiFly/DTList/releases/tag/v1.2.0">v1.2.0 发布说明</a>
</p>

# DT清单

一个常驻 Windows 桌面右上角的待办清单。想起一件事，点底部输入框，写完按 **Enter**。光标留在原地，接着记下一件。需要把注意力放回手头的工作时，双击日期就能收成一条窄栏。

<p align="center"><img src="docs/assets/strip.png" alt="收起时只显示日期、待办数和今天的完成进度" width="383"></p>

## 为什么把它留在桌面上

- **文件小，常驻开销看得见。** C++17 和 Win32 编写，v1.2.0 只有一个 121.5 KiB 的 EXE。两轮本机测试中，空清单冷启动时的进程工作集约 12–13 MiB，录入十条任务后约 15–28 MiB。[查看测量条件与原始读数](TESTING.md)
- **少切窗口，少挪鼠标。** 支持中文输入法组字，回车连续录入。双击文字就能改，之前写到一半的新计划会在编辑结束后回到输入框。
- **今天的清单短，过去的记录找得到。** 重要任务点星标排到前面。没做完的跨天保留，昨天完成的自动移入历史。在清单内按 `Ctrl + F`，输入关键词即可查找。
- **离线可用，无需账号。** 确认修改后立即写入本机，保留上一版，并在另一目录保存最新副本。任务、星标、皮肤和窗口位置都能跟着恢复。支持导出 UTF-8 文本。
- **想看时展开，忙起来收好。** 固定位置和始终置顶单独控制。可调大小、字号、配色，也可以开机登录后自动启动。

## 第一次使用

1. 下载 [DTList-v1.2.0-windows-x64.exe](https://github.com/HuiiiiiiFly/DTList/releases/download/v1.2.0/DTList-v1.2.0-windows-x64.exe)，把它放在准备长期使用的目录，双击运行。无需安装或配置开发环境。
2. 在底部输入第一条计划，按 `Enter`。点左边的圆圈标记完成，再点一次可恢复。
3. 打开右上角 **··· → 外观与大小**，选择适合桌面的颜色和字号。想让它随 Windows 登录自动出现，在 **···** 中勾选 **开机自启动**。

已在 Windows 11 x64 上测试。此版本没有代码签名。[下载校验文件](https://github.com/HuiiiiiiFly/DTList/releases/download/v1.2.0/SHA256SUMS.txt) · [查看校验和更新方法](GUIDE.md)

## 选一种适合桌面的样子

<p align="center">
  <img src="docs/assets/lake.png" width="31%" alt="湖蓝主题，浅色背景与蓝色山景">
  <img src="docs/assets/dusk.png" width="31%" alt="夜色主题，深色背景与月亮">
  <img src="docs/assets/ink.png" width="31%" alt="极简黑主题，去除顶部风景">
</p>
<p align="center">湖蓝　·　夜色　·　极简黑</p>

## 常用操作

| 想做什么 | 在清单窗口中操作 |
| --- | --- |
| 连续记几件事 | 输入计划后按 `Enter`，再继续输入 |
| 编辑 / 取消 | 双击文字或按 `F2`，按 `Esc` 取消 |
| 重要的事排在前面 | 悬停点星星，或选中待办后按 `S` |
| 移动任务 | 右键上移、下移，或按 `Ctrl + ↑ / ↓` |
| 恢复误删 | 立即点「撤销」，或在下一次修改前点「撤销上一步」 |
| 收起 / 展开 | 双击顶部日期 |
| 查历史 | `Ctrl + F` 打开完整清单并搜索 |
| 迁移或备份 | 右上角菜单可导出、打开数据文件夹或备份文件夹 |

**数据边界**　应用按本机用户保存明文文件，不提供云同步。删除也会同步到最新副本。重要记录建议定期导出到另一台设备。[数据位置与恢复顺序](GUIDE.md#数据和备份)

## 自行构建

在 Windows x64 上准备 PowerShell 7 和 Zig 0.14.1。在仓库根目录运行以下命令。

```powershell
.\build.ps1
.\build\DT清单.exe
```

Zig 未加入 PATH 时，给脚本传入 `-Zig` 和编译器的完整路径即可。测试依赖只供开发使用，详见 [构建与验证](TESTING.md)。

| 位置 | 内容 |
| --- | --- |
| [src/dt.cpp](src/dt.cpp) | 桌面组件、完整清单、设置、托盘和输入交互 |
| [src/art.h](src/art.h) | 矢量风景、图标、主题及高 DPI 绘制 |
| [src/store.h](src/store.h) | 任务读写、撤销、备份恢复与文本导出 |
| [qa](qa) | 隔离桌面的六组自动化测试 |
| [docs](docs) | 静态项目介绍页与演示截图 |

[更新记录](CHANGELOG.md) · [提交问题或建议](https://github.com/HuiiiiiiFly/DTList/issues)

反馈时请附上 Windows 版本、缩放比例和复现步骤。截图请遮住私人任务，清单数据文件无需上传。
