[English](README.md) ｜ [简体中文](README.zh-CN.md) ｜ [日本語](README.ja.md)

<div align="center">

# ✉️ Becky-i18n

**Non-Intrusive Internationalization & Localization Plug-In for Becky! Internet Mail**

[![Release: v1.0.0](https://img.shields.io/badge/Release-v1.0.0-2e8b57.svg?style=flat-square)](https://github.com/robot-dot-win/Becky-i18n/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-806000.svg?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Win32%20(x86)-404040.svg?style=flat-square)](https://www.rimarts.jp/becky.htm)
[![C++20](https://img.shields.io/badge/std-C%2B%2B20-2b5b84.svg?style=flat-square)](https://en.cppreference.com/w/cpp/20)
[![Sponsor](https://img.shields.io/badge/Sponsor-555555?style=flat-square&logo=githubsponsors)](https://github.com/sponsors/robot-dot-win)
[![Patron](https://img.shields.io/badge/❤%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.md)

</div>

**Becky-i18n** (`locale.dll`) is a modern, non-intrusive, data-driven internationalization (i18n) and localization plug-in for **Becky! Internet Mail**. Built with C++20 on top of the official Becky! Plug-In SDK, Win32 window subclassing, WinEvent hooks, and narrow-scope API detours, it translates Becky!'s user interface into any language at runtime using external UTF-8 JSON language packs—**without modifying or binary-patching `B2.exe`**.

---

## About

### The Host Application: Becky! Internet Mail

[**Becky! Internet Mail**](https://www.rimarts.jp/becky.htm) (developed by **RimArts, Inc.**) is a legendary Windows email client with over 30 years of continuous evolution. Written natively in Visual C++ for Win32, it remains a favorite among power users worldwide thanks to its defining characteristics:

* **Time-Tested & Actively Maintained**: Over three decades of proven reliability, running seamlessly on the latest Windows releases.
* **Pure Native Windows Application**: Built directly on Win32/MFC without bloated web frameworks.
* **Minimal Resource Footprint & Blazing Speed**: Starts instantaneously, consumes a fraction of the memory of modern clients, and handles hundreds of thousands of emails effortlessly.
* **Rock-Solid Stability**: Crash-free in nearly all cases.
* **Classic, Clean, and Intuitive UI**: A distraction-free, keyboard-friendly interface designed for maximum productivity.

### Why Becky-i18n?

Internally, Becky! uses **ANSI MBCS encoding** with UI strings hardcoded inside the executable, and RimArts officially provides only **English** and **Japanese** editions. Historically, localized editions (such as Chinese, French, or German) circulated on the internet were created by directly binary-patching `B2.exe`—an approach that breaks digital signatures, lags behind official updates, and risks stability issues.

**Becky-i18n** solves this permanently:

1. **Zero Binary Modification**: Works strictly as an in-process plug-in (`locale.dll`) loaded via Becky!'s official Plug-In SDK. You always run the untouched, official `B2.exe`.
2. **100% Data-Driven**: Adding a new language or refining translations requires only editing a human-readable UTF-8 `.json` file—no recompilation needed.
3. **Deep UI Coverage**: Translates not only standard menus, toolbars, dialogs, controls, and system message boxes (`message_boxes`), but also complex owner-draw menus (`ETO_GLYPH_INDEX`), custom double-buffered MIME tab strips (`AfxWnd`), dynamic status bar panes, list-view cell content (`column_data`), self-drawn control text (`draw_texts`), and owner-drawn GDI surfaces (`dynamic_data`), with optional per-control geometry adjustment (`widen_by` / `move_by`) to prevent text clipping.

---

## Project Status & Roadmap

**v1.0.0** is the first stable release. The core translation engine, memory-safety guards, UI Language Picker, Menu System, three resident windows, nine core dialogs, a number of system message boxes, and 20 international language packs are complete and tested.

### Completed in v1.0.0

* ✅ **Main Window**:
  * System Folder TreeView and dynamic root nodes.
  * Mail & Profile ListView column headers and cell content.
  * Message View header labels and Agent/Task controls.
  * Custom Owner-Draw Message View tab strip for MIME parts.
  * Status Bar dynamic panes.
  * Tasks View-related UI elements.
* ✅ **Menu System & Toolbars**:
  * Top-level and nested popup menus across Main Frame, Compose Window, and Address Book.
  * Global command pool covering fixed commands, multi-variant commands, dynamic ID ranges, toolbar tooltips, and status bar help hints.
  * Custom Owner-Draw header fields popup menu and Compose priority menu.
* ✅ **Compose Window**:
  * Standard control and button labels, along with their tooltips, across Compose, Reply, Forward, Template.
  * Data-driven regular-expression translation of window titles.
  * **Inline HTML editor toolbar** commands and status hints.
* ✅ **Address Book Window**:
  * Persistent toolbar button-face text.
  * Buttons, lists, combo boxes, and list-view headers.
  * Bottom status bar panes.
* ✅ **Dialogs (9 Dialogs)**:
  * **General Setup**: Complete localization of all **12 preference tabs** and their child controls.
  * **Mailbox Setup**: Complete localization of all **5 configuration tabs** and their child controls.
  * **Find / Mail Query**: Search options, filters, result list columns, and dynamic titles.
  * **Headlines Search**: Self-drawn placeholder text and hover hint.
  * **Add to Address Book**, **Address Group**, and **Choosing an Address Group**: All tabs, vCard properties, search controls, and group dialogs.
  * **List Of Templates**: Template tree categories and preview controls.
  * **UI Language Picker**: Data-driven modal dialog with **real-time preview** of the selected language.
* ✅ **Message Boxes**:
  * A number of confirmation and warning message boxes.
* ✅ **20 International Language Data Files (`locale/*.json`)**:
  * `en_US.json` — English (Baseline template)
  * `de_DE.json` — German (Deutsch)
  * `es_ES.json` — Spanish (Español)
  * `fr_FR.json` — French (Français)
  * `id_ID.json` — Indonesian (Bahasa Indonesia)
  * `it_IT.json` — Italian (Italiano)
  * `ja_JP.json` — Japanese (日本語)
  * `ko_KR.json` — Korean (한국어)
  * `ms_MY.json` — Malay (Bahasa Melayu)
  * `nl_NL.json` — Dutch (Nederlands)
  * `pl_PL.json` — Polish (Polski)
  * `pt_BR.json` — Brazilian Portuguese (Português do Brasil)
  * `pt_PT.json` — Portuguese (Português)
  * `ru_RU.json` — Russian (Русский)
  * `th_TH.json` — Thai (ไทย)
  * `tr_TR.json` — Turkish (Türkçe)
  * `uk_UA.json` — Ukrainian (Українська)
  * `vi_VN.json` — Vietnamese (Tiếng Việt)
  * `zh_CN.json` — Simplified Chinese (简体中文)
  * `zh_TW.json` — Traditional Chinese (繁體中文)

### To-Do (Upcoming Releases)

* [ ] **Remaining Dialogs & Message Boxes**: Additional dialogs (e.g., What's New, Message Property, Tasks Manager) and more message boxes.
* [ ] **Help Documentation**: Localized user manuals and context help documentation.
* [ ] **More International Language Data Files**: Expand community-contributed locales and regional refinements.

---

## Quick Start & Deployment (For End Users)

### 1. Prerequisite: Install `Becky! Internet Mail`

If you do not already have Becky! Internet Mail installed, download and install the official **English edition** from RimArts:

* **Official Website Download Page**: <https://www.rimarts.jp/becky.htm#download>

> **Note on Host UI Language:** `Becky-i18n` respects the host's built-in UI language and stays inactive when the host already provides a localized interface (for example, the official Japanese edition of Becky!). To use `Becky-i18n`, run it with the official **English edition**.

### 2. Deploy `Becky-i18n`

1. Download the latest `Becky-i18n` release archive from the [GitHub Releases](https://github.com/robot-dot-win/Becky-i18n/releases) page.
2. Locate your Becky! **`PlugIns`** directory. According to the Becky! specification, this can be either:
   * `[Becky! Program Directory]\PlugIns\` (e.g., `C:\Program Files (x86)\RimArts\B2\PlugIns\`), **or**
   * `[Becky! Data Directory]\PlugIns\`
3. Copy `locale.dll` and the `locale\` subfolder (containing the `.json` language files) into the `PlugIns\` directory so that the layout looks like this:

```text
PlugIns\
├── locale.dll          # Becky-i18n plug-in program
└── locale\             # Language pack directory
    ├── en_US.json      # English (Default / Baseline)
    ├── de_DE.json      # German (Deutsch)
    ├── es_ES.json      # Spanish (Español)
    ├── fr_FR.json      # French (Français)
    ├── id_ID.json      # Indonesian (Bahasa Indonesia)
    ├── it_IT.json      # Italian (Italiano)
    ├── ja_JP.json      # Japanese (日本語)
    ├── ko_KR.json      # Korean (한국어)
    ├── ms_MY.json      # Malay (Bahasa Melayu)
    ├── nl_NL.json      # Dutch (Nederlands)
    ├── pl_PL.json      # Polish (Polski)
    ├── pt_BR.json      # Brazilian Portuguese (Português do Brasil)
    ├── pt_PT.json      # Portuguese (Português)
    ├── ru_RU.json      # Russian (Русский)
    ├── th_TH.json      # Thai (ไทย)
    ├── tr_TR.json      # Turkish (Türkçe)
    ├── uk_UA.json      # Ukrainian (Українська)
    ├── vi_VN.json      # Vietnamese (Tiếng Việt)
    ├── zh_CN.json      # Simplified Chinese (简体中文)
    └── zh_TW.json      # Traditional Chinese (繁體中文)
```

> **Note:** When you launch Becky! for the first time after copying `locale.dll`, Becky! may display a prompt asking whether to load the new plug-in `locale.dll`. Click **Yes**.

### 3. Switch UI Language

1. Click the menu **Tools → UI Language** to open the language picker and select your desired language. The dialog previews the selected language in real time as you change the selection.
2. Click **OK** and **restart Becky!** for the selected language to take effect across the entire application.
   * *Technical note:* Clicking **OK** saves the selected locale identifier (e.g., `zh_CN`) to the Windows Registry under `HKEY_CURRENT_USER\Software\RimArts\B2\Settings` (value name: `Locale`, type: `REG_SZ`, default: `en_US`). By design, `Becky-i18n` performs a clean translation pass on startup rather than hot-swapping live window handles mid-session.

> **⚠️ Important Note on Windows System Locale (If Menus or Folder Tree Appear as `"?"`):**
> Because Becky! (`B2.exe`) is internally an ANSI/MBCS application, certain Win32/MFC paths rely on your Windows **Language for non-Unicode programs** (system ANSI code page). If you notice that menus or the folder tree display as question marks (`"?"`) after switching languages:
> 1. Open Windows **Control Panel → Region → Administrative** tab.
> 2. Click **Change system locale...** and select the region/language matching your chosen UI language.
> 3. Restart your computer.

---

## Language Pack Specification (For Localization Authors)

Adding a new language or refining an existing translation requires **no programming knowledge**. Simply copy `en_US.json` from `PlugIns\locale\`, rename it to your target locale code (e.g., `cs_CZ.json`), and edit the UTF-8 JSON file. Any UI element omitted or unmatched in the language file automatically stays in its original English text.

For the complete schema reference—covering file naming, inline comments (`__COMMENT__`), metadata & the access key (`&`) contract, menu pools (`menus`), the three top-level UI sections (`windows`, `dialogs`, `message_boxes`), decoupled title matching and translation (`match.title`), dialog locators (`parent` and structural `signature`), control text rules (`texts`, `draw_texts`, `items`, `column_data`, `dynamic_data`), geometry adjustments (`widen_by` / `move_by`), and runtime safety limits—please see the dedicated manual:

👉 **[Language Pack Specification (`manual/LANG_PACK.md`)](manual/LANG_PACK.md)**

---

## Technical Architecture & Building from Source (For Developers)

### 1. Core Translation Engine

Because Becky! hardcodes its UI strings and uses a mix of standard Win32 controls, MFC views, and custom GDI owner-drawn surfaces, `locale.dll` employs a non-intrusive dual-path interception architecture:

1. **SDK Callbacks, WinEvent Hooks & Window Subclassing (`UiTranslator`)**:
   * Hooks into Becky!'s exported `BKC_On*` lifecycle callbacks and installs a same-thread out-of-context `SetWinEventHook` (`EVENT_OBJECT_CREATE`) to bind resident windows and modal dialogs without inline-hooking dialog creation APIs.
   * Locates dialogs reliably via decoupled `match.title` rules, optional `parent` ancestor matching (single class name or OR array), and structural `signature` fingerprinting.
   * Recursively walks the HWND hierarchy of windows and dialogs and subclasses target window procedures to intercept notifications, translate standard controls and list-view cells, and apply optional per-control geometry adjustments, while skipping subclassing on static-item trees to keep the resident folder tree isolated.
   * Matches identifier-less controls (`65535` / `-1`) consistently, while leaving Windows standard dialog buttons (IDs `1..11`) and internal identifier controls untouched.
2. **Narrow-Scope Win32/GDI API Detours (`ApiHooks` via MinHook)**:
   * Owner-draw header popup menu (`ExtTextOutW` + EMF pre-replay) and Compose priority menu (`ETO_GLYPH_INDEX`).
   * Owner-drawn MIME tab strip interception; the same `DrawTextA` / `DrawTextW` channel also translates self-drawn control text (`draw_texts`), handle-less owner-drawn GDI text (`dynamic_data`), and owner-drawn virtual list-view cells.
   * Message box interception (`message_boxes`) for title-grouped exact and regular-expression body localization.
   * Zero-overhead pass-through & memory safety: Unmatched calls pass through with near-zero overhead. All pointers inspected in hooks and callbacks are validated via user-mode address range checks and SEH readability probes so exceptions never escape into `B2.exe`.

### 2. Development Environment & Third-Party Dependencies

#### Compiler & Platform Requirements

* **OS**: Windows 10 (or newer).
* **Compiler**: **Visual Studio 2022** (or newer) with the **Desktop development with C++** workload (MSVC toolchain).
* **C++ Standard**: **C++20** (`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`, `/utf-8 /W3 /permissive- /EHsc`).
* **Target Architecture**: **32-bit x86 (`Win32`) ONLY**. Because Becky! (`B2.exe`) is a 32-bit executable, CMake explicitly checks `CMAKE_SIZEOF_VOID_P` and aborts with a `FATAL_ERROR` if configured for 64-bit.
* **CRT Linkage**: **Static CRT** (`MultiThreaded` `/MT` for Release, `MultiThreadedDebug` `/MTd` for Debug) so `locale.dll` runs on any Windows machine without requiring VC++ Redistributable installations.
* **Build System**: **CMake ≥ 3.15**

#### External SDK & Third-Party Libraries (Offline Local Build)

By design, `CMakeLists.txt` does **not** fetch code from the internet during build time. It requires the official **Becky! Plug-In SDK** and two open-source libraries cloned locally:

1. **Becky! Official Plug-In SDK (`Becky-SDK`)**
   * **Download**: Available from the official Becky! download page: <https://www.rimarts.jp/becky.htm#download>
   * **Required Files**: `BeckyAPI.cpp` and `BeckyApi.h`
2. **nlohmann/json** (Header-only JSON library for Modern C++)
   * **Repository**: <https://github.com/nlohmann/json>
3. **MinHook** (Minimalistic x86/x64 API Hooking Library for Windows)
   * **Repository**: <https://github.com/TsudaKageyu/minhook>

#### Recommended Directory Layout

Place `Becky-SDK`, `nlohmann/json`, and `minhook` as sibling directories next to `Becky-i18n`:

```text
<workspace>/
├── Becky-i18n/          # This repository
│   ├── CMakeLists.txt   # Top-level CMake build script
│   ├── locale.def       # Module definition
│   └── src/             # C++ source files
├── Becky-SDK/           # Becky! Plug-In SDK
├── nlohmann/
│   └── json/            # git clone https://github.com/nlohmann/json.git
└── minhook/             # git clone https://github.com/TsudaKageyu/minhook.git
```

### 3. Building `locale.dll`

#### Option A: Using the Default Sibling Directory Layout

Open PowerShell or Command Prompt and run:

```powershell
# 1. Clone dependencies into sibling directories
git clone https://github.com/nlohmann/json.git nlohmann/json
git clone https://github.com/TsudaKageyu/minhook.git minhook
# (Ensure Becky-SDK/ with BeckyAPI.cpp & BeckyApi.h is also placed in the same parent folder)

# 2. Configure and build Becky-i18n (MUST specify -A Win32)
cd Becky-i18n
cmake -S . -B build -A Win32
cmake --build build --config Release
```

#### Option B: Specifying Custom Dependency Paths

If your SDK or third-party repositories are stored elsewhere, pass their absolute paths via `-D`:

```powershell
cd Becky-i18n
cmake -S . -B build -A Win32 `
  -DBECKY_SDK_DIR="D:/sdk/Becky-SDK" `
  -DNLOHMANN_JSON_DIR="D:/third_party/json" `
  -DMINHOOK_DIR="D:/third_party/minhook"

cmake --build build --config Release
```

Once built, the compiled plug-in binary will be located at `build/Release/locale.dll`.

#### Optional: Appending a Pre-Release Suffix to the DLL Version Resource

Official release builds (such as `1.0.0`) leave `BECKY_VERSION_SUFFIX` empty; the major/minor/patch version comes directly from the top-level `project(... VERSION ...)`. For pre-release builds, pass `-DBECKY_VERSION_SUFFIX=<identifier>` at configure time to append a SemVer pre-release suffix to the generated DLL file version and `version.hpp` (quote the argument in PowerShell when it contains a dot):

```powershell
cmake -S . -B build -A Win32 "-DBECKY_VERSION_SUFFIX=rc.1"
cmake --build build --config Release
```

The example above produces version `1.0.0-rc.1` with the `VS_FF_PRERELEASE` flag set.

---

## Intellectual Property, Credits & Third-Party Notices

This project respects the intellectual property rights of all original authors and third-party open-source projects:

1. **Becky! Internet Mail & Becky! Plug-In SDK**
   * **Copyright © RimArts, Inc. All rights reserved** (<https://www.rimarts.jp/>)
   * *Becky! Internet Mail* is a registered trademark and proprietary software of RimArts, Inc., authored by Tomohiro Norimatsu
   * `Becky-i18n` is an independent, community-driven open-source plug-in and is not affiliated with, sponsored by, or officially endorsed by RimArts, Inc.
2. **JSON for Modern C++ (`nlohmann/json`)**
   * **Copyright © 2013–2026 Niels Lohmann** (<https://github.com/nlohmann/json>)
   * Licensed under the **MIT License**
3. **MinHook — The Minimalistic x86/x64 API Hooking Library for Windows**
   * **Copyright © 2009–2017 Tsuda Kageyu. All rights reserved** (<https://github.com/TsudaKageyu/minhook>)
   * Licensed under the **BSD 2-Clause License**
4. **Becky-i18n (`locale.dll` & Language Packs)**
   * **Copyright © 2026 Martin Young & Becky-i18n Contributors**
   * Licensed under the **MIT License**

---

## Patronage & Sponsorship

🙏 Your patronage would directly fuel this project: [![Patron](https://img.shields.io/badge/❤%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.md)

---

## License

This project is open-source software licensed under the [MIT License](LICENSE).
