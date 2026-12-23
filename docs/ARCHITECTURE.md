# 架构说明

**简体中文** | [English](ARCHITECTURE.en.md)

## 设计边界

本项目是一个 Windows Explorer `IContextMenu` Shell 扩展，设计目标为 Windows 7 SP1 及之后版本。COM DLL 负责上下文菜单生命周期；JSON 负责可变配置（`menu.json` 和 `registration.json` 都由 `third_party/nlohmann/json` 解析，UTF-8 编码、可带 BOM）；C++ 负责 Gate、Executor、Shell 目标识别和注册表生命周期。配置加载是 fail-closed 的：类型错误、未知 Gate/Executor、未知 `actionType`、重复 `id` 等会让整份配置失效并回退内置菜单。

## 运行时流程

```text
Explorer 调用 IShellExtInit::Initialize
  -> ContextBuilder 构建 MenuContext
     - 选中路径、文件名、扩展名、属性、ProgID
     - ShellTargetType：file / directory / directoryBackground / drive / fileSystemObject
  -> Gate 1：全局 extensionGates
  -> 逐项目标匹配和 Gate 2：itemGates
  -> candidateItems

Explorer 调用 IContextMenu::QueryContextMenu
  -> Gate 3：presentationGates
  -> Hidden 不插入，Disabled 插入但禁用，Enabled 正常插入
  -> 为 insertedItems 分配命令 ID
  -> IconProviderRegistry 按 SVG/BMP/default 加载图标

Explorer 调用 IContextMenu::InvokeCommand
  -> 根据命令 offset 或 verb/canonicalName 找到 insertedItem
  -> Disabled 项不执行
  -> ExecutorRegistry 按配置顺序执行动作
```

Gate 1 没有通过或没有候选项时，扩展返回 `E_FAIL`；Gate 3 只影响当前菜单项的最终显示状态。配置在进程内缓存，并按文件路径、大小和修改时间校验，文件变化后下次菜单请求自动重新加载；缓存访问有互斥保护；未知 Gate/Executor 名称会被拒绝并回退内置菜单，不会被当作“无过滤”放行。所有 COM 入口都有 `try/catch(...)` 防火墙，异常不会穿过 ABI 进入 Explorer。

## Shell 注册目标

注册配置位于 `config/registration.json`，由 `DllRegisterServer` 读取。目标映射如下：

| 抽象目标 | 注册位置 | 上下文识别 |
|----------|----------|------------|
| `file` | `*` | 仅文件 |
| `directory` | `Directory` | 仅目录 |
| `directoryBackground` | `Directory\\Background` | 无选中且存在当前目录 |
| `drive` | `Drive` | 单个盘符根目录，例如 `C:\\` |
| `fileSystemObject` | `AllFilesystemObjects` | 同时存在文件和目录的混合选择 |

`fileSystemObject` 的注册范围是 Windows Shell 的文件系统对象范围，但当前 Demo 菜单只在混合选择上下文显示，避免与单文件 `-F` 和单目录 `-D` 重复。

注册流程：

1. 读取并严格校验 `registration.json`。配置无效时直接失败，**不修改注册表**，已有安装保持可用。
2. 注册 COM `InprocServer32`。
3. 注册配置中的目标；任一目标失败时清理本次涉及的注册（移除全部已配置目标及 `InprocServer32` 项，这是全量清理，不恢复注册前的旧状态）。
4. 清理已知但未启用的旧目标；清理失败时保留当前注册并记录日志。
5. 发送 `SHChangeNotify(SHCNE_ASSOCCHANGED, ...)` 通知 Shell 刷新关联。
6. 卸载时清理所有已知目标和本项目 CLSID，目标不存在视为成功，并发送同样的通知。

缺失 `registration.json` 时默认注册 `file`；存在但无效时注册失败，不静默降级。配置目标必须唯一且属于校验脚本允许的目标集合。

## MenuContext 与目标分类

`ContextBuilder` 每次右键只构建一次 `MenuContext`。选择对象包含完整路径、文件名、扩展名、目录标记和文件属性。

- 无选中且有 `folderPath`：`DirectoryBackground`
- 仅目录选择：`Directory`；单个盘符根目录进一步识别为 `Drive`
- 同时有文件和目录：`FileSystemObject`
- 其余文件选择：`File`

Gate 和 Executor 只读取已构建的 `MenuContext`，不应在 Gate 内重复访问文件系统。

## 配置模型

