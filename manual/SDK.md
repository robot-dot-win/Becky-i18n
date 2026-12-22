[English](SDK.md) ｜ [简体中文](SDK.zh-CN.md) ｜ [日本語](SDK.ja.md)

# Third-Party Plug-In Localization SDK (For Plug-In Developers)

**Becky-i18n** (`locale.dll`) includes an independent, declarative internationalization (i18n) service built for third-party **Becky! Internet Mail** plug-ins. By copying two lightweight header files into your plug-in project and placing flat Key-Value JSON language files under `PlugIns\locale\<domain>\`, your plug-in automatically follows Becky!'s active UI language—with zero implicit DLL dependencies, zero JSON parsing in your plug-in, and seamless fallback when `locale.dll` is not installed.

For project overview and end-user installation instructions, see [README](../README.md).

---

## 1. Architecture & Core Design Guarantees

Inside `locale.dll`, the **Third-Party Plug-In I18n Service** (`PluginI18nService`) runs completely independently from the **Host Patching Engine** (which translates `B2.exe` via subclassing, WinEvent hooks, and MinHook):

| Layer | Module | Responsibility |
| :--- | :--- | :--- |
| **Shared Foundation** | Locale Core + Logger + `limits.hpp` | Active locale resolution, host admission gate, diagnostic logging, and runtime safety limits |
| **Host Engine** | `I18nManager` + `UiTranslator` + `ApiHooks` | Loads `PlugIns\locale\<locale>.json` to localize `B2.exe` |
| **Plug-In Service** | `PluginI18nService` | Manages isolated `PlugIns\locale\<domain>\` dictionaries, opaque handles, one-shot UTF-8 → UTF-16LE loading, and read-only O(1) lookups |
| **Public SDK** | `include/bk_locale_abi.h` + `include/bk_locale.hpp` | Single exported C ABI entry point (`BkLocale_GetApi`) plus a thin, zero-logic C++20 header-only shim |

### Key Guarantees for Plug-In Authors

* **Soft Dependency & Graceful Degradation**: Never link against a `.lib` and never call `LoadLibrary("locale.dll")`. The SDK probes an already-loaded `locale.dll` with `GetModuleHandleW(L"locale.dll")`. If `locale.dll` is missing or disabled, your plug-in runs normally and outputs its built-in fallback strings with zero disk I/O.
* **Cross-Compiler / Cross-Language Pure C ABI**: Because `locale.dll` is compiled with static CRT (`/MT`) for 32-bit x86 (`Win32`), all cross-DLL calls go through a versioned pure C function table (`BkLocaleApiV1`) using `__stdcall`. No C++ types or heap allocations cross the DLL boundary.
* **Pure Unicode (UTF-16LE), Zero-Copy Borrowing**: `locale.dll` converts UTF-8 JSON strings to UTF-16LE (`std::wstring`) once at load time and returns read-only `const wchar_t*` pointers. `locale.dll` intentionally performs no ANSI (`CP_ACP`) conversion—callers that invoke legacy Becky! ANSI SDK APIs convert only at the call site.
* **Exception Firewall & Memory Safety**: Every exported C ABI function catches all exceptions internally and validates caller pointers before dereferencing, guaranteeing exceptions never cross module boundaries.

---

## 2. Deployment Layout, Active Locale Resolution & Fallback

### 2.1 Directory Convention

Third-party plug-in language packs live inside a domain subfolder under the `locale\` directory next to `locale.dll`:

```text
<Becky! PlugIns Directory>\
├── locale.dll                  # Becky-i18n host & plug-in i18n service
├── MailMerge.dll               # Example third-party plug-in
└── locale\
    ├── en_US.json              # Becky! host baseline pack
    ├── zh_CN.json              # Becky! host Chinese pack
    └── mailmerge\              # Domain directory for the "mailmerge" plug-in
        ├── en_US.json          # Plug-in baseline language pack
        └── zh_CN.json          # Plug-in Simplified Chinese language pack
