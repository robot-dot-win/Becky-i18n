[English](LANG_PACK.md) ｜ [简体中文](LANG_PACK.zh-CN.md) ｜ [日本語](LANG_PACK.ja.md)

# 语言包编写规范（面向语言翻译贡献者）

为 Becky! 添加一门新语言**不需要任何编程基础**。你只需复制 `PlugIns\locale\` 目录下的 `en_US.json`，将其重命名为目标语言代码（例如 `cs_CZ.json`、`sv_SE.json`），然后翻译其中的 `dst`、`replace`、`hint_dst` 与 `tooltip_dst` 等字段即可：`dst` 用于菜单与控件的精确文本，`replace` 用于正则规则的替换串，`hint_dst` 是状态栏帮助文字，`tooltip_dst` 是工具栏按钮的悬停提示。

## 1. 文件命名、编码与顶层结构

* **文件命名**：`<locale_id>.json`。其中 `<locale_id>` 必须符合安全白名单正则 `^[A-Za-z0-9_-]{1,32}$`（如 `en_US`、`zh_CN`、`fr_FR`）。
* **文件编码**：必须保存为 **无 BOM 的 UTF-8（UTF-8 without BOM）**。
* **内联注释（`__COMMENT__`）**：标准 JSON 不支持 `//` 或 `/* */` 注释。如需为翻译人员留下备注或注意事项，可以在任意 JSON 对象节点中添加 `"__COMMENT__"` 字符串字段。运行期解析器会安全忽略 `"__COMMENT__"` 等未知元数据键：

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 1101,
  "translate": false,
  "__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
  "column_data": [ ... ]
}
```

* **顶层键结构**：每个语言 JSON 文件固定由五个顶层对象组成：
  1. `"meta"`：语言包元数据及快捷键助记符（`&`）排版规则。
  2. `"menus"`：顶层菜单定义，分为 `"popups"`（弹出子菜单树）和 `"commands"`（全局命令池）。
  3. `"windows"`：顶层应用窗口树（`Main`、`Compose`、`Address Book`），运行期按 `class_name` 匹配。
  4. `"dialogs"`：通用对话框树（`General Setup`、`Mailbox Setup` 等），运行期按 `match.title` 匹配。
  5. `"message_boxes"`：消息框翻译规则，运行期按 `match.message` 匹配。

```json
{
  "meta": { ... },
  "menus": {
    "popups": { ... },
    "commands": [ ... ]
  },
  "windows": {
    "Main": { ... },
    "Compose": { ... },
    "Address Book": { ... }
  },
  "dialogs": {
    "General Setup": { ... },
    "Mailbox Setup": { ... }
  },
  "message_boxes": []
}
```

> **语义键说明**：`"windows"` 与 `"dialogs"` 下的键名（如 `"Main"`、`"Compose"`、`"General Setup"`、`"Mailbox Setup"`）仅作为便于人类阅读的语义标签，不参与运行期匹配。真实的 Win32 窗口类名写在 `"class_name"` 字段中，标题匹配规则配置在 `"match.title"` 中。

## 2. 元数据（`meta`）与快捷键助记符（`&`）契约

```json
"meta": {
  "locale": "zh_CN",
  "name": "简体中文 (zh_CN)",
  "access_key": "$1(&2)$3",
  "version": "1.1.2",
  "author": "Martin Young"
}
```

| 字段名 | 类型 | 说明 |
| :--- | :--- | :--- |
| `locale` | `string` | 与文件名一致的唯一语言标识（如 `"zh_CN"`）。 |
| `name` | `string` | 在 **UI Language** 语言选择下拉框及插件 **About** 窗口中展示的名称（如 `"简体中文 (zh_CN)"`）。 |
| `access_key` | `string` | 快捷键助记符（`&`）处理模式：可设为 `"as_is"`，或使用包含 `$1`、`&2`、`$3` 的匹配模式模板。 |
| `version` | `string` | 语言文件版本号（如 `"1.1.2"`）。 |
| `author` | `string` | 语言包作者或维护者署名。 |

### 原文 `src` 字符串的规范化

在语言文件中，所有菜单项及支持助记符控件的 `src` 原文均按严格顺序进行**规范化处理**：

1. **先循环剥离尾部（直至尾部无匹配项）**：
   * 去除末尾的 ASCII 空格（`0x20`）。
   * 剥离末尾的省略号（`...`，三个半角句点）或半角冒号（`:`）。
   * **仅当**末尾为带 `&` 的括号助记符 `(&X)` 时才予以剥离（因此不含 `&` 的普通括号，如 `View Memo(D)`，会被完整保留）。
2. **处理和号（`&`）**：删除单个助记符 `&`，并将用于转义字面量 `&` 的双和号 `&&` 折叠还原为单个 `"&"`。
3. **修剪两端空格**：去除结果首尾的 ASCII 空格（`0x20`）。

### 运行期对译文 `dst` 的处理规则（`as_is` 模式 vs. 模板匹配模式）

`locale.dll` 根据 `meta.access_key` 的配置支持两种截然不同的译文处理模式：

#### 模式 A：`"as_is"` 原样输出模式（`en_US.json` 使用）

* **运行期行为**：插件对 `dst` **不做任何加工处理**，直接原样输出。
* **作者职责**：语言包作者对 `dst` 的最终呈现格式负全责，需自行在对应字母前添加助记符 `&`、将字面量 `&` 转义为 `&&`，并自行保留尾部三点 `...`、冒号 `:` 等原始标点（例如 `"src": "Delete Folder"`, `"dst": "De&lete Folder..."`）。

#### 模式 B：模板匹配模式（例如 `"$1(&2)$3"`）

* **运行期行为**：`dst` 统一填写**规范化纯文本**。在模板匹配模式下，语言作者**无需也不应在 `dst` 中手写 `&` 助记符，也无需手写尾部 `...` 或冒号 `:`**（例如在 `zh_CN.json` 中，只需写 `"src": "Delete Folder"`, `"dst": "删除文件夹"`），由插件在运行期自动完成“`&` 转义 + 助记符插入 + 尾部标点（`...` / `:`）恢复”。
* **模板占位符定义**：
  * **`$1`**：代表主文本字符串（对应剥离了助记符与尾部标点（`...` / `:`）后的 `src` / `dst` 正文）。
  * **`&2`**：代表从实时 Win32 `src` 原文中提取出的**快捷键助记符**（如 `&F`）。
  * **`$3`**：代表从**实时 Win32 `src` 原文**末尾继承的尾部标点：原文以三个半角句点 `...` 结尾时取值为 `"..."`，以半角冒号 `:` 结尾时取值为 `":"`（二者互斥，至多命中一个）；若无此类尾部标点则为空字符串 `""`。该标点由插件在运行期按实时原文自动补回译文末尾，语言文件的 `dst` 无需书写。识别仅限 ASCII 三点 `...` 与半角冒号 `:`，全角冒号 `：` 与单个省略号字符 `…` 不会被自动恢复。
  * **模板顺序约定**：请始终将 `$3` 写在 `meta.access_key` 模板字符串的**最末尾**（下方各官方模板均遵循此约定），不要置于 `$1`、`&2` 之前或二者之间。
* **常用模板格式举例**（以实时 `src` = `"Save &As..."`、`dst` = `"另存为"` 为例）：

| 模板格式（`meta.access_key`） | 助记符排版风格 | `"Save &As..."` 的最终渲染结果 |
| :--- | :--- | :--- |
| **`"$1(&2)$3"`** | 尾部圆括号助记符（中日韩标准风格） | `"另存为(&A)..."` |
| **`"[&2]$1$3"`** | 首部方括号助记符 | `"[&A]另存为..."` |
| **`"&2-$1$3"`** | 首部连字符助记符 | `"&A-另存为..."` |
| **`"&2. $1$3"`** | 首部序号点助记符 | `"&A. 另存为..."` |

* **尾部冒号示例**（以撰写邮件窗口的密送、抄送按钮为例：实时 Win32 `src` 为 `"&Bcc:"` / `"&Cc:"`，语言文件中的规范化条目分别为 `"src": "Bcc", "dst": "密送"` 与 `"src": "Cc", "dst": "抄送"`，模板仍为 `"$1(&2)$3"`）：

| 实时 Win32 `src` 原文 | 语言文件条目（规范化 `src` / `dst`） | `"$1(&2)$3"` 最终渲染结果 |
| :--- | :--- | :--- |
| `"&Bcc:"` | `"src": "Bcc"`, `"dst": "密送"` | `"密送(&B):"` |
| `"&Cc:"` | `"src": "Cc"`, `"dst": "抄送"` | `"抄送(&C):"` |

### 单条规则的 `"as_is": true`（条目级原样输出）

除由 `meta.access_key` 决定的**整包**处理模式（上文模式 A / 模式 B）外，还可在**单条**菜单、弹出菜单或控件规则节点上添加 `"as_is": true`。命中该条目时，插件会跳过助记符模板后处理，将该条目的 `dst`（正则规则为 `replace`）**逐字原样输出**，由作者自行负责 `&` 助记符转义与尾部标点，例如：

```json
{ "src": "Next->", "dst": "&N-->", "as_is": true }
```

在模式 B 的译文语言包中，`dst` 按规范应是不含 `&` 的规范化纯文本；条目级 `"as_is": true` 是唯一的例外通道（另一例外是 `"access_key": "as_is"` 的英语母版 `en_US.json`，整包逐字保留 Becky! 原版呈现）。请仅在模板无法表达的特殊条目上谨慎使用。

## 3. 菜单系统（`menus`）

菜单定义与具体窗口解耦，统一置于顶层 `"menus"` 下，划分为 `"popups"` 和 `"commands"` 两部分。

### 3.1 `menus.popups`（弹出子菜单树）

没有固定 `cmd_id` 的弹出式容器菜单按所属窗口分为三个桶：`"main_frame"`（主窗口）、`"compose"`（撰写窗口）和 `"address"`（地址簿）。每个节点包含 `translate`、`src`、`dst` 以及可选的嵌套 `children` 数组。

### 3.2 `menus.commands`（全局命令池）

Becky! 中所有可执行菜单项按 `cmd_id` 升序存放在同一个扁平数组中。由于 Win32 命令 ID 具有全局语义，该命令池同时驱动**菜单项文本**、**工具栏按钮悬停提示（Tooltip）**以及**状态栏帮助提示**：`hint_src` / `hint_dst` 对应状态栏帮助文字，`tooltip_src` / `tooltip_dst` 对应工具栏按钮的悬停小提示。菜单/命令节点与工具栏控件均可提供 `tooltip_*` 字段；即使所在节点 `"translate": false`，其 tooltip 仍可单独生效，也可用 `"tooltip_translate": false` 显式关闭。

`menus.commands` 支持三种节点形态：

1. **固定单条命令（`cmd_id` + `src`/`dst`）**
2. **多变体命令（`cmd_id` + `rules`）**：用于同一个 `cmd_id` 在不同窗口下显示不同文本的场景（如 `57604` 或 `57636`）。
3. **动态命令 ID 区间（`cmd_id` + `cmd_id_end` + `rules`）**：用于 Becky! 在运行期动态分配 ID 的连续区间。凡是不在 `rules` 列表中的运行期文本（例如用户自建的拨号连接名称），插件均会安全放行、保持原文不变：
   * `1`–`100`（`"ownerdraw": true`）：邮件头字段自绘弹出菜单。
   * `10000`–`10099`：编辑器、解码、段落格式化、字符集与工具栏专属命令。
   * `20000`–`31999`：插件命令区间（如 PGP 插件、语音附件插件、全文检索插件、Becky-i18n 插件等）。
   * `55001`–`55099`：查看 → 字符集语言（View → Language）动态菜单项。
   * `56001`–`56099`：拨号连接（Dialup）动态菜单项（`(no dialup)`）。
   * `56100`–`56199`：工具 → 插件设置（Tools → Plug-Ins Setup）动态菜单项。

## 4. 窗口、对话框与消息框（`windows`、`dialogs`、`message_boxes`）

顶层界面规则划分为三个平级分区：

* **`"windows"`**：应用主框架窗口（`Main`、`Compose`、`Address Book`），运行期按 `"class_name"`（如 `"Becky2MainFrame"`、`"Becky2ComposeFrame"`、`"Becky2AddressFrame"`）匹配。
* **`"dialogs"`**：模态与非模态对话框（`General Setup`、`Mailbox Setup`），运行期按 `"match.title"`（`exact` 或 `regex`）匹配。
* **`"message_boxes"`**：消息提示框，运行期按 `"match.message"`（`exact` 或 `regex`）匹配。

`"windows"` 与 `"dialogs"` 下的每个条目均指定 `"class_name"` 与 `"match"`，并通过嵌套的 `"children"` 递归映射其 Win32 子控件树——包括中间的无标题结构容器（`#32770`），使 JSON 树忠实投影运行期的 HWND 层级。子控件通过 `class_name` 与 `ctrl_id` 精确定位（无标识符控件在不同宿主版本中可能报告为 `65535` 或 `-1`，插件均会一致匹配），并可辅以 `control_subtype`、`tab_page`、`sdk_role` 等标注字段（仅作数据说明，不参与运行期匹配）。

