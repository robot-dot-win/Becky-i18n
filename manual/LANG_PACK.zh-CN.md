[English](LANG_PACK.md) ｜ [简体中文](LANG_PACK.zh-CN.md) ｜ [日本語](LANG_PACK.ja.md)

# 语言包编写规范（面向语言翻译贡献者）

为 **Becky! Internet Mail** 添加一门新语言或润色现有译文**不需要任何编程基础**。你只需复制 `PlugIns\locale\` 目录下的 `en_US.json`，重命名为目标语言代码（例如 `cs_CZ.json` 或 `sv_SE.json`），然后编辑该 UTF-8 JSON 文件即可。

---

## 1. 核心概念：定位 → 匹配 → 替换

**Becky-i18n**（`locale.dll`）是一款 100% 数据驱动的本地化插件。DLL 本身不含任何译文，所有翻译字符串均保存在外部 JSON 语言文件中。程序运行时严格遵循三步流程：

1. **定位（Locate）**：识别当前活动的窗口、对话框或消息框，在语言文件中找到对应的规则节点。
2. **匹配（Match）**：通过英文原文（`src`）或正则表达式（`pattern`）查找界面元素。
3. **替换（Replace）**：命中则输出译文（`dst` 或 `replace`）；未命中则原样保留英文原文，不做任何猜测或兜底处理。

> **编写黄金法则**：只需列出你需要翻译的界面元素，用英文 `src` 原文（或 `pattern`）锚定。凡是省略或未命中的元素，程序都会自动保留英文原文。

---

## 2. 文件命名、编码与顶层结构

* **文件命名**：`<locale_id>.json`。其中 `<locale_id>` 必须符合安全白名单正则 `^[A-Za-z0-9_-]{1,32}$`（如 `en_US`、`zh_CN`、`pt_BR`）。
* **文件编码**：必须保存为 **无 BOM 的 UTF-8（UTF-8 without BOM）**。
* **内联注释（`__COMMENT__`）**：标准 JSON 不支持 `//` 或 `/* */` 注释。你可以在任意 JSON 对象中添加 `"__COMMENT__"` 字符串字段，为翻译人员留下备注（技术注释统一用英文书写，不本地化）。运行时解析器会完全忽略 `"__COMMENT__"`：

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 1101,
  "translate": false,
  "__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
  "column_data": [ ... ]
}
```

### 顶层结构

每个语言文件由五个顶层部分组成：

```json
{
  "meta": { },
  "menus": { },
  "windows": { },
  "dialogs": { },
  "message_boxes": [ ]
}
```

| 顶层键 | 内容 | 定位方式 |
| :--- | :--- | :--- |
| `meta` | 语言包元信息与快捷键助记符规则 | —— |
| `menus` | 菜单栏、弹出菜单与菜单命令 | 按 `cmd_id`（及弹出菜单树） |
| `windows` | 三个常驻主窗口（主窗口、撰写窗口、地址簿） | 按 `class_name` |
| `dialogs` | 模态、非模态与插件自有对话框 | 按 `match.title`（可辅以 `parent` 与 `signature`），插件自有对话框按精确键名查找 |
| `message_boxes` | 系统消息框（`MessageBox`） | 先按 `title`（精确或正则）分组，再按 `message` 正文匹配 |

> **语义键说明**：`"windows"` 与 `"dialogs"` 下的键名（如 `"Main"`、`"Compose"`、`"General Setup"`、`"List Of Templates"`）通常仅作便于人类阅读的标签，不参与自动运行时匹配。**例外：** 直接按键名查找的插件自有对话框（目前为 `"About Becky! I18n"`）必须保留精确键名——请勿重命名。

---

## 3. 元数据（`meta`）与快捷键助记符（`&`）契约

```json
"meta": {
  "locale": "zh_CN",
  "name": "简体中文 (zh_CN)",
  "access_key": "$1(&2)$3",
  "version": "1.0.0",
  "author": "Martin Young"
}
```

| 字段名 | 类型 | 说明 |
| :--- | :--- | :--- |
| `locale` | `string` | 与文件名一致的唯一语言标识（`^[A-Za-z0-9_-]{1,32}$`）。 |
| `name` | `string` | 在 **UI Language** 语言选择器与 **About** 对话框中显示的名称。 |
| `access_key` | `string` | 快捷键助记符（`&`）排版模式：`"as_is"` 或使用 `$1`、`&2`、`$3` 的模板。 |
| `version` | `string` | 语言包版本字符串（示例：`"1.0.0"`），最新版本请以随附的 `en_US.json` 为准。 |
| `author` | `string` | 作者或维护者信息。 |

### 3.1 原文 `src` 的规范化

菜单及支持助记符的控件，`src` 字符串均按以下严格顺序规范化：

1. **先循环剥离尾部（直至无匹配项）**：
   * 去除末尾的 ASCII 空格（`0x20`）。
   * 剥离末尾的 ASCII 省略号（`...`）或半角冒号（`:`）。
   * **仅当**末尾为带 `&` 的括号助记符 `(&X)` 时才予以剥离（不含 `&` 的普通括号，如 `View Memo(D)`，会被保留）。
2. **处理和号（`&`）**：删除单个助记符 `&`，将双和号 `&&` 折叠还原为单个字面 `"&"`。
3. **修剪两端空格**：去除首尾的 ASCII 空格（`0x20`），正文内部空格保留。

### 3.2 运行时对译文 `dst` 的处理（`as_is` 模式 vs. 模板模式）

* **模式 A — `"as_is"`**（`en_US.json` 或手动管理助记符的语言使用）：运行时原样输出 `dst`，不自动增删助记符或尾部标点。作者需自行负责 `&` 的位置、`&&` 转义以及尾部 `...` 或 `:`。
* **模式 B — 模板模式**（如 `"$1(&2)$3"`）：`dst` 统一填写**规范化纯文本**，不写 `&` 及尾部 `...` / `:`。运行时插件会自动转义字面 `&`、插入从实时英文 `src` 提取的助记符，并恢复末尾 ASCII 标点 `...` 或 `:`（全角 `：` 与 `…` 不会自动恢复）：
  * **`$1`**：译文正文（`dst`）。
  * **`&2`**：从实时 Win32 `src` 提取的快捷键助记符（如 `&A`）。
  * **`$3`**：从实时 `src` 末尾继承的 ASCII `...` 或 `:`（互斥；无则为空）。请始终将 `$3` 放在模板最末尾。

| 模板（`meta.access_key`） | 风格 | 实时 `"Save &As..."`（`dst`：`"另存为"`） | 实时 `"&Cc:"`（`dst`：`"抄送"`） |
| :--- | :--- | :--- | :--- |
| `"$1(&2)$3"` | 尾部圆括号（中日韩标准） | `"另存为(&A)..."` | `"抄送(&C):"` |
| `"[&2]$1$3"` | 首部方括号 | `"[&A]另存为..."` | `"[&C]抄送:"` |
| `"&2-$1$3"` | 首部连字符 | `"&A-另存为..."` | `"&C-抄送:"` |
| `"&2. $1$3"` | 首部序号点 | `"&A. 另存为..."` | `"&C. 抄送:"` |

### 3.3 条目级 `"as_is": true`

在单条菜单、弹出菜单或控件规则上添加 `"as_is": true`，可跳过 `meta.access_key` 加工，将该条的 `dst`（或正则 `replace`）逐字原样输出：

```json
{
  "mode": "regex",
  "pattern": "^Related ML(: ?.*)?$",
  "replace": "关联邮件列表(&R)$1",
  "as_is": true
}
```

---

## 4. 通用约定

* **精确匹配（`src` / `dst`）**：`src` 必须与界面上的英文原文逐字一致（加载时修剪两端 ASCII 空格，正文内部空格保留）：

  ```json
  { "src": "Subject", "dst": "主题" }
  ```
* **正则匹配（`mode` / `pattern` / `replace`）**：用于含动态内容（用户名、版本号、年份、数量、文件夹路径等）的文本。`pattern` 使用 ECMAScript 正则语法，`replace` 用 `$1`、`$2` 等引用捕获组。
* **`translate` 开关**：每个节点与文本条目均支持布尔值 `"translate"`（省略时默认为 `true`）：
  * 节点级 `"translate": false` 跳过该节点的标准文本翻译（用于容器、编辑框或签名控件）。
  * 条目级 `"translate": false` 仅跳过该条目。
* **无 ID 控件**：部分静态标签和容器没有标准 Win32 控件 ID（跨宿主版本可能报告为 `65535` 或 `-1`）。JSON 中统一记为 `"ctrl_id": 65535`，既可通过精确 `src` 文本锚定，**也可以**通过正则规则（`"mode": "regex"` + `"pattern"`，例如 *关于 Becky!* 中的 `^Copyright\b` 标签）锚定。同层存在多个同类的无 ID 控件时，精确文本匹配优先于正则匹配；若仍有多个候选命中，则按窗口顺序作为最终兜底。
* **Windows 标准对话框按钮**：ID 为 `1..11` 的标准按钮（确定、取消、是、否、帮助等）按对话框类型区分处理。在自建对话框（宿主或插件自行创建的对话框）中，它们与普通按钮完全一致，可照常通过 `"src"`/`"dst"` 或 `"texts"` 进行翻译（或设为 `"translate": false` 保持原样）；在 `MessageBox` 等 Windows 系统对话框中，这些按钮自动跟随 Windows 显示语言，无需在语言包中声明。

---

## 5. 菜单系统（`menus`）

菜单与窗口解耦，统一置于顶层 `"menus"` 下，分为两部分：

### 5.1 `menus.popups`

纯弹出菜单树（无固定 `cmd_id` 的子菜单），按所属窗口分为三个桶：`"main_frame"`、`"compose"` 与 `"address"`。每个节点包含 `translate`、`src`、`dst` 及可选嵌套 `children`。

### 5.2 `menus.commands`

按 `cmd_id` 排序的扁平命令数组。该池同时驱动**菜单项文本**、**工具栏悬停提示**（`tooltip_src` / `tooltip_dst`）与**状态栏帮助提示**（`hint_src` / `hint_dst`）。

支持三种节点形态：

1. **固定单条命令**：

   ```json
   { "cmd_id": 101, "translate": true, "src": "Display as Domestic Time", "dst": "显示为本地时间" }
   ```
2. **多变体命令**（`cmd_id` + `rules`）：用于同一 `cmd_id` 在不同窗口下显示不同文本的场景（如 `57636`）。
3. **动态命令 ID 区间**（`cmd_id` + `cmd_id_end` + `rules`）：用于运行期动态分配 ID 的连续区间。凡是不在 `rules` 中的运行期文本（如用户自建拨号名称）均保持英文原样：

   ```json
   {
     "cmd_id": 1,
     "cmd_id_end": 100,
     "ownerdraw": true,
     "translate": true,
     "rules": [
       { "src": "From:", "dst": "发件人：" },
       { "src": "To:", "dst": "收件人：" }
     ]
   }
   ```

   常见动态区间：`1–100`（邮件头字段自绘弹出菜单）、`10000–10099`（编辑器/格式化/工具栏命令）、`20000–31999`（插件命令）、`55001–55099`（View → Language）、`56001–56099`（拨号连接）、`56100–56199`（插件设置）。

---

## 6. 窗口与对话框（`windows`、`dialogs`）

`"windows"` 与 `"dialogs"` 下的每个条目均指定 `"class_name"`、`"match"`，并通过 `"children"` 递归映射其 Win32 子控件树（含中间无标题 `#32770` 容器）。

