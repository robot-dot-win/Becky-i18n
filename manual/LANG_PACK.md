[English](LANG_PACK.md) ｜ [简体中文](LANG_PACK.zh-CN.md) ｜ [日本語](LANG_PACK.ja.md)

# Language Pack Specification (For Localization Authors)

Adding a new language to Becky! requires **no programming knowledge**. You simply copy `en_US.json` from the `PlugIns\locale\` folder, rename it to your target locale code (for example, `cs_CZ.json` or `sv_SE.json`), and translate fields such as `dst`, `replace`, `hint_dst`, and `tooltip_dst`: `dst` is used for exact menu and control text, `replace` for regular-expression replacement strings, `hint_dst` for status-bar help text, and `tooltip_dst` for toolbar-button hover tooltips.

## 1. File Naming, Encoding & Top-Level Structure

* **File Naming**: `<locale_id>.json`. The `<locale_id>` must match the security whitelist regex `^[A-Za-z0-9_-]{1,32}$` (e.g., `en_US`, `zh_CN`, `fr_FR`).
* **File Encoding**: Must be saved as **UTF-8 without BOM**.
* **Inline Comments (`__COMMENT__`)**: Standard JSON does not support `//` or `/* */` comments. To leave notes or translation warnings for localization authors, you can add a `"__COMMENT__"` string field to any JSON object node. The runtime parser safely ignores unknown metadata keys like `"__COMMENT__"`:

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 1101,
  "translate": false,
  "__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
  "column_data": [ ... ]
}
```

* **Top-Level Keys**: Every language JSON file consists of five top-level objects:
  1. `"meta"`: Metadata and the access key (mnemonic `&`) formatting rule.
  2. `"menus"`: Top-level menu definitions, divided into `"popups"` and `"commands"`.
  3. `"windows"`: Top-level application frame trees (`Main`, `Compose`, `Address Book`), matched at runtime by `class_name`.
  4. `"dialogs"`: General dialog trees (`General Setup`, `Mailbox Setup`, etc.), matched at runtime by `match.title`.
  5. `"message_boxes"`: Message box translation rules, matched at runtime by `match.message`.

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

> **Semantic Keys**: Keys under `"windows"` and `"dialogs"` (such as `"Main"`, `"Compose"`, `"General Setup"`, `"Mailbox Setup"`) are pure human-readable labels and do not participate in runtime matching. The actual Win32 window class is specified in `"class_name"`, and title matching is configured in `"match.title"`.

## 2. Metadata (`meta`) & The Access Key (`&`) Contract

```json
"meta": {
  "locale": "zh_CN",
  "name": "简体中文 (zh_CN)",
  "access_key": "$1(&2)$3",
  "version": "1.1.2",
  "author": "Martin Young"
}
```

| Field | Type | Description |
| :--- | :--- | :--- |
| `locale` | `string` | Unique locale identifier matching the filename (e.g., `"zh_CN"`). |
| `name` | `string` | Display name shown in the **UI Language** dialog's drop-down list (`Tools → UI Language`) and the **About Becky! I18n** dialog (e.g., `"简体中文 (zh_CN)"`). |
| `access_key` | `string` | Mnemonic (`&`) formatting mode: either `"as_is"` or a pattern matching template using `$1`, `&2`, and `$3`. |
| `version` | `string` | Language file version (e.g., `"1.1.2"`). |
| `author` | `string` | Author or maintainer of the language pack. |

### Normalization of `src` Strings

In the language file schema, all `src` strings in menus and mnemonic-capable controls are **normalized** in a strict order:

1. **Strip trailing parts first (looping until no trailing tokens remain)**:
   * Strip trailing ASCII spaces (`0x20`).
   * Strip a trailing ellipsis (`...`, three ASCII dots) or a half-width colon (`:`).
   * Strip a trailing parenthesized access-key notation `(&X)` **only when it contains `&`** (so plain parentheses without `&`, such as `View Memo(D)`, are preserved).
2. **Process ampersands (`&`)**: Remove single mnemonic ampersands (`&`) and collapse double ampersands (`&&`) to a single literal `"&"`.
3. **Trim both ends**: Trim leading and trailing ASCII spaces (`0x20`).

### How Runtime Processes `dst` (`as_is` vs. Pattern Matching Mode)

`locale.dll` supports two distinct modes configured via `meta.access_key`:

#### Mode A: `"as_is"` Mode (Used by `en_US.json`)

* **Behavior**: The runtime outputs `dst` **verbatim without any modification**.
* **Author Responsibility**: The language author has full control and responsibility over the final presentation format in `dst`, including placing `&` before the mnemonic character, escaping literal `&` as `&&`, and preserving original trailing punctuation such as `...` and `:` (e.g., `"src": "Delete Folder"`, `"dst": "De&lete Folder..."`).

#### Mode B: Pattern Matching Mode (e.g., `"$1(&2)$3"`)

* **Behavior**: `dst` is written as **normalized plain text**. Under pattern matching mode, authors **must not** manually write `&` access keys or trailing `...` / `:` in `dst` (e.g., in `zh_CN.json`, simply write `"src": "Delete Folder"`, `"dst": "删除文件夹"`); at runtime the plug-in automatically performs "`&` escaping + access-key insertion + trailing-punctuation (`...` / `:`) restoration".
* **Placeholder Definitions in the Pattern**:
  * **`$1`**: Represents the main text string (the `src` / `dst` body after access keys and trailing punctuation (`...` / `:`) have been stripped).
  * **`&2`**: Represents the **access key** (e.g., `&F`, extracted from the live Win32 `src` string).
  * **`$3`**: Represents the trailing punctuation inherited from the end of the **live Win32 `src` string**: it is `"..."` when the source ends with three ASCII periods, or `":"` when it ends with a half-width colon `:` (the two are mutually exclusive; at most one is matched); otherwise it is the empty string `""`. The runtime automatically appends this punctuation back to the end of the translated text based on the live source, so `dst` does not need to include it. Only ASCII `...` and the half-width colon `:` are recognized; a full-width colon `：` or the single ellipsis character `…` is not restored automatically.
  * **Template ordering rule**: Always place `$3` at the **very end** of the `meta.access_key` template string (all official templates below follow this convention); do not put it before or between `$1` and `&2`.
* **Common Pattern Examples** (illustrated with live `src` = `"Save &As..."`, `dst` = `"另存为"`):

| Pattern (`meta.access_key`) | Placement Style | Rendered Output for `"Save &As..."` |
| :--- | :--- | :--- |
| **`"$1(&2)$3"`** | Trailing parenthesized access key (standard CJK style) | `"另存为(&A)..."` |
| **`"[&2]$1$3"`** | Leading bracketed access key | `"[&A]另存为..."` |
| **`"&2-$1$3"`** | Leading hyphenated access key | `"&A-另存为..."` |
| **`"&2. $1$3"`** | Leading numbered/dotted access key | `"&A. 另存为..."` |

* **Trailing-colon example** (using the Bcc/Cc buttons of the Compose window: the live Win32 `src` is `"&Bcc:"` / `"&Cc:"`, while the normalized entries in the language file are `"src": "Bcc", "dst": "密送"` and `"src": "Cc", "dst": "抄送"`; the template remains `"$1(&2)$3"`):

| Live Win32 `src` | Language-file entry (normalized `src` / `dst`) | Rendered result of `"$1(&2)$3"` |
| :--- | :--- | :--- |
| `"&Bcc:"` | `"src": "Bcc"`, `"dst": "密送"` | `"密送(&B):"` |
| `"&Cc:"` | `"src": "Cc"`, `"dst": "抄送"` | `"抄送(&C):"` |

### Single-Rule `"as_is": true` (Per-Entry Verbatim Output)

Besides the **whole-pack** mode determined by `meta.access_key` (Modes A/B above), `"as_is": true` can be added to an individual menu, popup-menu, or control rule node. When that entry matches, the plug-in skips access-key template post-processing and outputs the entry's `dst` (or `replace` for regex rules) **verbatim**, leaving `&` escaping and trailing punctuation to the author, for example:

```json
{ "src": "Next->", "dst": "&N-->", "as_is": true }
```

In a Mode B language pack, `dst` should normally be normalized plain text without `&`; a per-entry `"as_is": true` is the only exception channel (the other exception is the English master `en_US.json` with `"access_key": "as_is"`, which preserves the original Becky! presentation verbatim). Use it sparingly, only for special entries that the template cannot express.

## 3. Menu System (`menus`)

Menus are decoupled from individual windows and placed at the top level under `"menus"`, split into `"popups"` and `"commands"`.

### 3.1 `menus.popups` (Popup Menu Trees)

Popup containers (submenus without a fixed `cmd_id`) are organized into three window buckets: `"main_frame"`, `"compose"`, and `"address"`. Each node contains `translate`, `src`, `dst`, and optional nested `children`.

### 3.2 `menus.commands` (Global Command Pool)

All actionable menu items in Becky! are stored in one flat array sorted ascending by `cmd_id`. Because Win32 command IDs have global meaning, this pool simultaneously drives **menu-item text**, **toolbar-button hover tooltips**, and **status-bar help text**: `hint_src` / `hint_dst` carry the status-bar help text, while `tooltip_src` / `tooltip_dst` carry the small hover tooltips of toolbar buttons. Both menu/command nodes and toolbar controls may provide `tooltip_*` fields; a tooltip on a node can still take effect independently even when that node has `"translate": false`, and it can be explicitly disabled with `"tooltip_translate": false`.

`menus.commands` supports three node patterns:

1. **Fixed Single Command (`cmd_id` + `src`/`dst`)**
2. **Multi-Variant Command (`cmd_id` + `rules`)**: Used when the same `cmd_id` displays different text depending on the active window (e.g., `57604` or `57636`).
3. **Dynamic Command ID Range (`cmd_id` + `cmd_id_end` + `rules`)**: Used for dynamic ranges where Becky! assigns IDs at runtime. Any runtime item whose text is not in `rules` (such as user-created dialup connection names) is safely left untranslated:
   * `1`–`100` (`"ownerdraw": true`): Header fields popup menus.
   * `10000`–`10099`: Editor, decoding, formatting, charset, and toolbar-specific commands.
   * `20000`–`31999`: Plug-in command range (e.g., PGP plug-in, Voice Attachment plug-in, Full-text Search plug-in, Becky-i18n plug-in).
   * `55001`–`55099`: View → Language character set menu items.
   * `56001`–`56099`: Dialup connection menu items (`(no dialup)`).
   * `56100`–`56199`: Tools → Plug-Ins Setup dynamic items.

## 4. Windows, Dialogs & Message Boxes (`windows`, `dialogs`, `message_boxes`)

Top-level UI rules are split into three peer sections:

* **`"windows"`**: Application frames (`Main`, `Compose`, `Address Book`), matched at runtime by `"class_name"` (e.g., `"Becky2MainFrame"`, `"Becky2ComposeFrame"`, `"Becky2AddressFrame"`).
* **`"dialogs"`**: Modal and modeless dialogs (`General Setup`, `Mailbox Setup`), matched at runtime by `"match.title"` (`exact` or `regex`).
* **`"message_boxes"`**: Message box prompts, matched at runtime by `"match.message"` (`exact` or `regex`).

Each entry under `"windows"` and `"dialogs"` specifies `"class_name"`, `"match"`, and recursively mirrors its Win32 child-control tree through nested `"children"`—including any intermediate untitled structural `#32770` containers so the JSON tree faithfully reflects the runtime HWND hierarchy. Child controls are located precisely by `class_name` and `ctrl_id` (controls without an identifier—reported as `65535` or `-1` across host versions—are matched consistently), optionally supplemented by annotation fields such as `control_subtype`, `tab_page`, and `sdk_role` (descriptive metadata only; they do not participate in runtime matching).

