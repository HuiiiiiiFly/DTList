# 构建与验证

[返回项目](README.md) · [测试脚本](qa)

## 构建 Windows x64 程序

在 Windows x64 和 PowerShell 7 下使用 Zig 0.14.1。编译器要包含 Windows 资源编译器和 MinGW 头文件。正式版只需要一个 EXE。

```powershell
.\build.ps1
```

如果编译器没有加入 PATH，可指定安装路径。下面的路径仅供示例。

```powershell
.\build.ps1 -Zig 'C:\Tools\zig\zig.exe' -Out '.\build\DT清单.exe'
Get-FileHash -LiteralPath '.\build\DT清单.exe' -Algorithm SHA256
```

脚本会在 `build` 目录生成资源和程序。图标已包含在源码里，只有要重新生成图标时才需要运行 `src\make-icon.ps1`。v1.2.0 的 x64 发布文件为 124,416 字节，等于 121.5 KiB。

### 从源代码复现发布文件

Windows 资源编译器会把清单原样嵌入 EXE。主分支的构建脚本会在构建目录中将 `app.manifest` 统一为 CRLF 换行，保持工作区内的源文件不变。使用 Zig 0.14.1 时，本项目从全新检出目录构建的文件与 v1.2.0 发布版的 SHA-256 相同。

如果使用 GitHub 自动生成的 v1.2.0 标签源码压缩包，里面的旧脚本直接读取源文件。可先在 PowerShell 7 中运行下面两行，再运行 `.\build.ps1`，以免 LF 换行影响二进制校验结果。

```powershell
$path = (Resolve-Path -LiteralPath '.\src\app.manifest').Path
[IO.File]::WriteAllText($path, ([IO.File]::ReadAllText($path) -replace '\r?\n', "`r`n"), [Text.UTF8Encoding]::new($false))
```

## 运行测试

测试需要图形桌面、Python 3、pywin32 和 Pillow。它们不参与正式程序运行。以下命令使用单独的虚拟环境。

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r .\qa\requirements.txt
.\test.ps1 -Python .\.venv\Scripts\python.exe
```

`test.ps1` 把构建产物复制到工作区的 `test` 目录。每组测试在独立 Windows 桌面上运行，使用 `--test` 参数启动，并使用独立的实例锁、`test-data` 和 `test-backup`。测试模式禁用系统托盘注册和登录启动修改。请将 `test` 留给脚本使用，不要把个人清单放在这里。

| 测试 | 验证内容 |
| --- | --- |
| [regress](qa/regress.py) | 中文输入、添加、勾选、草稿恢复、撤销、搜索、滚动、主题及重启 |
| [minimal](qa/minimal.py) | 输入提示随焦点隐藏或恢复，极简黑背景一致，主题跨会话保存 |
| [export](qa/export.py) | 通过系统保存对话框导出中文、表情、星标和完成日期 |
| [recovery](qa/recovery.py) | 写入失败回滚、独立副本与上一版本恢复、跨日查看 |
| [durability](qa/durability.py) | 旧版本数据迁移、强制结束测试进程、主目录丢失、截断配置与备份重建 |
| [stress](qa/stress.py) | 多轮修改、资源计数、位置与大小保存、单实例 |

以上六组测试已在 Windows 11 x64、2560 × 1600、175% 缩放下运行。界面测试还受系统语言、窗口尺寸、字体与显示器布局影响。导出用例会打开系统保存对话框。失败时可查看 `test` 中的界面截图和控制台日志。

## 内存实测

同一台 Windows 11 x64 电脑、同一版 EXE、两次独立运行。在隔离桌面上运行 `stress.py`，记录指定时刻的进程工作集（WorkingSetSize，含共享页）。单位为 MiB。表中是离散采样值，不能用来推断整个过程的峰值或其他设备的内存上限。

| 阶段 | 第一次 | 第二次 |
| --- | ---: | ---: |
| 空清单冷启动 | 12.18 | 12.58 |
| 连续录入 10 条任务 | 28.15 | 14.81 |
| 切换标星 80 次 | 28.33 | 14.82 |
| 切换标星 160 次 | 28.35 | 14.91 |
| 切换标星 240 次 | 28.41 | 15.09 |
| 调整主题和字号共 72 次 | 28.68 | 15.52 |
| 关闭设置窗口 | 28.65 | 15.52 |
| 再开关完整清单 5 次 | 28.80 | 15.22 |

第二次测试中录入任务后的工作集低于第一次。两个结果一并列出。正式程序打开托盘、切换输入法、载入大量历史记录或打开系统对话框时，实际占用会变化。

## 存储恢复测试

[durability.py](qa/durability.py) 从兼容 v1.1 的模拟文件开始，修改任务和主题，直接结束测试子进程，再把主目录移出测试目录。下次启动后将任务和外观文件逐字节比对，并检查窗口尺寸。另一个用例损坏主文件和独立副本，验证能否从上一版恢复。

测试还覆盖了在主文件写入失败时保留上一次有效记录和输入草稿的情形。无法读取的文件会触发提示。正式环境中的登录自启动、桌面显示、托盘和多显示器布局需要单独检查。
