[English](LANG_PACK.md) ｜ [简体中文](LANG_PACK.zh-CN.md) ｜ [日本語](LANG_PACK.ja.md)

# Language Pack Specification (For Localization Authors)

Adding a new language to **Becky! Internet Mail** or refining an existing translation requires **no programming knowledge**. Simply copy `en_US.json` from `PlugIns\locale\`, rename it to your target locale code (for example, `cs_CZ.json` or `sv_SE.json`), and edit the UTF-8 JSON file.

---

## 1. Core Concept: Locate → Match → Replace

**Becky-i18n** (`locale.dll`) is a 100% data-driven localization plug-in. The DLL itself contains no translations; all translated strings live in external JSON language files. At runtime, the plug-in follows a strict three-step pipeline:

1. **Locate**: Identify the active window, dialog, or message box and find its corresponding rule node in the language file.
2. **Match**: Look up the UI element using its English source text (`src`) or regular-expression pattern (`pattern`).
3. **Replace**: If matched, output the translation (`dst` or `replace`). If unmatched, leave the original English text untouched—with no guessing or fallback heuristics.

> **Golden Rule for Authors**: Only list the UI elements you want to translate, anchored by their English `src` text (or `pattern`). Any element you omit or leave unmatched will automatically remain in its original English text.

---

## 2. File Naming, Encoding & Top-Level Structure

* **File Naming**: `<locale_id>.json`, where `<locale_id>` must match `^[A-Za-z0-9_-]{1,32}$` (e.g., `en_US`, `zh_CN`, `pt_BR`).
* **File Encoding**: Must be **UTF-8 without BOM**.
* **Inline Comments (`__COMMENT__`)**: Standard JSON does not support `//` or `/* */` comments. You may add a `"__COMMENT__"` string field to any JSON object to leave notes for translators (technical notes are written in English and are not localized). The runtime ignores `"__COMMENT__"` completely:

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 1101,
  "translate": false,
  "__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
  "column_data": [ ... ]
}
```

### Top-Level Sections

Every language file consists of five top-level sections:

```json
{
  "meta": { },
  "menus": { },
  "windows": { },
  "dialogs": { },
  "message_boxes": [ ]
}
```

| Top-Level Key | Contents | How It Is Located |
| :--- | :--- | :--- |
| `meta` | Language pack metadata and access-key rules | — |
| `menus` | Menu bars, popup menus, and menu commands | By `cmd_id` (and popup tree) |
| `windows` | The three resident frames (Main, Compose, Address Book) | By `class_name` |
| `dialogs` | Modal, modeless, and plug-in dialogs | By `match.title` (optionally `parent` and `signature`), or by exact key for plug-in-owned dialogs |
| `message_boxes` | System message boxes (`MessageBox`) | Grouped by `title` (exact or regex), then matched by `message` body |

> **Semantic Keys**: Keys under `"windows"` and `"dialogs"` (such as `"Main"`, `"Compose"`, `"General Setup"`, `"List Of Templates"`) are normally human-readable labels only and do not participate in automatic runtime matching. **Exception:** Plug-in-owned dialogs looked up directly by key (currently `"About Becky! I18n"`) require their exact key name—do not rename them.

---

## 3. Metadata (`meta`) & The Access Key (`&`) Contract

```json
"meta": {
  "locale": "zh_CN",
  "name": "简体中文 (zh_CN)",
  "access_key": "$1(&2)$3",
  "version": "1.0.0",
  "author": "Martin Young"
}
```

| Field | Type | Description |
| :--- | :--- | :--- |
| `locale` | `string` | Unique locale identifier matching the filename (`^[A-Za-z0-9_-]{1,32}$`). |
| `name` | `string` | Display name shown in the **UI Language** picker and **About** dialog. |
| `access_key` | `string` | Mnemonic (`&`) formatting mode: `"as_is"` or a template using `$1`, `&2`, and `$3`. |
| `version` | `string` | Language pack version string (example: `"1.0.0"`). Refer to the bundled `en_US.json` for the latest version. |
| `author` | `string` | Author or maintainer information. |

### 3.1 Normalization of `src` Strings

For menus and mnemonic-capable controls, `src` strings are normalized in a strict order:

1. **Strip trailing tokens first (looping until none remain)**:
   * Strip trailing ASCII spaces (`0x20`).
   * Strip a trailing ASCII ellipsis (`...`) or half-width colon (`:`).
   * Strip a trailing parenthesized access key `(&X)` **only when it contains `&`** (plain parentheses without `&`, such as `View Memo(D)`, are preserved).
2. **Process ampersands (`&`)**: Remove single mnemonic `&` markers and collapse double ampersands (`&&`) into a single literal `"&"`.
3. **Trim both ends**: Strip leading and trailing ASCII spaces (`0x20`). Internal spaces are preserved.

### 3.2 How Runtime Processes `dst` (`as_is` vs. Template Mode)

* **Mode A — `"as_is"`** (used by `en_US.json` or languages managing mnemonics manually): The runtime outputs `dst` verbatim without adding or removing access keys or trailing punctuation. The author is responsible for `&` placement, `&&` escaping, and trailing `...` or `:`.
* **Mode B — Template Mode** (e.g., `"$1(&2)$3"`): Write `dst` as **normalized plain text** without `&` or trailing `...` / `:`. At runtime, the plug-in automatically escapes literal `&`, inserts the access key extracted from the live English `src`, and restores trailing ASCII `...` or `:` (full-width `：` and `…` are not restored automatically):
  * **`$1`**: Translated main text (`dst`).
  * **`&2`**: Access key extracted from the live Win32 `src` (e.g., `&A`).
  * **`$3`**: Trailing ASCII `...` or `:` inherited from the live `src` (mutually exclusive; empty if none). Always place `$3` at the very end of the template.

| Template (`meta.access_key`) | Style | Live `"Save &As..."` (`dst`: `"另存为"`) | Live `"&Cc:"` (`dst`: `"抄送"`) |
| :--- | :--- | :--- | :--- |
| `"$1(&2)$3"` | Trailing parenthesized (CJK standard) | `"另存为(&A)..."` | `"抄送(&C):"` |
| `"[&2]$1$3"` | Leading bracketed | `"[&A]另存为..."` | `"[&C]抄送:"` |
| `"&2-$1$3"` | Leading hyphenated | `"&A-另存为..."` | `"&C-抄送:"` |
| `"&2. $1$3"` | Leading numbered | `"&A. 另存为..."` | `"&C. 抄送:"` |

### 3.3 Per-Entry `"as_is": true`

Adding `"as_is": true` to an individual menu, popup, or control rule bypasses `meta.access_key` post-processing and outputs that entry's `dst` (or regex `replace`) verbatim:

```json
{
  "mode": "regex",
  "pattern": "^Related ML(: ?.*)?$",
  "replace": "关联邮件列表(&R)$1",
  "as_is": true
}
```

---

## 4. General Conventions

* **Exact Matching (`src` / `dst`)**: `src` must match the English UI text verbatim (leading/trailing ASCII spaces are trimmed on load; internal spaces are preserved):

  ```json
  { "src": "Subject", "dst": "主题" }
  ```
* **Regex Matching (`mode` / `pattern` / `replace`)**: Used for strings containing dynamic values (usernames, version numbers, years, counts, folder paths, etc.). Uses ECMAScript regex syntax in `pattern` and capture-group substitutions (`$1`, `$2`, ...) in `replace`.
* **`translate` Switch**: Every node and text entry supports a boolean `"translate"` field (defaults to `true` if omitted):
  * Node-level `"translate": false` skips translating the node's standard text (used for containers, edit fields, or signature controls).
  * Entry-level `"translate": false` skips only that specific entry.
* **Identifier-Less Controls**: Some static labels and containers have no standard Win32 control ID (reported as `65535` or `-1` across host versions). They are represented as `"ctrl_id": 65535` in JSON and anchored by either their exact `src` text **or** a regular-expression rule (`"mode": "regex"` + `"pattern"`, e.g., the `^Copyright\b` label in *About Becky!*). When multiple identifier-less siblings share the same class name, exact-text matches take priority over regex matches; if multiple candidates still match, window order is used as a tiebreaker.
* **Windows Standard Dialog Buttons**: Buttons with standard Windows IDs `1..11` (OK, Cancel, Yes, No, Help, etc.) are handled according to the dialog type. In custom (application- or plug-in-created) dialogs, they are treated just like any other button and can be translated normally via `"src"`/`"dst"` or `"texts"` (or left untranslated with `"translate": false`). In Windows system dialogs (such as `MessageBox`), they automatically follow the Windows display language and do not need to be declared.

---

## 5. Menu System (`menus`)

Menus are decoupled from windows under top-level `"menus"` and divided into two parts:

### 5.1 `menus.popups`

Pure popup menu trees (submenus without a fixed `cmd_id`), organized into three buckets: `"main_frame"`, `"compose"`, and `"address"`. Each node has `translate`, `src`, `dst`, and optional nested `children`.

### 5.2 `menus.commands`

A flat array of actionable commands sorted by `cmd_id`. This pool drives **menu-item text**, **toolbar tooltips** (`tooltip_src` / `tooltip_dst`), and **status-bar help hints** (`hint_src` / `hint_dst`).

Three node forms are supported:

1. **Fixed Single Command**:

   ```json
   { "cmd_id": 101, "translate": true, "src": "Display as Domestic Time", "dst": "显示为本地时间" }
   ```
2. **Multi-Variant Command** (`cmd_id` + `rules`): Used when one `cmd_id` shows different text depending on the active window (e.g., `57636`).
3. **Dynamic Command ID Range** (`cmd_id` + `cmd_id_end` + `rules`): Used for ranges assigned dynamically at runtime. Any runtime text not listed in `rules` (such as user-created dialup names) stays in English:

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

   Common dynamic ranges: `1–100` (owner-draw header fields popup), `10000–10099` (editor/formatting/toolbar commands), `20000–31999` (plug-in commands), `55001–55099` (View → Language), `56001–56099` (Dialup), and `56100–56199` (Plug-Ins Setup).

---

## 6. Windows & Dialogs (`windows`, `dialogs`)

Each entry under `"windows"` or `"dialogs"` specifies `"class_name"`, `"match"`, and recursively mirrors its Win32 child-control tree via `"children"` (including intermediate untitled `#32770` containers).