| Control Class (`class_name`) | `ctrl_id` | Translation Configuration in JSON |
| :--- | :--- | :--- |
| **`SysTreeView32`** | `1000` | System folder tree. `"image_indices"` lists the icon indices of built-in folders covered by the current language data (`12`–`23`, plus `38` and `39` used by task folders; the set may grow with host versions), and `"root_nodes"` recognizes dynamic root nodes at runtime (e.g., Query Result). User-created mail folders are never mistranslated. |
| **`SysListView32`** | Various | List view (keeps `"translate": false` on the node itself). Column headers are translated via its child `SysHeader32`; cell content can be translated via the optional `"column_data"` array on the `SysListView32` node (see Section 5.6). |
| **`SysHeader32`** | `0` | List-view column headers inside `SysListView32`. |
| **`AfxWnd` (Tab Strip)** | `12562` | Owner-draw message view bottom tab bar. |
| **`Static`** | Various | Standard labels. Supports optional geometry adjustment (`widen_by` / `move_by`). |
| **`Button`** | Various | Standard push buttons, check boxes, radio buttons, and group boxes. Supports optional geometry adjustment (`widen_by` / `move_by`). Windows standard dialog buttons (IDs `1..11`, such as OK/Cancel/Help) are skipped (`"translate": false`) so the OS displays them in the user's system language. |
| **`Edit`** | Various | Standard edit fields. Supports optional geometry adjustment (`widen_by` / `move_by`) even when `"translate": false`. |
| **`ComboBox`** | Various | Drop-down list items declared in `"items": [{ "src": "...", "dst": "..." }, ...]` and matched by `src` text at runtime. Supports optional geometry adjustment (`widen_by` / `move_by`). Controls that carry internal identifiers (such as signature selectors) must keep `"translate": false`. |
| **`SysTabControl32`** | Various | Tab control located by tab `index`; each tab can use a single `src`/`dst` pair or a `"rules"` array listing multiple text variants for the same tab. |
| **`ToolbarWindow32`** | `59392` | Toolbar. Button-face text reuses the menu translation of the same command, so it does not need to be repeated on the control node. |
| **`msctls_statusbar32`** | `59393` | Bottom status bar divided into `"panes"` by `index`; each pane can use exact `src`/`dst` or `"mode": "regex"` to match dynamic text. |