### 6.1 定位与翻译解耦的标题规则（`match.title` 数组）

窗口和对话框的标题统一用 **`title` 数组**表达（即使只有一条也必须用数组）。每条规则包含两个独立的布尔开关，将**定位**与**翻译**解耦：

```json
{
  "match": true,
  "translate": true,
  "mode": "exact",
  "src": "General Setup",
  "dst": "常规设置"
}
```

* **`match`**：该条是否参与窗口定位识别。
* **`translate`**：命中后是否输出标题译文。
* **`mode`**：`"exact"`（`src` / `dst`）或 `"regex"`（`pattern`，可选 `replace`）。

**`windows` 与 `dialogs` 的区别**：

* **常驻主窗口（`windows`）** 靠 `class_name` 绑定而非标题，因此其 `title` 条目设为 `"match": false`（只负责翻译）。
* **对话框（`dialogs`）** 靠标题定位，用于定位的条目设为 `"match": true`。
* **按键查找的插件自有对话框**（如 `"About Becky! I18n"`）存放在 `"dialogs"` 下，设为 `"match": false` 与 `"translate": true`（且无 `parent` 或 `signature`）。由于该条目没有定位锚点，自动对话框匹配会直接跳过它以避免与宿主对话框冲突，而插件会直接按精确键名取用。