### 6.1 Decoupled Title Rules (`match.title` Array)

Window and dialog titles are always expressed as a **`title` array** (even when there is only one rule). Each entry has two independent booleans that decouple **locating** from **translating**:

```json
{
  "match": true,
  "translate": true,
  "mode": "exact",
  "src": "General Setup",
  "dst": "常规设置"
}
```

* **`match`**: Whether this entry is used to locate/identify the window.
* **`translate`**: Whether to output the translated title when matched.
* **`mode`**: `"exact"` (`src` / `dst`) or `"regex"` (`pattern`, optional `replace`).

**Difference between `windows` and `dialogs`**:

* **Resident frames (`windows`)** bind by `class_name` rather than title, so their `title` entries set `"match": false` (translation only).
* **Dialogs (`dialogs`)** locate by title, so locating entries set `"match": true`.
* **Key-looked-up plug-in dialogs** (such as `"About Becky! I18n"`) are stored under `"dialogs"` with `"match": false` and `"translate": true` (and no `parent` or `signature`). Because such an entry has no locating anchor, automatic dialog matching skips it to avoid colliding with host dialogs, while the plug-in fetches it directly by its exact key name.

You can also use a regex rule to **locate without translating** dynamic titles (e.g., a search dialog whose title gets a bracketed prefix at runtime):