### 4.1 Title & Message Matching (`match`)

#### Window & Dialog Title Matching (`match.title`)

Each node under `"windows"` and `"dialogs"` declares `"match": { "title": { ... } }`:

* **Non-translated dynamic titles** (such as `Main`, which displays `<AccountName> - Becky!`): set `"translate": false`.
* **Exact title matching**: set `"translate": true, "mode": "exact", "src": "...", "dst": "..."`.
* **Regular-expression title matching**: set `"translate": true, "mode": "regex"` with either a single `"pattern"` / `"replace"` pair or a `"rules"` array. The runtime takes the **first match** from top to bottom (first-match-wins) rather than chaining replacements:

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

#### Message Box Rules (`message_boxes`)

Each entry in the `"message_boxes"` array matches a message box by `"match.message"` (`exact` or `regex`) and provides optional translations for the dialog caption (`"title"`), body text (`"message"`), and custom button labels (`"buttons"`):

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

### 4.2 Control Geometry Adjustment (`widen_by` & `move_by`, Optional)

When a translated label, button, or combo box is wider than the original English control—or needs to be shifted to make room for a neighboring control—you can add signed pixel adjustment fields directly on a `Button`, `Static`, `Edit`, or `ComboBox` control node:

* **`"widen_by"`** (`int`, default `0`): Adjusts the control's width in pixels (positive widens to the right; negative narrows the right edge, clamped at runtime to a minimum width of `kMinControlWidth = 12` px).
* **`"move_by"`** (`int`, default `0`): Shifts the control's horizontal position in pixels (positive moves right; negative moves left).
* **Combinable & Independent of `translate`**: Both fields can be used together on the same node, and they still apply even when `"translate": false` (for example, shifting or narrowing an untranslated `Edit` box next to a widened `Static` label).
* **Bounds**: Both values must be within `[-100, 100]` (`kMaxGeometryAdjustPixels = 100`); out-of-range values are ignored during parsing (not clamped). Non-whitelisted control classes ignore these fields.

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