| 控件类名（`class_name`） | `ctrl_id` | JSON 翻译配置说明 |
| :--- | :--- | :--- |
| **`SysTreeView32`** | `1000` | 系统文件夹树。通过 `"image_indices"` 列出系统内置文件夹的图标索引（当前语言数据覆盖 `12`–`23` 以及任务文件夹使用的 `38`、`39`，随宿主版本可能扩充），并通过 `"root_nodes"` 识别运行期动态根节点（如 Query Result）；用户自建文件夹绝不会被误译。 |
| **`SysListView32`** | 多个 | 列表视图（节点本身保持 `"translate": false`）。表头列通过其子控件 `SysHeader32` 翻译；单元格内容可通过挂在 `SysListView32` 节点上的可选 `"column_data"` 数组翻译（详见第 5.6 节）。 |
| **`SysHeader32`** | `0` | `SysListView32` 内的列表表头列。 |
| **`AfxWnd`（页签条）** | `12562` | 邮件阅读区底部的自绘 MIME 页签条。 |
| **`Static`** | 多个 | 标准静态文本标签。支持可选的几何微调（`widen_by` / `move_by`）。 |
| **`Button`** | 多个 | 标准按钮、复选框、单选框与分组框。支持可选的几何微调（`widen_by` / `move_by`）。Windows 标准对话框按钮（ID `1..11`，如 OK/Cancel/Help）跳过翻译（`"translate": false`），由操作系统按系统语言自动显示。 |
| **`Edit`** | 多个 | 标准编辑框控件。即使 `"translate": false` 也支持可选的几何微调（`widen_by` / `move_by`）。 |
| **`ComboBox`** | 多个 | 下拉列表框，在 `"items": [{ "src": "...", "dst": "..." }, ...]` 中声明条目，运行期按 `src` 文本精确匹配。支持可选的几何微调（`widen_by` / `move_by`）。承载内部标识符的控件（如签名选择器）须保持 `"translate": false`。 |
| **`SysTabControl32`** | 多个 | 页签控件，按页签索引 `index` 定位；每个页签可用单对 `src`/`dst`，或用 `"rules"` 列出同一页签的多文本变体。 |
| **`ToolbarWindow32`** | `59392` | 工具栏。按钮面文字复用同一命令的菜单译文，无需在控件节点重复填写。 |
| **`msctls_statusbar32`** | `59393` | 底部状态栏，按分格索引 `index` 划分为多个 `"panes"`；每格可用精确 `src`/`dst`，也可用 `"mode": "regex"` 正则匹配动态文本。 |

