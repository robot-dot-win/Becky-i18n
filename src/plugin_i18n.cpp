// Implements the third-party plug-in i18n service and exports BkLocale_GetApi.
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
#include "plugin_i18n.hpp"

#include "config_reg.hpp"
#include "id_validator.hpp"
#include "logger.hpp"
#include "win32_guard.hpp"

#include <nlohmann/json.hpp>

#include <cctype>
#include <fstream>
#include <limits>
#include <optional>
#include <utility>

namespace bki18n {

namespace {

constexpr std::string_view kBaselineLocale = "en_US";

// Becky! 官方原生 UI 语言与 Becky-i18n 标准 Locale ID 的静态映射表。
// BKA_GetUILanguage()（Becky! Ver.2.85.01+）当前返回 "en" 或 "ja"。
struct HostLanguageMapping {
    std::string_view b2_code;
    std::string_view locale_id;
};

constexpr HostLanguageMapping kSupportedHostLanguages[] = {
    {"en", "en_US"},
    {"ja", "ja_JP"},
};

using PFN_BKA_GetUILanguage = LPCSTR(WINAPI*)();

inline char to_lower_ascii(char ch) noexcept {
    if (ch >= 'A' && ch <= 'Z') {
        return static_cast<char>(ch - 'A' + 'a');
    }
    return ch;
}

inline bool ascii_iequals(std::string_view a, std::string_view b) noexcept {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (to_lower_ascii(a[i]) != to_lower_ascii(b[i])) {
            return false;
        }
    }
    return true;
}

std::string to_lower_ascii_string(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char ch : sv) {
        out.push_back(to_lower_ascii(ch));
    }
    return out;
}

inline bool is_valid_key_char(char ch) noexcept {
    return is_valid_id_char(ch) || ch == '.';
}

// 校验插件 domain 白名单：^[A-Za-z0-9_-]{1,64}$
// 同时通过有界扫描防止外部传入未以 '\0' 结尾的非法缓冲区。
std::optional<std::string_view> validate_c_domain(const char* raw) noexcept {
    if (!is_valid_user_mode_ptr(raw)) {
        return std::nullopt;
    }
    std::size_t len = 0;
    while (len <= limits::kMaxPluginDomainLength) {
        if (!is_memory_readable(raw + len, 1)) {
            return std::nullopt;
        }
        const char ch = raw[len];
        if (ch == '\0') {
            break;
        }
        if (!is_valid_id_char(ch)) {
            return std::nullopt;
        }
        ++len;
    }
    if (len == 0 || len > limits::kMaxPluginDomainLength) {
        return std::nullopt;
    }
    return std::string_view(raw, len);
}

// 校验插件词条扁平 Key 白名单：^[A-Za-z0-9_.-]{1,128}$
bool is_valid_plugin_key(std::string_view key) noexcept {
    if (key.empty() || key.size() > limits::kMaxPluginKeyLength) {
        return false;
    }
    for (char ch : key) {
        if (!is_valid_key_char(ch)) {
            return false;
        }
    }
    return true;
}

// 有界读取调用方传入的 C 字符串 Key（不要求严格白名单，仅做安全长度与空指针保护）
std::optional<std::string_view> read_c_key(const char* raw) noexcept {
    if (!is_valid_user_mode_ptr(raw)) {
        return std::nullopt;
    }
    std::size_t len = 0;
    while (len <= limits::kMaxPluginKeyLength) {
        const char ch = raw[len];
        if (ch == '\0') {
            break;
        }
        ++len;
    }
    if (len == 0 || len > limits::kMaxPluginKeyLength) {
        return std::nullopt;
    }
    return std::string_view(raw, len);
}

// 线性预扫描 JSON 嵌套深度，防止极端恶意深嵌套文件在解析阶段触发栈溢出
bool check_json_nesting_depth(std::string_view raw, unsigned max_depth) noexcept {
    unsigned depth = 0;
    bool in_string = false;
    bool escaped = false;
    for (char ch : raw) {
        if (in_string) {
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == '"') {
                in_string = false;
            }
            continue;
        }
        if (ch == '"') {
            in_string = true;
        } else if (ch == '{' || ch == '[') {
            ++depth;
            if (depth > max_depth) {
                return false;
            }
        } else if (ch == '}' || ch == ']') {
            if (depth > 0) {
                --depth;
            }
        }
    }
    return true;
}