## 5. Translation Matching Rules

Across menu nodes, window/dialog controls, and status bar panes, translation rules are organized along two orthogonal dimensions:

1. **Rule Cardinality (Single vs. Multi-Rule)**:
   * **Single-Rule Matching**: When a node only needs to match a single text pattern, the matching fields are written directly as properties of that JSON node.
   * **Multi-Rule Matching (`"rules"` array)**: When a single node (such as a dynamic command range, a multi-variant command, a tab strip, or a status bar pane) needs to match multiple candidate strings or patterns, the rules are grouped inside a `"rules": [ ... ]` array.
2. **Matching Mode (Exact vs. Regex)**:
   * **Exact Mapping (`"src"` → `"dst"`)**: Default mode. Performs fast exact string matching (or normalized command lookup) and replaces `"src"` with `"dst"`.
   * **Regular Expression Mode (`"mode": "regex"` + `"pattern"` / `"replace"`)**: Enabled by setting `"mode": "regex"`. Uses ECMAScript regular expressions (`"pattern"`) and a dedicated `"replace"` field supporting capture group substitutions (`$1`, `$2`, etc.).

| Cardinality \ Mode | Exact Mapping (`src` → `dst`) | Regex Matching (`mode: "regex"` + `pattern` / `replace`) |
| :--- | :--- | :--- |
| **Single-Rule** *(Inline fields)* | `"src"` and `"dst"` defined directly on the node. | `"mode": "regex"`, `"pattern"`, and `"replace"` defined directly on the node. |
| **Multi-Rule** *(`"rules"` array)* | `"rules": [ { "src": "...", "dst": "..." }, ... ]` | `"mode": "regex"` with `"rules": [ { "pattern": "...", "replace": "..." }, ... ]` |