```

* `<domain>` must match `^[A-Za-z0-9_-]{1,64}$` (e.g., `mailmerge`, `my-plugin_2`).
* `<locale_id>.json` must match `^[A-Za-z0-9_-]{1,32}$` (e.g., `en_US.json`, `ja_JP.json`, `zh_CN.json`).

### 2.2 Active Locale Resolution Precedence

`PluginI18nService` resolves the active locale once on first demand using a strict priority chain:

1. **Native Host UI Language (`BKA_GetUILanguage`)**: Dynamically probes `GetProcAddress(GetModuleHandleA(NULL), "BKA_GetUILanguage")` (available in Becky! Ver.2.85.01+, where users can select one of Becky!'s natively supported UI languages under **Tools → General Setup → Advanced → UI Language**). The returned code is normalized via a static mapping table (`"en"` → `"en_US"`, `"ja"` → `"ja_JP"`).
   * If Becky! reports a **non-baseline** native language (e.g., `"ja"` when Japanese is selected as Becky!'s native UI language), `active_locale()` immediately resolves to `"ja_JP"`. Even though Becky-i18n's host patching engine stays inactive under a non-English native UI language, the **plug-in i18n service remains active** so third-party plug-ins match the host language.
2. **Registry Setting (`Locale`)**: If `BKA_GetUILanguage()` returns the baseline language (`"en"`), returns an unrecognized/empty string, or does not exist (older Becky! versions), `PluginI18nService` reads `HKEY_CURRENT_USER\Software\RimArts\B2\Settings\Locale` (configured via **Tools → UI Language**).
3. **Baseline Default**: If the registry value is missing, empty, or fails `^[A-Za-z0-9_-]{1,32}$` validation, it defaults to `"en_US"`.

> **Important (`en_US` Behavior):** When the active locale resolves to `en_US`, the host patching engine stays dormant, but the **plug-in i18n service stays active** and still loads `locale\<domain>\en_US.json` (falling back to code defaults only if the file or key is missing). This lets plug-ins refine English copy externally without recompiling.

### 2.3 Strict One-Step Fallback & Overlay Merge

`PluginI18nService` enforces a **strict one-step fallback** with no intermediate same-family fallback (e.g., `zh_TW` falls back directly to `en_US`, never to `zh_CN`):

```text
Target Locale (<target>.json)  →  Baseline (en_US.json)  →  Plug-In Code Fallback String
```

At domain registration time (**Eager Load**):

1. `locale\<domain>\en_US.json` is loaded first as the base dictionary (if present and valid).
2. If the active locale is not `en_US`, `locale\<domain>\<target_locale>.json` is loaded second and overlaid onto the dictionary entry by entry. Matching keys override `en_US`, missing keys inherit `en_US`, and keys unique to `<target_locale>.json` are preserved.

---

## 3. Host Admission Gate & Lifecycle Rules

### 3.1 Host Admission Gate

To prevent unauthorized external processes or rogue `LoadLibrary("locale.dll")` calls from abusing the service, `locale.dll` enforces a host admission gate tied to `CBeckyAPI::InitAPI()`:

* In `DllMain(DLL_PROCESS_ATTACH)`, `locale.dll` verifies the host via `CBeckyAPI::InitAPI()` (which resolves Becky!'s exported functions from the host process module and succeeds only inside `B2.exe`). Once `InitAPI()` succeeds, `locale.dll` initializes `PluginI18nService` and sets the atomic `host_admitted` flag. Outside `B2.exe`, `DllMain` returns `FALSE` and `LoadLibrary` fails immediately.
* `BKC_OnPlugInInfo` still sets `host_admitted` idempotently, but it is no longer the sole admission path (Becky! does not re-invoke `BKC_OnPlugInInfo` on startup for already-registered plug-ins, including in-place upgrades).
* If `host_admitted` is not set (for example, before initialization completes or after shutdown), `BkLocale_GetApi()` returns `NULL` and `register_domain()` returns `BKLOCALE_INVALID_HANDLE` with status `BKLOCALE_ERR_NOT_ADMITTED`.

### 3.2 Plug-In Load Order & Lazy Binding

Becky!'s enumeration order for DLLs in `PlugIns\` is unspecified—your plug-in may enter `DllMain` before `locale.dll` is loaded or admitted.

* **NEVER** call `BkLocale_GetApi()`, `register_domain()`, or any `PluginLocale` lookup method inside `DllMain`.
* Declare `bki18n::PluginLocale` as a global/static object (`constexpr` constructor performs zero Win32 or heap work) and let the first call inside a safe Becky! callback (`BKC_OnMenuInit`, `BKC_OnStart`, command handlers, or dialog initialization) trigger thread-safe lazy binding via `std::call_once`.

### 3.3 Domain Registration Semantics

* **Eager Load**: `register_domain()` reads and parses the domain's JSON files synchronously during registration (outside the internal slot write lock). Subsequent `get_wstr()` / `has_key()` lookups are pure in-memory O(1) hash lookups under a `std::shared_mutex` shared lock.
* **Idempotent Registration**: Calling `register_domain()` again for an already-registered domain returns the existing `BkLocaleHandle` and its recorded `BkLocaleStatus`. Deduplication uses ASCII case-insensitive matching to align with Windows NTFS directory semantics.
* **When No Files Exist (`BKLOCALE_ERR_NO_FILES`)**: If `locale\<domain>\` does not exist or contains no valid JSON files, `register_domain()` still registers an empty dictionary, returns a valid non-zero handle, and sets `*out_status = BKLOCALE_ERR_NO_FILES`. Subsequent lookups cleanly return `NULL` (falling back to code defaults) without re-probing the disk on every call.

### 3.4 Unload & Process-Exit Safety

* `locale.dll` intentionally does **not** destroy plug-in dictionaries in `BKC_OnExit`, ensuring other plug-ins whose `BKC_OnExit` runs later can still query strings safely.
* **NEVER call `unregister_domain()` or `PluginLocale::release()` during `DllMain(DLL_PROCESS_DETACH)` when `lpvReserved != NULL`** (process termination). During process teardown, module unload order is undefined and `locale.dll` may already be uninitialized. Let the OS reclaim process memory instead.
* `bki18n::PluginLocale::~PluginLocale()` intentionally does **not** call `unregister_domain()`, making global/static `PluginLocale` instances completely safe at process exit.
* Only call `unregister_domain()` / `release()` if your plug-in is explicitly unloaded at runtime (`lpvReserved == NULL`) while Becky! continues running.

---

## 4. Quick Start for C++20 Plug-Ins (`include/bk_locale.hpp`)

### 4.1 Prerequisites & Integration

* **Compiler**: C++20 or later (`_MSVC_LANG >= 202002L` or `__cplusplus >= 202002L`), 32-bit x86 (`Win32`).
* **Files to Copy**: Copy `include/bk_locale_abi.h` and `include/bk_locale.hpp` from this repository into your plug-in's include directory.
* **No Linker Changes**: Do **not** link any `.lib` for `locale.dll`, and do **not** define `BKLOCALE_BUILDING_DLL` in your plug-in project.

### 4.2 `bki18n::PluginLocale` Reference

All lookup methods are `const`, thread-safe (`std::call_once` lazy binding), and `noexcept` (except `format()`, which may allocate `std::wstring` while catching `std::format_error` internally):

| Method | Return Type | Behavior |
| :--- | :--- | :--- |
| `explicit constexpr PluginLocale(const char* domain)` | — | Stores a static-lifetime ASCII domain pointer (`^[A-Za-z0-9_-]{1,64}$`). Zero runtime work in `DllMain`. |
| `is_available()` | `bool` | Triggers lazy binding; returns `true` if `locale.dll` was found, admitted, and returned a valid handle (note: also `true` when `status()` is `BKLOCALE_ERR_NO_FILES`). |
| `status()` | `BkLocaleStatus` | Triggers lazy binding and returns the registration status (`BKLOCALE_OK`, `BKLOCALE_ERR_NO_FILES`, `BKLOCALE_ERR_NOT_ADMITTED`, etc.). |
| `active_locale()` | `const char*` | Returns the active locale ID (e.g., `"zh_CN"`, `"ja_JP"`, `"en_US"`), or `"en_US"` if `locale.dll` is unavailable. |
| `get(const char* key, const wchar_t* fallback)` | `const wchar_t*` | Returns a null-terminated UTF-16LE string owned by `locale.dll`, or `fallback` verbatim (or `L""` if `fallback == nullptr`) when unavailable or missing. |
| `view(const char* key, std::wstring_view fallback)` | `std::wstring_view` | O(1) lookup using the exact length reported by `get_wstr()`, returning `fallback` when unavailable or missing. |
| `has(const char* key)` | `bool` | Returns `true` if `key` exists in the loaded domain dictionary; `false` otherwise. |
| `format(const char* key, std::wstring_view fallback, Args&&... args)` | `std::wstring` | Formats the localized template with C++20 `std::vformat`. If `locale.dll` is unavailable, `key` is missing, or the external translation contains a malformed format string (`std::format_error`), automatically falls back to formatting `fallback` (or returns raw `fallback` if `fallback` itself fails). |
| `release()` | `void` | Optional manual release for runtime-only unload scenarios. **Never** call during `DllMain(DLL_PROCESS_DETACH)` when `lpvReserved != nullptr`. |

### 4.3 Complete C++20 Example (MailMerge Plug-In)

```cpp
#include "bk_locale.hpp"

