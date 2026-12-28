# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.3] - 2026-12-28

### Program

#### Changed

- The "About Becky! I18n" dialog now shows a copyright line instead
  of the former developer line.

### Language packs

#### Added

- Translations for the context menus in the template editor and the
  template-selection dialog.
- Translations for the Installing Plug-in dialog.
- A localized Becky! Mail Merge entry in the plug-in menu.

#### Changed

- Action buttons in the application's own dialogs now follow the active
  language; buttons in Windows system dialogs continue to follow the
  Windows display language.
- Adjusted a number of existing translations.

#### Fixed

- The Mailbox Setup toolbar drop-down menu now displays mailbox names
  correctly instead of incorrect translated command labels.

## [2.0.2] - 2026-12-22

### Program

#### Fixed

- Folder-tree nodes no longer intermittently revert to English in a long or
  fully expanded tree (issue [#1](https://github.com/robot-dot-win/Becky-i18n/issues/1)). Deleting a node had cleared the cached
  state of a neighboring surviving node; deletion now removes the state of
  the actual removed node through the tree-view delete notification.

## [2.0.1] - 2026-12-22

### Program

#### Added

- Localization of the plug-in's own About/setup dialog.
- A Plug-in SDK section on the About I18n dialog.
- Title-bar icons on the plug-in's own dialogs (About and UI Language).

#### Fixed

- The third-party plug-in localization service remains available after
  an in-place upgrade, so consuming plug-ins keep following the active
  UI language instead of falling back to their built-in strings.
- An unmatched dialog no longer disables translation of all the other
  dialogs.

### Language packs

#### Format changes

- The About I18n dialog is stored as a regular node under dialogs, with its
  title excluded from automatic window matching but still translated.

#### Data changes

- Added translations for the About Becky! I18n dialog across the
  language packs.

## [2.0.0] - 2026-12-19

### Program

#### Added

- A declarative internationalization service for third-party Becky!
  plug-ins, exposed through two lightweight header files and a single
  exported C entry point. A plug-in follows the active UI language
  without linking a library, and falls back to its built-in strings when
  the service is missing or unavailable.

### Language packs

#### Format changes

- Standard buttons are normalized to node-level source and translation
  entries, with the translation flag on the OK, Cancel, and Help buttons
  updated accordingly.

#### Data changes

- Added translations for the Import/Export Format dialog and a related
  batch-import message box.
- Modified the translation for the About version information.
- Standard buttons with host-overridden captions on the About and
  registration dialogs are now translated explicitly instead of relying
  on automatic Windows localization.

## [1.0.1] - 2026-12-15

### Program

#### Added

- Localization of edit control cue banners, the grayed placeholder text
  shown inside empty edit fields.
- Regular-expression matching for message-box titles, covering titles
  that change at runtime such as folder paths; an empty replacement
  locates the box without altering the title.

#### Fixed

- The Spelling Checker language text on the General Setup editor tab
  is now translated when it changes at runtime, not only when the page
  first opens.
- A message box that matches only a title rule now translates the title
  alone and keeps the original body text.
- Regular-expression rules on identifier-free static controls now bind
  correctly.

### Language packs

#### Format changes

- Message-box title entries accept a regular-expression mode (a pattern,
  with an optional replacement) alongside exact text.
- The language-detection rules are reorganized into three forms covering
  the Auto prefix and the unknown-locale state.
- Standard Windows buttons (OK, Cancel, Help) are added as non-translated
  entries with technical notes.

#### Data changes

- Added translations for the About Becky!, Creating New Mailbox, Folder
  Compaction, Registration Notification, and User Registration dialogs.
- Added translations for a number of more message boxes.
- Adjusted a number of existing translations and the geometry of some
  controls across the language packs.

## [1.0.0] - 2026-12-13

### Program

#### Added

- Message box localization implemented.
- Localization support for the List Of Templates dialog and the Add to
  Address Book dialog.

#### Changed

- The UI Language picker is now data-driven and previews the selected
  language in real time.
- The parent locator accepts an array with OR semantics, matching when
  any listed parent occurs in the ancestor chain; the single-string
  form remains supported.
- The maximum number of array elements is raised from 256 to 512.

#### Fixed

- Tree-view tooltips no longer reuse a menu-command translation; the
  native behavior of showing the full node text only when it is
  truncated is preserved.
- Static-item trees skip window subclassing, isolating the global tree
  subclass singleton so the resident folder tree keeps its original
  window procedure.

### Language packs

#### Format changes

- Window and dialog title matching is rebuilt as arrays with locating
  (match) and translation (translate) decoupled. Windows bind by class
  name and mark title entries match=false; dialogs locate by title and
  mark them match=true. Parent and signature fields are added for
  stable dialog locating.
- The indent command (cmd_id 10000) adds an uppercase "UnIndent" rule
  alongside the existing one.

#### Data changes

- Added translations for the inline HTML editor toolbar.
- Added translations for the following dialogs: Add to Address Book,
  Address Group, Choosing an Address Group, Find / Mail Query,
  Headlines Search, List Of Templates, and UI Language.
- Added translations for several message boxes.
- Adjusted a number of existing translations.
- The English master adds the Scheduled Date column in the main list
  (other languages unchanged) and removes a duplicate dynamic-text
  prefix.

## [1.0.0-rc.7] - 2026-12-08

### Program

#### Added

- Localization support for the Mailbox Setup dialog (five tabs).
- Geometry adjustment (width and position) for combo boxes.

#### Changed

- Dialog and message-box rules are organized into three parallel
  categories (windows, dialogs, message boxes), with human-readable keys
  independent of internal matching.
- Text without a matching rule is always passed through unchanged.

#### Fixed

- Exact (`src`/`dst`) matching for list-view cell content is now applied
  consistently; previously only regular-expression matching took effect
  on some cells.

### Language packs

#### Format changes

- The top level is organized into five sections: `meta`, `menus`,
  `windows`, `dialogs`, and `message_boxes`.
- Windows and dialogs use semantic keys (such as Main, Compose,
  General Setup, and Mailbox Setup) rather than class names; the class
  name is kept in the `class_name` field.
- Window and dialog title matching is unified under `match.title` with
  exact and regular-expression modes.
- Controls with standard Windows identifiers (1–11) are marked as
  non-translated, and explanatory notes use the `__COMMENT__` field.

#### Data changes

- Added translation of the Mailbox Setup dialog (five tabs).
- Added translation for the Profile Name and Connection columns in the
  account profile list.
- Signature selection controls keep their original internal names and are
  not translated, so signatures continue to be resolved correctly.
- Four new language packs: Indonesian (`id_ID`), Dutch (`nl_NL`),
  Brazilian Portuguese (`pt_BR`), and Turkish (`tr_TR`), bringing the
  total to 20.
- Refreshed the Simplified Chinese (`zh_CN`) language pack with revised
  translations.

## [1.0.0-rc.6] - 2026-12-05

### Program

#### Added

- Localization support for the General Setup dialog (12 tabs).
- Translation of list-view cell content, with exact or regular-expression
  matching.
- Control geometry adjustment: width adjustment (`widen_by`) and position
  shifting (`move_by`), both signed and combinable.
- The plug-in respects the host's built-in UI language and stays inactive
  when the host already provides a localized interface.

#### Changed

- Text normalization now strips the trailing part before processing access
  keys, and trims spaces from both ends.

#### Fixed

- Controls without an identifier (reported as 65535 or -1 across host
  versions) are now matched consistently.

### Language packs

#### Format changes

- Added a `column_data` structure for list-view cell content.
- Renamed `gdi_patterns` to `dynamic_data`.
- Regular-expression replacement text now uses a dedicated `replace` field.

#### Data changes

- Added translation of the General Setup dialog (12 tabs).
- Expanded translation coverage in existing windows.
- All 16 language packs refreshed.

## [1.0.0-rc.5] - 2026-11-25

### Added

- Address Book window (`Becky2AddressFrame`) translation in the bundled
  language packs.
- Translation of persistent toolbar button-face text, reusing the menu
  command translations.
- Multi-variant tab rules allowing a single tab to match several text forms.

### Fixed

- Wide-character (`W`) status-bar text updates (`SB_SETTEXTW`) are now
  translated, matching the existing ANSI path.

## [1.0.0-rc.4] - 2026-11-25

### Added

- Data-driven `glyph_menu` rules on the Compose window for translating the
  owner-drawn priority menu (five priority levels).
- Multi-rule regular-expression `window_title` rules covering all six Compose
  window title forms.

### Fixed

- The Compose window is now bound by its pure class-name key
  (`Becky2ComposeFrame`) instead of a title-dependent composite key, so all
  controls in all six Compose windows are translated.
- Added the wide-character (`W`) top-level window title translation branch,
  matching the existing ANSI branch, so runtime title updates are not reverted
  to English.

## [1.0.0-rc.3] - 2026-11-23

### Added

- Optional data-driven `gdi_patterns` rules for control nodes, allowing
  regular-expression translation of owner-drawn GDI text surfaces that are
  not standard controls. This enables translation of the Tasks pane status
  lines (`Task:`, `Deadline:`, `Comment:`) and the task tags shown in the
  message list; surfaces without these rules keep their previous behavior.
- Per-entry `as_is` flag for menu, popup and control rules, so a mnemonic
  ampersand explicitly written by the language author in a translation is
  preserved verbatim instead of being reformatted.
- Two additional bundled languages: Italian (`it_IT`) and Polish (`pl_PL`),
  bringing the total to 16 language packs under `locale/`.
- The bundled language packs now translate the Compose message window and
  the Tasks view, including the owner-drawn Task/Deadline/Comment lines, the
  system Tasks folder node, message-list task tags and related tooltips.

### Changed

- Refreshed the fourteen previously bundled language files with the latest
  translations and terminology.

## [1.0.0-rc.2] - 2026-11-18

### Changed

- Language packs are now scanned when the UI Language picker is opened
  instead of during startup, so adding or removing a language file takes
  effect the next time the picker is opened, without restarting.

### Fixed

- A crash that could terminate the host application when a new mailbox is
  created and a new root node is inserted into the folder tree.
- The UI Language picker now always lists English and the currently
  selected language, even when the active language pack file is missing.
- When the active language pack is unavailable, the plug-in safely falls
  back to English and records the fallback in the registry.

## [1.0.0-rc.1] - 2026-11-17

First public pre-release.

### Added

- Non-intrusive, data-driven localization plug-in (`locale.dll`) built with
  C++20 on the official Becky! Plug-In SDK. `B2.exe` is never modified or
  binary-patched.
- Dual-path interception engine:
  - SDK callbacks with Win32 window subclassing for menus and controls;
  - narrow-scope Win32/GDI API detours (MinHook) for owner-drawn surfaces and
    internal text-update paths, with zero-overhead pass-through when no rule
    matches.
- Main window localization: system folder tree view with dynamic root nodes,
  mail list column headers, message view header labels and controls,
  owner-drawn MIME tab strip, and dynamic status bar panes.
- Full menu system coverage: top-level and nested popup menus across the main
  frame, compose window and address book, a global command pool with dynamic
  ID ranges, toolbar tooltips, status bar help hints, and the owner-drawn header
  fields popup menu.
- Modal UI Language picker dialog and a Tools → UI Language menu entry; the
  selection is stored in the registry and applied on restart.
- Access key (mnemonic) contract that preserves Alt shortcuts while keeping
  literal ampersands correctly escaped.
- Fourteen UTF-8 language packs under `locale/`: `en_US`, `de_DE`, `es_ES`,
  `fr_FR`, `ja_JP`, `ko_KR`, `ms_MY`, `pt_PT`, `ru_RU`, `th_TH`, `uk_UA`,
  `vi_VN`, `zh_CN`, and `zh_TW`.
- Runtime safety limits (file size, nesting depth, string length, array size,
  regex bounds) with safe fallback to the native English UI, plus user-mode
  pointer validation so exceptions never escape into the host process.
- Static CRT linkage and an embedded Windows version resource, so the
  distributed DLL depends only on Windows system libraries.

[2.0.3]: https://github.com/robot-dot-win/Becky-i18n/compare/v2.0.2...v2.0.3
[2.0.2]: https://github.com/robot-dot-win/Becky-i18n/compare/v2.0.1...v2.0.2
[2.0.1]: https://github.com/robot-dot-win/Becky-i18n/compare/v2.0.0...v2.0.1
[2.0.0]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.1...v2.0.0
[1.0.1]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0...v1.0.1
[1.0.0]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.7...v1.0.0
[1.0.0-rc.7]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.6...v1.0.0-rc.7
[1.0.0-rc.6]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.5...v1.0.0-rc.6
[1.0.0-rc.5]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.4...v1.0.0-rc.5
[1.0.0-rc.4]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.3...v1.0.0-rc.4
[1.0.0-rc.3]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.2...v1.0.0-rc.3
[1.0.0-rc.2]: https://github.com/robot-dot-win/Becky-i18n/compare/v1.0.0-rc.1...v1.0.0-rc.2
[1.0.0-rc.1]: https://github.com/robot-dot-win/Becky-i18n/releases/tag/v1.0.0-rc.1