根级链可以被菜单项覆盖：菜单项显式配置的链**整体替换**根级默认链（而不是追加）；根级默认链只在配置缺失或为空时生效：

```json
{
  "schemaVersion": 1,
  "extensionGates": ["extensionPass"],
  "itemGates": ["jsonFilter"],
  "presentationGates": ["presentationPass"],
  "executors": ["messageBox"],
  "menuItems": [
    {
      "id": "example",
      "label": "&Example",
      "verb": "example",
      "targets": ["file"],
      "icon": "icons/example.svg",
      "actionType": "messageBox",
      "actionTitle": "Example",
      "actionTemplate": "Selected: %N"
    }
  ]
}
```

`schemaVersion` 可选，当前只接受 `1`。解析后还会做严格校验：字段类型、必填字段、Shell 目标、Gate/Executor 名称、`actionType`、重复 `id`、`launch` 的 `actionCommand`。任一校验失败都会让整份文档失效并回退内置菜单，避免“部分配置生效”导致过滤条件被静默放宽。

菜单项目标先于 Gate 和选择过滤执行。目标为空时保持兼容行为，由 `filesOnly`、`foldersOnly` 和扩展名等过滤条件决定。

动作支持：

- `messageBox`：展开占位符后显示 MessageBox。
- `launch`：展开占位符后启动命令行。启动前显式解析可执行文件：带引号的绝对路径原样使用，不带引号且含空格的绝对路径按 CreateProcess 规则渐进匹配，裸命令名只在系统目录和 PATH 绝对项中搜索（不搜索当前目录）；带引号或不带引号的相对可执行路径都会被拒绝，解析失败记录日志并拒绝启动。启动时用解析出的完整路径重新拼接带引号的 `lpCommandLine`，避免未加引号 exe 导致子进程 `argv` 错位。

占位符：`%1` 为第一个完整路径，`%*` 为所有路径，`%D` 为父目录，`%N` 为第一个对象或当前目录的名称。展开为单趟扫描，替换结果不会被重新解析，替换值中的 `%1`、`%N` 等 token 不会被再次展开。`%D` 由动态 `std::wstring` 计算，不受 `MAX_PATH` 限制。

长路径：`DragQueryFileW` 用两次调用获取实际长度；目录背景优先使用 `SHGetPathFromIDListEx`；文件属性读取在普通路径失败时会尝试 `\\?\` 扩展路径。真正超过 `MAX_PATH` 的路径仍要求系统 long path 策略和 long-path-aware 的 Explorer；否则 Shell 不会传递该类路径。

## Gate 与 Executor 扩展

Gate 分为三类：

| 类型 | 接口 | 时机 | 结果 |
|------|------|------|------|
| Extension | `IExtensionGate` | Initialize | 允许或拒绝扩展参与 |
| Item | `IMenuItemGate` | Initialize | 进入或排除候选菜单项 |
| Presentation | `IMenuItemPresentationGate` | QueryContextMenu | Hidden、Disabled 或 Enabled |

Extension/Item 链按 AND 语义求值；Presentation 状态按 Hidden 优先于 Disabled，Disabled 优先于 Enabled 的规则合并。

新增 Gate：在 `src/gates/` 实现接口，并在 `GateRegistry::RegisterBuiltInGates` 注册名称。新增 Executor：在 `src/actions/` 实现 `IActionExecutor`，并在 `ExecutorRegistry::RegisterBuiltInExecutors` 注册名称。

## 并发与缓存

`GateRegistry`、`ExecutorRegistry`、`IconProviderRegistry` 在首次使用时一次性构造，之后只读；使用 function-local static 保证初始化线程安全。`MenuConfig` 的进程级缓存由互斥量保护，缓存键包含文件路径、大小和修改时间，`menu.json` 变化后自动重新解析；`IconProviderRegistry` 的图标缓存同样由互斥量保护并设有容量上限，缓存键包含图标 spec、DPI、模块和图标文件时间戳；`DpiProvider` 和 `OsVersion` 的缓存也使用线程安全的一次性初始化。Explorer 的多个 UI 线程不会同时写入 `std::map`/`std::wstring` 缓存。

## 图标加载

`IconProviderRegistry` 按提供器链处理 `icon`：

1. SVG：`SvgIconProvider` 使用 NanoSVG 读取 DLL 目录相对路径并按 DPI 栅格化。
2. BMP：`BitmapFileIconProvider` 加载位图文件。
3. 空图标或失败回退：`DefaultResourceIconProvider` 使用资源位图。

成功加载的图标按图标 spec、DPI、模块和源文件时间戳缓存，命中时返回位图副本；调用方可以安全释放自己持有的 `HBITMAP`。

Demo 的 `file-F.svg`、`directory-D.svg`、`directoryBackground-DB.svg`、`drive-DR.svg`、`fileSystemObject-FS.svg` 都是独立 SVG，不应把它们硬编码进 C++。

## 源码布局

```text
src/extension/  COM DLL 入口、ClassFactory、FileContextMenuExt、ComGuard
src/context/   MenuContext、ContextBuilder、ShellTargetType
src/gates/     Gate 接口、注册表、内置 Gate
src/actions/   Executor 接口、注册表、动作实现
src/icons/     SVG/BMP/default 图标提供器
src/menu/      配置解析、过滤、菜单插入和命令执行
src/registry/  COM/Shell 注册表辅助和注册配置解析
config/        menu.json、registration.json、icons/
tools/         构建辅助、register.ps1、BAT 模板、配置校验
scripts/       内置 RepoRules 检查器
tests/         CTest 单元测试（编译真实源码）
third_party/   第三方库（nlohmann/json）
```

## 二次开发流程

1. 修改 `config/menu.json` 或 `config/registration.json`。
2. 新增 C++ Gate、Executor 或 Shell target 时同步更新 `CMakeLists.txt`、配置校验和文档。
3. 构建 Release，运行 ctest 单元测试和 `python tools/validate_menu_json.py`。
4. 使用输出目录的 `register.bat` 重新注册。
5. 在文件、目录、目录背景、驱动器和混合选择场景逐项验证。

## 验证清单

### 自动化

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DSHELLEXT_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
python tools/validate_menu_json.py
python scripts/repo_rules.py check --config repo-rules.json
python scripts/format_source.py --check
git -c core.whitespace=cr-at-eol diff --check
```

