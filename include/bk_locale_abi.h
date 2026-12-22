// Public C ABI for the Becky-i18n third-party plug-in localization service.
//
// Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the MIT License.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// MIT License for more details.
//
// You should have received a copy of the MIT License
// along with this program. If not, see <https://opensource.org/licenses/MIT>.
//------------------------------------------------------------------------------
#ifndef BK_LOCALE_ABI_H
#define BK_LOCALE_ABI_H

#include <stddef.h>
#include <stdint.h>
#include <wchar.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Win32 x86 standard calling convention (matches WINAPI / __stdcall) */
#ifndef BKLOCALE_CALL
#  if defined(_WIN32)
#    define BKLOCALE_CALL __stdcall
#  else
#    define BKLOCALE_CALL
#  endif
#endif

#define BKLOCALE_ABI_VERSION_1  ((uint32_t)1u)
#define BKLOCALE_INVALID_HANDLE ((BkLocaleHandle)0u)

/* Opaque domain handle (slot index + generation tag; never a raw pointer) */
typedef uint32_t BkLocaleHandle;

typedef enum BkLocaleStatus {
    BKLOCALE_OK               = 0, /* Success (at least one language file loaded) */
    BKLOCALE_ERR_NOT_ADMITTED = 1, /* host not admitted in DllMain via InitAPI() (PluginLocale also maps a missing locale.dll or export to this code) */
    BKLOCALE_ERR_INVALID_ARG  = 2, /* domain is NULL, empty, or violates ^[A-Za-z0-9_-]{1,64}$ */
    BKLOCALE_ERR_LIMIT        = 3, /* Maximum number of registered plugin domains reached */
    BKLOCALE_ERR_NO_FILES     = 4  /* Domain registered, but no valid JSON file found in locale\<domain>\ */
} BkLocaleStatus;

/*
 * Immutable V1 function table returned by BkLocale_GetApi(BKLOCALE_ABI_VERSION_1).
 * All returned wchar_t* pointers are read-only, null-terminated UTF-16LE strings
 * owned by locale.dll and guaranteed valid until unregister_domain(handle) is called.
 */
typedef struct BkLocaleApiV1 {
    uint32_t abi_version; /* Always BKLOCALE_ABI_VERSION_1 */
    uint32_t struct_size; /* Always sizeof(BkLocaleApiV1) */

    /* Returns active locale ID (e.g. "zh_CN", "ja_JP", "en_US"). Static lifetime; do not free. */
    const char* (BKLOCALE_CALL* get_active_locale)(void);

    /*
     * Registers a plugin domain and eagerly loads locale\<domain>\<locale>.json (with en_US overlay).
     * Idempotent: registering the same domain again returns the existing handle.
     * out_status is optional (may be NULL).
     */
    BkLocaleHandle (BKLOCALE_CALL* register_domain)(const char* domain, BkLocaleStatus* out_status);

    /*
     * Optional explicit release of a domain handle.
     * IMPORTANT: Never call during DllMain(DLL_PROCESS_DETACH) when lpvReserved != NULL.
     */
    void (BKLOCALE_CALL* unregister_domain)(BkLocaleHandle handle);

    /*
     * Looks up a UTF-16LE template string by flat dot-separated ASCII/UTF-8 key.
     * Returns NULL if handle is invalid or key does not exist.
     * out_len is optional (may be NULL); receives length in wchar_t units excluding '\0'.
     */
    const wchar_t* (BKLOCALE_CALL* get_wstr)(BkLocaleHandle handle, const char* key, uint32_t* out_len);

    /* Returns non-zero if key exists in the domain dictionary; 0 otherwise. */
    int (BKLOCALE_CALL* has_key)(BkLocaleHandle handle, const char* key);
} BkLocaleApiV1;

/* Function pointer type for GetProcAddress(GetModuleHandleW(L"locale.dll"), "BkLocale_GetApi") */
typedef const BkLocaleApiV1* (BKLOCALE_CALL* PFN_BkLocale_GetApi)(uint32_t abi_version);

/* Export symbol name */
#define BKLOCALE_GET_API_SYMBOL "BkLocale_GetApi"

#ifdef BKLOCALE_BUILDING_DLL
/* Exported by locale.dll via locale.def; third-party plug-ins must NOT implicitly link this symbol. */
const BkLocaleApiV1* BKLOCALE_CALL BkLocale_GetApi(uint32_t abi_version);
#endif

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* BK_LOCALE_ABI_H */