### 5.1 Single-Rule + Exact Mapping

Used when a control or fixed command has a single static text label:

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

### 5.2 Multi-Rule + Exact Mapping

Used when a single command ID, dynamic command range, or custom control can display one of several fixed strings at runtime:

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

### 5.3 Single-Rule + Regex Matching

Used when a control or status bar pane displays a single dynamic text format with runtime variables (such as line/column numbers or inline recipient prefixes):

```json
{
  "index": 2,
  "translate": true,
  "mode": "regex",
  "pattern": "^R:(\\d+)(\\s+)C:(\\d+)(\\s+)Lines:(\\d+)(\\s*)$",
  "replace": "行:$1$2列:$3$4总行:$5$6"
}
```

### 5.4 Multi-Rule + Regex Matching

Used when a control or status bar pane can display multiple distinct dynamic string formats that each require regular expression capture groups:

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

### 5.5 Owner-Drawn GDI Text Rules (`dynamic_data`, Optional)

Some Becky! UI is drawn directly by the host with GDI `DrawTextA` and has no corresponding standard control text (for example the `Task:` / `Deadline:` / `Comment:` status lines in the Task pane). Such text cannot be matched by `src` / `dst` control rules; instead, add an optional `"dynamic_data"` array on the container window or control node that hosts the drawing (as a sibling of `"children"`):

