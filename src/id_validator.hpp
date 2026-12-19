// Shared pure validators for identifier characters and locale IDs.
//
// These helpers are used by both the host-patching engine (I18nManager) and the
// third-party plug-in i18n service (PluginI18nService). They belong to neither
// engine and contain no state, so the two engines stay decoupled.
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

#include <string_view>

#include "limits.hpp"

namespace bki18n {

// Generic identifier character whitelist: A-Z, a-z, 0-9, '_', '-'.
inline constexpr bool is_valid_id_char(char ch) noexcept {
    return (ch >= 'A' && ch <= 'Z') ||
           (ch >= 'a' && ch <= 'z') ||
           (ch >= '0' && ch <= '9') ||
           ch == '_' || ch == '-';
}

// Locale ID whitelist: ^[A-Za-z0-9_-]{1,32}$.
inline bool is_valid_locale_identifier(std::string_view id) noexcept {
    if (id.empty() || id.size() > limits::kMaxLocaleIdLength) {
        return false;
    }
    for (char ch : id) {
        if (!is_valid_id_char(ch)) {
            return false;
        }
    }
    return true;
}

} // namespace bki18n