// 严格 UTF-8 → UTF-16LE 一次性转换；非法 UTF-8 字节序列返回 std::nullopt
std::optional<std::wstring> strict_utf8_to_wide(std::string_view u8) {
    if (u8.empty()) {
        return std::wstring{};
    }
    if (u8.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        return std::nullopt;
    }
    const int src_len = static_cast<int>(u8.size());
    const int dst_len = ::MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, u8.data(), src_len, nullptr, 0);
    if (dst_len <= 0) {
        return std::nullopt;
    }
    std::wstring out(static_cast<std::size_t>(dst_len), L'\0');
    const int written = ::MultiByteToWideChar(
        CP_UTF8, MB_ERR_INVALID_CHARS, u8.data(), src_len, out.data(), dst_len);
    if (written <= 0) {
        return std::nullopt;
    }
    return out;
}

// 安全写回可选 out_status
void set_status(BkLocaleStatus* out_status, BkLocaleStatus value) noexcept {
    if (out_status && is_valid_user_mode_ptr(out_status)) {
        *out_status = value;
    }
}

// ---------------------------------------------------------------------------
// C ABI V1 静态导出桥接函数（全部带异常防火墙，绝不向外部模块抛出异常）
// ---------------------------------------------------------------------------

const char* BKLOCALE_CALL ApiV1_GetActiveLocale(void) {
    try {
        if (!PluginI18nService::instance().is_host_admitted()) {
            return "en_US";
        }
        return PluginI18nService::instance().active_locale();
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in get_active_locale");
        return "en_US";
    }
}

BkLocaleHandle BKLOCALE_CALL ApiV1_RegisterDomain(const char* domain, BkLocaleStatus* out_status) {
    try {
        return PluginI18nService::instance().register_domain(domain, out_status);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in register_domain");
        set_status(out_status, BKLOCALE_ERR_INVALID_ARG);
        return BKLOCALE_INVALID_HANDLE;
    }
}

void BKLOCALE_CALL ApiV1_UnregisterDomain(BkLocaleHandle handle) {
    try {
        PluginI18nService::instance().unregister_domain(handle);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in unregister_domain");
    }
}

const wchar_t* BKLOCALE_CALL ApiV1_GetWStr(BkLocaleHandle handle, const char* key, uint32_t* out_len) {
    try {
        return PluginI18nService::instance().get_wstr(handle, key, out_len);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in get_wstr");
        if (out_len && is_valid_user_mode_ptr(out_len)) {
            *out_len = 0;
        }
        return nullptr;
    }
}

int BKLOCALE_CALL ApiV1_HasKey(BkLocaleHandle handle, const char* key) {
    try {
        return PluginI18nService::instance().has_key(handle, key);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in has_key");
        return 0;
    }
}

constexpr BkLocaleApiV1 kApiV1 = {
    BKLOCALE_ABI_VERSION_1,
    static_cast<uint32_t>(sizeof(BkLocaleApiV1)),
    &ApiV1_GetActiveLocale,
    &ApiV1_RegisterDomain,
    &ApiV1_UnregisterDomain,
    &ApiV1_GetWStr,
    &ApiV1_HasKey
};

} // namespace

// ---------------------------------------------------------------------------
// PluginI18nService 实现
// ---------------------------------------------------------------------------

PluginI18nService& PluginI18nService::instance() noexcept {
    static PluginI18nService inst;
    return inst;
}

void PluginI18nService::init(HINSTANCE hDll) noexcept {
    try {
        locale_root_dir_ = get_locale_dir(hDll);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: failed to resolve locale root directory");
    }
}

void PluginI18nService::mark_host_admitted() noexcept {
    host_admitted_.store(true, std::memory_order_release);
}