你也可以用正则条目**只定位、不翻译**动态标题（例如搜索对话框在运行时会加上方括号前缀）：

```json
"title": [
  { "match": true, "translate": true, "mode": "exact", "src": "Search Messages", "dst": "搜索邮件" },
  { "match": true, "translate": false, "mode": "regex", "pattern": "^\\[.*\\] " }
]
```

### 6.2 对话框父窗口定位（`match.parent`）

同一对话框可能由不同父窗口调出，或需要与标题相近的其他对话框区分。`match.parent` 用于限定目标对话框所属的父窗口。

支持三种写法：

1. **省略**：不限制父窗口，任意父窗口调出均可命中。
2. **单个字符串**：限定特定父窗口的**类名**（不是窗口标题）：

   ```json
   "parent": "Becky2MainFrame"
   ```
3. **数组（OR 语义）**：沿对话框祖先链向上查找，只要出现其中**任一**类名即通过：

   ```json
   "match": {
     "parent": [ "Becky2MainFrame", "Becky2ComposeFrame" ],
     "title": [
       { "match": true, "translate": true, "mode": "exact", "src": "List Of Templates", "dst": "模板列表" }
     ]
   }
   ```

> **说明**：匹配无父窗口的对话框（`GetParent() == NULL`）当前暂不支持，作为待定项保留。

