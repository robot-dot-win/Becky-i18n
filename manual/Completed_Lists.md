[English](Completed_Lists.md) ｜ [简体中文](Completed_Lists.zh-CN.md) ｜ [日本語](Completed_Lists.ja.md)

# Completed Localization Coverage

This document lists the UI areas, dialogs, message boxes, third-party plug-in SDK capabilities, and bundled language packs currently completed and tested in **Becky-i18n**. For project overview, deployment instructions, and upcoming roadmap items, see [README](../README.md).

---

## Resident Windows

* ✅ **Main Window**:
  * System Folder TreeView and dynamic root nodes.
  * Mail & Profile ListView column headers and cell content.
  * Message View header labels and Agent/Task controls.
  * Custom Owner-Draw Message View tab strip for MIME parts.
  * Status Bar dynamic panes.
  * Tasks View-related UI elements.
* ✅ **Compose Window**:
  * Standard control and button labels, along with their tooltips, across Compose, Reply, Forward, Preview, and Template modes.
  * Data-driven regular-expression translation of window titles.
  * **Inline HTML editor toolbar** commands and status hints.
* ✅ **Address Book Window**:
  * Persistent toolbar button-face text.
  * Buttons, lists, combo boxes, and list-view headers.
  * Bottom status bar panes.

---

## Menu System & Toolbars

* ✅ Top-level and nested popup menus across Main Frame, Compose Window, and Address Book.
* ✅ Global command pool covering fixed commands, multi-variant commands, dynamic ID ranges, toolbar tooltips, and status bar help hints.
* ✅ Custom Owner-Draw header fields popup menu and Compose priority menu.

---

## Dialogs

* ✅ **General Setup**: Complete localization of all **12 preference tabs** and their child controls, including runtime Spelling Checker language status updates on the Editor tab.
* ✅ **Mailbox Setup**: Complete localization of all **5 configuration tabs** and their child controls.
* ✅ **Find / Mail Query**: Search options, filters, result list columns, and dynamic titles.
* ✅ **Headlines Search**: Self-drawn placeholder text and hover hint.
* ✅ **Add to Address Book**, **Address Group**, and **Choosing an Address Group**: All tabs, vCard properties, search controls, and group dialogs.
* ✅ **List Of Templates**: Template tree categories and preview controls.
* ✅ **UI Language Picker**: Data-driven modal dialog with **real-time preview** of the selected language.
* ✅ **Creating New Mailbox**: Form labels, protocol guidance text, and edit control cue banners (grayed placeholder hints).
* ✅ **Folder Compaction**: Compaction mode options, header-removal descriptions, and usage notes.
* ✅ **Import/Export**: Import and export format options and related dialog controls.
* ✅ **Installing Plug-in**: Plug-in installation dialog text and controls.
* ✅ **Registration Notification**: Shareware notice, licensing instructions, and ordering/registration action buttons.
* ✅ **User Registration**: Registration form fields, permanent passcode-hiding option, and dialog buttons.
* ✅ **About Becky!**: Program version line, license attribution, copyright notice, and download/registration buttons.
* ✅ **About Becky! I18n**: Plug-in setup/about dialog (plug-in info with clickable homepage link, active language pack details, and Plug-in SDK summary).

---

## Message Boxes (Partial)

* ✅ Confirmation, warning, and operation-result message boxes under `"Message from Becky!"`.
* ✅ Dynamic-title message boxes matched via regular expressions.
* ✅ Independent title-only translation when a message box matches a title rule without a matching body rule.

---

## Third-Party Plug-In Localization Service (SDK)

* ✅ **Pure C ABI (`include/bk_locale_abi.h`)**: Single versioned export (`BkLocale_GetApi`), `BkLocaleApiV1` function table (`__stdcall`), opaque slot + generation handles, status codes, and exception firewall.
* ✅ **Thin C++20 Header-Only Shim (`include/bk_locale.hpp`)**: `bki18n::PluginLocale` with `constexpr` static construction, `std::call_once` lazy binding (`GetModuleHandleW` only, never `LoadLibrary`), zero-copy UTF-16LE lookups, and `std::vformat` formatting with automatic fallback.
* ✅ **Service Core & Schema v1**: `DllMain` (`CBeckyAPI::InitAPI()`) host admission gate (with `BKC_OnPlugInInfo` retained as an idempotent mark), `BKA_GetUILanguage` → registry `Locale` → `en_US` active locale resolution, isolated `locale\<domain>\<locale_id>.json` flat Key-Value packs, eager two-file overlay merge, strict UTF-8 → UTF-16LE conversion, and centralized safety limits.

---

## Bundled Language Data Files (20 Locales under `locale/*.json`)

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