void PluginI18nService::shutdown(bool process_terminating) noexcept {
    host_admitted_.store(false, std::memory_order_release);
    if (process_terminating) {
        // 进程终止阶段交由操作系统直接回收内存，避免与其他插件卸载顺序竞争
        return;
    }
    try {
        std::unique_lock lock(slots_mutex_);
        for (auto& slot : slots_) {
            if (slot.dict) {
                slot.generation = next_generation(slot.generation);
                slot.dict.reset();
            }
        }
    } catch (...) {
        // 卸载阶段静默吞掉异常
    }
}

void PluginI18nService::ensure_locale_resolved() noexcept {
    std::call_once(locale_once_, [this]() noexcept {
        try {
            // 1. 优先查询 Becky! 2.85.01+ 新版 SDK 导出的 BKA_GetUILanguage()
            HMODULE hBecky = ::GetModuleHandleA(nullptr);
            auto pfnGetUILang = hBecky
                ? reinterpret_cast<PFN_BKA_GetUILanguage>(::GetProcAddress(hBecky, "BKA_GetUILanguage"))
                : nullptr;

            if (pfnGetUILang) {
                LPCSTR hostLang = pfnGetUILang();
                if (hostLang && is_valid_user_mode_ptr(hostLang) && hostLang[0] != '\0') {
                    std::string_view code(hostLang);
                    bool matched = false;
                    for (const auto& mapping : kSupportedHostLanguages) {
                        if (ascii_iequals(code, mapping.b2_code)) {
                            matched = true;
                            if (mapping.locale_id != kBaselineLocale) {
                                active_locale_ = std::string(mapping.locale_id);
                                BKI_LOG_INFO("plugin_i18n: active locale='" << active_locale_
                                             << "' (from BKA_GetUILanguage='" << code << "')");
                                return;
                            }
                            BKI_LOG_INFO("plugin_i18n: BKA_GetUILanguage returned baseline '"
                                         << code << "', falling through to registry Locale");
                            break;
                        }
                    }
                    if (!matched) {
                        BKI_LOG_WARN("plugin_i18n: BKA_GetUILanguage returned unsupported code '"
                                     << code << "', falling through to registry Locale");
                    }
                }
            }

            // 2. 若 BKA_GetUILanguage 不可用（旧版 B2）或返回基准语言，则以注册表 Locale 为准
            std::string regLocale = read_reg_locale();
            if (is_valid_locale_identifier(regLocale)) {
                active_locale_ = std::move(regLocale);
            } else {
                BKI_LOG_WARN("plugin_i18n: invalid registry Locale '" << regLocale
                             << "', fallback to en_US");
                active_locale_ = std::string(kBaselineLocale);
            }

            BKI_LOG_INFO("plugin_i18n: active locale='" << active_locale_ << "' (from registry)");
        } catch (...) {
            active_locale_ = std::string(kBaselineLocale);
            BKI_LOG_ERROR("plugin_i18n: exception resolving active locale, fallback to en_US");
        }
    });
}

const char* PluginI18nService::active_locale() noexcept {
    ensure_locale_resolved();
    return active_locale_.c_str();
}