```json
"title": [
  { "match": true, "translate": true, "mode": "exact", "src": "Search Messages", "dst": "搜索邮件" },
  { "match": true, "translate": false, "mode": "regex", "pattern": "^\\[.*\\] " }
]
```

### 6.2 Dialog Parent Locator (`match.parent`)

Because the same dialog may be opened from different parent windows—or may need to be disambiguated from another dialog with a similar title—`match.parent` restricts which parent window(s) can own the dialog.

Three forms are supported:

1. **Omitted**: No parent restriction; matches regardless of parent window.
2. **Single string**: Requires a specific parent window **class name** (not title):

   ```json
   "parent": "Becky2MainFrame"
   ```
3. **Array (OR semantics)**: Matches if **any** listed class name appears in the dialog's ancestor chain:

   ```json
   "match": {
     "parent": [ "Becky2MainFrame", "Becky2ComposeFrame" ],
     "title": [
       { "match": true, "translate": true, "mode": "exact", "src": "List Of Templates", "dst": "模板列表" }
     ]
   }
   ```

> **Note**: Matching a parentless dialog (`GetParent() == NULL`) is currently unsupported and reserved as a pending item.

### 6.3 Dialog Structural Fingerprint (`match.signature`)

When a dialog has a dynamic or non-unique title, add `"signature"` to declare a small set of **stable child controls** as a structural fingerprint:

