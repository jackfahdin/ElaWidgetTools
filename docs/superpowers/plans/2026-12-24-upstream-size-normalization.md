# 上游控件尺寸归一化同步实现计划

> **面向 AI 代理的工作者：** 必需子技能：使用 subagent-driven-development（推荐）或 executing-plans 逐任务实现此计划。步骤使用复选框（`- [x]`）语法来跟踪进度。

**目标：** 完整整合上游 `d489319`，统一控件尺寸并更新弹层与布局，保留本地扩展能力。

**架构：** 以 `18a9bda..d489319` 为唯一上游差异来源，按文件应用无冲突补丁，对手工维护文件逐段移植。建议框的搜索状态机与弹层显示分离，仅替换显示层动画和定位。

**技术栈：** C++17、Qt 6.12 Widgets、CMake、QtTest。

**规格：** `docs/superpowers/specs/2026-12-24-upstream-size-normalization-design.md`

## 全局约束

- 最低 Qt 版本为 6.12.0，使用 C++17。
- 常规单行控件高度为 32，普通列表和菜单行高为 35，单位为 Qt 逻辑像素。
- 不覆盖本地异步搜索、无障碍、主题、平台和示例扩展代码。
- 不新增依赖，不修改版本号或发布标签。

## 审查重点（Review Focus）

- 搜索框靠近窗口底边或顶边：弹层必须落在可用空间内，隐藏后模型清空。
- 异步结果在弹层关闭或搜索框销毁后到达：不得重新打开弹层或访问失效对象。
- 开关高度变为 32 后：轨道仍高 22，鼠标、键盘、焦点环和无障碍行为不变。
- 标题栏设置为 0、30、45 和更大高度：内部按钮高度随标题栏调整且最大为 32，自定义区域行为不变。
- 无父窗口菜单由关联工具按钮触发：动画方向仍以真实触发按钮为基准。

---

### 任务 1：尺寸基线与基础控件

**文件：**
- 修改：`ElaWidgetTools/ElaWidgetToolsDef.h`
- 修改：上游提交涉及的按钮、输入、选择、列表、树、菜单和导航源码
- 测试：`tests/tst_upstream.cpp`、`tests/tst_controls.cpp`

- [x] 在 `tst_upstream.cpp` 增加 `defaultControlAndListSizes`，断言单行控件高度为 32，菜单和表格默认行高为 35。
- [x] 将开关半径测试的轨道高度改为 `qMin(22, toggle.height())`，新增 `switchUsesCenteredTrackInsideControlHeight`，断言控件高 32 且动画圆心范围仍按 22 计算。
- [x] 运行 `xvfb-run -a build/local-linux-debug/tests/tst_upstream defaultControlAndListSizes` 和对应 controls 用例，确认新断言失败。
- [x] 添加 `ElaWidgetToolsSize::DefaultControlHeight` 和 `DefaultListItemHeight`，移植基础控件尺寸和工具按钮图标缩放改动。
- [x] 运行 controls、upstream 回归并确认通过。

### 任务 2：日历、颜色、对话框和卡片布局

**文件：**
- 修改：上游提交涉及的 `ElaCalendar*`、`ElaColorDialog*`、`ElaContentDialog.cpp`、`ElaKeyBinder*`、`ElaMessageBar*`、`ElaPopularCard*`、`ElaRollerPicker*`、`ElaTeachingTip.cpp`
- 测试：`tests/tst_upstream.cpp`

- [x] 增加 `keyBinderAndDialogLayoutsUseContentHints`，验证快捷键绑定容器具有正的 `sizeHint()` 且不再固定为 140 高，颜色对话框尺寸不小于 600 宽且内容布局有效。
- [x] 运行该用例确认旧实现失败。
- [x] 移植动态尺寸、按钮区、日历头部和滚动选择器布局改动，保留本地可访问名称与主题刷新。
- [x] 运行 upstream、controls、theme 回归并确认通过。

### 任务 3：标题栏和菜单触发源

**文件：**
- 修改：`ElaWidgetTools/ElaAppBar.cpp`、`ElaWidgetTools/private/ElaMenuPrivate.cpp`
- 测试：`tests/tst_appbar.cpp`、`tests/tst_upstream.cpp`

- [x] 在 appbar 测试增加内部按钮高度随 `setAppBarHeight()` 变化的断言，同时保留独立标题栏默认 45 高的本地约定。
- [x] 为关联但无父窗口的工具按钮菜单增加触发源回归，运行并确认旧实现失败。
- [x] 移植标题栏按钮高度联动和菜单关联控件识别，保留平台分支和标题布局。
- [x] 运行 appbar、theme、upstream 回归并确认通过。

### 任务 4：建议框弹层整合

**文件：**
- 修改：`ElaWidgetTools/ElaSuggestBox.cpp`
- 修改：`ElaWidgetTools/private/ElaSuggestBoxPrivate.{h,cpp}`
- 修改：`ElaWidgetTools/Development/ElaSuggestBoxSearchViewContainer.{h,cpp}`、`ElaSuggestDelegate.cpp`、`ElaSuggestModel.{h,cpp}`
- 测试：`tests/tst_suggest.cpp`

- [x] 增加 `popupRepositionsAboveAndClearsOnHide` 与 `popupTracksHostWindow`，覆盖上下空间选择、窗口隐藏清空模型及搜索框销毁。
- [x] 运行新增用例确认旧弹层实现失败。
- [x] 移植 `QVariantAnimation` 揭示动画、裁剪、阴影区域和自动翻转定位；保留 `_cancelRequest()`、请求编号、防抖、键盘事件与现有信号。
- [x] 运行完整 suggest 测试，确认异步和键盘用例全部通过。

### 任务 5：示例、文档和交付验证

**文件：**
- 修改：上游提交涉及的 `ElaWidgetToolsExample` 文件
- 修改：`README.md`、`docs/upstream-sync.md`、`docs/testing.md`
- 创建：无额外产品文件

- [x] 移植示例尺寸和文案调整，将同步起点更新为 `d4893194681999b76f03769ff5e49ffd8d17469c`，记录本地保留差异和新增回归。
- [x] 运行格式检查及 Linux Debug、Release、静态库构建和全部 QtTest。
- [x] 运行动态/静态安装消费与示例启动退出检查。
- [x] 检查 `git diff 18a9bda..d489319` 的每个文件均有对应处理，检查工作区并清理本次生成的临时产物。