### 6.3 对话框结构指纹（`match.signature`）

当对话框标题为动态标题或并不唯一时，可添加 `"signature"` 声明一组**稳定的子控件**作为结构指纹：

```json
"signature": [
  { "class_name": "Button", "ctrl_id": 106 },
  { "class_name": "Button", "ctrl_id": 1470 },
  { "class_name": "Button", "ctrl_id": 119 }
]
```

* 每条指纹仅含 `class_name` 与 `ctrl_id` 两个结构特征，不含任何文本。
* **子集包含**：候选对话框必须包含此处列出的**全部**指纹控件；窗口中额外存在的其他控件不影响判定。
* 应只选取少量稳定、有代表性的控件，避免堆砌易变控件。

---

## 7. 控件翻译规则

### 7.1 普通控件文本（`texts` / `src` & `dst` / 正则规则）

按钮、静态标签等常规控件同时支持精确匹配与正则表达式规则，既覆盖初始创建，也覆盖运行期间经 ANSI 及宽字符 `WM_SETTEXT` 通道触发的动态更新：

* **精确文本**：使用内联 `"src"` / `"dst"` 或多变体 `"texts"` 数组：

  ```json
  {
    "class_name": "Button",
    "ctrl_id": 110,
    "translate": true,
    "texts": [
      { "translate": true, "src": "Search Entirely in the Folder", "dst": "在文件夹中完全搜索" }
    ]
  }
  ```