### 4.1 标题与消息匹配（`match`）

#### 窗口与对话框标题匹配（`match.title`）

`"windows"` 与 `"dialogs"` 下的每个节点均声明 `"match": { "title": { ... } }`：

* **不翻译的动态标题**（如 `Main`，显示 `<AccountName> - Becky!`）：设为 `"translate": false`。
* **精确标题匹配**：设为 `"translate": true, "mode": "exact", "src": "...", "dst": "..."`。
* **正则标题匹配**：设为 `"translate": true, "mode": "regex"`，配合单条 `"pattern"` / `"replace"` 或 `"rules"` 数组。运行期自上而下取**首个匹配**（first-match-wins），不做链式替换：

```json
"match": {
  "title": {
    "translate": true,
    "mode": "regex",
    "rules": [
      { "pattern": "^Template - \\[(.*)\\]\\s*$", "replace": "模板 - [$1]" },
      { "pattern": "^Compose - From:\\s*(.*)$",   "replace": "撰写 - 发件人: $1" }
    ]
  }
}
```

#### 消息框规则（`message_boxes`）

`"message_boxes"` 数组中的每个条目按 `"match.message"`（`exact` 或 `regex`）匹配消息框正文，并可为标题（`"title"`）、正文（`"message"`）及自定义按钮标签（`"buttons"`）提供译文：

