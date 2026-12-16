# 效果控制台源码

## 1.5.85 · 平滑小字和细线图标

[下载 Windows x64 安装包](https://github.com/Deng-pro-mex/xfx-effect-console/releases/download/effect-console-v1.5.85/EffectConsoleInstaller-1.5.85.exe) · [版本说明](https://github.com/Deng-pro-mex/xfx-effect-console/releases/tag/effect-console-v1.5.85) · [源码包](https://github.com/Deng-pro-mex/xfx-effect-console/releases/download/effect-console-v1.5.85/EffectConsole-1.5.85-source.zip) · [SHA-256 校验清单](https://github.com/Deng-pro-mex/xfx-effect-console/releases/download/effect-console-v1.5.85/SHA256SUMS.txt)

请先保存工程、退出 After Effects，再运行安装包。升级保留个人配置和词库。首次安装默认按 Ctrl+空格打开，升级后仍使用原快捷键。

**显示**优先使用本机已有的 Noto Sans SC 常规体，没有时使用微软雅黑 UI。不下载、不安装字体，也不修改 Windows 字体设置。面板标签、搜索结果和下拉选项使用 DirectWrite 灰度抗锯齿；输入框保留系统的光标、选区和输入法。图标改用 1.125 逻辑像素的细线，点击范围不变。

**首页**把 1–9 缩为第一排左上角的小号数字。效果名称和图层样式字号不变。按住 Tab 临时查看最近使用，松开恢复原绑定。

**搜索和筛选**只显示结果，空结果也不显示三排按钮。1–9 对应可见结果，当前行右侧显示置顶、收藏和加号。点击加号可填入第一排的下一个空位；要选位置，按住结果拖动，快捷栏会临时出现。松手完成绑定，按 Esc 取消。清空搜索并切回「全部」可返回首页。

在 AE 时间线选层后，回到首页点「投影」「描边」等九个文字按钮。悬停可查全名。样式不占用数字键。详见[图层样式](LAYER-STYLES.md)。

**设置**从右上角的滑杆图标打开。点「返回」或按 Esc 回到之前的搜索位置。

- **常规**：用「面板快捷键」打开或收起控制台。在「快捷栏布局」里选单排或双排；切到单排不会清空第二排。「数字键用途」只影响搜索结果：用 1–9 按可见编号应用，或直接输入数字。小键盘始终输入数字。
- 用「输入法切换」设置打开、关闭面板时的输入法；「面板主题」可跟随 AE，或固定为浅色、深色。在「切换窗口时」选择自动收起或保持打开。确认选择即保存；只打开页面不改配置。
- **管理与更新**：刷新索引、编辑译名、导入或导出个人配置、导出日志、检查更新。版本号在右下角。GitHub 图标只打开项目发布页，不安装更新。图标来自 [GitHub Primer Octicons](https://github.com/primer/octicons/blob/main/icons/mark-github-24.svg)。

焦点在页签时，按 ← / → 切页。Tab / Shift+Tab 在可见且可用的项目间移动。下拉框按 Enter 展开或确认，Esc 先取消未确认的选择。Ctrl+F 回到搜索并选中搜索词。搜索页的 Tab 仍切换筛选。

本版通过独立窗口与模拟宿主测试，已核对 AE 2025 的安装文件。未在真实 AE 工程中验证显示和图层操作。

### 连续操作

- 选完筛选或点完设置后，可接着输入。鼠标点过结果，再粘贴也会回到搜索框。只改变搜索词大小写且结果完全相同时，不重画整列。
- 连续应用时，成功后自动选中上一次搜索词。直接打字能换词；如果已经开始输入新词，就保留新词和光标。
- 工具栏会等 AE 实际执行再反馈，区分成功、部分完成和失败。队列满时拒绝新请求，保留已经接受的操作。
- AE 对话框未关闭、输入法仍在组词、正在拖动或选槽时先等待。收到已执行的结果后不因错误文本再次应用。
- 切到其他应用后，即使 AE 刚好处理完，控制台也不会跳回来抢输入。回到 AE 后用原快捷键再次打开。
- AE 确实有对话框时继续等待；没有对话框、脚本服务却连续 20 秒不可用时，报告本次未执行，不在恢复后补跑。

### 快捷操作（包含 1.5.76 未单独发布的改进）

- 输入中文、拼音、英文或 matchName。↑↓ 选结果，PgUp / PgDn 翻页，光标留在搜索框；Ctrl+F 选中搜索词。Tab / Shift+Tab 正反切换全部、效果、预设、收藏、最近。
- 按 Enter 应用高亮项，成功后继续搜索。滚动会把高亮留在可见区；若高亮已在屏幕外，第一次 Enter 只定位，第二次才应用。输入法组词期间不截获确认键。
- 打开首页，第一排第一格默认高亮。按 `Enter` 应用，按一次 `↓` 到第二排同列，`←`、`→` 移动，`↑` 回第一排。方向选择后按 `Esc` 回到输入框。无需先点击即可打字搜索。
- 在首页按主键盘 `1–9` 直接选第一排；切到搜索或筛选列表后，同一组数字只对应当前完整可见的结果，最多九项，滚动后重新编号。没有结果、编号不存在或正在中文组词时不触发首页。按住数字只执行一次。
- 在首页短按 `Tab` 切换筛选。按住约 250 毫秒，临时显示最近成功用过的效果或预设，去重并跳过已失效项。两排最多 18 个，隐藏第二排时显示 9 个。按住时可点击、按 `1–9` 选第一排，或用方向键和 `Enter`。松开只恢复原快捷栏和选中位置，不应用、不改绑定。
- 用小键盘输入数字。没有小键盘时，点击搜索框或按 `Ctrl+F` 可从首位输入数字，例如 `3D`。按 `↑↓` 回到选择；常搜带数字的名称可将「数字键用途」改为「输入数字」。
- 点击空槽，或按住 Shift 点击已有槽位，进入绑定。已有可见结果时按 Enter 确认，或直接打字另搜。绑定只写槽位，不向图层应用。也可直接拖放结果。
- Esc 先取消当前操作，再依次返回搜索、清空搜索词、退出筛选、关窗。取消或确认绑定后恢复搜索位置。

### 性能复测

用 `scripts/run-native-ui-tests.ps1 -Background -Check --search-throughput` 测 1,203 项实库输入，`--preset-throughput` 测合成 10,000 项预设的收窄与回删。两项各预热 6 次、采样 60 次，分别报告同步编辑耗时与消息泵、绘制、GdiFlush 完成耗时。`--search-navigation` 检查所见即所选、空槽绑定、输入法与搜索现场恢复。以上是独立原生窗口测试，不含 AE 宿主及实际显示延时。

用 `--continuous-workflow` 检查连续应用、中文组词、队列、脚本回退与焦点，`--owned-combo` 核对下拉选择的事件顺序，`--recent-survives` 验证关闭并重建窗口后的最近记录。测试使用真实 Windows 控件和模拟宿主，不是对用户工程的操作。

退出 AE 后，可用 `--preferences` 检查设置导航、开关、旧配置和写入失败。用 `--home-navigation` 检查首格、两排、长按 Tab、可见编号、松开和失焦。连续操作测试示例： `powershell.exe -NoProfile -File scripts/run-native-ui-tests.ps1 -Background -Check --continuous-workflow`。此模式只接受指定的独立测试，使用从不切到前台的独立窗口环境；未支持的用例或隔离失败直接退出，不回退到当前桌面。系统输入法和实际 AE 工程仍需单独验收。

## 历史维护说明

源码版本标识见 [VERSION](VERSION)。1.5.71被用户反馈打开及各界面频繁停顿，实机体验未通过；1.5.72针对搜索、绘制资源、ScriptUI桥接、日志及idle/IME生命周期优化，并将设置控件改为首次进入时创建。原37项质量门保留，再加首次打开设置50ms门，不能仅把初始化卡顿挪到预热。实际安装、全部失败/通过记录和未验证范围见[项目记录](projects/效果控制台/续装与并行AE授权-20261118.md)。用户明确授权后可带-AllowRunningAE构建/安装；默认保护仍保留，不关闭AE、不操作工程、不绕过系统文件锁；运行中仅更新磁盘文件，下次手动重启AE生效，不是热更新。以下旧版本段落仅作历史记录。

这是 Windows x64 原生插件、安装器、卸载器和测试的可审查源码。技术文件名 XFXNativeConsole 与个人配置目录保持兼容，用户看到的名称为“效果控制台”。本地维护版与GitHub已公开的1.0.19区分，不自动提交或发布。

在1.0.22＋输入修复的基础上，1.0.24仅将快捷槽子菜单变为各行右侧的绑定/备注/清空图标，删除执行菜单，并清理82条重复英文译名及恢复原生中文显示。**首页布局、筛选下拉和执行快捷键保持原样**；被撤回的1.0.23首页改版不回归。见 [本轮范围](MENU-LABELS.md) 与 [历史输入修复](INPUT-FIX.md)。

1.0.25额外仅修正筛选文字＋箭头整体居中，以及筛选改变列表高度时父窗口未完整重绘导致的底部残影/漏背景；不改首页布局或快捷槽行为。见 [绘制修复](PAINT-FIX.md)。

1.0.26针对用户从AE“窗口”菜单打开面板时报告的第226行“应为:”错误，将图标颜色的嵌套条件表达式改为等价显式if/else，不改原生AEX或UI布局。28项ScriptUI模拟回归通过；模拟运行于Node/V8，不等于Adobe解析器测试。更新安装后用户已重开AE并确认“窗口”菜单能正常打开、没有再报错。只读编译probe未运行，未声称已自动捕获旧表达式在Adobe解析器中的根因。

1.0.27保留上述1.0.26补丁，修复相机/灯光图层抓取错误项目选项、无用ICC profile门禁；保存后检查用户目标PNG可解码，搜索控制台相机明确弹出成功路径或失败原因。已复现分支缺陷不等于已确认用户当次宿主根因。另加入正式Release更新：仅新版出现双入口更新按钮，下载校验后显式交互安装，AE需自行保存退出；不自动发布。见 [更新协议](UPDATES.md)。

1.0.28依据用户真实截图“已打开工程仍报请先打开工程”继续修正：原生相机按钮只排队，先在AE Idle选保存路径、返回宿主后下一次Idle才渲染；深度改为读取NewFromItem创建选项的GetWorldType，不再依赖独立ProjectH非空。设置区常驻“检查更新”，发现新版显示“更新至 x.x.x”。保留1.0.26/27全部补丁，真实宿主效果仍待用户重开验证；不以FakeHost通过宣称宿主根因完全证实。

## 参数翻译的历史状态

后续开发已按用户决定移除“参数中文对照”及离线参数翻译模块，**特效名称译名保留**。旧版[参数说明](PARAMETER-REFERENCE.md)属于历史材料，不是当前功能或当前安装承诺。本轮交互修复不会恢复该模块。

## 构建依赖

- Windows x64、Windows PowerShell 5.1 或 PowerShell 7；本次使用 5.1 验证。
- Visual Studio 2022 Build Tools：MSVC v143（本轮 14.44.35207）及 Windows SDK 10.0.26100.0。脚本固定该已验证版本的工具路径；若使用其他版本需调整脚本中的路径。
- 自行从 Adobe 获取 After Effects SDK（本轮使用 25.6），解压到 vendor/ae-sdk，使 Examples/Headers/AEConfig.h 存在。SDK 和参考软件安装器不随源码分发。

源码 ZIP 和 Git 源文件统一使用 LF 换行，保留 UTF-8 BOM（适用的 PowerShell 脚本）；`SOURCE-SHA256SUMS.txt` 不依赖 Windows 的 CRLF 检出设置。打包脚本从 `VERSION` 读取版本号，并拒绝覆盖既有导出目录或压缩包。

## 编译

在本目录打开 PowerShell：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/build-effect-console-release.ps1
```

输出 artifacts/native-plugin/AEGP/XFXNativeConsole.aex、installer/XFXNativeConsoleInstaller.exe 和 installer/EffectConsoleUninstaller.exe。构建过程只编译、打包和校验，不安装到真实 AE。

## 测试

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/test-native-installer-cpp.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/test-native-installer.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/test-effect-console-lifecycle.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/run-native-core-tests.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/run-console-support-tests.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File scripts/run-native-ui-tests.ps1
node scripts/scriptui-toolbar-tests.cjs
node scripts/effect-inventory-tests.cjs
node scripts/audit-effect-translations-tests.cjs
node scripts/generate-effect-translations-tests.cjs
node scripts/generate-effect-translations.cjs --check
```

Node 用于工具栏、诊断脚本和词典生成器测试，最终用户不需要。生命周期测试使用临时目录和复制的 PING 伪 AE，不结束真实 AE；测试入口 EXE 仅将 UAC 清单改为 asInvoker，并写入 artifacts/installer-entry-tests。发行 EXE 始终要求管理员权限。

## 译名覆盖核对

在 AE 中通过“文件 → 脚本 → 运行脚本文件”运行 `scripts/export-effect-inventory.jsx`，只读导出已注册效果到 `artifacts/effect-inventory/ae-effects.json`，不修改工程。脚本写入权限未开启时会报告错误，不自动更改首选项。

```powershell
node scripts/audit-effect-translations.cjs artifacts/effect-inventory/ae-effects.json installer/XFXNativeConsole.aliases.tsv
```

1.0.20 已按实际导出的1,401项清单补齐原先906项缺失中文标签；其中3项功能/身份待确认，明确标注，不编造译名功能。统计仅限这份本机清单，非所有厂商/版本全覆盖，也不翻译效果参数面板。详细范围、未决项与回归见 [中文标签覆盖说明](LOCALIZATION.md)。

编辑TSV后运行 `node scripts/generate-effect-translations.cjs`，用 `--check` 检查编译内置表一致性。用户词库优先级保持不变；审计不读取个人词库，系列分类仍为启发式。

## 图层样式快捷按钮

1.0.22 在原快捷栏/结果区域下新增独立一排9种AE原生图层样式按钮，**不进入搜索，不占用原1–9快捷槽**。点击对所选图层添加/启用；已有样式保留参数，锁定/不兼容层报告错误，父样式组总开关关闭时提示用户处理，不擅自打开其他样式。九种已在AE25.4x86实际测试：两层初次添加、重复与关闭后重启均通过，测试自有资源已清理，项目项14→14。操作、Undo/选择恢复与跨版本限制见 [图层样式说明](LAYER-STYLES.md)。

## 默认效果目录校验

1.0.21 修复已注册条目全部进入搜索的问题：按宿主精确 `_Obsolete` 与空分类/无效元数据排除隐藏旧项和内部辅助注册，不按显示名合并效果，不误删 `BCC Obsolete` 或中文“过时”分类。真实1,401项快照的默认目录为1,203项，原68组同名冲突消失；这不是逐项添加/授权/渲染验收。应用时重新检查当前注册目录和每个图层的可添加性，缓存/快捷槽旧项不会静默替换成同名效果。详见 [目录策略与验证边界](CATALOG.md)。

```powershell
node scripts/audit-effect-catalog.cjs artifacts/effect-inventory/ae-effects.json
node scripts/effect-catalog-tests.cjs
node scripts/effect-availability-tests.cjs
```

真实可添加性探针仅在现有图层上调用 `canAddProperty`，不新增或应用效果。解除AE模式对话框阻塞后，已取得普通AV图层的1,401项报告，全部返回允许；当前默认目录1,204项且同名冲突为0（新增Bokeh/临时伪效果退出导致与历史夹具相差1项）。`canAddProperty`不等于实际应用、授权或渲染验证，不能声称所有插件可用；详见CATALOG.md的上下文与限制。

## 目录

- native/plugin 与 native/src：AE 入口、Win32 界面、搜索、设置、图片和桥接实现。
- native/tests、installer/tests：测试源码。
- installer：安装/卸载共用 C++ 源码、资源、清单、词库和 JSX 工具栏。内部 JSX 源文件保留旧名，安装目标为 效果控制台.jsx。
- scripts：构建、测试、源码打包与安全安装脚本。
- vendor/zlib-inflate、native/src/data：随附第三方来源与许可。vendor/ae-sdk 仅包含获取说明。

本仓库未为自有代码声明开源许可证；上传源码不表示额外授予许可。第三方内容遵循其随附许可。测试范围和限制见[发布说明](https://github.com/Deng-pro-mex/xfx-effect-console/releases/tag/effect-console-v1.5.85)。