```json
"signature": [
  { "class_name": "Button", "ctrl_id": 106 },
  { "class_name": "Button", "ctrl_id": 1470 },
  { "class_name": "Button", "ctrl_id": 119 }
]
```

* Each fingerprint entry uses only `class_name` and `ctrl_id` (no text).
* **Subset containment**: The candidate dialog must contain **all** listed fingerprint controls; any additional controls in the dialog are ignored.
* Choose a few stable, representative controls rather than volatile ones.

---

## 7. Control Translation Rules

### 7.1 Standard Control Text (`texts` / `src` & `dst` / Regex Rules)

Buttons, static labels, and similar controls support both exact and regular-expression text rules, covering initial creation as well as runtime updates via ANSI and wide-character `WM_SETTEXT` paths:

* **Exact text**: Use inline `"src"` / `"dst"` or a multi-variant `"texts"` array:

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

* **Regular-expression text**: Set `"mode": "regex"` with either a single `"pattern"` / `"replace"` pair (including on identifier-less `ctrl_id: 65535` controls) or an ordered `"rules"` array (first match wins):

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

### 7.2 Self-Drawn Control Text & Edit Cue Banners (`draw_texts`)

Some control text is not set via `SetWindowText`—it is either painted directly by the control using GDI `DrawText` (such as custom placeholder text and hover hints in *Headlines Search*) or set as a standard Win32 **edit control cue banner** (`EM_SETCUEBANNER`, the grayed placeholder text inside empty `Edit` fields such as *Creating New Mailbox*). Both mechanisms reuse the same `"draw_texts"` array on the hosting control node, matched by exact `src`:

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

Example for an edit control cue banner (`EM_SETCUEBANNER`):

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

> **Important**: `draw_texts` takes effect **even when the control node itself has `"translate": false`** (so user input inside an `Edit` box is never touched while its placeholder or cue banner text is translated).

### 7.3 ComboBox & Static TreeView Items (`items`)

* **`ComboBox`**: List drop-down entries in `"items"` matched by exact `src` text (independent of item index). Unlisted items (such as installed font names) remain untouched:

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

  Controls carrying internal identifiers (such as signature selectors) must keep `"translate": false`.
* **`SysTreeView32`**: Fixed tree nodes (such as template categories) also use `"items"` matched by exact `src`. Unlisted nodes (account names, user-created folders/templates) stay in English:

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

  The main folder tree (`ctrl_id: 1000`) additionally uses `"image_indices"` and `"root_nodes"` to guard built-in system folders.

### 7.4 List-View Cells (`column_data`)

To translate cell content inside a `SysListView32` (keep `"translate": false` on the list view itself), add `"column_data"` anchored by the English header name (`"column_name"`). Each column supports exact `"items"` or `"mode": "regex"` with `"rules"`:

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

Setting `"column_data": []` explicitly disables cell translation for that list view.

### 7.5 Owner-Drawn GDI Text (`dynamic_data`)

For handle-less text drawn directly by a parent container via `DrawTextA` (such as `Task:`, `Deadline:`, and `Comment:` lines in the Tasks pane), add `"dynamic_data"` on the container node. Rules run in array order as regex substring replacements and take effect **even when the container has `"translate": false`**:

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

### 7.6 Control Geometry Adjustment (`widen_by` / `move_by`)

When a translated label or control is wider than the original English layout, add signed pixel adjustments (range `[-100, 100]`) on `Button` (including GroupBox), `Static`, `Edit`, or `ComboBox` nodes:

* **`widen_by`**: Adjusts width only (positive widens right; negative narrows right, clamped to a minimum width of `12` px).
* **`move_by`**: Shifts horizontal position only (positive moves right; negative moves left).
* Both fields can be combined and apply **even when `"translate": false`**. Out-of-range values or non-whitelisted control classes are ignored.

```json
{ "class_name": "Static", "ctrl_id": 1544, "translate": true, "src": "Status", "dst": "状态", "widen_by": 6 }
```

### 7.7 Other Controls