```json
{
  "translate": true,
  "match": {
    "message": {
      "mode": "exact",
      "src": "Are you sure you want to empty Trash?"
    }
  },
  "title": "Confirm",
  "message": "确定要清空废件箱吗？"
}
```

### 4.2 控件几何微调（`widen_by` 与 `move_by`，可选）

当译文标签、按钮或下拉框比英文原控件更宽、或需要平移为相邻控件腾出空间时，可直接在 `Button`、`Static`、`Edit` 或 `ComboBox` 控件节点上添加带符号的像素微调字段：

* **`"widen_by"`**（`int`，默认 `0`）：调整控件宽度（单位：像素；正值向右加宽，负值向右边界收窄，运行期保证不低于最小宽度 `kMinControlWidth = 12` 像素）。
* **`"move_by"`**（`int`，默认 `0`）：水平平移控件位置（单位：像素；正值右移，负值左移）。
* **可组合且独立于 `translate`**：两个字段可在同一节点上同时使用，且即使节点为 `"translate": false` 依然生效（例如将加宽后的 `Static` 标签旁边的未翻译 `Edit` 输入框右移并收窄）。
* **安全边界**：两项取值均须在 `[-100, 100]` 范围内（`kMaxGeometryAdjustPixels = 100`）；越界值在解析时会被直接忽略（不截断）。非白名单控件类会忽略这两个字段。