bool PluginI18nService::load_single_json_file(
    const std::filesystem::path& file_path,
    const std::string& expected_domain,
    const std::string& expected_locale,
    EntryMap& out_entries) const {

    std::error_code ec;
    if (!std::filesystem::exists(file_path, ec) || !std::filesystem::is_regular_file(file_path, ec)) {
        return false;
    }

    const auto file_size = std::filesystem::file_size(file_path, ec);
    if (ec || file_size == 0 || file_size > limits::kMaxPluginJsonFileBytes) {
        BKI_LOG_WARN("plugin_i18n: reject file (size out of range): domain='"
                     << expected_domain << "' locale='" << expected_locale
                     << "' bytes=" << file_size);
        return false;
    }

    std::ifstream in(file_path, std::ios::binary);
    if (!in) {
        BKI_LOG_WARN("plugin_i18n: failed to open file: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    std::string raw(static_cast<std::size_t>(file_size), '\0');
    in.read(raw.data(), static_cast<std::streamsize>(file_size));
    if (!in || static_cast<std::size_t>(in.gcount()) != static_cast<std::size_t>(file_size)) {
        BKI_LOG_WARN("plugin_i18n: short read: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    // 规范要求无 BOM UTF-8
    if (raw.size() >= 3 &&
        static_cast<unsigned char>(raw[0]) == 0xEF &&
        static_cast<unsigned char>(raw[1]) == 0xBB &&
        static_cast<unsigned char>(raw[2]) == 0xBF) {
        BKI_LOG_WARN("plugin_i18n: reject file with UTF-8 BOM: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    if (!check_json_nesting_depth(raw, limits::kMaxPluginJsonNestingDepth)) {
        BKI_LOG_WARN("plugin_i18n: reject file exceeding max nesting depth: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    nlohmann::json root = nlohmann::json::parse(raw, nullptr, false);
    if (root.is_discarded() || !root.is_object()) {
        BKI_LOG_WARN("plugin_i18n: JSON syntax error or non-object root: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    // 校验 meta 节
    if (!root.contains("meta") || !root["meta"].is_object()) {
        BKI_LOG_WARN("plugin_i18n: missing meta object: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }
    const auto& meta = root["meta"];

    if (!meta.contains("schema_version") ||
        !meta["schema_version"].is_number_integer() ||
        meta["schema_version"].is_boolean()) {
        BKI_LOG_WARN("plugin_i18n: missing or non-integer meta.schema_version: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }
    const std::int64_t schema_ver = meta["schema_version"].get<std::int64_t>();
    if (schema_ver != static_cast<std::int64_t>(limits::kPluginSchemaVersion)) {
        BKI_LOG_WARN("plugin_i18n: unsupported meta.schema_version=" << schema_ver
                     << " (expected " << limits::kPluginSchemaVersion << "): domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    // 可选 meta.domain：若填写则必须与注册域一致，防止不同插件语言包误放
    if (meta.contains("domain")) {
        if (!meta["domain"].is_string() || meta["domain"].get<std::string>() != expected_domain) {
            BKI_LOG_WARN("plugin_i18n: meta.domain mismatch: expected='" << expected_domain
                         << "' locale='" << expected_locale << "'");
            return false;
        }
    }

    // 可选 meta.locale：不一致仅告警，不阻断加载
    if (meta.contains("locale") && meta["locale"].is_string()) {
        const std::string meta_loc = meta["locale"].get<std::string>();
        if (meta_loc != expected_locale) {
            BKI_LOG_WARN("plugin_i18n: meta.locale='" << meta_loc
                         << "' differs from filename locale='" << expected_locale
                         << "' in domain='" << expected_domain << "'");
        }
    }

    // 校验 strings 节
    if (!root.contains("strings") || !root["strings"].is_object()) {
        BKI_LOG_WARN("plugin_i18n: missing strings object: domain='"
                     << expected_domain << "' locale='" << expected_locale << "'");
        return false;
    }

    std::size_t loaded_count = 0;
    std::size_t skipped_count = 0;
    bool limit_warned = false;

    for (const auto& [key, val] : root["strings"].items()) {
        // 忽略所有 "__" 前缀注释键（如 "__COMMENT__"、"__COMMENT_MENU__"）
        if (key.size() >= 2 && key[0] == '_' && key[1] == '_') {
            continue;
        }

        if (!is_valid_plugin_key(key)) {
            ++skipped_count;
            BKI_LOG_WARN("plugin_i18n: skip invalid key in domain='" << expected_domain
                         << "' locale='" << expected_locale << "'");
            continue;
        }

        if (!val.is_string()) {
            ++skipped_count;
            BKI_LOG_WARN("plugin_i18n: skip non-string value for key='" << key
                         << "' in domain='" << expected_domain << "'");
            continue;
        }

        const std::string& u8val = val.get_ref<const std::string&>();
        if (u8val.empty() || u8val.size() > limits::kMaxStringBytes) {
            ++skipped_count;
            BKI_LOG_WARN("plugin_i18n: skip empty or oversized value (bytes=" << u8val.size()
                         << ") for key='" << key << "' in domain='" << expected_domain << "'");
            continue;
        }

        // 限制单个域词条总数（仅对新增键生效，覆盖已有键不增加总数）
        const bool exists = (out_entries.find(key) != out_entries.end());
        if (!exists && out_entries.size() >= limits::kMaxPluginEntriesPerDomain) {
            ++skipped_count;
            if (!limit_warned) {
                limit_warned = true;
                BKI_LOG_WARN("plugin_i18n: entry limit (" << limits::kMaxPluginEntriesPerDomain
                             << ") reached for domain='" << expected_domain << "'");
            }
            continue;
        }

        auto wide_opt = strict_utf8_to_wide(u8val);
        if (!wide_opt.has_value()) {
            ++skipped_count;
            BKI_LOG_WARN("plugin_i18n: skip invalid UTF-8 value for key='" << key
                         << "' in domain='" << expected_domain << "'");
            continue;
        }

        out_entries.insert_or_assign(key, std::move(*wide_opt));
        ++loaded_count;
    }

    BKI_LOG_INFO("plugin_i18n: loaded domain='" << expected_domain
                 << "' locale='" << expected_locale
                 << "' entries=" << loaded_count
                 << " skipped=" << skipped_count);
    return true;
}

std::shared_ptr<const PluginI18nService::DomainDictionary>
PluginI18nService::load_domain_dictionary(
    const std::string& domain,
    const std::string& canonical_domain,
    const std::string& target_locale) const {

    auto dict = std::make_shared<DomainDictionary>();
    dict->domain = domain;
    dict->canonical_domain = canonical_domain;

    if (locale_root_dir_.empty()) {
        dict->load_status = BKLOCALE_ERR_NO_FILES;
        return dict;
    }

    const std::filesystem::path domain_dir = locale_root_dir_ / domain;
    bool loaded_any = false;

    // 严格一步回退 + 双文件叠合加载（Overlay Merge）：
    // 1. 先加载 en_US.json 填底（生效语言为 en_US 时仅加载此文件）；
    // 2. 若目标语言非 en_US，再加载 <target_locale>.json 逐条覆盖，同时自然保留目标语言独有 Key。
    const std::filesystem::path baseline_path = domain_dir / "en_US.json";
    if (load_single_json_file(baseline_path, domain, std::string(kBaselineLocale), dict->entries)) {
        loaded_any = true;
    }

    if (target_locale != kBaselineLocale) {
        const std::filesystem::path target_path = domain_dir / (target_locale + ".json");
        if (load_single_json_file(target_path, domain, target_locale, dict->entries)) {
            loaded_any = true;
        }
    }

    if (!loaded_any) {
        dict->load_status = BKLOCALE_ERR_NO_FILES;
        BKI_LOG_INFO("plugin_i18n: no valid language files found for domain='"
                     << domain << "' (locale='" << target_locale << "')");
    } else {
        dict->load_status = BKLOCALE_OK;
    }

    return dict;
}

BkLocaleHandle PluginI18nService::register_domain(const char* domain, BkLocaleStatus* out_status) noexcept {
    if (!is_host_admitted()) {
        set_status(out_status, BKLOCALE_ERR_NOT_ADMITTED);
        return BKLOCALE_INVALID_HANDLE;
    }

    const auto domain_opt = validate_c_domain(domain);
    if (!domain_opt.has_value()) {
        set_status(out_status, BKLOCALE_ERR_INVALID_ARG);
        return BKLOCALE_INVALID_HANDLE;
    }

    try {
        const std::string domain_str(*domain_opt);
        const std::string canonical = to_lower_ascii_string(domain_str);

        // 1. 读锁快路径：同 domain 幂等返回已有句柄
        {
            std::shared_lock lock(slots_mutex_);
            for (std::size_t i = 0; i < slots_.size(); ++i) {
                const auto& slot = slots_[i];
                if (slot.dict && slot.dict->canonical_domain == canonical) {
                    set_status(out_status, slot.dict->load_status);
                    return make_handle(i, slot.generation);
                }
            }
        }

        // 2. 锁外解析当前生效语言并同步加载磁盘 JSON（Eager Load），避免持锁执行文件 I/O
        ensure_locale_resolved();
        auto loaded_dict = load_domain_dictionary(domain_str, canonical, active_locale_);

        // 3. 写锁提交槽位（二次检查并发重复注册）
        std::unique_lock lock(slots_mutex_);
        std::size_t free_index = slots_.size();
        for (std::size_t i = 0; i < slots_.size(); ++i) {
            const auto& slot = slots_[i];
            if (slot.dict) {
                if (slot.dict->canonical_domain == canonical) {
                    set_status(out_status, slot.dict->load_status);
                    return make_handle(i, slot.generation);
                }
            } else if (free_index == slots_.size()) {
                free_index = i;
            }
        }

        if (free_index == slots_.size()) {
            BKI_LOG_WARN("plugin_i18n: max registered domains (" << limits::kMaxPluginDomains
                         << ") reached, reject domain='" << domain_str << "'");
            set_status(out_status, BKLOCALE_ERR_LIMIT);
            return BKLOCALE_INVALID_HANDLE;
        }

        auto& target_slot = slots_[free_index];
        target_slot.generation = next_generation(target_slot.generation);
        target_slot.dict = std::move(loaded_dict);

        set_status(out_status, target_slot.dict->load_status);
        return make_handle(free_index, target_slot.generation);
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unexpected exception while registering domain");
        set_status(out_status, BKLOCALE_ERR_INVALID_ARG);
        return BKLOCALE_INVALID_HANDLE;
    }
}

void PluginI18nService::unregister_domain(BkLocaleHandle handle) noexcept {
    if (handle == BKLOCALE_INVALID_HANDLE) {
        return;
    }
    const std::size_t slot_index = static_cast<std::size_t>(handle & kSlotIndexMask);
    const uint32_t gen = handle >> kGenerationShift;
    if (gen == 0 || slot_index >= slots_.size()) {
        return;
    }

    try {
        std::unique_lock lock(slots_mutex_);
        auto& slot = slots_[slot_index];
        if (slot.dict && slot.generation == gen) {
            BKI_LOG_INFO("plugin_i18n: unregistered domain='" << slot.dict->domain << "'");
            slot.generation = next_generation(slot.generation);
            slot.dict.reset();
        }
    } catch (...) {
        // 忽略异常
    }
}

const wchar_t* PluginI18nService::get_wstr(BkLocaleHandle handle, const char* key, uint32_t* out_len) const noexcept {
    if (out_len && is_valid_user_mode_ptr(out_len)) {
        *out_len = 0;
    }
    if (handle == BKLOCALE_INVALID_HANDLE || !is_host_admitted()) {
        return nullptr;
    }

    const std::size_t slot_index = static_cast<std::size_t>(handle & kSlotIndexMask);
    const uint32_t gen = handle >> kGenerationShift;
    if (gen == 0 || slot_index >= slots_.size()) {
        return nullptr;
    }

    const auto key_opt = read_c_key(key);
    if (!key_opt.has_value()) {
        return nullptr;
    }

    std::shared_lock lock(slots_mutex_);
    const auto& slot = slots_[slot_index];
    if (!slot.dict || slot.generation != gen) {
        return nullptr;
    }

    const auto it = slot.dict->entries.find(*key_opt);
    if (it == slot.dict->entries.end()) {
        return nullptr;
    }

    if (out_len && is_valid_user_mode_ptr(out_len)) {
        *out_len = static_cast<uint32_t>(it->second.size());
    }
    return it->second.c_str();
}

int PluginI18nService::has_key(BkLocaleHandle handle, const char* key) const noexcept {
    return get_wstr(handle, key, nullptr) != nullptr ? 1 : 0;
}

} // namespace bki18n

// ---------------------------------------------------------------------------
// 单一导出入口（经由 locale.def @17 导出，不随 SDK 分发 .lib）
// ---------------------------------------------------------------------------
extern "C" const BkLocaleApiV1* BKLOCALE_CALL BkLocale_GetApi(uint32_t abi_version) {
    try {
        if (!bki18n::PluginI18nService::instance().is_host_admitted()) {
            return nullptr;
        }
        if (abi_version != BKLOCALE_ABI_VERSION_1) {
            return nullptr;
        }
        return &bki18n::kApiV1;
    } catch (...) {
        BKI_LOG_ERROR("plugin_i18n: unhandled exception in BkLocale_GetApi");
        return nullptr;
    }
}