* **正则文本**：设置 `"mode": "regex"`，可搭配单对 `"pattern"` / `"replace"`（包括无 ID 的 `ctrl_id: 65535` 控件）或有序 `"rules"` 数组（第一条命中即生效）：

  ```json
  {
    "class_name": "Static",
    "ctrl_id": 1592,
    "control_subtype": "TextStatic",
    "translate": true,
    "mode": "regex",
    "rules": [
      { "pattern": "^Auto: (.*?)(Unknown Locale)(.*)$", "replace": "自动: $1未知区域$3" },
      { "pattern": "^Auto: (.*)$", "replace": "自动: $1" },
      { "pattern": "^(.*?)(Unknown Locale)(.*)$", "replace": "$1未知区域$3" }
    ]
  }
  ```

### 7.2 控件自绘固定文本与编辑框占位提示（`draw_texts`）

部分控件文本并非通过 `SetWindowText` 设置——它们或由控件自身通过 GDI `DrawText` 直接绘制（如 *标题检索* 中的自定义占位提示与悬停提示），或通过标准 Win32 **编辑框占位提示（cue banner，`EM_SETCUEBANNER`）**设置（如 *新建邮箱* 空输入框内的灰色提示文字）。两种机制均复用宿主控件节点上的 `"draw_texts"` 数组，按精确 `src` 匹配：

```json
{
  "class_name": "Edit",
  "ctrl_id": 111,
  "translate": false,
  "draw_texts": [
    { "translate": true, "src": "Headlines Search", "dst": "标题检索" },
    {
      "translate": true,
      "src": "Quickly searches in Subject, From, To, and Cc and shows in the list.",
      "dst": "在主题、发件人、收件人和抄送中快速搜索，并在列表过滤"
    }
  ]
}
```

编辑框 cue banner（`EM_SETCUEBANNER`）示例：

```json
{
  "class_name": "Edit",
  "ctrl_id": 1313,
  "control_subtype": "Edit",
  "translate": false,
  "draw_texts": [
    { "translate": true, "src": "Input your E-mail address. (mandatory)", "dst": "输入您的电子邮件地址（必填）" }
  ]
}
```

> **重要**：**即使控件节点本身设置了 `"translate": false`，`draw_texts` 仍照常生效**（从而保证 `Edit` 中用户输入的内容永不被翻译，而占位提示或 cue banner 文字正常翻译）。

### 7.3 下拉框与静态树控件条目（`items`）

* **`ComboBox`**：在 `"items"` 中列出下拉选项，按精确 `src` 文本匹配（不依赖序号）。未列出的项（如本机字体名）自动保留原文：

  ```json
  {
    "class_name": "ComboBox",
    "ctrl_id": 1532,
    "translate": true,
    "items": [
      { "src": "Active", "dst": "进行中" },
      { "src": "Done", "dst": "已完成" },
      { "src": "Suspended", "dst": "已挂起" }
    ]
  }
  ```

  承载内部标识符的控件（如签名选择器）必须保持 `"translate": false`。
* **`SysTreeView32`**：树中需要翻译的固定节点（如模板分类）同样使用 `"items"` 按精确 `src` 匹配。未列出的节点（账户名、用户自建文件夹/模板名）保持英文原文：

  ```json
  {
    "class_name": "SysTreeView32",
    "ctrl_id": 1071,
    "translate": true,
    "items": [
      { "src": "[For Replying]", "dst": "[用于回复]" },
      { "src": "[For Forwarding]", "dst": "[用于转发]" }
    ]
  }
  ```

  主文件夹树（`ctrl_id: 1000`）还额外使用 `"image_indices"` 与 `"root_nodes"` 保护系统内置文件夹。

### 7.4 列表视图单元格（`column_data`）