* **`SysHeader32`**: Column headers inside `SysListView32`.
* **`SysTabControl32`**: Located by tab `index`; supports single `src`/`dst` or multi-variant `"rules"`.
* **`AfxWnd` (`ctrl_id: 12562`)**: Owner-draw MIME tab strip at the bottom of the message view.
* **`ToolbarWindow32` (`ctrl_id: 59392`)**: Button-face text reuses menu command translations automatically.
* **`msctls_statusbar32` (`ctrl_id: 59393`)**: Divided into `"panes"` by `index`, supporting exact `src`/`dst` or regex rules.

---

## 8. Message Boxes (`message_boxes`)

Over 90% of Becky!'s system message boxes share the title `"Message from Becky!"`, while a few use dynamic runtime titles such as a Windows folder path. Message boxes therefore use a **two-level title-grouped structure** supporting both exact and regular-expression titles:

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

* **`title`**: Supports two modes:
  * **Exact mode** (`src` / `dst`, default): Matches the exact title and translates it to `dst`.
  * **Regex mode** (`"mode": "regex"`, `"pattern"`, optional `"replace"`): Matches runtime-varying titles (such as Windows directory paths). Omitting `"replace"` or leaving it empty locates the message box while keeping its original title unchanged.
* **`message`**: An ordered array of body rules under that title:
  * **`mode: "exact"`**: For fixed body text without dynamic values.
  * **`mode: "regex"`**: For body text containing dynamic values (names, email addresses, counts, paths), preserved via capture groups (`$1`, `$2`, ...). Represent line breaks as `\n` in JSON and escape regex metacharacters (such as `\?`, `\.`).
* **Matching Flow**:
  1. **Two-pass title matching**: All **exact-title** groups are evaluated first in array order; **regex-title** groups are evaluated in array order only if no exact-title group matched. This prevents a general regex title from accidentally swallowing an exact-title group.
  2. **Body matching**: Inside the matched title group, evaluate the `message` array **in order; the first match wins**. Place more specific rules before general ones.
  3. **Independent title-only translation**: If a message box matches a title group whose title is translatable, but no rule in `message` matches the body, the plug-in still translates the title and leaves the original body text unchanged.
* **Not Handled**:
  * Standard buttons (OK / Cancel / Yes / No) automatically follow the Windows display language and do not need to be declared.
  * Untitled (`NULL` title) message boxes are not handled.

---

## 9. Runtime Safety Limits

To protect `B2.exe`, `locale.dll` enforces strict limits on load (`src/limits.hpp`). Exceeding any limit rejects the file or rule and falls back safely to the native English UI:

| Constraint | Limit | Description |
| :--- | :--- | :--- |
| Single file size (`kMaxJsonFileBytes`) | `2 MB` | Maximum UTF-8 byte size of a single `.json` language file. |
| Nesting depth (`kMaxNestingDepth`) | `20` | Maximum JSON object/array nesting depth. |
| String length (`kMaxStringBytes`) | `4096` bytes | Maximum UTF-8 byte length of any single JSON string. |
| Regex pattern length (`kMaxRegexPatternBytes`) | `256` bytes | Maximum UTF-8 byte length of a regex `pattern`. |
| Regex input length (`kMaxRegexInputChars`) | `1024` chars | Maximum UTF-16 length evaluated by regex at runtime. |
| Array elements (`kMaxArrayElements`) | `512` | Maximum elements in any JSON array (`commands`, `items`, `message`, etc.). |
| Runtime ComboBox items (`kMaxComboItemsRuntime`) | `4096` | Maximum runtime items processed for a `ComboBox`. |
| Language file count (`kMaxLocaleFiles`) | `32` | Maximum `.json` files scanned in `PlugIns\locale\`. |
| Locale ID length (`kMaxLocaleIdLength`) | `32` chars | Maximum length of `locale` (`^[A-Za-z0-9_-]{1,32}$`). |
| Geometry adjustment (`kMaxGeometryAdjustPixels`) | `[-100, 100]` px | Allowed signed pixel range for `widen_by` and `move_by`. |
| Minimum control width (`kMinControlWidth`) | `12` px | Minimum width preserved when narrowing via negative `widen_by`. |

---

## 10. Deployment

* Place `locale.dll` in Becky!'s `PlugIns\` directory.
* Place your `<locale_id>.json` file in `PlugIns\locale\`.
* Select the language via **Tools → UI Language** and restart Becky!. Any unmatched UI element will remain in English.
