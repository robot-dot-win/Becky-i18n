[English](README.md) ｜ [简体中文](README.zh-CN.md) ｜ [日本語](README.ja.md)

<div align="center">

# ✉️ Becky-i18n

**Non-Intrusive Internationalization & Localization Plug-In for Becky! Internet Mail**

[![Release: v2.0.1](https://img.shields.io/badge/Release-v2.0.1-2e8b57.svg?style=flat-square)](https://github.com/robot-dot-win/Becky-i18n/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-806000.svg?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Win32%20(x86)-404040.svg?style=flat-square)](https://www.rimarts.jp/becky.htm)
[![C++20](https://img.shields.io/badge/std-C%2B%2B20-2b5b84.svg?style=flat-square)](https://en.cppreference.com/w/cpp/20)
[![Sponsor](https://img.shields.io/badge/Sponsor-555555?style=flat-square&logo=githubsponsors)](https://github.com/sponsors/robot-dot-win)
[![Patron](https://img.shields.io/badge/❤%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.md)

</div>

**Becky-i18n** (`locale.dll`) is a modern, non-intrusive, data-driven internationalization (i18n) and localization plug-in for **Becky! Internet Mail**, as well as a **shared in-process localization service for third-party Becky! plug-ins**. Built with C++20 on top of the official Becky! Plug-In SDK, Win32 window subclassing, WinEvent hooks, and narrow-scope API detours, it translates Becky!'s user interface into any language at runtime using external UTF-8 JSON language packs—**without modifying or binary-patching `B2.exe`**—while exposing a pure C ABI and thin C++20 SDK so other plug-ins can localize their own interfaces with isolated language files.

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

Internally, Becky! uses **ANSI MBCS encoding** with UI strings hardcoded inside the executable. Becky! bundles its native language resources into a single executable and lets users pick the native UI language in General Setup. Currently, only **English** (`en`) and **Japanese** (`ja`) are natively supported. Historically, localized editions (such as Chinese, French, or German) circulated on the internet were created by directly binary-patching `B2.exe`—an approach that breaks digital signatures, lags behind official updates, and risks stability issues. Meanwhile, third-party Becky! plug-ins also lacked a shared, standardized way to follow Becky!'s active UI language without shipping separate parsers or coupling their strings into a single monolithic file.

**Becky-i18n** solves both problems cleanly:

1. **Zero Binary Modification**: Works strictly as an in-process plug-in (`locale.dll`) loaded via Becky!'s official Plug-In SDK. You always run the untouched, official `B2.exe`.
2. **100% Data-Driven**: Adding a new language or refining translations requires only editing a human-readable UTF-8 `.json` file—no recompilation needed.
3. **Deep Host UI Coverage**: Translates not only standard menus, toolbars, dialogs, controls, and system message boxes (`message_boxes`), but also complex owner-draw menus (`ETO_GLYPH_INDEX`), custom double-buffered MIME tab strips (`AfxWnd`), dynamic status bar panes, list-view cell content (`column_data`), self-drawn control text and edit cue banners (`draw_texts`), and owner-drawn GDI surfaces (`dynamic_data`), with optional per-control geometry adjustment (`widen_by` / `move_by`) to prevent text clipping.
4. **Shared Localization Service for Third-Party Plug-Ins**: Exports a lightweight, declarative in-process i18n service (`BkLocale_GetApi`) alongside a zero-dependency C++20 header-only shim (`bk_locale.hpp`). Third-party plug-ins ship isolated flat Key-Value JSON packs under `PlugIns\locale\<domain>\`, automatically follow Becky!'s active UI language, and degrade gracefully to their built-in strings when `locale.dll` is not installed.

---

## Project Status & Roadmap

Becky-i18n is actively maintained and ready for daily use. The core host translation engine, the third-party plug-in localization service (`BkLocale_GetApi` C ABI & C++20 SDK), memory-safety guards, menu system, three resident windows, 16 dialogs, a growing collection of system message boxes, and **20 bundled international language packs** are complete and tested.

### Completed

👉 **[Completed Coverage List (`manual/Completed_Lists.md`)](manual/Completed_Lists.md)**

### To-Do (Upcoming Releases)

* [ ] **Remaining Dialogs & Message Boxes**: Additional dialogs (e.g., What's New, Message Property, Tasks Manager) and more message boxes.
* [ ] **Help Documentation**: Localized user manuals and context help documentation.
* [ ] **More International Language Data Files**: Expand community-contributed locales and regional refinements.

---

## Quick Start & Deployment (For End Users)

### 1. Prerequisite: Install `Becky! Internet Mail`

If you do not already have Becky! Internet Mail installed, download and install the latest official release from RimArts:

* **Official Website Download Page**: <https://www.rimarts.jp/becky.htm#download>

> **Note on Host UI Language:** Starting with Ver.2.85.01, users can select one of Becky!'s natively supported UI languages (currently English and Japanese) under **Tools → General Setup → Advanced → UI Language**. For Becky!'s own interface, `Becky-i18n` respects this setting and keeps its host translation engine inactive when a non-English native UI language (such as Japanese) is selected. To localize Becky! itself with `Becky-i18n`, set Becky!'s native UI language to **English** *(or use the English edition on releases prior to Ver.2.85.01)*.
>
> **Third-Party Plug-In Service under Native Localized UI:** Even when the host translation engine is inactive (such as when Becky!'s native UI language is set to Japanese on Ver.2.85.01+, or when `en_US` is selected), the **third-party plug-in localization service** remains active and automatically resolves the active language (e.g., `ja_JP` when Japanese is selected), allowing third-party plug-ins to follow the host language seamlessly.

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
    ├── zh_TW.json      # Traditional Chinese (繁體中文)
    └── <domain>\       # Optional per-plug-in language packs (for third-party plug-ins)
        ├── en_US.json
        └── zh_CN.json
```

> **Note:** When you launch Becky! for the first time after copying `locale.dll`, Becky! may display a prompt asking whether to load the new plug-in `locale.dll`. Click **Yes**.

### 3. Switch UI Language

1. Click the menu **Tools → UI Language** to open the language picker and select your desired language. The dialog previews the selected language in real time as you change the selection.
2. Click **OK** and **restart Becky!** for the selected language to take effect across the entire application (including any third-party plug-ins consuming `locale.dll`).
   * *Technical note:* Clicking **OK** saves the selected locale identifier (e.g., `zh_CN`) to the Windows Registry under `HKEY_CURRENT_USER\Software\RimArts\B2\Settings` (value name: `Locale`, type: `REG_SZ`, default: `en_US`). By design, `Becky-i18n` performs a clean translation pass on startup rather than hot-swapping live window handles mid-session.

> **⚠️ Important Note on Windows System Locale (If Menus or Folder Tree Appear as `"?"`):**
> Because Becky! (`B2.exe`) is internally an ANSI/MBCS application, certain Win32/MFC paths rely on your Windows **Language for non-Unicode programs** (system ANSI code page). If you notice that menus or the folder tree display as question marks (`"?"`) after switching languages:
> 1. Open Windows **Control Panel → Region → Administrative** tab.
> 2. Click **Change system locale...** and select the region/language matching your chosen UI language.
> 3. Restart your computer.

---

## Language Pack Specification (For Localization Authors)

Adding a new language for Becky!'s host interface or refining an existing translation requires **no programming knowledge**. Simply copy `en_US.json` from `PlugIns\locale\`, rename it to your target locale code (e.g., `cs_CZ.json`), and edit the UTF-8 JSON file. Any UI element omitted or unmatched in the language file automatically stays in its original English text.

For the complete host schema reference—covering file naming, inline comments (`__COMMENT__`), metadata & the access key (`&`) contract, menu pools (`menus`), the three top-level UI sections (`windows`, `dialogs`, `message_boxes`), decoupled title matching and translation (`match.title`), dialog locators (`parent` and structural `signature`), control text rules (`texts`, `draw_texts` including edit cue banners, `items`, `column_data`, `dynamic_data`), regex title/body message-box rules, geometry adjustments (`widen_by` / `move_by`), and runtime safety limits—please see the dedicated manual:

👉 **[Language Pack Specification (`manual/LANG_PACK.md`)](manual/LANG_PACK.md)**

---

## Third-Party Plug-In Localization SDK (For Plug-In Developers)

If you develop a third-party plug-in for **Becky! Internet Mail**, you do not need to write your own JSON parser, maintain a separate language switcher, or bundle strings into Becky!'s host language pack. `locale.dll` provides a **declarative, domain-isolated i18n service** designed specifically for third-party plug-ins:

* **Zero Implicit Coupling**: Plug-ins never link a `.lib` and never call `LoadLibrary("locale.dll")`. They probe an already-loaded `locale.dll` at runtime via `GetModuleHandleW` + `GetProcAddress("BkLocale_GetApi")` and transparently fall back to built-in strings if `locale.dll` is absent or disabled.
* **Pure C ABI + Thin C++20 Shim**: Use `include/bk_locale_abi.h` from any language (C, C++, Rust, Delphi), or drop in `include/bk_locale.hpp` (`bki18n::PluginLocale`) for `constexpr` static construction, `std::call_once` lazy binding, zero-copy `std::wstring_view` lookups, and `std::vformat` formatting with automatic fallback on malformed templates.
* **Isolated Flat Key-Value Packs (Schema v1)**: Ship your plug-in's translations in `PlugIns\locale\<domain>\<locale_id>.json` with strict one-step overlay fallback (`<target>` → `en_US` → built-in default).

For the complete developer guide—covering architecture, active locale precedence, host admission & lifecycle rules, the C++20 `PluginLocale` wrapper, the `BkLocaleApiV1` C ABI reference, Plug-In Language Pack Schema v1, runtime safety limits, and integration examples—please see the dedicated SDK manual:

👉 **[Third-Party Plug-In Localization SDK (`manual/SDK.md`)](manual/SDK.md)**

---

## Technical Architecture & Building from Source (For Developers)

### 1. Core Architecture

Because Becky! hardcodes its UI strings and uses a mix of standard Win32 controls, MFC views, and custom GDI owner-drawn surfaces, while third-party plug-ins have source access and need a clean native API, `locale.dll` is organized as two independent engines sharing a common locale, logging, and hardening foundation:

1. **Host Engine — SDK Callbacks, WinEvent Hooks & Window Subclassing (`UiTranslator`)**:
   * Hooks into Becky!'s exported `BKC_On*` lifecycle callbacks and installs a same-thread out-of-context `SetWinEventHook` (`EVENT_OBJECT_CREATE`) to bind resident windows and modal dialogs without inline-hooking dialog creation APIs.
   * Locates dialogs reliably via decoupled `match.title` rules, optional `parent` ancestor matching (single class name or OR array), and structural `signature` fingerprinting.
   * Recursively walks the HWND hierarchy of windows and dialogs and subclasses target window procedures to intercept notifications, translate standard controls and list-view cells, and apply optional per-control geometry adjustments, while skipping subclassing on static-item trees to keep the resident folder tree isolated.
   * Matches identifier-less controls (`65535` / `-1`) consistently using both exact-text and regular-expression anchoring, while keeping Windows standard dialog buttons (IDs `1..11`) untranslated by default and leaving internal identifier controls untouched.
2. **Host Engine — Narrow-Scope Win32/GDI API Detours (`ApiHooks` via MinHook)**:
   * Owner-draw header popup menu (`ExtTextOutW` + EMF pre-replay) and Compose priority menu (`ETO_GLYPH_INDEX`).
   * Owner-drawn MIME tab strip interception; the same `DrawTextA` / `DrawTextW` channel also translates self-drawn control text (`draw_texts`), handle-less owner-drawn GDI text (`dynamic_data`), and owner-drawn virtual list-view cells.
   * Edit control cue banner interception (`EM_SETCUEBANNER` via `SendMessageA`, reusing `draw_texts`) and wide-character `WM_SETTEXT` translation for dynamically updated `Static` and `Button` controls.
   * Message box interception (`message_boxes`) supporting exact and regular-expression title matching (with exact groups prioritized), body localization, and independent title-only translation when no body rule matches.
   * Zero-overhead pass-through & memory safety: Unmatched calls pass through with near-zero overhead. All pointers inspected in hooks and callbacks are validated via user-mode address range checks and SEH readability probes so exceptions never escape into `B2.exe`.
3. **Third-Party Plug-In I18n Service (`PluginI18nService`)**:
   * Isolated declarative localization subsystem exporting a single versioned C ABI entry point (`BkLocale_GetApi`, ordinal `@17` in `locale.def`).
   * Protected by a host admission gate set inside `DllMain` (`DLL_PROCESS_ATTACH`) once `CBeckyAPI::InitAPI()` succeeds (with `BKC_OnPlugInInfo` retained only as an idempotent mark), causing unauthorized `LoadLibrary` calls from outside Becky! to fail during loading.
   * Determines active locale by probing `BKA_GetUILanguage()` (Becky! Ver.2.85.01+) with non-baseline host languages taking precedence, falling back to the registry `Locale` setting and finally `en_US`.
   * Manages per-domain immutable dictionaries (`locale\<domain>\`) via a fixed-capacity slot + generation opaque handle table (`std::shared_mutex` read concurrency), eager overlay merge (`en_US.json` + `<target>.json`), and one-shot strict UTF-8 → UTF-16LE conversion on load.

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
│   ├── locale.def       # Module definition (BKC_On* + BkLocale_GetApi)
│   ├── include/         # Public SDK headers (bk_locale_abi.h, bk_locale.hpp)
│   ├── res/             # Embedded icon and resource script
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

Official release builds leave `BECKY_VERSION_SUFFIX` empty; the major/minor/patch version comes directly from the top-level `project(... VERSION ...)`. For pre-release builds, pass `-DBECKY_VERSION_SUFFIX=<identifier>` at configure time to append a SemVer pre-release suffix to the generated DLL file version and `version.hpp` (quote the argument in PowerShell when it contains a dot):

```powershell
cmake -S . -B build -A Win32 "-DBECKY_VERSION_SUFFIX=rc.1"
cmake --build build --config Release
```

The example above appends `-rc.1` to the configured project version (producing `<major>.<minor>.<patch>-rc.1`) with the `VS_FF_PRERELEASE` flag set.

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