如需翻译 `SysListView32` 内的单元格内容（列表视图节点本身保持 `"translate": false`），可添加 `"column_data"`，以英文列名（`"column_name"`）锚定逻辑列。每列支持精确 `"items"` 或 `"mode": "regex"` + `"rules"`：

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 59648,
  "translate": false,
  "column_data": [
    {
      "column_name": "Profile Name",
      "translate": true,
      "items": [ { "src": "(Default)", "dst": "(默认)" } ]
    }
  ]
}
```

设置 `"column_data": []` 可显式禁用该列表视图的单元格翻译。

### 7.5 自绘 GDI 文本（`dynamic_data`）

用于没有独立窗口句柄、由父容器通过 `DrawTextA` 直接绘制的行文本（如任务窗格中的 `Task:`、`Deadline:`、`Comment:` 行），在容器节点上添加 `"dynamic_data"`。规则按数组顺序执行正则子串替换，**不受容器节点 `"translate": false` 限制**：

```json
{
  "class_name": "#32770",
  "ctrl_id": 59664,
  "translate": false,
  "dynamic_data": [
    { "pattern": "^Task:\\s", "replace": "任务：" }
  ]
}
```

### 7.6 控件几何微调（`widen_by` / `move_by`）

译文比英文原控件更宽时，可在 `Button`（含 GroupBox）、`Static`、`Edit` 或 `ComboBox` 节点上添加带符号像素微调（范围 `[-100, 100]`）：

* **`widen_by`**：只调整宽度（正值向右加宽，负值向右边界收窄，最小保留宽度 `12` 像素）。
* **`move_by`**：只做水平平移（正值右移，负值左移）。
* 两者可组合使用，且**即使节点 `"translate": false` 依然生效**。越界值或非白名单控件类会被忽略。

```json
{ "class_name": "Static", "ctrl_id": 1544, "translate": true, "src": "Status", "dst": "状态", "widen_by": 6 }
```

### 7.7 其他控件

* **`SysHeader32`**：`SysListView32` 内的表头列。
* **`SysTabControl32`**：按页签 `index` 定位；支持单对 `src`/`dst` 或多变体 `"rules"`。
* **`AfxWnd`（`ctrl_id: 12562`）**：邮件预览区底部的自绘 MIME 页签条。
* **`ToolbarWindow32`（`ctrl_id: 59392`）**：工具栏按钮常驻面文字自动复用菜单命令译文。
* **`msctls_statusbar32`（`ctrl_id: 59393`）**：按 `index` 划分为多个 `"panes"`，支持精确 `src`/`dst` 或正则规则。

---

## 8. 消息框（`message_boxes`）

Becky! 九成以上的系统消息框标题都是 `"Message from Becky!"`，另有少数消息框会在运行时使用动态标题（如 Windows 文件夹路径）。因此，消息框采用**按标题分组的两级结构**，标题同时支持精确匹配与正则表达式：

```json
"message_boxes": [
  {
    "title": { "src": "Message from Becky!", "dst": "Becky! 提示信息" },
    "message": [
      {
        "mode": "exact",
        "src": "Are you sure you want to empty Trash box?",
        "dst": "确认要清空垃圾箱吗？"
      },
      {
        "mode": "regex",
        "pattern": "^Do you want to delete the following entry from the address book\\?\\nName: (.*)\\nE-mail: (.*)$",
        "replace": "确认要从地址簿中删除这个条目？\n\n姓名：$1\n邮件：$2"
      }
    ]
  },
  {
    "title": {
      "__COMMENT__": "[File→System→Change Data Folder]",
      "mode": "regex",
      "pattern": "^[A-Za-z]:\\\\(?:[^\\\\/:*?\"<>|\\r\\n]+\\\\)*$"
    },
    "message": [
      {
        "mode": "exact",
        "src": "The program will be terminated to change the data folder.\nPlease restart the program and specify a new location of the data folder.\n\n!!! WARNING !!!\nIf you change the data folder, you will no more be able to see the data you are currently viewing including e-mail messages and address books. You will have to set up mailbox settings from scratch.",
        "dst": "程序将关闭以更改数据文件夹。\n请重新启动程序，并指定新的数据文件夹位置。\n\n!!! 警告 !!!\n更改数据文件夹后，将无法再查看当前数据（包括邮件和地址簿），且需重新配置所有邮箱设置。"
      }
    ]
  }
]
```

* **`title`**：支持两种模式：
  * **精确模式**（`src` / `dst`，默认）：按精确文本匹配标题并翻译为 `dst`。
  * **正则模式**（`"mode": "regex"`、`"pattern"`、可选 `"replace"`）：用于运行时动态变化的标题（如 Windows 文件夹路径）。省略 `"replace"` 或留空表示仅用于定位消息框、标题保留原文。
* **`message`**：该标题下的有序正文规则数组：
  * **`mode: "exact"`**：用于无动态内容的固定正文。
  * **`mode: "regex"`**：用于含动态内容（姓名、邮箱、数量、路径等）的正文，通过捕获组（`$1`、`$2` 等）原样保留动态值。JSON 中换行用 `\n` 表示，正则元字符（如 `\?`、`\.`）须按正则规则转义。
* **匹配流程**：
  1. **两轮标题匹配**：优先按数组顺序匹配所有**精确标题**分组；仅在精确标题均未命中时，才按数组顺序匹配**正则标题**分组，避免通用正则误吞精确分组。
  2. **正文匹配**：在命中的标题分组内，按 `message` 数组**顺序逐条匹配，第一条命中即返回**。请将更具体、更特殊的规则放在前面。
  3. **标题独立翻译**：当消息框命中了可翻译的标题分组，但 `message` 中无规则命中正文时，插件仍会翻译标题并将正文保留原文。
* **不处理的部分**：
  * 标准按钮（确定 / 取消 / 是 / 否等）自动跟随 Windows 显示语言，无需在数据中声明。
  * 无标题（`NULL` 标题）的消息框不处理。

---

## 9. 运行期安全限额

为保障 `B2.exe` 稳定运行，`locale.dll` 在加载时会校验严格限额（`src/limits.hpp`）。触发任一限额将拒绝对应文件或规则并安全回退到英文原生界面：

| 约束 | 上限值 | 说明 |
| :--- | :--- | :--- |
| 单个文件大小（`kMaxJsonFileBytes`） | `2 MB` | 单个 `.json` 语言文件的 UTF-8 字节上限。 |
| 嵌套深度（`kMaxNestingDepth`） | `20` | JSON 对象/数组的最大嵌套层数。 |
| 字符串长度（`kMaxStringBytes`） | `4096` 字节 | 单条 JSON 字符串的 UTF-8 字节上限。 |
| 正则 pattern 长度（`kMaxRegexPatternBytes`） | `256` 字节 | 单个正则 `pattern` 的 UTF-8 字节上限。 |
| 正则输入长度（`kMaxRegexInputChars`） | `1024` 字符 | 运行期送入正则引擎的最大 UTF-16 字符数。 |
| 数组元素数（`kMaxArrayElements`） | `512` | 任一 JSON 数组（`commands`、`items`、`message` 等）的元素上限。 |
| 运行时 ComboBox 条目数（`kMaxComboItemsRuntime`） | `4096` | 运行时 `ComboBox` 处理的最大条目数。 |
| 语言文件数量（`kMaxLocaleFiles`） | `32` | `PlugIns\locale\` 目录最多扫描的 `.json` 文件数。 |
| 语言标识长度（`kMaxLocaleIdLength`） | `32` 字符 | `locale` 标识最大长度（`^[A-Za-z0-9_-]{1,32}$`）。 |
| 几何调整幅度（`kMaxGeometryAdjustPixels`） | `[-100, 100]` 像素 | `widen_by` 与 `move_by` 允许的带符号像素范围。 |
| 最小控件宽度（`kMinControlWidth`） | `12` 像素 | 负值 `widen_by` 收窄控件时保留的最小宽度。 |

---

## 10. 部署方式

* 将 `locale.dll` 放入 Becky! 的 `PlugIns\` 目录。
* 将 `<locale_id>.json` 文件放入 `PlugIns\locale\` 目录。
* 通过 **Tools → UI Language** 选择目标语言并重启 Becky!；未命中的界面元素将始终保留英文原文。