```json
"dynamic_data": [
  { "pattern": "^Task:\\s", "replace": "任务：" },
  { "pattern": "^Deadline:", "replace": "截止:" },
  { "pattern": "^Comment:",  "replace": "备注:" }
]
```

* Each element is a regex rule: `"pattern"` uses ECMAScript regex syntax, and `"replace"` is the replacement string with capture-group support (`$1`, `$2`, etc.). Rules run in array order as **substring replacements**, so you may replace only a fixed leading label while preserving dynamic content such as dates or user comments.
* An individual rule may set `"translate": false` to temporarily disable it without deleting it.
* A non-empty `"dynamic_data"` array takes effect even when the containing container node has top-level `"translate": false`—the host often marks such containers `false` and translates the real child controls only through their `children`.
* Its scope is limited to the drawing cycle of that window (including the double-buffered memory DC); owner-drawn surfaces without `"dynamic_data"` configured keep their original host behavior.

### 5.6 List-View Cell Content (`column_data`, Optional)

To translate cell text inside a `SysListView32` (such as profile defaults and connection types in the main profile list, command descriptions in the General Setup shortcut list, MIME actions, or task tags in the mail list), add a `"column_data"` array directly on the `SysListView32` node (while keeping `"translate": false` on the list view itself).

Each entry in `"column_data"` targets a logical column by its English header name (`"column_name"`) and supports either **exact mapping** (`"items"`) or **regular-expression matching** (`"mode": "regex"` + `"rules"`):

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

* Setting `"column_data": []` (an empty array) explicitly disables cell translation for that list view.
* For owner-drawn virtual list views (`LVS_OWNERDRAWFIXED`), both `"items"` (exact match against the original cell text) and `"mode": "regex"` columns in `"column_data"` are evaluated in the `DrawTextA` rendering path (after `"dynamic_data"`).

## 6. Runtime Safety Limits

To guarantee host process stability (`B2.exe`), `locale.dll` enforces strict validation limits (`src/limits.hpp`) when parsing any `.json` language pack. Exceeding any limit causes the plug-in to reject the malformed file/rule and safely fall back to the native `en_US` UI:

| Limit Constant | Max Value | Description |
| :--- | :--- | :--- |
| `kMaxJsonFileBytes` | `2 MB` | Maximum size of a single locale `.json` file (in UTF-8 bytes). |
| `kMaxNestingDepth` | `20` | Maximum JSON object/array nesting depth. |
| `kMaxStringBytes` | `4096` | Maximum UTF-8 byte length of any single JSON string value. |
| `kMaxRegexPatternBytes` | `256` | Maximum UTF-8 byte length of a `regex` `pattern`. |
| `kMaxRegexInputChars` | `1024` | Maximum UTF-16 character length of a runtime string evaluated by regex (longer inputs skip regex matching). |
| `kMaxArrayElements` | `256` | Maximum elements allowed in any JSON array (`commands`, `rules`, `children`, etc.). |
| `kMaxComboItemsRuntime` | `4096` | Maximum runtime item count processed for a `ComboBox` (guards against abnormal control counts while supporting large font lists). |
| `kMaxLocaleFiles` | `32` | Maximum number of `.json` files scanned in the `locale\` directory. |
| `kMaxLocaleIdLength` | `32` | Maximum character length of a locale identifier (`^[A-Za-z0-9_-]{1,32}$`). |
| `kMaxLogFileBytes` | `1 MB` | Maximum diagnostic log file size before automatic truncation/recreation on next startup. |
| `kRegexSmokeTestLength` | `256` | UTF-16 character length of synthetic input used for regex smoke-testing. |
| `kMaxGeometryAdjustPixels` | `100` | Signed pixel bound `[-100, 100]` for `widen_by` and `move_by`; out-of-range values are ignored during parsing rather than clamped. |
| `kMinControlWidth` | `12` | Minimum control width (in pixels) preserved at runtime when narrowing via negative `widen_by`. |