CI 在 push/PR 时执行 Release 构建、单元测试（ctest）和菜单配置校验；hygiene workflow 另外执行仓库规则检查、用 clang-format 20.1.8 检查手写 C/C++ 格式，并对比上游 RepoRules 校验内置检查器副本是否最新。当前 CTest 覆盖：COM 异常边界、配置严格解析与缓存失效、占位符与路径辅助函数（含长路径 `%D` 和尾随反斜杠转义）、上下文构建、注册配置解析、注册事务回滚与幂等清理（使用一次性 HKCU 子树）、launch 参数保留与相对路径拒绝、Gate 与 Executor 链语义、`JsonFilterGate` 过滤矩阵、`QueryContextMenu` 插入行为和 `InvokeCommand` 分派（Unicode/ANSI 动词与命令偏移）。手写 C/C++ 遵守根目录 `.clang-format`、`.editorconfig` 及 `AGENTS.md` 中的规则。

### 手动

| 场景 | 预期 |
|------|------|
| 文件右键 | 只显示文件目标菜单，如 `Demo -F` |
| 文件夹右键 | 显示 `Demo -D` |
| 文件夹背景右键 | 显示 `Demo -DB` |
| 驱动器根目录右键 | 显示 `Demo -DR` |
| 文件与目录混选 | 显示 `Demo -FS` |
| MessageBox | `%N` 显示名称，不包含父路径 |
| 超长路径（>260 字符） | 菜单正常，`%1`/`%*`/`%N`/`%D` 展开完整；需系统 long path 策略 + long-path-aware Explorer |
| 注册后菜单 | 无需重启 Explorer，`SHChangeNotify` 生效 |
| 无效 `registration.json` | 注册失败，已有安装不被破坏 |
| 32 位 DLL | 脚本使用 `SysWOW64\regsvr32.exe` |
| 只读/临时目录 | 对应 Gate 按配置隐藏或禁用 |
| 高 DPI | SVG 图标清晰，菜单布局不抖动 |
| 卸载后注册表 | 本项目目标和 CLSID 清理完整 |

## 平台和安全边界

- DLL 位数必须匹配 Explorer；注册脚本按 PE 位数选择 `System32`/`SysWOW64`。
- 注册和卸载需要管理员权限。
- 注册表操作只删除本项目 CLSID 对应键；无效配置不会先删除已有 CLSID。
- Gate 不应执行扫描磁盘、网络访问等重 IO。
- DLL 静态链接 MSVC CRT，目标机不需要额外 VC++ 运行库。
- Win7 支持在发布前必须通过虚拟机回归；VS 2026 工具链/静态 CRT 的 Win7 兼容性需单独确认。
