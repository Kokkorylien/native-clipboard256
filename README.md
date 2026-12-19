# Native Clipboard 256

保留 Windows 原生 **Win+V** 面板，把普通历史扩展到 **256 条**，增加本地保存和后台退出后的自动恢复。点击记录后仍使用系统原有粘贴流程。

这是在单台 Windows 11 x64 电脑上使用和验证的源码版本。持久化依赖特定系统 DLL 的内部接口，兼容范围见下文。

## 功能

- 普通记录上限 256 条，单条 4 MiB，总历史预算 256 MiB；固定记录由系统原有规则处理。
- 用 Windows 原生存储与加密保存记录；在剪贴板服务重新初始化时合并恢复。
- 保留手动删除、清空、固定和取消固定的行为；超过容量仍会淘汰旧的普通记录。
- `clipboard-supervisor.exe` 等待 Windhawk 退出事件，记录退出码并自动重新启动。正常驻留不轮询进程列表或剪贴板内容。
- 当前用户的 Windows 登录任务启动监督程序；任务无运行时限，允许电池供电。

## 可选更新：Win+V 历史动图恢复

从 QQ 复制 GIF、切换到另一张图片，再用 Win+V 点旧 GIF 时，系统可能只粘贴白底静图。助手根据历史记录 ID 或 Windows 图片缓存重新提供原文件、GIF/PNG 和 HTML 格式，移除白底位图。普通新复制不做转换。面板缩略图仍可能静止。

已有安装无需重装 Windhawk。另需 .NET Framework 4.8 开发包和 Windows 10/11 SDK。在仓库目录用当前用户的管理员 PowerShell 执行（路径替换为自己的便携版目录）：

```powershell
.\image-restore.ps1 -WindhawkRoot 'C:\Tools\Windhawk' -Action Install
# 单独停止并取消助手自启动；卸载主程序前也请先执行此命令
.\image-restore.ps1 -WindhawkRoot 'C:\Tools\Windhawk' -Action Stop
```

- 验收：在支持动图的输入框用 Win+V 选另一张图，再点旧 GIF，检查**第一次自动插入**的结果。单机已验证 QQ 透明 GIF；另按 Ctrl+V 不算这项验收。透明 PNG 尚未单独实机验证。
- 仅处理带历史标记、有单图 HTML 和可用原图的记录，单图最多 4 MiB。QQ 原图匹配盘符根目录下的 `QQ\Tencent Files` 标准子目录。只有位图的记录无法还原。只支持位图的应用可能无法粘贴，部分应用会插入文件。
- 助手登录任务为 `NativeClipboard256ImageRestore`。匹配的 QQ 原图另存为当前用户 DPAPI 加密副本，位于 `%LOCALAPPDATA%\NativeClipboard256\Images`，成功同步后清理移出历史的副本。无源文件时会写临时明文图片，下次剪贴板变化时尝试删除。异常退出或停止后可能留存，停止助手后可手动清理该目录。

## 兼容性与已知限制

- Windows 11 **x64**，Windhawk 便携版；开发验证使用 **Windhawk 1.7.3**。
- 持久化只接受下列 `cbdhsvc.dll` CodeView/RSDS 标识（包含 age）：

  ```text
  5253445316ae153426629bf57760fe374ef0b2e601000000
  ```

- DLL 不匹配时不安装持久化钩子，状态为 `UnsupportedBuild`；符号扩容部分也可能因版本变化而无法加载。Windows 更新后应重新检查状态，不能认为所有 Windows 11 版本均可使用。
- 部分图片或 HTML 资源可能引用来源软件的文件。已遇到过两条图片引用丢失，无法保证所有格式都是独立的完整备份；本地加密也不代表外部引用资源已被复制进存档。
- 本机测试通过了休眠恢复、剪贴板服务重建、后台退出自动恢复。**整机重启后的登录加载尚未实测。**
- 首次恢复会等待反序列化完成；耗时取决于记录大小，不宣称无延迟。不同系统上的行为未验证。

## 构建