```json
{
  "class_name": "ComboBox",
  "ctrl_id": 111,
  "control_subtype": "DropDownCombo",
  "translate": true,
  "widen_by": -12,
  "move_by": 12,
  "items": [
    { "src": "(Default)", "dst": "（默认）" }
  ]
}
```

## 5. 译文匹配规则

在菜单节点、窗口/对话框控件和状态栏分格中，翻译规则沿着两个正交维度组织：

1. **规则数量维度（单条匹配 vs. 多条匹配）**：
   * **单条匹配（Single-Rule）**：当一个节点只需匹配单一文本模式时，匹配字段直接作为该 JSON 节点的属性书写。
   * **多条匹配（Multi-Rule，`"rules"` 数组）**：当单个节点（如动态命令区间、多变体命令、自绘页签条或状态栏分格）需要匹配多个候选字符串或正则模式时，将多条规则统一放入 `"rules": [ ... ]` 数组中。
2. **匹配模式维度（精确映射 vs. 正则匹配）**：
   * **精确映射（`"src"` → `"dst"`）**：默认模式。执行高速字符串精确匹配（或规范化命令查找），将 `"src"` 替换为 `"dst"`。
   * **正则表达式模式（`"mode": "regex"` + `"pattern"` / `"replace"`）**：通过设置 `"mode": "regex"` 启用。使用 ECMAScript 正则表达式（`"pattern"`），并在专用的 `"replace"` 字段中支持捕获组替换（`$1`、`$2` 等）。