// Global static instance: constexpr construction does zero work in DllMain.
static bki18n::PluginLocale g_i18n("mailmerge");

// Plug-in's own ANSI converter (used only when calling legacy Becky! ANSI SDK APIs).
static std::string wide_to_acp(std::wstring_view ws) {
    if (ws.empty()) return {};
    int len = ::WideCharToMultiByte(
        CP_ACP, 0, ws.data(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    std::string out(len > 0 ? static_cast<std::size_t>(len) : 0, '\0');
    if (len > 0) {
        ::WideCharToMultiByte(
            CP_ACP, 0, ws.data(), static_cast<int>(ws.size()), out.data(), len, nullptr, nullptr);
    }
    return out;
}

// 1. BKC_OnMenuInit: first lookup triggers lazy discovery & eager dictionary load.
int WINAPI BKC_OnMenuInit(HWND hWnd, HMENU hMenu, int nType) {
    if (nType == BKC_MENU_MAIN) {
        std::string hint  = wide_to_acp(g_i18n.view(
            "menu.tools.mail_merge.hint", L"Create and send personalized batch emails"));
        std::string label = wide_to_acp(g_i18n.view(
            "menu.tools.mail_merge", L"&Mail Merge..."));
        UINT cmdId = bka.RegisterCommand(hint.c_str(), nType, OnMailMergeCmd);
        ::AppendMenuA(::GetSubMenu(hMenu, 4), MF_STRING, cmdId, label.c_str());
    }
    return 0;
}

// 2. Native Unicode dialog & C++20 std::format dynamic status message.
void UpdateSendStatus(HWND hDlg, int sent, int total, std::wstring_view addr) {
    ::SetWindowTextW(hDlg, g_i18n.get("dialog.main.title", L"Mail Merge"));
    std::wstring status = g_i18n.format(
        "status.sending_progress",
        L"Generating message {0} of {1} for {2}...",
        sent, total, addr
    );
    ::SetDlgItemTextW(hDlg, IDC_STATUS_LABEL, status.c_str());
}
```

---

## 5. Pure C ABI Reference (`include/bk_locale_abi.h`)

Plug-ins written in **C**, pre-C++20 **C++**, **Rust**, **Delphi**, or other Win32-capable languages can consume `include/bk_locale_abi.h` directly.

### 5.1 Export Symbol & Discovery Protocol

`locale.dll` exports a single C ABI function (ordinal `@17` in `locale.def`):

```c
#define BKLOCALE_ABI_VERSION_1  ((uint32_t)1u)
#define BKLOCALE_INVALID_HANDLE ((BkLocaleHandle)0u)
#define BKLOCALE_GET_API_SYMBOL "BkLocale_GetApi"

typedef const BkLocaleApiV1* (BKLOCALE_CALL* PFN_BkLocale_GetApi)(uint32_t abi_version);
```

* **Calling convention**: `BKLOCALE_CALL` expands to `__stdcall` on Win32 (matching `WINAPI`).
* **`BKLOCALE_BUILDING_DLL` guard**: `BkLocale_GetApi` is declared only when `BKLOCALE_BUILDING_DLL` is defined (private to `locale.dll`'s own CMake target), preventing third-party plug-ins from accidentally creating an implicit import dependency.
* **Required discovery sequence**:
  1. Call `GetModuleHandleW(L"locale.dll")` (**never** `LoadLibrary`). If `NULL`, run in fallback mode.
  2. Call `GetProcAddress(hMod, "BkLocale_GetApi")`. If `NULL`, run in fallback mode.
  3. Call `get_api(BKLOCALE_ABI_VERSION_1)`. If `NULL` (not admitted or unsupported ABI version), run in fallback mode.
  4. Verify `api->abi_version == BKLOCALE_ABI_VERSION_1` and `api->struct_size >= sizeof(BkLocaleApiV1)`.

### 5.2 Handle & Status Codes

* **`BkLocaleHandle`** (`typedef uint32_t BkLocaleHandle`): An opaque 32-bit handle encoding an 8-bit slot index and a 24-bit generation tag (`0` is `BKLOCALE_INVALID_HANDLE`). Never cast or treat a handle as a pointer. Stale handles after `unregister_domain()` safely fail generation checks and never cause dangling-pointer reads.
* **`BkLocaleStatus`**:

| Value | Code | Meaning |
| :--- | :---: | :--- |
| `BKLOCALE_OK` | `0` | Domain registered and at least one valid language file (`en_US.json` and/or `<target>.json`) was loaded. |
| `BKLOCALE_ERR_NOT_ADMITTED` | `1` | `locale.dll` has not passed host admission (or was not found when reported by `PluginLocale`). |
| `BKLOCALE_ERR_INVALID_ARG` | `2` | `domain` is `NULL`, unreadable, empty, or violates `^[A-Za-z0-9_-]{1,64}$`. |
| `BKLOCALE_ERR_LIMIT` | `3` | Maximum number of concurrently registered plug-in domains (`64`) has been reached. |
| `BKLOCALE_ERR_NO_FILES` | `4` | Domain was registered (returns a **valid non-zero handle** with an empty dictionary), but no valid JSON file was found in `locale\<domain>\`. |

### 5.3 `BkLocaleApiV1` Function Table

```c
typedef struct BkLocaleApiV1 {
    uint32_t abi_version; /* Always BKLOCALE_ABI_VERSION_1 */
    uint32_t struct_size; /* Always sizeof(BkLocaleApiV1) */

    const char*    (BKLOCALE_CALL* get_active_locale)(void);
    BkLocaleHandle (BKLOCALE_CALL* register_domain)(const char* domain, BkLocaleStatus* out_status);
    void           (BKLOCALE_CALL* unregister_domain)(BkLocaleHandle handle);
    const wchar_t* (BKLOCALE_CALL* get_wstr)(BkLocaleHandle handle, const char* key, uint32_t* out_len);
    int            (BKLOCALE_CALL* has_key)(BkLocaleHandle handle, const char* key);
} BkLocaleApiV1;
```

* **`get_active_locale()`**: Returns a null-terminated ASCII locale identifier (e.g., `"zh_CN"`, `"ja_JP"`, `"en_US"`). Static lifetime; never free. Returns `"en_US"` if not admitted.
* **`register_domain(domain, out_status)`**: Validates `domain` (`^[A-Za-z0-9_-]{1,64}$`), resolves the active locale if needed, eagerly loads and overlays `en_US.json` and `<target>.json`, and returns a `BkLocaleHandle` (or `BKLOCALE_INVALID_HANDLE` on error). `out_status` is optional (`NULL` allowed). Thread-safe and idempotent.
* **`unregister_domain(handle)`**: Advances the slot generation and releases the domain dictionary. Safe to call with `BKLOCALE_INVALID_HANDLE` or an already-released handle (no-op). **Never** call during `DllMain(DLL_PROCESS_DETACH)` when `lpvReserved != NULL`.
* **`get_wstr(handle, key, out_len)`**: Looks up a null-terminated UTF-16LE string by flat ASCII key. Returns `NULL` if `handle` is invalid/stale, `key` is `NULL`/empty/oversized, or the key does not exist. If `out_len` is non-`NULL`, writes the length in `wchar_t` code units excluding the null terminator (`0` on miss). Returned pointers are read-only, owned by `locale.dll`, and guaranteed valid until `unregister_domain(handle)` is called.
* **`has_key(handle, key)`**: Returns `1` if `key` exists in the domain dictionary, `0` otherwise.

### 5.4 Minimal Pure C Example

```c
#include <windows.h>
#include "bk_locale_abi.h"

static const BkLocaleApiV1* g_api = NULL;
static BkLocaleHandle g_handle = BKLOCALE_INVALID_HANDLE;

void InitMyPluginI18n(void) {
    HMODULE hMod = GetModuleHandleW(L"locale.dll");
    if (!hMod) return;

    PFN_BkLocale_GetApi pfn = (PFN_BkLocale_GetApi)GetProcAddress(hMod, BKLOCALE_GET_API_SYMBOL);
    if (!pfn) return;

    const BkLocaleApiV1* api = pfn(BKLOCALE_ABI_VERSION_1);
    if (!api || api->abi_version != BKLOCALE_ABI_VERSION_1 || api->struct_size < sizeof(BkLocaleApiV1)) {
        return;
    }

    BkLocaleStatus st = BKLOCALE_ERR_NOT_ADMITTED;
    BkLocaleHandle h = api->register_domain("mailmerge", &st);
    if (h != BKLOCALE_INVALID_HANDLE) {
        g_api = api;
        g_handle = h;
    }
}

const wchar_t* Tr(const char* key, const wchar_t* fallback) {
    if (g_api && g_handle != BKLOCALE_INVALID_HANDLE) {
        const wchar_t* s = g_api->get_wstr(g_handle, key, NULL);
        if (s) return s;
    }
    return fallback;
}
```

---

## 6. Plug-In Language Pack Specification (Schema v1)

Unlike Becky!'s host language packs (which model Win32 control trees and hooks), third-party plug-in language packs use a **minimal, flat Key-Value JSON schema**.

### 6.1 File Format & Encoding

* **Path**: `<locale.dll directory>\locale\<domain>\<locale_id>.json`
* **Encoding**: **UTF-8 without BOM** (files starting with a UTF-8 BOM `0xEF 0xBB 0xBF` are rejected).
* **Top-Level Structure**: Must be a JSON object containing `"meta"` and `"strings"`. Maximum JSON nesting depth is `4`.

### 6.2 `meta` Section

| Field | Required | Type | Validation & Behavior |
| :--- | :---: | :--- | :--- |
| `schema_version` | Yes | `integer` | Must equal `1` (boolean values are rejected). Mismatch rejects the entire file. |
| `domain` | Optional | `string` | If present, must match the registered `domain` **exact case-sensitively**. Mismatch rejects the entire file (prevents misplaced packs). |
| `locale` | Optional | `string` | Informational locale ID. If it differs from the filename's `<locale_id>`, a warning is logged without blocking the load. |
| `name` | Optional | `string` | Human-readable language display name (e.g., `"English (en_US)"`, `"简体中文 (zh_CN)"`). |
| `version` | Optional | `string` | Plug-in language pack version string. |
| `author` | Optional | `string` | Author or translator attribution. |

### 6.3 `strings` Section

* **Flat Dot-Separated Keys**: Keys must match `^[A-Za-z0-9_.-]{1,128}$` (e.g., `"menu.tools.mail_merge"`, `"dialog.main.title"`, `"error.file_open_failed"`). Nested objects, arrays, and pluralization blocks are not supported.
* **Comment Keys**: Any key starting with `"__"` (such as `"__COMMENT__"`, `"__COMMENT_MENU__"`, `"__COMMENT_DIALOG__"`) is silently ignored by the loader.
* **Values**: Must be non-empty, valid UTF-8 strings up to `4096` UTF-8 bytes.
* **Placeholders**: Use C++20 `std::format` syntax (`{0}`, `{1}`, `{2}`, ...). Explicit positional indices are strongly recommended so translators can reorder parameters freely to match target-language grammar (see `status.sending_progress` below).
* **Access Keys (`&`)**: Write Win32 mnemonic ampersands directly inside the translated string (e.g., `"&Mail Merge..."` in English, `"邮件合并(&M)..."` in Chinese). Unlike Becky!'s host packs, no `meta.access_key` template post-processing is performed.

### 6.4 Validation & Fault Tolerance

* **Whole-File Rejection** (falls back to `en_US.json` or code defaults, with a warning logged):
  * File size is `0` or exceeds `1 MB`.
  * File contains a UTF-8 BOM.
  * JSON nesting depth exceeds `4` or JSON syntax is invalid.
  * Missing `"meta"` or `"strings"` object, missing/unsupported `meta.schema_version != 1`, or mismatched `meta.domain`.
* **Per-Entry Skipping** (valid entries in the same file still load, with a warning logged):
  * Key violates `^[A-Za-z0-9_.-]{1,128}$`.
  * Value is not a string, is empty, exceeds `4096` UTF-8 bytes, or contains invalid UTF-8 byte sequences (`MB_ERR_INVALID_CHARS`).
  * Domain entry limit (`8192` unique keys) is reached (overwriting an existing baseline key during overlay does not count as a new entry).

### 6.5 Sample Language Packs

**`PlugIns\locale\mailmerge\en_US.json`**

```json
{
  "meta": {
    "schema_version": 1,
    "domain": "mailmerge",
    "locale": "en_US",
    "name": "English (en_US)",
    "version": "1.0.0",
    "author": "Martin Young"
  },
  "strings": {
    "__COMMENT_MENU__": "Becky! main & compose menu entries",
    "menu.tools.mail_merge": "&Mail Merge...",
    "menu.tools.mail_merge.hint": "Create and send personalized batch emails from a data source",
    "menu.compose.insert_field": "Insert Merge &Field",

    "__COMMENT_DIALOG__": "Main Mail Merge dialog",
    "dialog.main.title": "Mail Merge",
    "dialog.main.btn_start": "&Start Merge",
    "dialog.main.btn_cancel": "Cancel",

    "__COMMENT_STATUS__": "Runtime status & prompts (C++20 std::format placeholders)",
    "status.records_loaded": "Loaded {0} records ({1} columns).",
    "status.sending_progress": "Generating message {0} of {1} for {2}...",
    "status.completed": "Mail Merge completed: {0} succeeded, {1} failed.",

    "__COMMENT_ERROR__": "Validation & error messages",
    "error.file_open_failed": "Failed to open data source file:\n{0}",
    "confirm.cancel_merge": "Mail Merge is still running ({0}/{1} processed). Stop now?"
  }
}
```

**`PlugIns\locale\mailmerge\zh_CN.json`**

```json
{
  "meta": {
    "schema_version": 1,
    "domain": "mailmerge",
    "locale": "zh_CN",
    "name": "简体中文 (zh_CN)",
    "version": "1.0.0",
    "author": "Martin Young"
  },
  "strings": {
    "__COMMENT_MENU__": "Becky! 主窗口与撰写窗口菜单项",
    "menu.tools.mail_merge": "邮件合并(&M)...",
    "menu.tools.mail_merge.hint": "从数据源批量生成并发送个性化邮件",
    "menu.compose.insert_field": "插入合并字段(&F)",

    "__COMMENT_DIALOG__": "邮件合并主对话框",
    "dialog.main.title": "邮件合并",
    "dialog.main.btn_start": "开始合并(&S)",
    "dialog.main.btn_cancel": "取消",

    "__COMMENT_STATUS__": "运行状态与提示（C++20 std::format 占位符）",
    "status.records_loaded": "已加载 {0} 条记录（共 {1} 列）。",
    "status.sending_progress": "正在为 {2} 生成第 {0} / {1} 封邮件...",
    "status.completed": "邮件合并完成：成功 {0} 封，失败 {1} 封。",

    "__COMMENT_ERROR__": "校验与错误提示",
    "error.file_open_failed": "无法打开数据源文件：\n{0}",
    "confirm.cancel_merge": "邮件合并仍在进行中（已处理 {0}/{1}），确定要停止吗？"
  }
}
```

---

## 7. Runtime Safety Limits

All third-party plug-in service limits are defined centrally in `src/limits.hpp`:

| Constraint | Limit | Description |
| :--- | :--- | :--- |
| Schema version (`kPluginSchemaVersion`) | `1` | Supported `meta.schema_version` integer value. |
| Registered domains (`kMaxPluginDomains`) | `64` | Maximum concurrently registered plug-in domains (slot table capacity). |
| Domain ID length (`kMaxPluginDomainLength`) | `64` chars | Maximum length of `domain` (`^[A-Za-z0-9_-]{1,64}$`). |
| Flat key length (`kMaxPluginKeyLength`) | `128` chars | Maximum length of a `strings` key (`^[A-Za-z0-9_.-]{1,128}$`). |
| Plug-in JSON file size (`kMaxPluginJsonFileBytes`) | `1 MB` | Maximum UTF-8 byte size of a single plug-in `.json` file. |
| JSON nesting depth (`kMaxPluginJsonNestingDepth`) | `4` | Maximum JSON object/array nesting depth for plug-in files. |
| Entries per domain (`kMaxPluginEntriesPerDomain`) | `8192` | Maximum unique keys stored per registered domain. |
| Single value length (`kMaxStringBytes`) | `4096` bytes | Maximum UTF-8 byte length of any single translated string value. |
| Locale ID length (`kMaxLocaleIdLength`) | `32` chars | Maximum length of `<locale_id>` (`^[A-Za-z0-9_-]{1,32}$`). |

---

## 8. Integration Verification Checklist

Before releasing a third-party plug-in integrated with `locale.dll`, verify the following scenarios:

1. **Graceful Degradation Without `locale.dll`**: Remove or disable `locale.dll` and launch Becky!. Your plug-in must start normally, display all built-in fallback strings, and perform no disk I/O or crashes.
2. **Host Admission Gate**: Calling `LoadLibraryW(L"locale.dll")` from an external non-Becky! executable must fail (returning `NULL` because `DllMain` fails `CBeckyAPI::InitAPI()` and returns `FALSE`), preventing access to `BkLocale_GetApi(1)`.
3. **Native Host Language Precedence**: On Becky! Ver.2.85.01+ with Becky!'s native UI language set to Japanese (**Tools → General Setup → Advanced → UI Language**), `active_locale()` must return `"ja_JP"` and load `locale\<domain>\ja_JP.json` with one-step fallback to `en_US.json` and then code defaults.
4. **Registry Language Switching**: With Becky!'s native UI language set to English, switch to another locale (e.g., `zh_CN`) via **Tools → UI Language** and restart Becky!. Verify `active_locale()` returns `"zh_CN"`, overlaid keys translate, missing keys fall back to `en_US.json`, and target-only keys are preserved.
5. **Malformed Format String Resilience**: Temporarily corrupt a `{0}` placeholder in your external `.json` pack (e.g., `{99}` or unclosed `{`). Verify `PluginLocale::format()` catches `std::format_error` and cleanly renders your built-in `fallback` template.
6. **Export Table Check (When Building `locale.dll`)**: Run `dumpbin /EXPORTS build\Release\locale.dll` and confirm the 16 `BKC_On*` callbacks plus `BkLocale_GetApi` (`@17`) are exported.