1. 从 [Windhawk 官方发布页](https://github.com/ramensoftware/windhawk/releases/tag/v1.7.3) 准备专用的便携目录，包含 `windhawk.exe`、`windhawk.ini`、`Engine` 和 `Compiler`。不要与已有 Windhawk 模组共用目录。
2. 选择普通磁盘路径，例如 `C:\Tools\WindhawkClipboard`。避免 MSIX 应用的虚拟化目录；剪贴板服务必须能访问存档路径。
3. 下载本仓库源码，在普通 PowerShell 中执行：

   ```powershell
   .\build.ps1 -WindhawkRoot 'C:\Tools\WindhawkClipboard'
   ```

构建使用该便携目录自带的 Clang、C++/WinRT 头文件和 Windhawk 导入库，无需在线下载依赖。也可用 `-Compiler` 指定匹配的 Windhawk Clang 路径。

产物位于 `out`，其中 `clipboard-build-config.h` 写入本次选择的绝对运行路径，并带上匹配的编译器运行库供安装使用。**移动运行目录后需要重新构建。** 构建不会安装 DLL、改动服务或启动后台程序。

## 安装和停止

安装脚本要求一个全新的专用便携目录；它会为这个目录写入模组和引擎配置，并注册当前用户的登录任务：

```powershell
.\install.ps1 -WindhawkRoot 'C:\Tools\WindhawkClipboard'
```

如 PowerShell 脚本受本机策略阻止，请先阅读脚本，再按你的策略允许运行。安装后打开一次 Win+V 触发初始化。已运行的另一套同名监督任务需要先停止；脚本不会直接覆盖已有安装。

停止并移除登录任务，保留存档和安装文件：

```powershell
.\stop.ps1 -WindhawkRoot 'C:\Tools\WindhawkClipboard'
```

退出扩容后，Windows 会重新按默认限制处理后续历史。重新安装前请保留自己的 `AppData\PersistentHistory`。

## 检查运行状态

在运行目录检查：

| 位置 | 用途 |
| --- | --- |
| `AppData\PersistentHistory` | 本地加密存档；不要提交到 Git |
| `AppData\PersistenceStatus.ini` | 初始化状态；`StoredItems` 是初始化时数量 |
| `AppData\Supervisor.log` | 后台启动、退出、退出码，不记录复制内容 |
| 任务计划程序 `NativeClipboard256Supervisor` | 登录启动及监督程序自身失败后的重启 |

`State=Ready` 只能说明此前初始化过，不能单独证明进程现在仍运行；还需看任务、`windhawk.exe` 与日志。日常验收：先让记事本编辑区获得光标，按 Win+V 选择较早文字，再按 Ctrl+V，确认两次粘贴正常。

## 验证记录

2026-11-23 至 2026-12-09 的本机使用和检查：

- 隔离原生列表加入 270 条后保留最新 256 条，独立进程恢复成功。
- 测过文字、HTML、图片、固定/取消固定、删除/清空、存储错误路径。
- 用户实际确认原生面板与粘贴正常、休眠后较早记录仍在。
- 监督机制受控退出恢复检查中，恢复前后 256 条记录标识摘要一致。
- 12 月 5 日后台实际退出一次，日志显示约 1 秒后自动启动。退出码为 0，触发者未确认。
- 12 月 9 日原生列表与磁盘均为 256 条，记录标识完全一致；格式文件和当时的引用路径均存在。该检查没有逐条解密全部内容或模拟粘贴。

这些结果描述已测范围，不代表所有版本和所有格式都得到验证。此次公开版本只调整路径注入、默认值和发布脚本，**未替换原电脑正在运行的版本**；新构建的首次安装仍需自行验收。

## 源码与许可

扩容部分衍生自 [takattowo 的 Expanded Clipboard](https://github.com/ramensoftware/windhawk-mods/blob/main/mods/expanded-clipboard.wh.cpp)。本仓库增加本地持久化、监督程序、构建与安装脚本，采用 MIT；详见 [LICENSE](LICENSE) 和 [第三方说明](THIRD-PARTY-NOTICES.md)。

仓库只包含源码和文档；不包含实际剪贴板内容、存档、日志、恢复备份、Windows 系统 DLL 或 Windhawk 分发文件。