| 数量维度 \ 模式维度 | 精确映射（`src` → `dst`） | 正则匹配（`mode: "regex"` + `pattern` / `replace`） |
| :--- | :--- | :--- |
| **单条匹配** *（节点内联属性）* | 在节点上直接定义 `"src"` 与 `"dst"`。 | 在节点上直接定义 `"mode": "regex"`、`"pattern"` 与 `"replace"`。 |
| **多条匹配** *（`"rules"` 数组）* | `"rules": [ { "src": "...", "dst": "..." }, ... ]` | `"mode": "regex"` 配合 `"rules": [ { "pattern": "...", "replace": "..." }, ... ]` |

### 5.1 单条匹配 + 精确映射

适用于具有单一静态文本标签的普通控件或固定命令：

```json
{
  "class_name": "Button",
  "ctrl_id": 1068,
  "control_subtype": "PushButton",
  "translate": true,
  "src": "Edit Task",
  "dst": "编辑任务"
}
```

### 5.2 多条匹配 + 精确映射

适用于同一个命令 ID、动态命令区间或自定义控件在运行期可能显示多种固定文本之一的场景：

```json
{
  "cmd_id": 57636,
  "translate": true,
  "rules": [
    { "src": "Find", "dst": "查找" },
    { "src": "Search Address", "dst": "查找地址" },
    { "src": "Find Address", "dst": "查找地址" }
  ],
  "hint_src": "Find the specified text",
  "hint_dst": "查找指定文本"
}
```

### 5.3 单条匹配 + 正则匹配

适用于控件或状态栏分格显示带有运行期动态变量（如行列号或内联抄送前缀）的单一格式文本：

```json
{
  "index": 2,
  "translate": true,
  "mode": "regex",
  "pattern": "^R:(\\d+)(\\s+)C:(\\d+)(\\s+)Lines:(\\d+)(\\s*)$",
  "replace": "行:$1$2列:$3$4总行:$5$6"
}
```

### 5.4 多条匹配 + 正则匹配

适用于同一个控件或状态栏分格可能显示多种不同格式的动态文本、且每种都需要正则捕获组替换的场景：

```json
{
  "index": 0,
  "translate": true,
  "mode": "regex",
  "rules": [
    {
      "pattern": "^Switch language to (.*)$",
      "replace": "切换界面语言为 $1"
    },
    {
      "pattern": "^Receiving message \\((\\d+)/(\\d+)\\)\\.\\.\\.$",
      "replace": "正在接收邮件 ($1/$2)..."
    }
  ]
}
```

### 5.5 自绘 GDI 文本规则（`dynamic_data`，可选）

部分 Becky! 界面由宿主直接以 GDI `DrawTextA` 绘制，并不存在对应的标准控件文本（例如任务窗格中的 `Task:` / `Deadline:` / `Comment:` 状态行）。这类文本无法用 `src` / `dst` 控件规则匹配，可在**承载该绘制的容器窗口或控件节点**上（与 `"children"` 同级）添加可选的 `"dynamic_data"` 数组：

```json
"dynamic_data": [
  { "pattern": "^Task:\\s", "replace": "任务：" },
  { "pattern": "^Deadline:", "replace": "截止:" },
  { "pattern": "^Comment:",  "replace": "备注:" }
]
```

* 每个元素是一条正则规则：`"pattern"` 使用 ECMAScript 正则语法，`"replace"` 为替换串并支持 `$1`、`$2` 等捕获组；规则按数组顺序依次执行**子串替换**，因此可只替换行首固定标签，同时保留日期、用户备注等动态内容。
* 可在单条规则上设置 `"translate": false` 临时停用该条而不必将其删除。
* `"dynamic_data"` 数组非空即生效，**不受所在容器节点顶层 `"translate": false` 影响**——宿主常把这类容器标为 `false`，仅通过其 `children` 翻译真实子控件。
* 作用域限于该窗口的绘制周期（含双缓冲内存 DC）；未配置 `"dynamic_data"` 的自绘表面保持宿主原始行为。

