// Thin C++20 client shim for Becky! third-party plug-ins consuming locale.dll.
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
#pragma once

#if !((defined(_MSVC_LANG) && _MSVC_LANG >= 202002L) || __cplusplus >= 202002L)
#  error "bk_locale.hpp requires C++20 or later."
#endif

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <format>
#include <mutex>
#include <string>
#include <string_view>

#include "bk_locale_abi.h"

namespace bki18n {

/*
 * Thin C++20 client shim for Becky! third-party plug-ins.
 *
 * Guarantees:
 *   - Never calls LoadLibrary(); only probes an already-loaded locale.dll via GetModuleHandleW().
 *   - Performs zero JSON parsing, zero disk I/O, and zero character encoding conversion.
 *   - Safe to declare as a global/static object (constexpr ctor does no Win32/heap work in DllMain).
 *   - Destructor intentionally does NOT call unregister_domain() to prevent process-exit crashes.
 */
class PluginLocale {
public:
    /* domain must point to a static-lifetime ASCII identifier matching ^[A-Za-z0-9_-]{1,64}$ */
    explicit constexpr PluginLocale(const char* domain) noexcept
        : domain_(domain) {}

    ~PluginLocale() = default;

    PluginLocale(const PluginLocale&) = delete;
    PluginLocale& operator=(const PluginLocale&) = delete;
    PluginLocale(PluginLocale&&) = delete;
    PluginLocale& operator=(PluginLocale&&) = delete;

    /* Triggers lazy discovery & domain registration on first safe callback (NEVER call in DllMain). */
    [[nodiscard]] bool is_available() const noexcept {
        ensure_bound();
        return api_ != nullptr && handle_ != BKLOCALE_INVALID_HANDLE;
    }

    [[nodiscard]] BkLocaleStatus status() const noexcept {
        ensure_bound();
        return status_;
    }

    [[nodiscard]] const char* active_locale() const noexcept {
        ensure_bound();
        if (api_ && api_->get_active_locale) {
            if (const char* loc = api_->get_active_locale()) {
                return loc;
            }
        }
        return "en_US";
    }

    /*
     * Returns null-terminated UTF-16LE string from locale.dll, or fallback verbatim if unavailable/missing.
     */
    [[nodiscard]] const wchar_t* get(const char* key, const wchar_t* fallback) const noexcept {
        ensure_bound();
        if (api_ && handle_ != BKLOCALE_INVALID_HANDLE && key) {
            if (const wchar_t* str = api_->get_wstr(handle_, key, nullptr)) {
                return str;
            }
        }
        return fallback ? fallback : L"";
    }

    /*
     * Returns std::wstring_view in O(1) using length reported by locale.dll.
     */
    [[nodiscard]] std::wstring_view view(const char* key, std::wstring_view fallback) const noexcept {
        ensure_bound();
        if (api_ && handle_ != BKLOCALE_INVALID_HANDLE && key) {
            uint32_t len = 0;
            if (const wchar_t* str = api_->get_wstr(handle_, key, &len)) {
                return std::wstring_view(str, len);
            }
        }
        return fallback;
    }

    [[nodiscard]] bool has(const char* key) const noexcept {
        ensure_bound();
        if (api_ && handle_ != BKLOCALE_INVALID_HANDLE && key) {
            return api_->has_key(handle_, key) != 0;
        }
        return false;
    }

    /*
     * Formats localized template with C++20 std::vformat.
     * Automatically falls back to formatting `fallback` if:
     *   1) locale.dll is not loaded or key is missing, OR
     *   2) external language pack contains a malformed format string (catches std::format_error).
     */
    template <typename... Args>
    [[nodiscard]] std::wstring format(const char* key, std::wstring_view fallback, Args&&... args) const {
        ensure_bound();
        auto fmt_args = std::make_wformat_args(args...);

        if (api_ && handle_ != BKLOCALE_INVALID_HANDLE && key) {
            uint32_t len = 0;
            if (const wchar_t* tmpl = api_->get_wstr(handle_, key, &len)) {
                try {
                    return std::vformat(std::wstring_view(tmpl, len), fmt_args);
                } catch (const std::format_error&) {
                    /* Malformed translation template; fall back to plug-in's built-in template. */
                }
            }
        }

        try {
            return std::vformat(fallback, fmt_args);
        } catch (const std::format_error&) {
            return std::wstring(fallback);
        }
    }

    /*
     * Optional manual release for runtime-only unload scenarios.
     * NEVER call this during DllMain(DLL_PROCESS_DETACH) when lpvReserved != nullptr.
     */
    void release() noexcept {
        if (api_ && handle_ != BKLOCALE_INVALID_HANDLE && api_->unregister_domain) {
            api_->unregister_domain(handle_);
        }
        handle_ = BKLOCALE_INVALID_HANDLE;
    }

private:
    void ensure_bound() const noexcept {
        std::call_once(init_once_, [this]() noexcept {
            if (!domain_ || domain_[0] == '\0') {
                status_ = BKLOCALE_ERR_INVALID_ARG;
                return;
            }

            HMODULE hMod = ::GetModuleHandleW(L"locale.dll");
            if (!hMod) {
                status_ = BKLOCALE_ERR_NOT_ADMITTED;
                return;
            }

            auto get_api = reinterpret_cast<PFN_BkLocale_GetApi>(
                ::GetProcAddress(hMod, BKLOCALE_GET_API_SYMBOL));
            if (!get_api) {
                status_ = BKLOCALE_ERR_NOT_ADMITTED;
                return;
            }

            const BkLocaleApiV1* api = get_api(BKLOCALE_ABI_VERSION_1);
            if (!api ||
                api->abi_version != BKLOCALE_ABI_VERSION_1 ||
                api->struct_size < sizeof(BkLocaleApiV1) ||
                !api->register_domain ||
                !api->get_wstr ||
                !api->has_key) {
                status_ = BKLOCALE_ERR_NOT_ADMITTED;
                return;
            }

            BkLocaleStatus st = BKLOCALE_ERR_NOT_ADMITTED;
            BkLocaleHandle h = api->register_domain(domain_, &st);
            status_ = st;
            if (h != BKLOCALE_INVALID_HANDLE) {
                api_ = api;
                handle_ = h;
            }
        });
    }

    const char* domain_{nullptr};
    mutable std::once_flag init_once_{};
    mutable const BkLocaleApiV1* api_{nullptr};
    mutable BkLocaleHandle handle_{BKLOCALE_INVALID_HANDLE};
    mutable BkLocaleStatus status_{BKLOCALE_ERR_NOT_ADMITTED};
};

} // namespace bki18n
