// Declares the independent third-party plug-in i18n service subsystem inside locale.dll.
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

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <string_view>
#include <unordered_map>

#include "bk_locale_abi.h"
#include "limits.hpp"

namespace bki18n {

// 面向第三方 Becky! 插件的声明式国际化服务（与宿主 B2.exe 汉化引擎并行隔离）。
//
// 核心契约：
// 1. DllMain 中 InitAPI() 成功即准入：先 init() 记录 locale 根目录、再置位 host_admitted（release 序），BKC_OnPlugInInfo 仅作幂等保留；
// 2. 生效语言判定优先级：BKA_GetUILanguage()（非基准语优先）→ 注册表 Locale → en_US；
// 3. 严格一步回退：目标语言 → en_US → 调用方代码默认串；
// 4. 语言包固定位于 <locale.dll 同级>\locale\<domain>\<locale_id>.json；
// 5. 读盘时一次性完成 UTF-8 → UTF-16 转换，内存中仅保留不可变 std::wstring，零编码转换；
// 6. 注册采用 Eager Load + 同 domain 幂等返回；槽位+代际句柄表确保无悬空指针风险。
class PluginI18nService {
public:
    static PluginI18nService& instance() noexcept;

    // 在 DllMain(DLL_PROCESS_ATTACH) 调用：仅记录 locale 根目录，不调用任何 Becky! API 或磁盘 I/O
    void init(HINSTANCE hDll) noexcept;

    // 原子置位宿主准入标志（不调用任何 Becky! API，幂等）。
    // 主路径：DllMain 中 InitAPI() 成功后立即调用；BKC_OnPlugInInfo 内另保留一次幂等置位。
    void mark_host_admitted() noexcept;

    // 在 DllMain(DLL_PROCESS_DETACH) 调用：进程终止期不做跨模块危险释放；仅显式卸载时清理
    void shutdown(bool process_terminating) noexcept;

    [[nodiscard]] bool is_host_admitted() const noexcept {
        return host_admitted_.load(std::memory_order_acquire);
    }

    // 返回当前对第三方插件生效的语言标识（如 "zh_CN"、"ja_JP"、"en_US"），静态生命周期
    [[nodiscard]] const char* active_locale() noexcept;

    // 注册第三方插件域（幂等 + Eager Load）
    [[nodiscard]] BkLocaleHandle register_domain(const char* domain, BkLocaleStatus* out_status) noexcept;

    // 显式注销句柄（推进代际号并释放词典；进程退出期禁止由第三方插件调用）
    void unregister_domain(BkLocaleHandle handle) noexcept;

    // O(1) 零拷贝查询只读 UTF-16LE 模板串（句柄有效期内指针恒有效）
    [[nodiscard]] const wchar_t* get_wstr(BkLocaleHandle handle, const char* key, uint32_t* out_len) const noexcept;

    // 查询指定 Key 是否存在
    [[nodiscard]] int has_key(BkLocaleHandle handle, const char* key) const noexcept;

private:
    PluginI18nService() = default;

    struct TransparentStringHash {
        using is_transparent = void;
        std::size_t operator()(std::string_view sv) const noexcept {
            return std::hash<std::string_view>{}(sv);
        }
    };

    struct TransparentStringEqual {
        using is_transparent = void;
        bool operator()(std::string_view a, std::string_view b) const noexcept {
            return a == b;
        }
    };

    using EntryMap = std::unordered_map<
        std::string,
        std::wstring,
        TransparentStringHash,
        TransparentStringEqual>;

    struct DomainDictionary {
        std::string domain;
        std::string canonical_domain; // ASCII 小写，用于 NTFS 不区分大小写的幂等去重
        BkLocaleStatus load_status{BKLOCALE_OK};
        EntryMap entries;
    };

    struct DomainSlot {
        uint32_t generation{0}; // 合法代际号范围为 [1, 0x00FFFFFF]
        std::shared_ptr<const DomainDictionary> dict;
    };

    void ensure_locale_resolved() noexcept;

    [[nodiscard]] std::shared_ptr<const DomainDictionary> load_domain_dictionary(
        const std::string& domain,
        const std::string& canonical_domain,
        const std::string& target_locale) const;

    // 加载单个插件 JSON 文件并将合法词条写入（或覆盖到）out_entries；
    // 仅当文件整体通过校验且成功解析时返回 true。
    [[nodiscard]] bool load_single_json_file(
        const std::filesystem::path& file_path,
        const std::string& expected_domain,
        const std::string& expected_locale,
        EntryMap& out_entries) const;

    static_assert(limits::kMaxPluginDomains > 0 && limits::kMaxPluginDomains <= 255u,
                  "kMaxPluginDomains must fit in the 8-bit handle slot index");
    static constexpr uint32_t kSlotIndexMask = 0xFFu;
    static constexpr uint32_t kGenerationShift = 8u;
    static constexpr uint32_t kMaxGeneration = 0x00FFFFFFu;

    [[nodiscard]] static constexpr BkLocaleHandle make_handle(std::size_t slot_index, uint32_t generation) noexcept {
        return (generation << kGenerationShift) | (static_cast<uint32_t>(slot_index) & kSlotIndexMask);
    }

    [[nodiscard]] static constexpr uint32_t next_generation(uint32_t current) noexcept {
        return (current >= kMaxGeneration) ? 1u : (current + 1u);
    }

    std::atomic<bool> host_admitted_{false};
    std::filesystem::path locale_root_dir_;

    std::once_flag locale_once_{};
    std::string active_locale_{"en_US"};

    mutable std::shared_mutex slots_mutex_;
    std::array<DomainSlot, limits::kMaxPluginDomains> slots_{};
};

} // namespace bki18n