### 5.6 列表视图单元格内容（`column_data`，可选）

如需翻译 `SysListView32` 内部的单元格文本（例如主窗口配置方案列表的默认项与连接方式、常规设置“快捷键”页签中的命令说明、MIME 操作列，或邮件列表中的任务标签），可在 `SysListView32` 节点上直接添加 `"column_data"` 数组（列表视图节点本身保持 `"translate": false`）。

`"column_data"` 中的每个条目通过英文表头列名（`"column_name"`）指定逻辑列，并支持**精确映射**（`"items"`）或**正则匹配**（`"mode": "regex"` + `"rules"`）：

```json
"__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
"column_data": [
  {
    "column_name": "Col",
    "translate": true,
    "items": [
      { "src": "Yes", "dst": "Y是" },
      { "src": "No",  "dst": "N否" }
    ]
  },
  {
    "column_name": "Action",
    "translate": true,
    "mode": "regex",
    "rules": [
      { "pattern": "^Open$", "replace": "打开" },
      { "pattern": "^Save$", "replace": "保存" },
      { "pattern": "^Launch (.*)$", "replace": "启动 $1" }
    ]
  }
]
```

* 设置 `"column_data": []`（空数组）可显式禁用该列表视图的单元格翻译。
* 对于自绘虚拟列表视图（`LVS_OWNERDRAWFIXED`），`"column_data"` 中的 `"items"`（按原始单元格文本精确匹配）与 `"mode": "regex"` 列均会在 `DrawTextA` 绘制通道中被求值（顺序在 `"dynamic_data"` 之后）。

## 6. 运行期安全限额

为保障宿主进程（`B2.exe`）的绝对稳定，`locale.dll` 在解析任何 `.json` 语言包时均会强制执行严格的安全限额校验（定义于 `src/limits.hpp`）。一旦触发任一限额，插件将拒绝该异常语言包（或单条规则）并安全回退至原生 `en_US` 界面：

| 限额常量 | 上限值 | 含义说明 |
| :--- | :--- | :--- |
| `kMaxJsonFileBytes` | `2 MB` | 单个语言 `.json` 文件的最大字节数（按 UTF-8 计）。 |
| `kMaxNestingDepth` | `20` | JSON 对象/数组的最大嵌套深度。 |
| `kMaxStringBytes` | `4096` | 单条 JSON 字符串值的最大 UTF-8 字节长度。 |
| `kMaxRegexPatternBytes` | `256` | 正则表达式 `pattern` 的最大 UTF-8 字节长度。 |
| `kMaxRegexInputChars` | `1024` | 运行期送入正则引擎的最大 UTF-16 字符数（超出则跳过正则匹配）。 |
| `kMaxArrayElements` | `256` | 单个 JSON 数组（`commands`、`rules`、`children` 等）允许的最大元素个数。 |
| `kMaxComboItemsRuntime` | `4096` | 运行时 `ComboBox` 实际处理的条目数上限（在支持大量系统字体的同时防御异常控件返回值）。 |
| `kMaxLocaleFiles` | `32` | `locale\` 目录下最多扫描的 `.json` 语言包文件数量。 |
| `kMaxLocaleIdLength` | `32` | 语言标识符的最大字符长度（`^[A-Za-z0-9_-]{1,32}$`）。 |
| `kMaxLogFileBytes` | `1 MB` | 诊断日志文件的大小上限（超出后在下一次启动时截断重建）。 |
| `kRegexSmokeTestLength` | `256` | 正则冒烟测试合成输入的 UTF-16 字符数。 |
| `kMaxGeometryAdjustPixels` | `100` | `widen_by` 与 `move_by` 的带符号像素边界 `[-100, 100]`；越界值在解析时直接忽略而非截断。 |
| `kMinControlWidth` | `12` | 通过负值 `widen_by` 收窄控件时，运行期保留的最小宽度（像素）。 |