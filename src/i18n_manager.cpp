//  Implements locale loading, validation, and indexing, along with text matching and access-key application.
//
//  Copyright (C) 2026, Martin Young <martin_young@live.cn>
//
//  This program is free software: you can redistribute it and/or modify
//  it under the terms of the MIT License.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//  MIT License for more details.
//
//  You should have received a copy of the MIT License
//  along with this program. If not, see <https://opensource.org/licenses/MIT>.
//------------------------------------------------------------------------------
#include "i18n_manager.hpp"
#include "config_reg.hpp"
#include "id_validator.hpp"
#include "limits.hpp"
#include "logger.hpp"

#include <array>
#include <fstream>
#include <algorithm>
#include <cwctype>
#include <stdexcept>
#include <string>
#include <string_view>

namespace bki18n {

namespace {

inline wchar_t ToUpperAsciiW(wchar_t ch) noexcept {
    if (ch >= L'a' && ch <= L'z') {
        return static_cast<wchar_t>(ch - L'a' + L'A');
    }
    return ch;
}

inline bool EqualsIgnoreCaseAsciiW(wchar_t a, wchar_t b) noexcept {
    return ToUpperAsciiW(a) == ToUpperAsciiW(b);
}

inline bool IsAccessKeyFormatAsIs(std::wstring_view fmt) noexcept {
    if (fmt.empty()) return true;
    return _wcsicmp(std::wstring(fmt).c_str(), L"as_is") == 0 ||
           _wcsicmp(std::wstring(fmt).c_str(), L"as is") == 0;
}

// 无 ID 控件（GroupBox/TextStatic，IDC_STATIC）的 GWL_ID 在标准 16 位对话框模板下为
// 65535(0x0000FFFF)、扩展 32 位模板下为 -1(0xFFFFFFFF)，两者语义相同。数据保留真实值、
// 不强制统一，匹配时把这两个无 ID 表示视为等价；有真实 ID 的控件按原值比较。
inline bool ctrl_id_equal(int a, int b) noexcept {
    if ((a == 65535 || a == -1) && (b == 65535 || b == -1)) return true;
    return a == b;
}

// 是否为无 ID（IDC_STATIC）表示
inline bool is_noid_ctrl(int id) noexcept {
    return id == 65535 || id == -1;
}

// 对话框规则是否具备至少一个有效锚点（定位器）：title 中存在 use_in_match=true 的
// 条目，或 parent_classes / signature 非空。三者全空的规则无法定位任何特定窗口，
// 普通自动绑定通道（match_dialog）将其忽略，避免其匹配一切窗口而拖垮全局对话框翻译；
// 数据本身不删除，专用通道（find_dialog_by_key）仍可直接取用。
inline bool dialog_rule_has_anchor(const WindowRule& rule) noexcept {
    for (const auto& tr : rule.title_rules) {
        if (tr.use_in_match) return true;
    }
    return !rule.parent_classes.empty() || !rule.signature.empty();
}

// 递归全树查找第一个 SysTabControl32（不要求它是顶层直接子级）。
// 对话框可能把 TabControl 包在无标题的子容器内，只按位置遍历直接子级会漏，故深度优先递归。
HWND find_tab_control_recursive(HWND hParent) {
    for (HWND h = ::GetWindow(hParent, GW_CHILD); h != nullptr;
         h = ::GetWindow(h, GW_HWNDNEXT)) {
        char cls[64]{};
        if (::GetClassNameA(h, cls, sizeof(cls)) > 0 &&
            std::strcmp(cls, "SysTabControl32") == 0) {
            return h;
        }
        if (HWND nested = find_tab_control_recursive(h)) {
            return nested;
        }
    }
    return nullptr;
}

// 在控件数据树中递归查找第一个指定类名的节点（节点可能位于无标题容器等子层内）。
const ControlRule* find_control_node_recursive(
    const std::vector<ControlRule>& nodes, std::string_view className) {
    for (const auto& n : nodes) {
        if (n.class_name == className) return &n;
        if (const ControlRule* deep = find_control_node_recursive(n.children, className)) {
            return deep;
        }
    }
    return nullptr;
}

// 递归查找身份映射为指定页名的 #32770 页面 HWND（页面可能位于无标题容器子层）。
HWND find_page_hwnd_by_name(HWND hParent,
                            const std::unordered_map<HWND, std::string>& pageMap,
                            const std::string& targetName) {
    for (HWND c = ::GetWindow(hParent, GW_CHILD); c != nullptr;
         c = ::GetWindow(c, GW_HWNDNEXT)) {
        char pc[64]{};
        if (::GetClassNameA(c, pc, sizeof(pc)) > 0 &&
            std::strcmp(pc, "#32770") == 0) {
            auto mit = pageMap.find(c);
            if (mit != pageMap.end() && mit->second == targetName) return c;
        }
        if (HWND deep = find_page_hwnd_by_name(c, pageMap, targetName)) {
            return deep;
        }
    }
    return nullptr;
}

// 归一化定义在本匿名命名空间后文，此处先声明以供控件文本读取使用
std::wstring NormalizeCaptionW(std::wstring_view input);
// regex 安全包装定义在本匿名命名空间后文，此处先声明以供无 ID 控件身份锚定使用
bool SafeRegexMatch(const std::wregex& re, const std::wstring& input) noexcept;

// 读取控件当前文本，并按与文本翻译通道完全相同的归一化输出（数据 TextPair.src 即该口径）
std::string read_normalized_control_caption(HWND hWnd) {
    wchar_t buf[512]{};
    const int len = ::GetWindowTextW(hWnd, buf, 511);
    if (len <= 0) return {};
    return I18nManager::wide_to_utf8(
        NormalizeCaptionW(std::wstring_view(buf, static_cast<size_t>(len))));
}

// 同一页面内存在多个无 ID 同 class 节点时锁定当前控件对应的唯一节点。
// 优先用语义身份：以控件当前文本（与文本翻译同一归一）匹配节点 src，src 在页内唯一时直接
// 锚定、不依赖任何顺序。仅当同 tab 内同 ID（无 ID）且同 src、语义无法区分时（如 Receive 页
// 两个 "Delete After"），才按顺序兜底：运行时控件在父容器同 class 无 ID 直接子窗口中的页内
// 枚举序号，对应到按 JSON 顺序排列的候选节点。页内枚举顺序由对话框创建顺序决定、不随属性页
// 切换改变，与 JSON 抓取顺序同源；语言开发者若发现错位，调整 JSON 节点顺序即可。
// 文本为空、无 src 匹配、序号越界或 src 校验失败时返回 nullptr。
const ControlRule* resolve_noid_by_caption(
    HWND hParent, HWND hWnd,
    const std::vector<const ControlRule*>& candidates) {
    const std::string norm = read_normalized_control_caption(hWnd);
    if (norm.empty() || candidates.empty()) return nullptr;
    // norm 已是归一化 UTF-8，转回宽串即归一化宽文本，供 regex 身份匹配
    const std::wstring wNorm = I18nManager::utf8_to_wide(norm);

    // 收集与当前文本匹配的候选（语义身份）：精确 texts 命中，或 regex 节点的 regex_rules 命中
    std::vector<const ControlRule*> srcMatches;
    for (const auto* node : candidates) {
        bool hit = false;
        for (const auto& tp : node->texts) {
            if (tp.src == norm) {
                hit = true;
                break;
            }
        }
        if (!hit && node->is_regex) {
            for (const auto& rx : node->regex_rules) {
                if (SafeRegexMatch(rx.pattern, wNorm)) {
                    hit = true;
                    break;
                }
            }
        }
        if (hit) srcMatches.push_back(node);
    }
    if (srcMatches.empty()) return nullptr;
    if (srcMatches.size() == 1) return srcMatches.front();

    // 页内 src 重复：用控件在同 class 无 ID 兄弟（GW 顺序）中的全局序号定位
    const std::string targetClass = candidates.front()->class_name;
    int globalIdx = 0;
    bool found = false;
    for (HWND h = ::GetWindow(hParent, GW_CHILD); h != nullptr;
         h = ::GetWindow(h, GW_HWNDNEXT)) {
        if (::GetAncestor(h, GA_PARENT) != hParent) continue;
        char cls[64]{};
        if (::GetClassNameA(h, cls, sizeof(cls)) <= 0 ||
            std::string(cls) != targetClass) {
            continue;
        }
        if (!is_noid_ctrl(::GetDlgCtrlID(h))) continue;
        if (h == hWnd) {
            found = true;
            break;
        }
        ++globalIdx;
    }
    if (!found || globalIdx >= static_cast<int>(candidates.size())) return nullptr;

    const ControlRule* node = candidates[globalIdx];
    for (const auto& tp : node->texts) {
        if (tp.src == norm) return node;
    }
    if (node->is_regex) {
        for (const auto& rx : node->regex_rules) {
            if (SafeRegexMatch(rx.pattern, wNorm)) return node;
        }
    }
    return nullptr;
}

// 加载完成后向控件树传播 owner_tab_page：页面节点（active_tab_page 非空）以其页名为起点，
// 递归把同一页名赋给全部子孙；非页面内顶层控件（TabControl、确定按钮等）inherited 为空、
// 保持空。纯结构遍历，不依赖任何运行时窗口状态。
void propagate_owner_tab_page(std::vector<ControlRule>& nodes,
                              const std::string& inherited) {
    for (auto& node : nodes) {
        if (!node.active_tab_page.empty()) {
            node.owner_tab_page = node.active_tab_page;
            propagate_owner_tab_page(node.children, node.owner_tab_page);
        } else {
            node.owner_tab_page = inherited;
            propagate_owner_tab_page(node.children, inherited);
        }
    }
}

// 从原文提取热键字母（&2）；尾部标点与括号图示由 NormalizeCaptionW / ExtractRawTailW 负责。
wchar_t ExtractSrcAccessKeyW(std::wstring_view rawSrc) noexcept {
    for (size_t i = 0; i + 1 < rawSrc.size(); ++i) {
        if (rawSrc[i] == L'&') {
            if (rawSrc[i + 1] == L'&') {
                ++i; // 跳过转义的 &&
                continue;
            }
            wchar_t nextCh = rawSrc[i + 1];
            if (nextCh != L' ' && nextCh != L'\t' && nextCh != L'\r' && nextCh != L'\n') {
                return ToUpperAsciiW(nextCh);
            }
        }
    }
    return L'\0';
}

// 可扩展尾部常量串集合（与 inspector rev9 kTrailingSuffixes 对齐）：互斥，按长度降序匹配。
// 全角冒号 L"：" 不在集合内；仅当常量串真正位于最末尾才命中，尾随空格不剥。
constexpr std::array<std::wstring_view, 2> kTrailingSuffixesW = {
    L"...",
    L":"
};

// 剥离首个命中的尾部常量串；无命中则原样返回。
std::wstring_view StripTrailingSuffixW(std::wstring_view sv) noexcept {
    for (std::wstring_view suffix : kTrailingSuffixesW) {
        if (sv.size() >= suffix.size() && sv.ends_with(suffix)) {
            sv.remove_suffix(suffix.size());
            return sv;
        }
    }
    return sv;
}

// 去除两端 ASCII 空格（仅 0x20），保留内部空格与其他空白（制表/换行）。宽字符版。
std::wstring_view TrimAsciiSpacesW(std::wstring_view sv) noexcept {
    size_t begin = 0;
    while (begin < sv.size() && sv[begin] == L' ') ++begin;
    size_t end = sv.size();
    while (end > begin && sv[end - 1] == L' ') --end;
    return sv.substr(begin, end - begin);
}

// 仅去除前导 ASCII 空格（仅 0x20），保留尾部与内部的所有字符。宽字符版。
std::wstring_view TrimLeadingAsciiSpacesW(std::wstring_view sv) noexcept {
    size_t begin = 0;
    while (begin < sv.size() && sv[begin] == L' ') ++begin;
    return sv.substr(begin);
}

// 去除两端 ASCII 空格（仅 0x20），保留内部空格与其他空白。UTF-8 版，返回新串。
std::string TrimAsciiSpaces(std::string_view sv) {
    size_t begin = 0;
    while (begin < sv.size() && sv[begin] == ' ') ++begin;
    size_t end = sv.size();
    while (end > begin && sv[end - 1] == ' ') --end;
    return std::string(sv.substr(begin, end - begin));
}

// 判断 sv 最末尾是否为带 & 的括号访问键图示 "(&X)"（4 字符）：X 为单个非括号、非 &、
// 非空白字符。必须在处理 & 之前判定，靠原始的 '&' 精确识别；普通括号（无 '&'）不会命中。
bool EndsWithMnemonicParenW(std::wstring_view sv) noexcept {
    if (sv.size() < 4) return false;
    const size_t closePos = sv.size() - 1;
    if (sv[closePos] != L')') return false;
    if (sv[closePos - 3] != L'(') return false;
    if (sv[closePos - 2] != L'&') return false;
    const wchar_t key = sv[closePos - 1];
    return key != L'(' && key != L')' && key != L'&' &&
           key != L' ' && key != L'\t' && key != L'\r' && key != L'\n';
}

// 存储/匹配规范化（宽字符版）：
// 先循环剥离尾部——"去末尾 ASCII 空格 → 剥尾部常量串（"..." / ":"）→ 剥带 & 括号图示
// "(&X)"（4 字符）"，使被标点/空格包裹的图示也能暴露到末尾；尾部剥净后再处理 &——
// 单 & 助记符删除、"&&" 折叠为字面 &。括号判定先于 & 处理，依据原始 '&' 精确识别，
// 不靠外形猜测，普通括号（如 "(D)"、"(Mail)"）不会被误剥。保留原始大小写与其余空白（含换行）。
// 对已规范化文本幂等，可用于实时文本与数据 src 两侧。
std::wstring NormalizeCaptionW(std::wstring_view input) {
    std::wstring s(input);

    // 1) 循环剥离尾部：尾空格 → 尾部常量串（"..." / ":"）→ 带 & 括号图示 "(&X)"
    bool changed = true;
    while (changed) {
        changed = false;

        while (!s.empty() && s.back() == L' ') {
            s.pop_back();
            changed = true;
        }

        const std::wstring_view sv(s);
        const std::wstring_view stripped = StripTrailingSuffixW(sv);
        if (stripped.size() < sv.size()) {
            s.resize(stripped.size());
            changed = true;
            continue;
        }

        if (EndsWithMnemonicParenW(s)) {
            s.resize(s.size() - 4);
            changed = true;
            continue;
        }
    }

    // 2) 尾部剥净后再处理 &：单 & 助记符删除，"&&" 折叠为字面 &
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == L'&') {
            if (i + 1 < s.size() && s[i + 1] == L'&') {
                out.push_back(L'&'); // "&&" -> 字面 &
                ++i;
            }
            // 单个 &（助记符）直接丢弃
        } else {
            out.push_back(s[i]);
        }
    }

    // 3) 最后对结果两端去 ASCII 空格，宽容编辑人员的手工输入
    return std::wstring(TrimAsciiSpacesW(out));
}

// 在 rawSrc 中按顺序匹配纯正文 body 的每个字符（正确处理单 & 助记符跳过与 "&&" 折叠为字面 &），
// 返回 body 之后的原始尾部片段（含括号里的 &、冒号、空格等）。匹配异常时返回空视图。
std::wstring_view ExtractRawTailW(std::wstring_view rawSrc, std::wstring_view body) noexcept {
    size_t ri = 0;
    // body 经 NormalizeCaptionW 已去掉前导 ASCII 空格，这里同步跳过，保证起始对齐
    while (ri < rawSrc.size() && rawSrc[ri] == L' ') ++ri;
    size_t bi = 0;
    while (bi < body.size()) {
        if (ri >= rawSrc.size()) return {};
        if (rawSrc[ri] == L'&') {
            if (ri + 1 < rawSrc.size() && rawSrc[ri + 1] == L'&') {
                // "&&" -> 字面 &，应匹配 body 中的一个 &
                if (body[bi] != L'&') return {};
                ++bi;
                ri += 2;
                continue;
            }
            // 单个 &：助记符，跳过
            ++ri;
            continue;
        }
        if (rawSrc[ri] != body[bi]) return {};
        ++bi;
        ++ri;
    }
    return rawSrc.substr(ri);
}

// 判断 sv 是否以带 & 的括号访问键图示 "(&X)" 开头（4 字符）：X 为单个非括号、非 &、
// 非空白字符。在处理 & 之前的原始尾部上判定，普通括号（无 '&'）不会命中。
bool StartsWithMnemonicParenW(std::wstring_view sv) noexcept {
    if (sv.size() < 4) return false;
    if (sv[0] != L'(' || sv[1] != L'&' || sv[3] != L')') return false;
    const wchar_t key = sv[2];
    return key != L'(' && key != L')' && key != L'&' &&
           key != L' ' && key != L'\t' && key != L'\r' && key != L'\n';
}

// 匹配模式下，dst 规范化正文里的所有 & 都是字面 &（助记符已在数据端删除），
// 统一转义为 "&&"，避免被控件/菜单解释成助记符。
std::wstring EscapeLiteralAmpersandsW(std::wstring_view input) {
    if (input.find(L'&') == std::wstring_view::npos) {
        return std::wstring(input);
    }
    std::wstring out;
    out.reserve(input.size() + 1);
    for (wchar_t ch : input) {
        if (ch == L'&') {
            out.push_back(L'&');
            out.push_back(L'&');
        } else {
            out.push_back(ch);
        }
    }
    return out;
}

// 语言包加载期的内部错误：触发即拒绝整个语言包并回退 en_US
struct LoadError : std::runtime_error {
    explicit LoadError(const std::string& msg) : std::runtime_error(msg) {}
};

// 校验 UTF-8 字节串长度并禁止内嵌 NUL
void CheckString(std::string_view s, const char* what) {
    if (s.size() > limits::kMaxStringBytes) {
        throw LoadError(std::string("string exceeds limit at ") + what);
    }
    if (s.find('\0') != std::string_view::npos) {
        throw LoadError(std::string("embedded NUL at ") + what);
    }
}

// 校验 JSON 数组元素数量
void CheckArraySize(std::size_t count, const char* what) {
    if (count > limits::kMaxArrayElements) {
        throw LoadError(std::string("array elements exceed limit at ") + what);
    }
}

// 编译 UTF-8 pattern 并执行加载期冒烟测试。
// 校验 pattern 长度；用合成输入试匹配，提前触发引擎 error_complexity/error_stack。
// 任何失败返回 std::nullopt，调用方跳过该规则。std::regex 无代码执行能力，不存在注入。
std::optional<std::wregex> CompileRegexChecked(std::string_view patUtf8) {
    if (patUtf8.empty() || patUtf8.size() > limits::kMaxRegexPatternBytes) {
        return std::nullopt;
    }
    try {
        std::wregex re(I18nManager::utf8_to_wide(patUtf8),
                       std::regex_constants::ECMAScript | std::regex_constants::optimize);

        const std::wstring probe(limits::kRegexSmokeTestLength, L'a');
        (void)std::regex_match(probe, re);
        (void)std::regex_search(probe, re);
        return re;
    } catch (...) {
        return std::nullopt;
    }
}

// 运行期正则安全包装：输入超 kMaxRegexInputChars 直接不匹配；
// 引擎异常（complexity/stack/bad_alloc）吞掉按不匹配处理，绝不逃逸到系统回调。
// 用 regex_search 而非 regex_match：全串 pattern（带 ^...$）因锚点仍等价于全串匹配；
// 无锚点的子串 pattern（如 "Cc: "）也能命中，配合 regex_replace 完成子串替换。
bool SafeRegexMatch(const std::wregex& re, const std::wstring& input) noexcept {
    if (input.size() > limits::kMaxRegexInputChars) return false;
    try {
        return std::regex_search(input, re);
    } catch (...) {
        return false;
    }
}

// 替换失败（含输入超限/异常）时原样返回输入，调用方据此跳过写入
std::wstring SafeRegexReplace(const std::wregex& re,
                              const std::wstring& input,
                              const std::wstring& fmt) noexcept {
    if (input.size() > limits::kMaxRegexInputChars) return input;
    try {
        return std::regex_replace(input, re, fmt);
    } catch (...) {
        return input;
    }
}

// B2 官方 UILanguage 注册表枚举值（REG_DWORD）
constexpr DWORD kB2UiLangFollowWindows = 0;
constexpr DWORD kB2UiLangJapanese = 1;
constexpr DWORD kB2UiLangEnglish = 2;

// "跟随 Windows"（UILanguage=0）模式下，B2 官方能自动本地化的非英语语言集合。
// 每项含系统 locale 名与其对应的 UILanguage 枚举值；目前仅日语一项，将来官方扩语言时在此追加。
struct BuiltInLocaleEntry {
    const wchar_t* locale_name;
    DWORD ui_language_value;
};
constexpr BuiltInLocaleEntry kBuiltInNonEnglishLocales[] = {
    {L"ja-JP", kB2UiLangJapanese},
};

// 读取当前用户默认 locale 名（如 L"ja-JP"、L"zh-CN"）；失败返回空串。
std::wstring read_user_locale_name() noexcept {
    wchar_t buf[LOCALE_NAME_MAX_LENGTH]{};
    if (::GetUserDefaultLocaleName(buf, LOCALE_NAME_MAX_LENGTH) <= 0) return {};
    return std::wstring(buf);
}

// 判定宿主 B2 是否会以官方非英语界面呈现：返回 true 表示本插件不应加载。
// 调用前提：本插件 Locale 不是 en_US（en_US 在 init 中已优先拦截）。
bool host_presents_native_ui(const std::optional<DWORD>& uiLanguage) noexcept {
    if (!uiLanguage.has_value()) return false;  // UILanguage 缺失：低版本 B2，加载

    switch (*uiLanguage) {
        case kB2UiLangEnglish:
            return false;  // 显式英语：加载
        case kB2UiLangJapanese:
            return true;   // 显式日语：不加载
        case kB2UiLangFollowWindows: {
            // 跟随系统：系统命中官方内置非英语（日语）则不加载，否则 B2 回退英语、加载
            const std::wstring sysLocale = read_user_locale_name();
            for (const auto& e : kBuiltInNonEnglishLocales) {
                if (sysLocale == e.locale_name) return true;
            }
            return false;
        }
        default:
            return true;  // 未知更高值：保守按官方非英语处理，不加载
    }
}

} // namespace

I18nManager& I18nManager::instance() {
    static I18nManager inst;
    return inst;
}

bool I18nManager::is_valid_locale_id(std::string_view id) noexcept {
    // 双引擎共享的纯校验（见 id_validator.hpp）；保留本静态方法签名以兼容现有调用点。
    return is_valid_locale_identifier(id);
}

std::string I18nManager::wide_to_utf8(std::wstring_view wstr) {
    if (wstr.empty()) return {};
    int len = ::WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()),
                                    nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, wstr.data(), static_cast<int>(wstr.size()),
                          out.data(), len, nullptr, nullptr);
    return out;
}

std::wstring I18nManager::utf8_to_wide(std::string_view u8str) {
    if (u8str.empty()) return {};
    int len = ::MultiByteToWideChar(CP_UTF8, 0, u8str.data(), static_cast<int>(u8str.size()),
                                    nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, u8str.data(), static_cast<int>(u8str.size()),
                          out.data(), len);
    return out;
}

std::wstring I18nManager::ansi_to_wide(std::string_view astr) {
    if (astr.empty()) return {};
    int len = ::MultiByteToWideChar(CP_ACP, 0, astr.data(), static_cast<int>(astr.size()),
                                    nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    ::MultiByteToWideChar(CP_ACP, 0, astr.data(), static_cast<int>(astr.size()),
                          out.data(), len);
    return out;
}

std::string I18nManager::wide_to_ansi(std::wstring_view wstr) {
    if (wstr.empty()) return {};
    int len = ::WideCharToMultiByte(CP_ACP, 0, wstr.data(), static_cast<int>(wstr.size()),
                                    nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    ::WideCharToMultiByte(CP_ACP, 0, wstr.data(), static_cast<int>(wstr.size()),
                          out.data(), len, nullptr, nullptr);
    return out;
}

std::string I18nManager::ansi_to_utf8(std::string_view astr) {
    return wide_to_utf8(ansi_to_wide(astr));
}

std::string I18nManager::normalize_newlines(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') {
                continue;
            }
            out.push_back('\n');
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

std::string I18nManager::trim_right_copy(std::string_view s) {
    size_t end = s.size();
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) {
        --end;
    }
    return std::string(s.substr(0, end));
}

std::wstring I18nManager::apply_access_key_format(std::wstring_view rawSrcWide, std::wstring_view rawDstWide) const {
    if (rawDstWide.empty()) return {};

    // as_is 模式：dst 原样输出，作者全权负责，不做任何助记符/三点处理
    if (access_key_as_is_) {
        return std::wstring(rawDstWide);
    }

    // 1. 剥离实时 src：得到纯正文 body、访问键 accessKey，并定位原始尾部 rawTail
    const wchar_t accessKey = ExtractSrcAccessKeyW(rawSrcWide);
    const std::wstring body = NormalizeCaptionW(rawSrcWide);
    const std::wstring_view rawTail = ExtractRawTailW(rawSrcWide, body);

    // 2. 计算尾巴 t（$3）：去前导空格后若以括号访问键 "(&X)" 开头，t 为括号之后的部分；
    //    否则整体 rawTail 即标点尾部（"..." / ":" / 空）
    const std::wstring_view tailTrimmed = TrimLeadingAsciiSpacesW(rawTail);
    const std::wstring_view t = StartsWithMnemonicParenW(tailTrimmed)
                                    ? tailTrimmed.substr(4)
                                    : rawTail;

    // 模板渲染：$1=转义正文、$2/&2=访问键、$3=尾巴
    auto renderTemplate = [&](std::wstring_view tplSuffix) -> std::wstring {
        const std::wstring escapedBody = EscapeLiteralAmpersandsW(rawDstWide);
        std::wstring result;
        result.reserve(escapedBody.size() + access_key_pattern_.size() + tplSuffix.size() + 4);
        const std::wstring& tpl = access_key_pattern_;
        for (size_t i = 0; i < tpl.size(); ++i) {
            if (tpl[i] == L'$' && i + 1 < tpl.size()) {
                if (tpl[i + 1] == L'1') {
                    result += escapedBody;
                    ++i;
                    continue;
                }
                if (tpl[i + 1] == L'2') {
                    result.push_back(accessKey);
                    ++i;
                    continue;
                }
                if (tpl[i + 1] == L'3') {
                    result += tplSuffix;
                    ++i;
                    continue;
                }
            } else if (tpl[i] == L'&' && i + 1 < tpl.size() && tpl[i + 1] == L'2') {
                result.push_back(L'&');
                result.push_back(accessKey);
                ++i;
                continue;
            }
            result.push_back(tpl[i]);
        }
        return result;
    };

    // 3. 实时 src 无访问键：仅转义 dst 字面 &，末尾恢复尾巴
    if (accessKey == L'\0') {
        return EscapeLiteralAmpersandsW(rawDstWide) + std::wstring(t);
    }

    // 4. 在 dst 里定位访问键字母，忽略大小写，取第一个
    size_t keyPos = std::wstring_view::npos;
    for (size_t i = 0; i < rawDstWide.size(); ++i) {
        if (EqualsIgnoreCaseAsciiW(rawDstWide[i], accessKey)) {
            keyPos = i;
            break;
        }
    }

    // 5. dst 找不到访问键：按 meta.access_key 模板三段拼接，尾巴由 $3 恢复
    if (keyPos == std::wstring_view::npos) {
        return renderTemplate(t);
    }

    // 6. 命中访问键：一次遍历同时完成"字面 & 转义 &&"与"键前插助记符 &"，末尾恢复尾巴
    std::wstring bodyResult;
    bodyResult.reserve(rawDstWide.size() + t.size() + 2);
    for (size_t i = 0; i < rawDstWide.size(); ++i) {
        if (i == keyPos) {
            bodyResult.push_back(L'&'); // 助记符
        }
        if (rawDstWide[i] == L'&') {
            bodyResult.push_back(L'&');
            bodyResult.push_back(L'&');
        } else {
            bodyResult.push_back(rawDstWide[i]);
        }
    }
    return bodyResult + std::wstring(t);
}

std::string I18nManager::normalize_class_name(std::string_view rawClass) {
    if (rawClass.starts_with("Afx:")) {
        return "AfxWnd";
    }
    if (rawClass.starts_with("AfxWnd")) {
        return "AfxWnd";
    }
    if (rawClass.starts_with("AfxControlBar")) {
        return "AfxControlBar";
    }
    if (rawClass.starts_with("AfxFrameOrView")) {
        return "AfxFrameOrView";
    }
    return std::string(rawClass);
}

void I18nManager::init(HINSTANCE hDll) {
    startup_locale_ = read_reg_locale();
    if (startup_locale_.empty() || !is_valid_locale_id(startup_locale_)) {
        if (!startup_locale_.empty() && startup_locale_ != "en_US") {
            BKI_LOG_WARN("invalid locale id in registry, fallback to en_US: " << startup_locale_);
        }
        startup_locale_ = "en_US";
    }

    // 启动时不再枚举语言目录。active_meta_ 默认即 en_US；非 en_US 时由
    // load_locale_json 从该语言包的 meta 填充（用于 About 窗口显示）。
    if (startup_locale_ == "en_US") {
        active_ = false;
        return;
    }

    // B2 官方多语言（rev19）：根据 UILanguage 与系统 locale 判定宿主是否已以官方非英语界面呈现。
    // 这是策略选择而非错误，不回写 Locale 注册表；判定不加载时直接停用、不加载 JSON。
    const auto uiLanguage = read_b2_ui_language();
    const std::string sysLocale = wide_to_utf8(read_user_locale_name());
    if (host_presents_native_ui(uiLanguage)) {
        BKI_LOG_INFO("host native UI active, skip translation: UILanguage=" << *uiLanguage
                     << " systemLocale=" << sysLocale);
        active_ = false;
        return;
    }
    BKI_LOG_INFO("translation enabled: UILanguage="
                 << (uiLanguage.has_value() ? std::to_string(*uiLanguage) : std::string("absent"))
                 << " systemLocale=" << sysLocale);

    const auto localeDir = get_locale_dir(hDll);
    const auto targetJson = localeDir / (startup_locale_ + ".json");
    const auto loadStatus = load_locale_json(targetJson);
    if (loadStatus == LocaleLoadStatus::Success) {
        active_ = true;
        return;
    }

    // 加载失败：区分"包不可用（文件缺失/打不开）"与"数据错误（语法/结构/限额）"。
    // 二者都回退内置英文并把注册表同步为 en_US，避免注册表与实际生效语言长期不一致
    // （active_meta_ 还原为默认 en_US）。
    if (loadStatus == LocaleLoadStatus::Unavailable) {
        BKI_LOG_WARN("selected locale pack unavailable, fallback to en_US: " << startup_locale_);
    } else {
        BKI_LOG_ERROR("selected locale pack data error, fallback to en_US: " << startup_locale_);
    }
    startup_locale_ = "en_US";
    active_meta_ = LocaleMeta{
        "en_US",
        L"English (en_US)",
        L"(Becky! native)",
        L"(Becky! native)"
    };
    active_ = false;
    write_reg_locale("en_US");
}

std::vector<LocaleMeta> I18nManager::scan_available_locales(const std::filesystem::path& localeDir) {
    LocaleMeta defaultEn{
        "en_US",
        L"English (en_US)",
        L"(Becky! native)",
        L"(Becky! native)"
    };

    std::error_code ec;
    if (!std::filesystem::exists(localeDir, ec) || !std::filesystem::is_directory(localeDir, ec)) {
        return std::vector<LocaleMeta>{std::move(defaultEn)};
    }

    std::vector<LocaleMeta> others;

    std::size_t scanned = 0;
    for (const auto& entry : std::filesystem::directory_iterator(localeDir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const auto& path = entry.path();
        if (path.extension() != L".json") continue;

        std::string stem = path.stem().string();
        // 彻底忽略 en_US.json 模板文件，不加载也不解析
        if (stem.empty() || stem == "en_US") continue;

        // 文件名即 locale id：白名单外的文件直接跳过，防路径穿越与非法字符
        if (!is_valid_locale_id(stem)) {
            BKI_LOG_WARN("skip locale file with invalid id: " << stem);
            continue;
        }
        // 语言包数量上限，防止目录塞满导致扫描卡死
        if (scanned >= limits::kMaxLocaleFiles) {
            BKI_LOG_WARN("locale file count exceeds limit, ignore remaining files");
            break;
        }
        // 前置大小检查：超限文件不打开不解析
        if (const auto fileSize = entry.file_size(ec); !ec && fileSize > limits::kMaxJsonFileBytes) {
            BKI_LOG_WARN("locale file exceeds size limit, skip: " << stem);
            continue;
        }
        ++scanned;

        LocaleMeta meta;
        meta.id = stem;
        meta.display_name = utf8_to_wide(stem);
        meta.version = L"1.0.0";
        meta.author = L"Unknown";

        try {
            std::ifstream ifs(path, std::ios::binary);
            if (ifs) {
                nlohmann::json j = nlohmann::json::parse(ifs, nullptr, false);
                if (!j.is_discarded() && j.contains("meta") && j["meta"].is_object()) {
                    const auto& jm = j["meta"];
                    if (jm.contains("name") && jm["name"].is_string()) {
                        std::string nameStr = jm["name"].get<std::string>();
                        if (!nameStr.empty()) {
                            meta.display_name = utf8_to_wide(nameStr);
                        }
                    }
                    if (jm.contains("version") && jm["version"].is_string()) {
                        meta.version = utf8_to_wide(jm["version"].get<std::string>());
                    }
                    if (jm.contains("author") && jm["author"].is_string()) {
                        meta.author = utf8_to_wide(jm["author"].get<std::string>());
                    }
                }
            }
        } catch (...) {
        }

        others.push_back(std::move(meta));
    }

    std::sort(others.begin(), others.end(), [](const LocaleMeta& a, const LocaleMeta& b) {
        return a.id < b.id;
    });

    std::vector<LocaleMeta> result;
    result.reserve(others.size() + 1);
    result.push_back(std::move(defaultEn));
    for (auto& item : others) {
        result.push_back(std::move(item));
    }
    return result;
}

void I18nManager::parse_regex_rules(const nlohmann::json& j, std::vector<CompiledRegexRule>& outRules) {
    if (j.contains("rules") && j["rules"].is_array()) {
        const auto& ruleArray = j["rules"];
        CheckArraySize(ruleArray.size(), "regex.rules");
        for (const auto& r : ruleArray) {
            if (!r.is_object()) continue;
            std::string pat = r.value("pattern", "");
            std::string rep = r.value("replace", "");
            CheckString(pat, "regex.pattern");
            CheckString(rep, "regex.replace");
            if (pat.empty()) continue;

            auto compiled = CompileRegexChecked(pat);
            if (!compiled) {
                BKI_LOG_WARN("regex rule rejected: " << pat);
                continue;
            }
            CompiledRegexRule cr;
            cr.pattern = std::move(*compiled);
            cr.replace = utf8_to_wide(rep);
            outRules.push_back(std::move(cr));
        }
    } else if (j.contains("pattern") && j["pattern"].is_string()) {
        std::string pat = j.value("pattern", "");
        std::string rep = j.value("replace", "");
        CheckString(pat, "regex.pattern");
        CheckString(rep, "regex.replace");
        if (pat.empty()) return;

        auto compiled = CompileRegexChecked(pat);
        if (!compiled) {
            BKI_LOG_WARN("regex rule rejected: " << pat);
            return;
        }
        CompiledRegexRule cr;
        cr.pattern = std::move(*compiled);
        cr.replace = utf8_to_wide(rep);
        outRules.push_back(std::move(cr));
    }
}

MenuNodeRule I18nManager::parse_menu_node(const nlohmann::json& j, unsigned depth, bool defaultIsPopup) const {
    if (depth > limits::kMaxNestingDepth) {
        throw LoadError("menu node nesting too deep");
    }

    MenuNodeRule node;
    if (j.contains("type") && j["type"].is_string()) {
        std::string type = j.value("type", "");
        CheckString(type, "menu.type");
        node.is_popup = (type == "popup");
    } else {
        node.is_popup = defaultIsPopup || (!j.contains("cmd_id") && j.contains("src"));
    }
    node.is_regex = (j.value("mode", "") == "regex");
    node.is_ownerdraw = j.value("ownerdraw", false);
    node.as_is = j.value("as_is", false);
    node.cmd_id = static_cast<UINT>(j.value("cmd_id", 0));
    node.cmd_id_end = static_cast<UINT>(j.value("cmd_id_end", 0));
    if (node.cmd_id_end != 0 && node.cmd_id_end < node.cmd_id) {
        throw LoadError("menu cmd_id_end is less than cmd_id");
    }
    node.translate = j.value("translate", false);
    node.src = TrimAsciiSpaces(j.value("src", ""));
    CheckString(node.src, "menu.src");
    if (node.is_regex) {
        // regex 模式只认 replace 替换模板，不读 dst；数据保留真实值，不做 dst 兜底
        std::string replace = j.value("replace", "");
        CheckString(replace, "menu.replace");
        node.replace_utf16 = utf8_to_wide(replace);
    } else {
        node.dst = j.value("dst", "");
        CheckString(node.dst, "menu.dst");
        node.raw_dst_utf16 = utf8_to_wide(node.dst);
    }

    if (j.contains("rules") && j["rules"].is_array()) {
        // 含 rules 的节点（动态区间 / ownerdraw / 多规则固定命令）：子项文本按 src 匹配，
        // 统一存原始译文（数据已去 &），并收集各 rule 独立 hint。
        const auto& rulesArray = j["rules"];
        CheckArraySize(rulesArray.size(), "menu.rules");
        for (const auto& r : rulesArray) {
            if (!r.is_object()) continue;
            if (!r.value("translate", true)) continue;
            std::string rSrc = TrimAsciiSpaces(r.value("src", ""));
            std::string rDst = r.value("dst", "");
            CheckString(rSrc, "menu.rules.src");
            CheckString(rDst, "menu.rules.dst");
            if (!rSrc.empty() && !rDst.empty()) {
                node.dynamic_texts.push_back(TextPair{rSrc, utf8_to_wide(rDst)});
            }
            // rule 级状态栏提示（可选，成对出现）
            std::string rHintSrc = r.value("hint_src", "");
            std::string rHintDst = r.value("hint_dst", "");
            CheckString(rHintSrc, "menu.rules.hint_src");
            CheckString(rHintDst, "menu.rules.hint_dst");
            if (!rHintSrc.empty() && !rHintDst.empty()) {
                node.rule_hints.push_back(
                    TextPair{rHintSrc, utf8_to_wide(rHintDst)});
            }
        }
    }

    if (node.is_regex) {
        std::string pat = j.value("pattern", node.src);
        CheckString(pat, "menu.pattern");
        if (auto compiled = CompileRegexChecked(pat)) {
            node.regex_pattern = std::move(*compiled);
        } else if (!pat.empty()) {
            BKI_LOG_WARN("menu regex pattern rejected: " << pat);
        }
        // 替换模板已在上方从 replace 读取进 replace_utf16，regex 不使用 dst_utf16
    } else if (!node.is_dynamic_range() && !node.is_ownerdraw) {
        // 普通固定命令（单节点）：数据已去 &，dst_utf16 仅存无 & 原始译文；
        // access key 无法在加载期得知（数据 src 无 &），延后到运行时用实时文本应用。
        node.dst_utf16 = node.raw_dst_utf16;
    }

    // 解析菜单项的状态栏提示 (hint_src / hint_dst)：不受 node.translate == false 限制
    if (j.value("hint_translate", true)) {
        node.hint_src = j.value("hint_src", "");
        std::string hintDst = j.value("hint_dst", "");
        CheckString(node.hint_src, "menu.hint_src");
        CheckString(hintDst, "menu.hint_dst");
        if (!node.hint_src.empty() && !hintDst.empty()) {
            node.hint_dst_utf16 = utf8_to_wide(hintDst);
        }
    }

    // 兼容在菜单节点上直接附加 tooltip_src / tooltip_dst 的情况：不受 node.translate == false 限制
    if (j.value("tooltip_translate", true)) {
        node.tooltip_src = j.value("tooltip_src", "");
        std::string tipDst = j.value("tooltip_dst", "");
        CheckString(node.tooltip_src, "menu.tooltip_src");
        CheckString(tipDst, "menu.tooltip_dst");
        if (!node.tooltip_src.empty() && !tipDst.empty()) {
            node.tooltip_dst_utf16 = utf8_to_wide(tipDst);
        }
    }

    if (j.contains("children") && j["children"].is_array()) {
        const auto& childArray = j["children"];
        CheckArraySize(childArray.size(), "menu.children");
        for (const auto& child : childArray) {
            if (child.is_object()) {
                node.children.push_back(parse_menu_node(child, depth + 1, node.is_popup));
            }
        }
    }
    return node;
}

WindowRule I18nManager::parse_window_rule(const nlohmann::json& jWin,
                                          const std::string& key,
                                          WindowKind kind) const {
    WindowRule wRule;
    wRule.kind = kind;
    wRule.window_key = key;
    wRule.class_name = normalize_class_name(jWin.value("class_name", ""));
    wRule.sdk_role = jWin.value("sdk_role", "");
    CheckString(wRule.class_name, "window.class_name");
    CheckString(wRule.sdk_role, "window.sdk_role");

    // 标题规则从 match.title 读取：必须是数组（windows/dialogs 统一，不兼容旧对象格式，
    // 哪怕一条也用数组）。定位与翻译解耦：match 控制是否参与定位，translate 控制是否输出译文。
    if (jWin.contains("match") && jWin["match"].is_object() &&
        jWin["match"].contains("title")) {
        const auto& jTitle = jWin["match"]["title"];
        if (!jTitle.is_array()) {
            throw LoadError("match.title must be an array");
        }
        CheckArraySize(jTitle.size(), "match.title");
        for (const auto& jEntry : jTitle) {
            if (!jEntry.is_object()) continue;
            TitleRule tr;
            tr.use_in_match = jEntry.value("match", true);
            tr.translate = jEntry.value("translate", true);
            if (!tr.use_in_match && !tr.translate) {
                throw LoadError("title entry with match=false and translate=false is meaningless");
            }
            tr.is_regex = (jEntry.value("mode", "") == "regex");
            if (tr.is_regex) {
                parse_regex_rules(jEntry, tr.regex_rules);
            } else {
                tr.src = TrimAsciiSpaces(jEntry.value("src", ""));
                CheckString(tr.src, "title.src");
                if (tr.translate) {
                    const std::string titleDst = jEntry.value("dst", "");
                    CheckString(titleDst, "title.dst");
                    tr.dst = utf8_to_wide(titleDst);
                }
            }
            if (tr.translate) wRule.has_title_translation = true;
            wRule.title_rules.push_back(std::move(tr));
        }
    }

    // parent 与 signature 定位（纯程序消费；人读说明写在 __COMMENT__）
    if (jWin.contains("match") && jWin["match"].is_object()) {
        const auto& jMatch = jWin["match"];
        if (jMatch.contains("parent")) {
            const auto& jParent = jMatch["parent"];
            if (jParent.is_string()) {
                std::string pc = normalize_class_name(jParent.get<std::string>());
                if (!pc.empty()) wRule.parent_classes.push_back(pc);
            } else if (jParent.is_array()) {
                CheckArraySize(jParent.size(), "match.parent");
                for (const auto& jEntry : jParent) {
                    if (!jEntry.is_string()) continue;
                    std::string pc = normalize_class_name(jEntry.get<std::string>());
                    if (!pc.empty()) wRule.parent_classes.push_back(pc);
                }
            }
        }
        if (jMatch.contains("signature") && jMatch["signature"].is_array()) {
            const auto& jSig = jMatch["signature"];
            CheckArraySize(jSig.size(), "match.signature");
            for (const auto& jEntry : jSig) {
                SignatureEntry entry;
                entry.class_name = normalize_class_name(jEntry.value("class_name", ""));
                CheckString(entry.class_name, "signature.class_name");
                entry.ctrl_id = jEntry.value("ctrl_id", 0);
                wRule.signature.push_back(entry);
            }
        }
    }

    if (jWin.contains("children") && jWin["children"].is_array()) {
        const auto& winChildren = jWin["children"];
        CheckArraySize(winChildren.size(), "window.children");
        for (const auto& child : winChildren) {
            if (child.is_object()) {
                wRule.children.push_back(parse_control_node(child, 1));
            }
        }
    }
    return wRule;
}

MessageBoxRule I18nManager::parse_message_box_rule(const nlohmann::json& j) const {
    MessageBoxRule rule;

    // title 分组键：exact（src 必填、dst 可选）或 regex（pattern 必填、replace 可选）
    if (j.contains("title") && j["title"].is_object()) {
        const auto& jTitle = j["title"];
        rule.title_is_regex = (jTitle.value("mode", "") == "regex");
        if (rule.title_is_regex) {
            const std::string pat = jTitle.value("pattern", "");
            CheckString(pat, "message_box.title.pattern");
            const std::string titleReplace = jTitle.value("replace", "");
            CheckString(titleReplace, "message_box.title.replace");
            rule.title_src = pat;
            auto compiled = CompileRegexChecked(pat);
            if (!compiled) {
                BKI_LOG_ERROR("message_box title regex rejected: " << pat);
            } else {
                rule.title_regex = std::move(*compiled);
            }
            rule.title_replace = utf8_to_wide(titleReplace);
            rule.translate_title = !titleReplace.empty();
        } else {
            rule.title_src = TrimAsciiSpaces(jTitle.value("src", ""));
            CheckString(rule.title_src, "message_box.title_src");
            const std::string titleDst = jTitle.value("dst", "");
            CheckString(titleDst, "message_box.title_dst");
            rule.title_dst = utf8_to_wide(titleDst);
            rule.translate_title = !titleDst.empty();
        }
    }

    // message 数组：数组顺序即匹配优先级
    if (j.contains("message") && j["message"].is_array()) {
        const auto& jMsgs = j["message"];
        CheckArraySize(jMsgs.size(), "message_box.message");
        for (const auto& jm : jMsgs) {
            if (!jm.is_object()) continue;
            MessageBoxMessageRule mr;
            mr.is_regex = (jm.value("mode", "") == "regex");
            if (mr.is_regex) {
                const std::string pat = jm.value("pattern", "");
                const std::string rep = jm.value("replace", "");
                CheckString(pat, "message_box.regex.pattern");
                CheckString(rep, "message_box.regex.replace");
                if (pat.empty()) continue;
                auto compiled = CompileRegexChecked(pat);
                if (!compiled) {
                    BKI_LOG_WARN("message_box regex rejected: " << pat);
                    continue;
                }
                mr.regex = std::move(*compiled);
                mr.replace = utf8_to_wide(rep);
            } else {
                mr.src = TrimAsciiSpaces(jm.value("src", ""));
                CheckString(mr.src, "message_box.message_src");
                const std::string dst = jm.value("dst", "");
                CheckString(dst, "message_box.message_dst");
                mr.dst = utf8_to_wide(dst);
            }
            rule.messages.push_back(std::move(mr));
        }
    }
    return rule;
}

bool I18nManager::translate_message_box(
    const std::wstring& srcMessage,
    const std::wstring* srcTitle,
    std::optional<std::wstring>& outMessage,
    std::optional<std::wstring>& outTitle) const {

    // caption 为 NULL 时无分组可匹配，直接放行
    if (!srcTitle) return false;
    const std::string titleU8 = wide_to_utf8(*srcTitle);

    // 第一级：按 title 命中分组。精确分组优先于正则分组，同类型按数组顺序首条命中
    const MessageBoxRule* group = nullptr;
    for (const auto& rule : message_box_rules_) {
        if (!rule.title_is_regex && !rule.title_src.empty() &&
            titleU8 == rule.title_src) {
            group = &rule;
            break;
        }
    }
    if (!group) {
        for (const auto& rule : message_box_rules_) {
            if (rule.title_is_regex && rule.title_regex &&
                SafeRegexMatch(*rule.title_regex, *srcTitle)) {
                group = &rule;
                break;
            }
        }
    }
    if (!group) return false;

    // 第二级：message 数组顺序匹配，第一条正文命中即返回
    const std::string msgU8 = wide_to_utf8(srcMessage);
    bool matched = false;
    for (const auto& mr : group->messages) {
        if (mr.is_regex) {
            if (mr.regex && SafeRegexMatch(*mr.regex, srcMessage)) {
                std::wstring replaced =
                    SafeRegexReplace(*mr.regex, srcMessage, mr.replace);
                if (replaced != srcMessage) outMessage = std::move(replaced);
                matched = true;
                break;
            }
        } else if (!mr.src.empty() && msgU8 == mr.src) {
            if (!mr.dst.empty()) outMessage = mr.dst;
            matched = true;
            break;
        }
    }
    // message 未命中时不设置 outMessage（调用方据此保留原文正文），仍继续输出标题译文：
    // 即“只命中 Title 就只翻译 Title”。
    if (!matched) {
        BKI_LOG_INFO("message box title group matched but no message rule, keep original body");
    }

    // 标题输出：exact 输出 title_dst；regex 仅在有 replace 时按正则替换，否则保留原文
    if (group->translate_title) {
        if (group->title_is_regex) {
            if (group->title_regex && !group->title_replace.empty()) {
                std::wstring replaced = SafeRegexReplace(
                    *group->title_regex, *srcTitle, group->title_replace);
                if (replaced != *srcTitle) outTitle = std::move(replaced);
            }
        } else {
            outTitle = group->title_dst;
        }
    }
    return true;
}

ControlRule I18nManager::parse_control_node(const nlohmann::json& j, unsigned depth) const {
    if (depth > limits::kMaxNestingDepth) {
        throw LoadError("control node nesting too deep");
    }

    ControlRule ctrl;
    ctrl.class_name = normalize_class_name(j.value("class_name", ""));
    CheckString(ctrl.class_name, "control.class_name");
    ctrl.ctrl_id = j.value("ctrl_id", 0);
    ctrl.control_subtype = j.value("control_subtype", "");
    ctrl.active_tab_page = j.value("tab_page", "");
    CheckString(ctrl.control_subtype, "control.control_subtype");
    CheckString(ctrl.active_tab_page, "control.active_tab_page");
    ctrl.translate = j.value("translate", false);
    ctrl.is_regex = (j.value("mode", "") == "regex");
    ctrl.as_is = j.value("as_is", false);
    // widen_by：带符号，接受 [-kMax, kMax]，越界直接忽略、保持 0；正值向右加宽、负值向右边界收窄
    const int rawWiden = j.value("widen_by", 0);
    if (rawWiden >= -limits::kMaxGeometryAdjustPixels &&
        rawWiden <= limits::kMaxGeometryAdjustPixels) {
        ctrl.widen_by = rawWiden;
    }
    // move_by：仅接受 [-kMax, kMax]，越界直接忽略、保持 0；正值向右、负值向左
    const int rawMove = j.value("move_by", 0);
    if (rawMove >= -limits::kMaxGeometryAdjustPixels &&
        rawMove <= limits::kMaxGeometryAdjustPixels) {
        ctrl.move_by = rawMove;
    }

    if (ctrl.is_regex) {
        parse_regex_rules(j, ctrl.regex_rules);
    } else if (j.contains("rules") && j["rules"].is_array()) {
        // 支持非正则模式下在 rules 数组中直接配置 {"src": "...", "dst": "..."} 或 {"pattern": "...", "replace": "..."}
        const auto& ruleArray = j["rules"];
        CheckArraySize(ruleArray.size(), "control.rules");
        for (const auto& r : ruleArray) {
            if (!r.is_object()) continue;
            if (!r.value("translate", true)) continue;
            std::string src = TrimAsciiSpaces(r.value("src", r.value("pattern", "")));
            std::string dst = r.value("dst", r.value("replace", ""));
            CheckString(src, "control.rules.src");
            CheckString(dst, "control.rules.dst");
            if (!src.empty() && !dst.empty()) {
                ctrl.texts.push_back(TextPair{src, utf8_to_wide(dst)});
            }
        }
    }

    if (j.contains("image_indices") && j["image_indices"].is_array()) {
        const auto& imgArray = j["image_indices"];
        CheckArraySize(imgArray.size(), "control.image_indices");
        for (const auto& idx : imgArray) {
            if (idx.is_number_integer()) {
                ctrl.image_indices.insert(idx.get<int>());
            }
        }
    }

    // SysTreeView32 根级动态图标节点（与 image_indices 并列）；仅做精确 src -> dst 映射
    if (j.contains("root_nodes") && j["root_nodes"].is_array()) {
        const auto& rootArray = j["root_nodes"];
        CheckArraySize(rootArray.size(), "control.root_nodes");
        for (const auto& rn : rootArray) {
            if (!rn.is_object()) continue;
            if (!rn.value("translate", true)) continue;
            std::string src = TrimAsciiSpaces(rn.value("src", ""));
            std::string dst = rn.value("dst", "");
            CheckString(src, "control.root_nodes.src");
            CheckString(dst, "control.root_nodes.dst");
            if (!src.empty() && !dst.empty()) {
                ctrl.root_nodes.push_back(TextPair{src, utf8_to_wide(dst)});
            }
        }
    }

    // 动态绘制文本正则规则（JSON dynamic_data，与 children 同级）：作用于该窗口 DC 及其
    // 双缓冲内存 DC 上的 DrawTextA 文本；每条独立启用，编译失败的 pattern 跳过并告警。
    if (j.contains("dynamic_data") && j["dynamic_data"].is_array()) {
        const auto& dynArray = j["dynamic_data"];
        CheckArraySize(dynArray.size(), "control.dynamic_data");
        for (const auto& dp : dynArray) {
            if (!dp.is_object()) continue;
            if (!dp.value("translate", true)) continue;
            const std::string pat = dp.value("pattern", "");
            const std::string rep = dp.value("replace", "");
            CheckString(pat, "control.dynamic_data.pattern");
            CheckString(rep, "control.dynamic_data.replace");
            if (pat.empty()) continue;

            auto compiled = CompileRegexChecked(pat);
            if (!compiled) {
                BKI_LOG_WARN("dynamic data pattern rejected: " << pat);
                continue;
            }
            CompiledRegexRule cr;
            cr.pattern = std::move(*compiled);
            cr.replace = utf8_to_wide(rep);
            ctrl.dynamic_data.push_back(std::move(cr));
        }
    }

    // 控件自绘固定文本（JSON draw_texts，与 children 同级）：src/dst 精确匹配，
    // 加载后由 index_control_tree_recursive 汇总进全局表
    if (j.contains("draw_texts") && j["draw_texts"].is_array()) {
        const auto& dtArray = j["draw_texts"];
        CheckArraySize(dtArray.size(), "control.draw_texts");
        for (const auto& dt : dtArray) {
            if (!dt.is_object()) continue;
            if (!dt.value("translate", true)) continue;
            std::string src = TrimAsciiSpaces(dt.value("src", ""));
            std::string dst = dt.value("dst", "");
            CheckString(src, "control.draw_texts.src");
            CheckString(dst, "control.draw_texts.dst");
            if (!src.empty() && !dst.empty()) {
                ctrl.draw_texts.push_back(TextPair{src, utf8_to_wide(dst)});
            }
        }
    }

    // SysListView32 单元格内容翻译（JSON column_data，与 children 同级）：以英文列名锚定，
    // 每列严格二选一——缺省精确模式用 items(src/dst)，mode:"regex" 用 rules(pattern/replace)。
    if (j.contains("column_data") && j["column_data"].is_array()) {
        const auto& cdArray = j["column_data"];
        CheckArraySize(cdArray.size(), "control.column_data");
        for (const auto& cd : cdArray) {
            if (!cd.is_object()) continue;
            ColumnDataRule cdr;
            cdr.column_name = cd.value("column_name", "");
            cdr.translate = cd.value("translate", true);
            CheckString(cdr.column_name, "control.column_data.column_name");
            if (cdr.column_name.empty()) continue;

            cdr.is_regex = (cd.value("mode", "") == "regex");
            if (cdr.is_regex) {
                if (cd.contains("rules") && cd["rules"].is_array()) {
                    const auto& rArr = cd["rules"];
                    CheckArraySize(rArr.size(), "control.column_data.rules");
                    for (const auto& rn : rArr) {
                        if (!rn.is_object()) continue;
                        const std::string pat = rn.value("pattern", "");
                        const std::string rep = rn.value("replace", "");
                        CheckString(pat, "control.column_data.rules.pattern");
                        CheckString(rep, "control.column_data.rules.replace");
                        if (pat.empty()) continue;
                        auto compiled = CompileRegexChecked(pat);
                        if (!compiled) {
                            BKI_LOG_WARN("column_data regex rejected: " << pat);
                            continue;
                        }
                        CompiledRegexRule cr;
                        cr.pattern = std::move(*compiled);
                        cr.replace = utf8_to_wide(rep);
                        cdr.rules.push_back(std::move(cr));
                    }
                }
            } else if (cd.contains("items") && cd["items"].is_array()) {
                const auto& iArr = cd["items"];
                CheckArraySize(iArr.size(), "control.column_data.items");
                for (const auto& it : iArr) {
                    if (!it.is_object()) continue;
                    if (!it.value("translate", true)) continue;
                    std::string src = TrimAsciiSpaces(it.value("src", ""));
                    std::string dst = it.value("dst", "");
                    CheckString(src, "control.column_data.items.src");
                    CheckString(dst, "control.column_data.items.dst");
                    if (!src.empty() && !dst.empty()) {
                        cdr.items.push_back(TextPair{src, utf8_to_wide(dst)});
                    }
                }
            }
            ctrl.column_data.push_back(std::move(cdr));
        }
    }

    // 单文本与多文本 (texts / nodes)：对话框控件经实测不设 access key，dst 原样使用，
    // 避免字面 '&' 与尾部 '...' 被误剥离（access key 模板仅保留给菜单与工具栏按钮）
    if (j.contains("src") && j["src"].is_string() && j.contains("dst") && j["dst"].is_string()) {
        std::string src = TrimAsciiSpaces(j["src"].get<std::string>());
        std::string dst = j["dst"].get<std::string>();
        CheckString(src, "control.src");
        CheckString(dst, "control.dst");
        if (!src.empty() && !dst.empty()) {
            ctrl.texts.push_back(TextPair{src, utf8_to_wide(dst)});
        }
    }
    for (const char* arrKey : {"texts", "nodes"}) {
        if (j.contains(arrKey) && j[arrKey].is_array()) {
            const auto& textArray = j[arrKey];
            CheckArraySize(textArray.size(), "control.texts");
            for (const auto& t : textArray) {
                if (!t.is_object()) continue;
                if (!t.value("translate", true)) continue;
                std::string src = TrimAsciiSpaces(t.value("src", ""));
                std::string dst = t.value("dst", "");
                CheckString(src, "control.texts.src");
                CheckString(dst, "control.texts.dst");
                if (!src.empty() && !dst.empty()) {
                    ctrl.texts.push_back(TextPair{src, utf8_to_wide(dst)});
                }
            }
        }
    }

    // SysHeader32 表头列
    if (j.contains("columns") && j["columns"].is_array()) {
        const auto& colArray = j["columns"];
        CheckArraySize(colArray.size(), "control.columns");
        for (const auto& col : colArray) {
            if (!col.is_object()) continue;
            if (!col.value("translate", false)) continue;
            std::string src = TrimAsciiSpaces(col.value("src", ""));
            std::string dst = col.value("dst", "");
            CheckString(src, "control.columns.src");
            CheckString(dst, "control.columns.dst");
            if (!src.empty() && !dst.empty()) {
                ctrl.header_columns[src] = utf8_to_wide(dst);
            }
        }
    }

    // SysTabControl32 页签：新写法（index + rules 多文本变体）与旧写法（src/dst 单对）
    if (j.contains("tabs") && j["tabs"].is_array()) {
        const auto& tabArray = j["tabs"];
        CheckArraySize(tabArray.size(), "control.tabs");
        for (const auto& tab : tabArray) {
            if (!tab.is_object() || !tab.value("translate", false)) continue;
            const int tabIndex = tab.value("index", -1);

            if (tab.contains("rules") && tab["rules"].is_array()) {
                const auto& ruleArray = tab["rules"];
                CheckArraySize(ruleArray.size(), "control.tabs.rules");
                TabItemRule tabRule;
                tabRule.index = tabIndex;
                tabRule.translate = true;
                for (const auto& r : ruleArray) {
                    if (!r.is_object()) continue;
                    std::string s = TrimAsciiSpaces(r.value("src", ""));
                    std::string d = r.value("dst", "");
                    CheckString(s, "control.tabs.rules.src");
                    CheckString(d, "control.tabs.rules.dst");
                    if (!s.empty() && !d.empty()) {
                        tabRule.variants.push_back(TextPair{s, utf8_to_wide(d)});
                    }
                }
                if (tabIndex >= 0 && !tabRule.variants.empty()) {
                    ctrl.tab_index_names[tabIndex] = tabRule.variants.front().src;
                    ctrl.tab_rules.push_back(std::move(tabRule));
                }
            } else {
                std::string src = TrimAsciiSpaces(tab.value("src", ""));
                std::string dst = tab.value("dst", "");
                CheckString(src, "control.tabs.src");
                CheckString(dst, "control.tabs.dst");
                if (!src.empty() && !dst.empty()) {
                    ctrl.tab_items[src] = utf8_to_wide(dst);
                    if (tabIndex >= 0) ctrl.tab_index_names[tabIndex] = src;
                }
            }
        }
    }

    // ToolbarWindow32 工具栏按钮：忽略 translate: false 对 tooltip_src/tooltip_dst 的限制
    if (j.contains("buttons") && j["buttons"].is_array()) {
        const auto& btnArray = j["buttons"];
        CheckArraySize(btnArray.size(), "control.buttons");
        bool anySurfaceTextTranslate = false;
        for (const auto& btn : btnArray) {
            if (!btn.is_object()) continue;
            ToolbarButtonRule bRule;
            bRule.cmd_id = btn.value("cmd_id", 0);
            bRule.translate = btn.value("translate", false);
            bRule.src = TrimAsciiSpaces(btn.value("src", ""));
            CheckString(bRule.src, "control.buttons.src");
            std::string rawBtnDst = btn.value("dst", "");
            CheckString(rawBtnDst, "control.buttons.dst");
            if (!rawBtnDst.empty()) {
                bRule.dst = apply_access_key_format(utf8_to_wide(bRule.src), utf8_to_wide(rawBtnDst));
            }
            if (btn.value("tooltip_translate", true)) {
                bRule.tooltip_src = btn.value("tooltip_src", "");
                std::string tipDst = btn.value("tooltip_dst", "");
                CheckString(bRule.tooltip_src, "control.buttons.tooltip_src");
                CheckString(tipDst, "control.buttons.tooltip_dst");
                bRule.tooltip_dst = utf8_to_wide(tipDst);
            }

            if (bRule.translate && !bRule.dst.empty()) {
                anySurfaceTextTranslate = true;
            }
            if ((bRule.translate && !bRule.dst.empty()) || !bRule.tooltip_dst.empty()) {
                ctrl.toolbar_buttons.push_back(std::move(bRule));
            }
        }
        if (anySurfaceTextTranslate) {
            ctrl.translate = true;
        }
    }

    // ComboBox / SysTreeView32 列表项 (items)
    if (j.contains("items") && j["items"].is_array()) {
        const auto& itemArray = j["items"];
        CheckArraySize(itemArray.size(), "control.items");
        for (const auto& item : itemArray) {
            if (!item.is_object()) continue;
            if (!item.value("translate", true)) continue;
            std::string src = TrimAsciiSpaces(item.value("src", ""));
            std::string dst = item.value("dst", "");
            CheckString(src, "control.items.src");
            CheckString(dst, "control.items.dst");
            if (!src.empty() && !dst.empty()) {
                ComboItemRule cRule;
                cRule.index = item.value("index", -1);
                cRule.src = src;
                cRule.dst = utf8_to_wide(dst);
                ctrl.combo_items.push_back(std::move(cRule));
                if (ctrl.class_name == "SysTreeView32") {
                    ctrl.texts.push_back(TextPair{src, utf8_to_wide(dst)});
                }
            }
        }
    }

    // msctls_statusbar32 状态栏分格
    if (j.contains("panes") && j["panes"].is_array()) {
        const auto& paneArray = j["panes"];
        CheckArraySize(paneArray.size(), "control.panes");
        for (const auto& pane : paneArray) {
            if (!pane.is_object()) continue;
            StatusPaneRule pRule;
            pRule.index = pane.value("index", -1);
            pRule.translate = pane.value("translate", false);
            pRule.is_regex = (pane.value("mode", "") == "regex");
            if (pRule.index < 0 || !pRule.translate) continue;

            if (pRule.is_regex) {
                parse_regex_rules(pane, pRule.regex_rules);
            } else {
                pRule.src = TrimAsciiSpaces(pane.value("src", ""));
                std::string paneDst = pane.value("dst", "");
                CheckString(pRule.src, "control.panes.src");
                CheckString(paneDst, "control.panes.dst");
                pRule.dst = utf8_to_wide(paneDst);
            }
            if (pane.contains("texts") && pane["texts"].is_array()) {
                const auto& paneTexts = pane["texts"];
                CheckArraySize(paneTexts.size(), "control.panes.texts");
                for (const auto& t : paneTexts) {
                    if (!t.is_object() || !t.value("translate", true)) continue;
                    std::string s = TrimAsciiSpaces(t.value("src", ""));
                    std::string d = t.value("dst", "");
                    CheckString(s, "control.panes.texts.src");
                    CheckString(d, "control.panes.texts.dst");
                    if (!s.empty() && !d.empty()) {
                        pRule.texts.push_back(TextPair{s, utf8_to_wide(d)});
                    }
                }
            }
            ctrl.status_panes[pRule.index] = std::move(pRule);
        }
    }

    // 递归解析子控件树
    if (j.contains("children") && j["children"].is_array()) {
        const auto& childArray = j["children"];
        CheckArraySize(childArray.size(), "control.children");
        for (const auto& child : childArray) {
            if (child.is_object()) {
                ctrl.children.push_back(parse_control_node(child, depth + 1));
            }
        }
    }

    return ctrl;
}

void I18nManager::index_menu_tree_recursive(const std::vector<MenuNodeRule>& nodes) {
    for (const auto& node : nodes) {
        // 无论 node.translate 是否为 true，只要存在 hint_src / hint_dst 均建立索引
        if (!node.hint_src.empty() && !node.hint_dst_utf16.empty()) {
            menu_hint_map_[node.hint_src] = node.hint_dst_utf16;
            std::string trimmed = trim_right_copy(node.hint_src);
            if (!trimmed.empty() && trimmed != node.hint_src) {
                menu_hint_map_[trimmed] = node.hint_dst_utf16;
            }
        }

        // 动态区间 rules 内各子项独立的 hint：同样登记进统一 hint 索引，供状态栏第 0 格查询
        for (const auto& hp : node.rule_hints) {
            menu_hint_map_[hp.src] = hp.dst;
            std::string trimmed = trim_right_copy(hp.src);
            if (!trimmed.empty() && trimmed != hp.src) {
                menu_hint_map_[trimmed] = hp.dst;
            }
        }

        // 无论 node.translate 是否为 true，只要存在 tooltip_src / tooltip_dst 均建立索引
        if (!node.tooltip_src.empty() && !node.tooltip_dst_utf16.empty()) {
            tooltip_by_src_[node.tooltip_src] = node.tooltip_dst_utf16;
            tooltip_by_dst_u8_[wide_to_utf8(node.tooltip_dst_utf16)] = node.tooltip_dst_utf16;
            if (node.cmd_id != 0) {
                tooltip_by_cmd_id_[node.cmd_id].push_back(TextPair{node.tooltip_src, node.tooltip_dst_utf16});
            }
        }

        if (node.is_popup) {
            all_popup_nodes_.push_back(&node);
        } else {
            // 区间归属只看 ID 范围，与绘制方式解耦：任何动态区间节点（含 ownerdraw 的 1..100）
            // 都登记进范围表，translate_menu_command 才能按 cmd_id 回退到该区间内的标准文本项
            // （如 statusbar Q 菜单里 cmd_id=42 的 Clear All，MFT_STRING 而非自绘）。
            if (node.is_dynamic_range()) {
                if (node.translate) {
                    dynamic_cmd_ranges_.push_back(&node);
                }
            }
            // ownerdraw 仅决定自绘项的文本获取：区间内自绘项的 rules 额外登记进自绘规则表，
            // 供 GDI 拦截（ExtTextOutW）翻译；标准文本项不依赖此路径，二者可同时存在。
            if (node.is_ownerdraw) {
                if (node.translate && !node.dynamic_texts.empty()) {
                    for (const auto& pair : node.dynamic_texts) {
                        ownerdraw_menu_rules_.push_back(pair);
                    }
                }
            }
            // 固定命令（非区间、非 popup）：按 cmd_id 精确索引
            if (!node.is_dynamic_range() && node.translate && node.cmd_id != 0) {
                const bool hasVariants = !node.dynamic_texts.empty();
                const bool hasRegexReplace = node.is_regex && !node.replace_utf16.empty();
                if (hasVariants || hasRegexReplace ||
                    (!node.is_regex && !node.raw_dst_utf16.empty())) {
                    MenuCommandRule cmdRule;
                    cmdRule.cmd_id = node.cmd_id;
                    cmdRule.is_regex = node.is_regex;
                    cmdRule.as_is = node.as_is;
                    cmdRule.raw_dst_utf16 = node.raw_dst_utf16;
                    cmdRule.replace_utf16 = node.replace_utf16;
                    cmdRule.regex_pattern = node.regex_pattern;
                    if (hasVariants) {
                        // 多规则固定命令：按去 & 实时文本在 variants 中选 dst
                        cmdRule.variants = node.dynamic_texts;
                    }
                    menu_cmd_map_[node.cmd_id].push_back(std::move(cmdRule));
                }
            }

            // rev18：固定 cmd_id 自绘命令的 hint 译文（translate=true 且 hint 成对），按 cmd_id 索引供 DrawTextA 取用
            if (!node.is_dynamic_range() && node.translate && node.cmd_id != 0 &&
                !node.hint_dst_utf16.empty()) {
                fixed_cmd_hint_by_cmd_id_[node.cmd_id] = node.hint_dst_utf16;
            }
        }
        if (!node.children.empty()) {
            index_menu_tree_recursive(node.children);
        }
    }
}

void I18nManager::index_control_tree_recursive(const std::vector<ControlRule>& controls) {
    for (const auto& ctrl : controls) {
        if (ctrl.class_name == "ToolbarWindow32") {
            for (const auto& btn : ctrl.toolbar_buttons) {
                // 忽略 btn.translate == false 对 tooltip_dst 的限制
                if (btn.tooltip_dst.empty()) continue;
                if (!btn.tooltip_src.empty()) {
                    tooltip_by_src_[btn.tooltip_src] = btn.tooltip_dst;
                    std::string trimmed = trim_right_copy(btn.tooltip_src);
                    if (!trimmed.empty() && trimmed != btn.tooltip_src) {
                        tooltip_by_src_[trimmed] = btn.tooltip_dst;
                    }
                }
                tooltip_by_dst_u8_[wide_to_utf8(btn.tooltip_dst)] = btn.tooltip_dst;
                if (btn.cmd_id != 0) {
                    tooltip_by_cmd_id_[static_cast<UINT>(btn.cmd_id)].push_back(
                        TextPair{btn.tooltip_src, btn.tooltip_dst}
                    );
                }
            }
        } else if (ctrl.class_name == "AfxWnd" && ctrl.ctrl_id == 12562 && ctrl.translate) {
            for (const auto& pair : ctrl.texts) {
                mail_tab_rules_.push_back(pair);
            }
        }
        // 自绘固定文本：汇总到全局 src->dst 表，供 DrawTextA/W 拦截按文本精确查表
        for (const auto& dt : ctrl.draw_texts) {
            if (!dt.src.empty() && !dt.dst.empty()) {
                draw_text_by_src_[dt.src] = dt.dst;
            }
        }
        if (!ctrl.children.empty()) {
            index_control_tree_recursive(ctrl.children);
        }
    }
}

I18nManager::LocaleLoadStatus I18nManager::load_locale_json(const std::filesystem::path& jsonPath) {
    std::error_code ec;
    if (!std::filesystem::exists(jsonPath, ec)) {
        return LocaleLoadStatus::Unavailable;
    }
    // 前置文件大小检查：超限直接拒绝，不打开不解析
    if (const auto fileSize = std::filesystem::file_size(jsonPath, ec);
        !ec && fileSize > limits::kMaxJsonFileBytes) {
        BKI_LOG_WARN("reject locale file, size exceeds limit: " << jsonPath.filename().string());
        return LocaleLoadStatus::DataError;
    }

    nlohmann::json root;
    try {
        std::ifstream ifs(jsonPath, std::ios::binary);
        if (!ifs) return LocaleLoadStatus::Unavailable;

        // 解析深度限制：超过 kMaxNestingDepth 时抛异常中止解析。
        // 注意：parse_event_t 必须通过 basic_json 的嵌套类型 json::parse_event_t 访问——
        // 3.12 起 nlohmann 顶层不再导出该名，而嵌套类型自 1.0 起稳定，3.11/3.12 通用。
        // 深度回调里 return false 只能丢弃元素、无法使 parse 失败，故超限必须 throw。
        auto depthCallback = [](int depth,
                                nlohmann::json::parse_event_t event,
                                nlohmann::json& /*parsed*/) -> bool {
            if ((event == nlohmann::json::parse_event_t::object_start ||
                 event == nlohmann::json::parse_event_t::array_start) &&
                static_cast<unsigned>(depth) > limits::kMaxNestingDepth) {
                throw std::runtime_error("JSON nesting depth exceeds limit");
            }
            return true;
        };

        root = nlohmann::json::parse(ifs, depthCallback, false);
        if (root.is_discarded() || !root.is_object()) {
            BKI_LOG_ERROR("failed to parse locale JSON, invalid syntax or root not an object: "
                          << jsonPath.filename().string());
            return LocaleLoadStatus::DataError;
        }
    } catch (const std::exception& e) {
        BKI_LOG_ERROR("exception while parsing locale JSON: " << e.what());
        return LocaleLoadStatus::DataError;
    } catch (...) {
        BKI_LOG_ERROR("unknown exception while parsing locale JSON: "
                      << jsonPath.filename().string());
        return LocaleLoadStatus::DataError;
    }

    // 规则构建期任何限额触发（LoadError）或异常都在此收口，拒绝整个语言包
    try {

    windows_.clear();
    dialogs_.clear();
    frame_by_class_.clear();
    message_box_rules_.clear();
    window_popup_trees_.clear();
    menu_command_nodes_.clear();
    menu_cmd_map_.clear();
    all_popup_nodes_.clear();
    dynamic_cmd_ranges_.clear();
    ownerdraw_menu_rules_.clear();
    mail_tab_rules_.clear();
    menu_hint_map_.clear();
    tooltip_by_cmd_id_.clear();
    tooltip_by_src_.clear();
    tooltip_by_dst_u8_.clear();
    {
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        top_window_cache_.clear();
        control_rule_cache_.clear();
        tree_item_orig_text_.clear();
    }

    access_key_pattern_ = L"as_is";
    access_key_as_is_ = true;

    // 读取 meta：填充当前语言包元信息（用于 About），并读取 access_key 配置
    if (root.contains("meta") && root["meta"].is_object()) {
        const auto& jm = root["meta"];

        // 当前语言包元信息，缺省回退到 locale id 与占位值
        active_meta_.id = startup_locale_;
        active_meta_.display_name = utf8_to_wide(startup_locale_);
        active_meta_.version = L"1.0.0";
        active_meta_.author = L"Unknown";
        if (jm.contains("name") && jm["name"].is_string()) {
            const std::string nm = jm["name"].get<std::string>();
            if (!nm.empty()) active_meta_.display_name = utf8_to_wide(nm);
        }
        if (jm.contains("version") && jm["version"].is_string()) {
            active_meta_.version = utf8_to_wide(jm["version"].get<std::string>());
        }
        if (jm.contains("author") && jm["author"].is_string()) {
            active_meta_.author = utf8_to_wide(jm["author"].get<std::string>());
        }

        std::string ak = jm.value("access_key", "");
        CheckString(ak, "meta.access_key");
        if (!ak.empty()) {
            access_key_pattern_ = utf8_to_wide(ak);
            access_key_as_is_ = IsAccessKeyFormatAsIs(access_key_pattern_);
        }
    }

    if (!root.contains("windows") || !root["windows"].is_object()) {
        BKI_LOG_ERROR("locale JSON missing windows object: " << jsonPath.filename().string());
        return LocaleLoadStatus::DataError;
    }
    CheckArraySize(root["windows"].size(), "windows");
    CheckArraySize(root["meta"].is_object() ? root["meta"].size() : 0, "meta");

    // windows 节点：Frame 窗口（语义键，定位靠 class_name）
    for (auto it = root["windows"].begin(); it != root["windows"].end(); ++it) {
        const std::string winKey = it.key();
        if (!it.value().is_object()) continue;
        CheckString(winKey, "window.key");
        windows_[winKey] = parse_window_rule(it.value(), winKey, WindowKind::Frame);
    }

    // dialogs 节点：对话框（缺失或为空则无对话框规则；定位靠 match.title）
    if (root.contains("dialogs") && root["dialogs"].is_object()) {
        CheckArraySize(root["dialogs"].size(), "dialogs");
        for (auto it = root["dialogs"].begin(); it != root["dialogs"].end(); ++it) {
            const std::string dlgKey = it.key();
            if (!it.value().is_object()) continue;
            CheckString(dlgKey, "dialog.key");
            dialogs_[dlgKey] = parse_window_rule(it.value(), dlgKey, WindowKind::Dialog);
        }
    }

    // 注意：无锚点规则（如 About 故意 match=false 走专用通道）不在此删除，数据完整保留，
    // 供 find_dialog_by_key 等专用通道直接取用；其在普通自动绑定通道的忽略见 match_dialog。

    // message_boxes 节点：title 分组数组（先按 title 命中分组，再按 message 数组顺序匹配）
    if (root.contains("message_boxes") && root["message_boxes"].is_array()) {
        const auto& jMB = root["message_boxes"];
        CheckArraySize(jMB.size(), "message_boxes");
        for (const auto& item : jMB) {
            if (item.is_object()) {
                message_box_rules_.push_back(parse_message_box_rule(item));
            }
        }
    }

    // ---- 顶层 menus（rev12 已从窗口上移）：popups 三窗口骨架 + commands 全局池 ----
    if (!root.contains("menus") || !root["menus"].is_object()) {
        BKI_LOG_ERROR("locale JSON missing menus object: " << jsonPath.filename().string());
        return LocaleLoadStatus::DataError;
    }
    const auto& jMenus = root["menus"];
    CheckArraySize(jMenus.size(), "menus");

    // 1) popups 三桶：每桶 parse 成该窗口的 popup 骨架，存入稳定存储后再索引
    if (jMenus.contains("popups") && jMenus["popups"].is_object()) {
        const auto& jPopups = jMenus["popups"];
        for (auto pIt = jPopups.begin(); pIt != jPopups.end(); ++pIt) {
            if (!pIt.value().is_array()) continue;
            const std::string bucket = pIt.key();
            CheckString(bucket, "menus.popups.bucket");
            CheckArraySize(pIt.value().size(), "menus.popups.tree");
            std::vector<MenuNodeRule> tree;
            for (const auto& item : pIt.value()) {
                if (item.is_object()) {
                    tree.push_back(parse_menu_node(item, 1, true));
                }
            }
            // 先移入稳定存储（节点地址固定），再建立索引，避免指针悬垂
            auto& stored = window_popup_trees_[bucket];
            stored = std::move(tree);
            index_menu_tree_recursive(stored);
        }
    }

    // 2) commands 全局池：parse 进稳定存储后统一索引（固定/区间/自绘/hint/tooltip）
    if (jMenus.contains("commands") && jMenus["commands"].is_array()) {
        const auto& jCommands = jMenus["commands"];
        CheckArraySize(jCommands.size(), "menus.commands");
        for (const auto& item : jCommands) {
            if (item.is_object()) {
                menu_command_nodes_.push_back(parse_menu_node(item, 1, false));
            }
        }
        index_menu_tree_recursive(menu_command_nodes_);
    }

    // 3) 各 Frame/Dialog 控件树索引
    for (const auto& [key, wRule] : windows_) {
        index_control_tree_recursive(wRule.children);
    }
    for (const auto& [key, wRule] : dialogs_) {
        index_control_tree_recursive(wRule.children);
    }

    // 4) 向各控件树传播 owner_tab_page（页面名由页面节点向子孙递归），供翻译分支按活动页收窄
    for (auto& [key, wRule] : windows_) {
        propagate_owner_tab_page(wRule.children, "");
    }
    for (auto& [key, wRule] : dialogs_) {
        propagate_owner_tab_page(wRule.children, "");
    }

    // 5) 建立 Frame 的 class_name -> 规则索引（节点此时已稳定，运行期只读）
    for (const auto& [key, wRule] : windows_) {
        if (!wRule.class_name.empty()) {
            frame_by_class_[wRule.class_name] = &wRule;
        }
    }

    if (windows_.empty() && dialogs_.empty()) {
        BKI_LOG_ERROR("locale JSON contains no usable windows or dialogs: " << jsonPath.filename().string());
        return LocaleLoadStatus::DataError;
    }
    return LocaleLoadStatus::Success;
    } catch (const LoadError& e) {
        BKI_LOG_ERROR("locale load rejected by limit: " << e.what());
        return LocaleLoadStatus::DataError;
    } catch (const std::exception& e) {
        BKI_LOG_ERROR("locale load rejected: " << e.what());
        return LocaleLoadStatus::DataError;
    } catch (...) {
        BKI_LOG_ERROR("locale load rejected: unknown error");
        return LocaleLoadStatus::DataError;
    }
}

const std::vector<MenuNodeRule>* I18nManager::find_window_popup_tree(HWND hOwner) const {
    if (!hOwner || !::IsWindow(hOwner)) return nullptr;

    // 菜单所属窗口可能是子窗口，统一取顶级窗口类名做桶映射
    HWND hTop = ::GetAncestor(hOwner, GA_ROOT);
    if (!hTop) hTop = hOwner;

    wchar_t wClass[64]{};
    if (::GetClassNameW(hTop, wClass, static_cast<int>(std::size(wClass))) == 0) {
        return nullptr;
    }
    const std::string normClass = normalize_class_name(wide_to_utf8(wClass));

    std::string bucket;
    if (normClass == "Becky2MainFrame") {
        bucket = "main_frame";
    } else if (normClass == "Becky2ComposeFrame") {
        bucket = "compose";
    } else if (normClass == "Becky2AddressFrame") {
        bucket = "address";
    } else {
        return nullptr;
    }

    auto it = window_popup_trees_.find(bucket);
    if (it == window_popup_trees_.end()) return nullptr;
    return &it->second;
}

const WindowRule* I18nManager::find_dialog_by_key(std::string_view key) const {
    const auto found = dialogs_.find(std::string(key));
    if (found == dialogs_.end()) return nullptr;
    return &found->second;
}

// rev18：按固定 cmd_id 取自绘命令 hint 译文；未收录（translate=false 或无 hint）返回 nullopt，由调用方原样放行
std::optional<std::wstring> I18nManager::translate_fixed_cmd_hint(UINT cmdId) const {
    if (!active_ || cmdId == 0) return std::nullopt;
    auto it = fixed_cmd_hint_by_cmd_id_.find(cmdId);
    if (it == fixed_cmd_hint_by_cmd_id_.end()) return std::nullopt;
    return it->second;
}

std::optional<std::wstring> I18nManager::translate_menu_command(UINT cmdId, std::string_view rawText, bool isUtf8) const {
    if (!active_ || cmdId == 0) return std::nullopt;

    std::string u8Full = isUtf8 ? std::string(rawText) : ansi_to_utf8(rawText);
    std::string baseText = u8Full;
    std::wstring accelSuffix;

    size_t tabPos = u8Full.find('\t');
    if (tabPos != std::string::npos) {
        baseText = u8Full.substr(0, tabPos);
        accelSuffix = utf8_to_wide(u8Full.substr(tabPos));
    }

    // 实时文本（菜单带 &/尾部串）：保留原始宽串用于提取 key 字母，同时得到规范化串，
    // 使 regex 与控件同口径、只作用于规范化串
    const std::wstring wBaseText = utf8_to_wide(baseText);
    const std::wstring wNorm = NormalizeCaptionW(wBaseText);
    const std::string baseNoAmp = wide_to_utf8(wNorm);

    // 1) 精确 cmd_id 索引：固定命令（普通单 dst / 多规则 variants / 正则）
    auto it = menu_cmd_map_.find(cmdId);
    if (it != menu_cmd_map_.end() && !it->second.empty()) {
        for (const auto& rule : it->second) {
            if (rule.is_regex && rule.regex_pattern.has_value()) {
                // regex 作用于规范化串（与控件统一），替换模板取 replace 字段
                if (SafeRegexMatch(*rule.regex_pattern, wNorm)) {
                    std::wstring replaced =
                        SafeRegexReplace(*rule.regex_pattern, wNorm, rule.replace_utf16);
                    if (replaced == wNorm) continue;
                    // as_is：跳过 access key 加工，作者显式写就的 & 原样保留；
                    // 否则从原始实时文本（带 &）提取 key
                    if (rule.as_is) return replaced + accelSuffix;
                    return apply_access_key_format(wBaseText, replaced) + accelSuffix;
                }
            } else if (!rule.variants.empty()) {
                // 多规则固定命令（如 57604/57636）：先按规范化实时文本选 dst，再套 access key
                for (const auto& v : rule.variants) {
                    if (v.src == baseNoAmp) {
                        if (rule.as_is) return v.dst + accelSuffix;
                        return apply_access_key_format(wBaseText, v.dst) + accelSuffix;
                    }
                }
            } else if (!rule.raw_dst_utf16.empty()) {
                // 普通固定命令：as_is 原样输出，否则按原规范应用 access key
                if (rule.as_is) return rule.raw_dst_utf16 + accelSuffix;
                return apply_access_key_format(wBaseText, rule.raw_dst_utf16) + accelSuffix;
            }
        }
    }

    // 2) 动态 ID 区间回退：cmdId 落入某区间，按规范化文本在 dynamic_texts 匹配后套 access key。
    //    各区间在设计上互斥，命中某区间即不再考察其他区间。
    for (const auto* rangeNode : dynamic_cmd_ranges_) {
        if (!rangeNode || cmdId < rangeNode->cmd_id || cmdId > rangeNode->cmd_id_end) continue;

        for (const auto& pair : rangeNode->dynamic_texts) {
            if (pair.src == baseNoAmp) {
                if (rangeNode->as_is) return pair.dst + accelSuffix;
                return apply_access_key_format(wBaseText, pair.dst) + accelSuffix;
            }
        }
        return std::nullopt;
    }

    return std::nullopt;
}

// 自绘命令（ownerdraw，cmd 1–100 邮件头标签）专用匹配：直接对原始串做整词/行首前缀比较，
// 不经过 NormalizeCaptionW、也不做尾部恢复，故 src/dst 里的冒号必须显式写出（如 "From:"→"发件:"）。
std::optional<std::wstring> I18nManager::translate_ownerdraw_menu_text(std::string_view utf8Text) const {
    if (!active_ || utf8Text.empty() || ownerdraw_menu_rules_.empty()) {
        return std::nullopt;
    }

    for (const auto& pair : ownerdraw_menu_rules_) {
        // 1. 整词精确匹配（用于 From / Subject / Date 下拉菜单的独立左栏标签）
        if (utf8Text == pair.src) {
            return pair.dst;
        }
        // 2. 行首前缀 + 空格匹配（用于 To 下拉菜单中 "To: xxx" / "Cc: xxx" / "Bcc: xxx"
        //    的单行拼接文本，前缀译文后原样保留右栏值）
        if (utf8Text.size() > pair.src.size() &&
            utf8Text.starts_with(pair.src) &&
            utf8Text[pair.src.size()] == ' ') {
            return pair.dst + utf8_to_wide(utf8Text.substr(pair.src.size()));
        }
    }

    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_mail_tab_text(std::string_view rawAnsiText) const {
    if (!active_ || rawAnsiText.empty() || mail_tab_rules_.empty()) {
        return std::nullopt;
    }

    std::string u8Text = ansi_to_utf8(rawAnsiText);
    if (u8Text.empty()) return std::nullopt;

    std::string_view sv = u8Text;

    // 保留首尾空白（如 " Memo " 左右两侧的内边距空格）
    size_t leadLen = 0;
    while (leadLen < sv.size() && (sv[leadLen] == ' ' || sv[leadLen] == '\t')) {
        ++leadLen;
    }
    size_t trailLen = 0;
    while (trailLen < (sv.size() - leadLen) &&
           (sv[sv.size() - 1 - trailLen] == ' ' || sv[sv.size() - 1 - trailLen] == '\t')) {
        ++trailLen;
    }

    std::string_view trimmed = sv.substr(leadLen, sv.size() - leadLen - trailLen);
    if (trimmed.empty()) return std::nullopt;

    std::string_view prefixPart;
    std::string_view corePart = trimmed;

    // 1. 含 '/' 的 MIME 缩写页签（如 "2: >t/plain"、"5: >m/delivery-status"）
    size_t slashPos = trimmed.rfind('/');
    if (slashPos != std::string_view::npos && slashPos + 1 < trimmed.size()) {
        prefixPart = trimmed.substr(0, slashPos + 1);
        corePart   = trimmed.substr(slashPos + 1);
    } else {
        // 2. 含 ':' 的带序号页签（如 "1: Body"、"0: Headers"）
        size_t colonPos = trimmed.find(':');
        if (colonPos != std::string_view::npos && colonPos + 1 < trimmed.size()) {
            size_t afterColon = colonPos + 1;
            while (afterColon < trimmed.size() && trimmed[afterColon] == ' ') {
                ++afterColon;
            }
            prefixPart = trimmed.substr(0, afterColon);
            corePart   = trimmed.substr(afterColon);
        }
    }

    if (corePart.empty()) return std::nullopt;

    for (const auto& pair : mail_tab_rules_) {
        if (corePart == pair.src) {
            std::wstring out;
            if (leadLen > 0) {
                out.append(utf8_to_wide(sv.substr(0, leadLen)));
            }
            if (!prefixPart.empty()) {
                out.append(utf8_to_wide(prefixPart));
            }
            out.append(pair.dst);
            if (trailLen > 0) {
                out.append(utf8_to_wide(sv.substr(sv.size() - trailLen)));
            }
            return out;
        }
    }

    return std::nullopt;
}

// 动态绘制文本（dynamic_data）：直接对原始宽串顺序做正则子串替换，不经过 NormalizeCaptionW
// （行首锚点与用户注释正文必须保留），故 pattern/replace 里的冒号必须显式写出（如 "^Task:"→"任务:"）。
std::optional<std::wstring> I18nManager::translate_dynamic_data_text(
    const std::vector<const ControlRule*>& rules,
    std::string_view rawAnsiText) const {
    if (!active_ || rawAnsiText.empty()) return std::nullopt;

    // DrawTextA 入参为系统 ANSI 代码页（任务 pane 的中文日期/注释为 GBK 字节）；统一转宽字符后
    // 在宽串上做 regex 子串替换，调用方改走 DrawTextW 输出，避免破坏多字节日期与用户注释正文。
    std::wstring wCur = ansi_to_wide(rawAnsiText);
    if (wCur.empty()) return std::nullopt;

    bool changed = false;
    for (const auto* rule : rules) {
        if (!rule || rule->dynamic_data.empty()) continue;
        for (const auto& rx : rule->dynamic_data) {
            std::wstring replaced = SafeRegexReplace(rx.pattern, wCur, rx.replace);
            if (replaced != wCur) {
                wCur = std::move(replaced);
                changed = true;
            }
        }
    }

    if (!changed) return std::nullopt;
    return wCur;
}

std::optional<std::wstring> I18nManager::translate_column_data_drawtext(
    const std::vector<const ControlRule*>& rules,
    std::string_view rawAnsiText) const {
    if (!active_ || rawAnsiText.empty()) return std::nullopt;

    const std::wstring wOriginal = ansi_to_wide(rawAnsiText);
    if (wOriginal.empty()) return std::nullopt;

    std::wstring wCur = wOriginal;
    bool changed = false;
    for (const auto* rule : rules) {
        if (!rule || rule->column_data.empty()) continue;
        for (const auto& col : rule->column_data) {
            if (!col.translate) continue;

            if (col.is_regex) {
                // 正则：部分替换，可跨列链式累积
                for (const auto& rx : col.rules) {
                    std::wstring replaced = SafeRegexReplace(rx.pattern, wCur, rx.replace);
                    if (replaced != wCur) {
                        wCur = std::move(replaced);
                        changed = true;
                    }
                }
            } else {
                // 精确：DrawTextA 不携带列序号，全局遍历各列，原始文本与 src 完全相等即整体替换
                for (const auto& pair : col.items) {
                    if (utf8_to_wide(pair.src) == wOriginal) {
                        return pair.dst;
                    }
                }
            }
        }
    }

    if (!changed) return std::nullopt;
    return wCur;
}

std::optional<std::wstring> I18nManager::translate_draw_text(std::string_view utf8Text) const {
    if (!active_ || utf8Text.empty()) return std::nullopt;
    const auto it = draw_text_by_src_.find(std::string(utf8Text));
    if (it == draw_text_by_src_.end()) return std::nullopt;
    return it->second;
}

std::optional<std::wstring> I18nManager::translate_listview_cell(
    const std::vector<const ControlRule*>& rules,
    const std::string& columnName,
    std::wstring_view rawWideText) const {
    if (!active_ || columnName.empty() || rawWideText.empty()) return std::nullopt;

    const std::wstring wCur(rawWideText);

    for (const auto* rule : rules) {
        if (!rule || rule->column_data.empty()) continue;
        for (const auto& col : rule->column_data) {
            if (!col.translate || col.column_name != columnName) continue;

            if (col.is_regex) {
                // 正则模式：顺序 regex 替换，有变化才返回
                std::wstring cur = wCur;
                bool changed = false;
                for (const auto& rx : col.rules) {
                    std::wstring replaced = SafeRegexReplace(rx.pattern, cur, rx.replace);
                    if (replaced != cur) {
                        cur = std::move(replaced);
                        changed = true;
                    }
                }
                if (changed) return cur;
            } else {
                // 精确模式：宽串直接相等，不做 caption 归一（单元格无助记符/尾冒号）
                for (const auto& pair : col.items) {
                    const std::wstring wSrc = utf8_to_wide(pair.src);
                    if (wSrc == wCur) {
                        return pair.dst;
                    }
                }
            }
        }
    }
    return std::nullopt;
}

void I18nManager::remember_header_original_name(HWND hHeader, int colIndex,
                                                const std::string& englishName) {
    if (!hHeader || colIndex < 0 || englishName.empty()) return;
    std::lock_guard<std::mutex> lk(header_original_mutex_);
    header_original_names_[hHeader][colIndex] = englishName;
}

bool I18nManager::lookup_header_original_name(HWND hHeader, int colIndex,
                                              std::string& out) const {
    if (!hHeader || colIndex < 0) return false;
    std::lock_guard<std::mutex> lk(header_original_mutex_);
    auto it = header_original_names_.find(hHeader);
    if (it == header_original_names_.end()) return false;
    auto jt = it->second.find(colIndex);
    if (jt == it->second.end()) return false;
    out = jt->second;
    return true;
}

const MenuNodeRule* I18nManager::find_popup_menu_node(std::string_view baseUtf8Text,
                                                     const std::vector<MenuNodeRule>* currentLevelNodes) const {
    if (!active_ || baseUtf8Text.empty()) return nullptr;

    std::wstring wBase = utf8_to_wide(baseUtf8Text);
    // 实时文本按新契约完整 normalize（去 &/...、&& 折叠），与数据 src 同口径
    const std::wstring wBaseNorm = NormalizeCaptionW(wBase);

    auto matches_popup = [&](const MenuNodeRule& node) -> bool {
        if (!node.is_popup) return false;
        // 1. 原始精确匹配（未翻译英文、as_is 译文等，实时文本未归一形态）
        if (node.src == baseUtf8Text || node.dst == baseUtf8Text ||
            node.raw_dst_utf16 == wBase) {
            return true;
        }
        // 数据 src/dst 均为规范化文本（normalize 幂等）
        const std::wstring srcNorm = NormalizeCaptionW(utf8_to_wide(node.src));
        const std::wstring dstNorm = NormalizeCaptionW(node.raw_dst_utf16);
        // 2. 归一骨架一致：实时英文带 & 对数据规范化 src，或已翻译的规范化 dst
        if (wBaseNorm == srcNorm) {
            return true;
        }
        if (dstNorm.empty()) return false;
        // 3. 译文形态：纯译文一致，或模板形态 dst(X)（dst 归一骨架 + 括号助记）
        if (wBaseNorm == dstNorm) return true;
        if (wBaseNorm.size() == dstNorm.size() + 3 &&
            wBaseNorm.starts_with(dstNorm) &&
            wBaseNorm[dstNorm.size()] == L'(' &&
            wBaseNorm[wBaseNorm.size() - 1] == L')') {
            return true;
        }
        return false;
    };

    if (currentLevelNodes) {
        for (const auto& node : *currentLevelNodes) {
            if (matches_popup(node)) {
                return &node;
            }
        }
    }

    for (const auto* node : all_popup_nodes_) {
        if (matches_popup(*node)) {
            return node;
        }
    }
    return nullptr;
}

std::optional<std::wstring> I18nManager::translate_tooltip(UINT cmdId,
                                                           std::string_view rawText,
                                                           bool isUtf8,
                                                           bool allowAlreadyTranslated) const {
    if (!active_) return std::nullopt;

    std::string u8Full = isUtf8 ? std::string(rawText) : ansi_to_utf8(rawText);
    std::string u8Trimmed = trim_right_copy(u8Full);

    // 拆分可能附带的快捷键后缀，例如 "Send And Receive (Ctrl+D)" 或 "Send And Receive\tCtrl+D"
    std::string baseText = u8Trimmed;
    std::wstring suffixWide;
    size_t tabPos = u8Trimmed.find('\t');
    if (tabPos != std::string::npos) {
        baseText = trim_right_copy(u8Trimmed.substr(0, tabPos));
        suffixWide = utf8_to_wide(u8Trimmed.substr(tabPos));
    } else if (u8Trimmed.ends_with(')')) {
        size_t parenPos = u8Trimmed.rfind(" (");
        if (parenPos != std::string::npos && parenPos > 0) {
            baseText = trim_right_copy(u8Trimmed.substr(0, parenPos));
            suffixWide = utf8_to_wide(u8Trimmed.substr(parenPos));
        }
    }

    // 1. 优先以按钮命令 ID (cmd_id) 作为唯一索引查找
    if (cmdId != 0) {
        auto it = tooltip_by_cmd_id_.find(cmdId);
        if (it != tooltip_by_cmd_id_.end() && !it->second.empty()) {
            return it->second.front().dst + suffixWide;
        }
        // rev11 起工具栏不再单独存储 buttons/tooltip，tooltip 已按 cmd_id 合并进 commands：
        // 固定命令（含 toolbar_only）用该命令 dst，动态区间按 tooltip 文本匹配区间 rules。
        // baseText 已在本函数开头统一转为 UTF-8 并剥离后缀，故按 UTF-8 传入再补回后缀。
        if (auto cmdTrans = translate_menu_command(cmdId, baseText, true)) {
            return *cmdTrans + suffixWide;
        }
    }

    // 2. 无 cmd_id 时按 Tooltip 原文匹配
    if (!u8Trimmed.empty()) {
        auto srcIt = tooltip_by_src_.find(u8Full);
        if (srcIt != tooltip_by_src_.end()) {
            return srcIt->second;
        }
        srcIt = tooltip_by_src_.find(u8Trimmed);
        if (srcIt != tooltip_by_src_.end()) {
            return srcIt->second;
        }
        if (!suffixWide.empty()) {
            srcIt = tooltip_by_src_.find(baseText);
            if (srcIt != tooltip_by_src_.end()) {
                return srcIt->second + suffixWide;
            }
        }
        if (allowAlreadyTranslated) {
            auto dstIt = tooltip_by_dst_u8_.find(u8Trimmed);
            if (dstIt != tooltip_by_dst_u8_.end()) {
                return dstIt->second;
            }
            if (!suffixWide.empty()) {
                dstIt = tooltip_by_dst_u8_.find(baseText);
                if (dstIt != tooltip_by_dst_u8_.end()) {
                    return dstIt->second + suffixWide;
                }
            }
        }
    }

    return std::nullopt;
}

const WindowRule* I18nManager::find_or_bind_window_rule(HWND hTop,
                                                        const std::wstring* candidateTitle) {
    if (!active_ || !hTop || !::IsWindow(hTop)) return nullptr;

    {
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        auto it = top_window_cache_.find(hTop);
        if (it != top_window_cache_.end()) {
            return it->second;
        }
    }

    char rawClass[128]{};
    ::GetClassNameA(hTop, rawClass, sizeof(rawClass));
    const std::string normClass = normalize_class_name(rawClass);
    if (normClass.empty()) return nullptr;

    // 1. Frame：按 class_name 索引命中
    auto frameIt = frame_by_class_.find(normClass);
    if (frameIt != frame_by_class_.end() && frameIt->second != nullptr) {
        const WindowRule* rule = frameIt->second;
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        top_window_cache_[hTop] = rule;
        return rule;
    }

    // 2. Dialog：在 dialogs_ 中按多定位器（title/parent/signature）匹配，要求唯一命中
    if (const WindowRule* dlg = match_dialog(hTop, candidateTitle)) {
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        top_window_cache_[hTop] = dlg;
        return dlg;
    }

    return nullptr;
}

const WindowRule* I18nManager::match_dialog(HWND hTop,
                                            const std::wstring* candidateTitle) const {
    const WindowRule* hit = nullptr;
    for (const auto& [key, rule] : dialogs_) {
        // 普通自动绑定通道只处理有锚点的规则。无锚点规则（如 About 故意 match=false、
        // 改由 find_dialog_by_key 专用通道取用）在此直接忽略，避免其匹配一切窗口而与
        // 具体规则产生全局歧义；规则数据仍完整保留，不影响其自身的标题/控件翻译。
        if (!dialog_rule_has_anchor(rule)) continue;
        if (!dialog_locators_match(hTop, rule, candidateTitle)) continue;
        if (hit != nullptr) {
            BKI_LOG_ERROR("ambiguous dialog match, locators not unique: " << key);
            return nullptr;  // 多命中=数据歧义，不猜测、不绑定
        }
        hit = &rule;
    }
    return hit;  // 0 命中返回 nullptr（透明放行），唯一命中返回该规则
}

bool I18nManager::dialog_locators_match(HWND hTop, const WindowRule& rule,
                                        const std::wstring* candidateTitle) const {
    // title 定位：只看 use_in_match（match）=true 的条目，实际标题命中任一条目即通过（OR）；
    // 没有任何 match=true 条目时，title 定位器视为未提供、不参与判定。
    bool has_title_locator = false;
    for (const auto& tr : rule.title_rules) {
        if (tr.use_in_match) { has_title_locator = true; break; }
    }
    if (has_title_locator) {
        // WM_SETTEXT 拦截点：用“即将设置的新标题”定位，确保动态标题在设置瞬间即可命中，
        // 不依赖 GetWindowText 读到旧值后再等后续消息；其他入口仍实时读取当前标题。
        std::wstring title;
        if (candidateTitle != nullptr) {
            title = *candidateTitle;
        } else {
            wchar_t wTitleBuf[512]{};
            ::GetWindowTextW(hTop, wTitleBuf, 512);
            title = wTitleBuf;
        }
        bool title_ok = false;
        for (const auto& tr : rule.title_rules) {
            if (!tr.use_in_match) continue;
            if (tr.is_regex) {
                for (const auto& rx : tr.regex_rules) {
                    if (SafeRegexMatch(rx.pattern, title)) {
                        title_ok = true;
                        break;
                    }
                }
            } else {
                title_ok = !title.empty() && wide_to_utf8(title) == tr.src;
            }
            if (title_ok) break;
        }
        if (!title_ok) return false;
    }

    // parent 定位：父/owner 祖先链中须出现任一指定类名（OR 语义）
    if (!rule.parent_classes.empty()) {
        bool parentOk = false;
        for (const auto& pc : rule.parent_classes) {
            if (parent_chain_has_class(hTop, pc)) {
                parentOk = true;
                break;
            }
        }
        if (!parentOk) return false;
    }

    // signature 定位：直接子控件严格子集包含（指纹条目须全部命中，额外控件不参与判定）
    if (!rule.signature.empty() && !signature_matches(hTop, rule.signature)) {
        return false;
    }

    return true;
}

bool I18nManager::parent_chain_has_class(HWND hTop, const std::string& targetClass) const {
    for (HWND p = ::GetParent(hTop); p != nullptr; p = ::GetParent(p)) {
        char raw[128]{};
        ::GetClassNameA(p, raw, sizeof(raw));
        if (normalize_class_name(raw) == targetClass) return true;
    }
    return false;
}

bool I18nManager::signature_matches(HWND hTop,
                                    const std::vector<SignatureEntry>& expected) const {
    // 收集实际直接子控件（GetWindow GW_CHILD/HWNDNEXT 只遍历直接子级，与探针口径一致）
    std::vector<std::pair<std::string, int>> actual;
    for (HWND c = ::GetWindow(hTop, GW_CHILD); c != nullptr;
         c = ::GetWindow(c, GW_HWNDNEXT)) {
        char raw[128]{};
        ::GetClassNameA(c, raw, sizeof(raw));
        actual.emplace_back(normalize_class_name(raw), ::GetDlgCtrlID(c));
    }

    // 严格子集包含：每个期望条目都能在实际直接子控件中找到一个未使用的 class+id 匹配，
    // 不要求实际控件数量与期望一致（实际允许存在指纹之外的额外控件，如动态页面）
    std::vector<bool> used(actual.size(), false);
    for (const auto& e : expected) {
        bool found = false;
        for (std::size_t i = 0; i < actual.size(); ++i) {
            if (used[i]) continue;
            const int actualId = actual[i].second;
            const bool id_equal = is_noid_ctrl(e.ctrl_id) && is_noid_ctrl(actualId)
                                      ? true
                                      : (e.ctrl_id == actualId);
            if (actual[i].first == e.class_name && id_equal) {
                used[i] = true;
                found = true;
                break;
            }
        }
        if (!found) return false;
    }
    return true;
}

std::vector<const ControlRule*> I18nManager::find_control_rules(HWND hWnd) {
    if (!active_ || !hWnd || !::IsWindow(hWnd)) return {};

    // 缓存命中即返回（仅可能是非空结果，写入条件见下）
    {
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        auto cached = control_rule_cache_.find(hWnd);
        if (cached != control_rule_cache_.end()) {
            return cached->second;
        }
    }

    std::vector<const ControlRule*> result = compute_control_rules(hWnd);

    // 仅缓存确定的非空结果。空结果可能只是“窗口规则尚未绑定/祖先链未就绪”的临时状态
    // （控件创建期的 SetWindowText 等 detour 会提前触发本函数）；若做负缓存会固化该空结果，
    // 导致后续 WM_INITDIALOG 命中陈旧空值、控件永远不翻译。
    if (!result.empty()) {
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        control_rule_cache_[hWnd] = result;
    }
    return result;
}

std::vector<const ControlRule*> I18nManager::compute_control_rules(HWND hWnd) {
    if (!active_ || !hWnd || !::IsWindow(hWnd)) return {};

    HWND hTop = ::GetAncestor(hWnd, GA_ROOT);
    if (!hTop) hTop = hWnd;
    if (hWnd == hTop) return {};

    const WindowRule* winRule = find_or_bind_window_rule(hTop);
    if (!winRule) return {};

    // 构建从顶级窗口直接子级到目标控件 hWnd 的祖先链
    std::vector<HWND> chain;
    chain.reserve(8);
    HWND curr = hWnd;
    while (curr != nullptr && curr != hTop) {
        chain.push_back(curr);
        curr = ::GetParent(curr);
    }
    if (curr != hTop || chain.empty()) return {};
    std::reverse(chain.begin(), chain.end());

    // 当前活动页名与活动页 HWND：找运行时 TabControl，读切换分支维护的状态。非属性表窗口无
    // TabControl，activePage 保持空、activePageHwnd 为空，不做页面过滤（其控件 owner 也均为空）。
    std::string activePage;
    HWND activePageHwnd = nullptr;
    // TabControl 可能位于无标题子容器内，递归全树定位，不依赖“顶层直接子级”位置。
    HWND hTabFound = find_tab_control_recursive(hTop);
    const bool hasTabControl = (hTabFound != nullptr);
    // 数据插入瞬间以 TabControl 实时选中为权威活动页，不依赖可能滞后的事后缓存。
    std::string liveName;
    if (hasTabControl) {
        int liveSel = static_cast<int>(::SendMessageW(hTabFound, TCM_GETCURSEL, 0, 0));
        // TabControl 数据节点同样可能在容器子层内，递归查找。
        if (const ControlRule* tabNode =
                find_control_node_recursive(winRule->children, "SysTabControl32")) {
            auto nit = tabNode->tab_index_names.find(liveSel);
            if (nit != tabNode->tab_index_names.end()) liveName = nit->second;
        }
        activePage = liveName;
        activePageHwnd = get_active_page_hwnd(hTabFound);
    }
    // 节点是否在当前活动作用域：非页面内控件（owner 空）始终保留；页面内控件须属于活动页。
    auto inActiveScope = [&](const ControlRule* n) {
        return n->owner_tab_page.empty() || n->owner_tab_page == activePage;
    };

    // 沿 JSON 控件树逐层向下匹配
    std::vector<const ControlRule*> currentCandidates;
    for (const auto& c : winRule->children) {
        currentCandidates.push_back(&c);
    }

    for (size_t depth = 0; depth < chain.size(); ++depth) {
        HWND stepHwnd = chain[depth];
        char rawClass[128]{};
        ::GetClassNameA(stepHwnd, rawClass, sizeof(rawClass));
        std::string stepClass = normalize_class_name(rawClass);
        int stepCtrlId = ::GetDlgCtrlID(stepHwnd);

        // 页面 HWND 精确校验：class/id 全相同的 #32770 页面，仅靠 owner 软过滤会把非活动页
        // HWND 张冠李戴。数据插入瞬间以实时 TCM_GETCURSEL 得到的页名为权威：已有锚点的页面按
        // 锚点比对；无锚点的新页面（WM_INITDIALOG 事后回调之前就同步填充）当场绑定，仅当没有
        // 其他存活页面占用该页名时才绑定。是否校验由数据决定：仅当前候选层存在“带 tab_page 的
        // 页面节点”时才拦截；无 tab_page 的 #32770（如无标题容器）是普通结构节点，按 class/id
        // 常规匹配、不做此校验。
        const bool candidateHasPage = std::any_of(
            currentCandidates.begin(), currentCandidates.end(),
            [](const ControlRule* n) {
                return n->class_name == "#32770" && !n->active_tab_page.empty();
            });
        if (hasTabControl && stepClass == "#32770" && candidateHasPage) {
            bool allow = false;
            {
                std::lock_guard<std::mutex> lk(active_tab_mutex_);
                auto ait = page_hwnd_to_name_.find(stepHwnd);
                if (ait != page_hwnd_to_name_.end()) {
                    allow = (ait->second == liveName);
                } else if (!liveName.empty()) {
                    bool claimedElsewhere = false;
                    for (const auto& kv : page_hwnd_to_name_) {
                        if (kv.first == stepHwnd || kv.second != liveName) continue;
                        if (::IsWindow(kv.first)) {
                            claimedElsewhere = true;
                            break;
                        }
                    }
                    if (!claimedElsewhere) {
                        page_hwnd_to_name_[stepHwnd] = liveName;
                        active_tab_page_[hTabFound] = liveName;
                        active_page_hwnd_[hTabFound] = stepHwnd;
                        allow = true;
                    }
                }
            }
            if (!allow) {
                return {};
            }
        }

        std::vector<const ControlRule*> matched;
        for (const auto* node : currentCandidates) {
            if (node->class_name == stepClass &&
                ctrl_id_equal(node->ctrl_id, stepCtrlId) &&
                inActiveScope(node)) {
                matched.push_back(node);
            }
        }

        // 兼容属性页/子对话框动态 ID 回退匹配 (#32770 ctrl_id == 0)
        if (matched.empty() && stepClass == "#32770") {
            for (const auto* node : currentCandidates) {
                if (node->class_name == "#32770" && node->ctrl_id == 0 &&
                    inActiveScope(node)) {
                    matched.push_back(node);
                }
            }
        }

        if (matched.empty()) {
            return {};
        }

        // 同层存在多个无 ID（IDC_STATIC）同 class 节点时，class+id 无法区分；
        // 用当前文本 src 匹配、并在同 class 无 ID 兄弟（GW 顺序）中按全局序号定位唯一节点，
        // 使 move_by/widen_by 只作用于该节点，不在无 ID 兄弟间误广播；src 重复时靠序号区分。
        // 锚定失败（文本为空/序号越界/src 不符）一律返回空，空文本可经 find_control_rules
        // 的不缓存机制后续重试，其余情况不处理更安全。
        if (matched.size() > 1 && is_noid_ctrl(stepCtrlId)) {
            const ControlRule* anchored =
                resolve_noid_by_caption(::GetParent(stepHwnd), stepHwnd, matched);
            if (!anchored) {
                return {};
            }
            matched.clear();
            matched.push_back(anchored);
        }

        if (depth + 1 == chain.size()) {
            return matched;
        }

        currentCandidates.clear();
        for (const auto* m : matched) {
            for (const auto& child : m->children) {
                currentCandidates.push_back(&child);
            }
        }
        if (currentCandidates.empty()) {
            return {};
        }
    }

    return {};
}

std::optional<ControlTextResult> I18nManager::translate_control_text(const std::vector<const ControlRule*>& rules,
                                                                      std::string_view utf8Text) const {
    if (utf8Text.empty()) return std::nullopt;

    // 实时控件文本经与 inspector normalize_caption_text 完全相同的归一（剥离尾部常量串
    // "..." / ":"、单 & 助记符删除、"&&" 折叠为字面 &，保留大小写与其余空白）。数据 src
    // 本身即该归一的输出，故直接相等比较，不引入额外变换，保证两侧算法呼应一致。
    const std::wstring wNorm = NormalizeCaptionW(utf8_to_wide(utf8Text));
    const std::string normInput = wide_to_utf8(wNorm);

    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;

        for (const auto& pair : rule->texts) {
            if (pair.src == normInput) {
                return ControlTextResult{pair.dst, rule->as_is};
            }
        }

        // 无锚点子串正则（如 Edit 115 的 "Cc: "）匹配字符串中间的结构性标签，normalize 只剥尾部、
        // 不动中间冒号，故 pattern/replace 显式写冒号；只替换标签、保留其后的值。
        if (rule->is_regex && !rule->regex_rules.empty()) {
            for (const auto& rx : rule->regex_rules) {
                if (SafeRegexMatch(rx.pattern, wNorm)) {
                    std::wstring replaced = SafeRegexReplace(rx.pattern, wNorm, rx.replace);
                    // 返回规范化结果与条目 as_is；access key 由 ui_translator 按控件类白名单统一应用
                    if (replaced != wNorm) {
                        return ControlTextResult{std::move(replaced), rule->as_is};
                    }
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_header_column(const std::vector<const ControlRule*>& rules,
                                                                 std::string_view utf8ColText) const {
    if (utf8ColText.empty()) return std::nullopt;
    std::string key(utf8ColText);
    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;
        auto it = rule->header_columns.find(key);
        if (it != rule->header_columns.end()) {
            return it->second;
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_tab_item(const std::vector<const ControlRule*>& rules,
                                                            int index,
                                                            std::string_view utf8TabText) const {
    if (utf8TabText.empty()) return std::nullopt;
    const std::string key(utf8TabText);
    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;

        // 新写法：按 index 定位页签，再在其变体中精确匹配文本
        for (const auto& tabRule : rule->tab_rules) {
            if (!tabRule.translate || tabRule.index != index) continue;
            for (const auto& pair : tabRule.variants) {
                if (pair.src == key) {
                    return pair.dst;
                }
            }
        }

        // 旧写法回退：全局文本映射
        auto it = rule->tab_items.find(key);
        if (it != rule->tab_items.end()) {
            return it->second;
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_tree_item(const std::vector<const ControlRule*>& rules,
                                                             int imageIndex,
                                                             std::wstring_view wideItemText) const {
    if (wideItemText.empty()) return std::nullopt;
    std::wstring wInput(wideItemText);
    std::string u8Input = wide_to_utf8(wInput);

    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;
        if (!rule->image_indices.empty() && !rule->image_indices.contains(imageIndex)) {
            continue;
        }

        // 1. 优先支持非正则精确匹配（items / texts / rules 中的 src -> dst）
        for (const auto& pair : rule->texts) {
            if (pair.src == u8Input && pair.dst != wInput) {
                return pair.dst;
            }
        }

        // 2. 兼容正则表达式匹配
        for (const auto& rx : rule->regex_rules) {
            if (SafeRegexMatch(rx.pattern, wInput)) {
                std::wstring replaced = SafeRegexReplace(rx.pattern, wInput, rx.replace);
                if (replaced != wInput) {
                    return replaced;
                }
            }
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_root_item(
    const std::vector<const ControlRule*>& rules,
    std::wstring_view wideItemText) const {
    if (wideItemText.empty()) return std::nullopt;
    const std::string u8Input = wide_to_utf8(wideItemText);

    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;
        for (const auto& pair : rule->root_nodes) {
            if (pair.src == u8Input && pair.dst != wideItemText) {
                return pair.dst;
            }
        }
    }
    return std::nullopt;
}

void I18nManager::record_tree_item_orig_text(HTREEITEM hItem, std::string_view origText) {
    if (!hItem || origText.empty()) return;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    tree_item_orig_text_[hItem] = std::string(origText);
}

std::optional<std::string> I18nManager::get_tree_item_orig_text(HTREEITEM hItem) const {
    if (!hItem) return std::nullopt;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    auto it = tree_item_orig_text_.find(hItem);
    if (it != tree_item_orig_text_.end()) {
        return it->second;
    }
    return std::nullopt;
}

void I18nManager::record_tree_item_state(HTREEITEM hItem, bool isRoot, int imageIndex) {
    if (!hItem) return;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    tree_item_state_[hItem] = TreeItemState{isRoot, imageIndex};
}

std::optional<TreeItemState> I18nManager::get_tree_item_state(HTREEITEM hItem) const {
    if (!hItem) return std::nullopt;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    auto it = tree_item_state_.find(hItem);
    if (it != tree_item_state_.end()) {
        return it->second;
    }
    return std::nullopt;
}

void I18nManager::forget_tree_item(HTREEITEM hItem) {
    if (!hItem) return;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    tree_item_state_.erase(hItem);
    tree_item_orig_text_.erase(hItem);
}

void I18nManager::update_tree_item_image(HTREEITEM hItem, int imageIndex) {
    if (!hItem || imageIndex < 0) return;
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    auto it = tree_item_state_.find(hItem);
    if (it != tree_item_state_.end() && it->second.image_index < 0) {
        it->second.image_index = imageIndex;
    }
}

void I18nManager::on_folder_tree_destroyed() {
    // 仅在文件夹树控件自身销毁（其全部 HTREEITEM 随之失效）时调用。
    // 这两个表以 HTREEITEM 为键、从属于存活的树控件；其他顶级窗口（Compose、对话框等）
    // 销毁时绝不能清空，否则存活主窗树的节点元数据丢失后，无法在 TVN_GETDISPINFO 中重建，
    // 会导致整棵树回退原文（开关一次 Compose 后主树系统文件夹全英文的回归）。
    std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
    tree_item_orig_text_.clear();
    tree_item_state_.clear();
}

void I18nManager::on_window_destroyed(HWND hWnd) {
    if (!hWnd) return;
    {
        // 只做与被销毁 HWND 一一对应的精确失效。每个窗口（含各子控件）都会在
        // WM_NCDESTROY 到达本钩子，因此无需因某个顶级窗口销毁而 clear 全局缓存：
        // 那样会误删其他存活顶级窗口（如主窗口文件夹树）的规则与节点状态。
        std::lock_guard<std::mutex> lock(hwnd_cache_mutex_);
        top_window_cache_.erase(hWnd);
        control_rule_cache_.erase(hWnd);
    }
    // caption 原始文本缓存使用独立互斥锁，放在 hwnd_cache_mutex_ 作用域外清理，
    // 保持单锁获取、避免嵌套加锁；此处仅删本窗口键，其子控件由各自 NCDESTROY 清理。
    erase_caption_raw(hWnd);
    // 若销毁的是 TabControl 自身，移除其活动页状态；其他 HWND 不命中该键、无副作用。
    erase_active_tab_page(hWnd);
    {
        // 页面销毁：移除其 HWND->页名 映射，防止句柄复用命中陈旧身份。
        std::lock_guard<std::mutex> lock(active_tab_mutex_);
        page_hwnd_to_name_.erase(hWnd);
    }
    // 移除该控件的几何幂等标记（控件销毁）；其他 HWND 不命中、无副作用。
    clear_geometry_applied(hWnd);
}

void I18nManager::refresh_active_tab_page(HWND hParent) {
    if (!hParent || !active_) return;

    HWND hTop = ::GetAncestor(hParent, GA_ROOT);
    if (!hTop) hTop = hParent;
    const WindowRule* winRule = find_or_bind_window_rule(hTop);
    if (!winRule) return;

    // 运行时 TabControl HWND：递归全树定位（可能位于无标题子容器内），不依赖直接子级位置。
    HWND hTab = find_tab_control_recursive(hTop);
    if (!hTab) return;

    // TabControl 规则节点：递归在数据树中查找（同样可能在容器子层内）。
    const ControlRule* tabNode =
        find_control_node_recursive(winRule->children, "SysTabControl32");
    if (!tabNode) return;

    const int curSel = static_cast<int>(::SendMessageW(hTab, TCM_GETCURSEL, 0, 0));
    auto nameIt = tabNode->tab_index_names.find(curSel);
    if (nameIt == tabNode->tab_index_names.end() || nameIt->second.empty()) {
        return;
    }

    // 页面身份映射：若本次 refresh 由某个 #32770 页面的 WM_INITDIALOG 触发（hParent 即该页面），
    // 此时 curSel 已指向该页面，直接建立 页面HWND->页名 的可靠锚点，不依赖窗口可见性。
    // 容器同样是 #32770 且会收 WM_INITDIALOG，但容器标题为空、页面标题为页面名，据此只锚定真实页面。
    bool hParentIsPage = false;
    if (hParent != hTop) {
        char hpc[64]{};
        if (::GetClassNameA(hParent, hpc, sizeof(hpc)) > 0 &&
            std::strcmp(hpc, "#32770") == 0) {
            wchar_t wParentTitle[256]{};
            if (::GetWindowTextW(hParent, wParentTitle, 256) > 0 &&
                wParentTitle[0] != L'\0') {
                hParentIsPage = true;
            }
        }
    }

    std::lock_guard<std::mutex> lock(active_tab_mutex_);
    active_tab_page_[hTab] = nameIt->second;
    if (hParentIsPage) {
        page_hwnd_to_name_[hParent] = nameIt->second;
    }

    // 活动页 HWND 由页面映射按目标页名递归反查（页面在容器子层），而非可见性猜测。
    HWND activeHwnd = find_page_hwnd_by_name(hTop, page_hwnd_to_name_, nameIt->second);
    if (activeHwnd) {
        active_page_hwnd_[hTab] = activeHwnd;
    } else {
        active_page_hwnd_.erase(hTab);
    }
}

std::string I18nManager::get_active_tab_page(HWND hTab) const {
    if (!hTab) return {};
    std::lock_guard<std::mutex> lock(active_tab_mutex_);
    auto it = active_tab_page_.find(hTab);
    if (it == active_tab_page_.end()) return {};
    return it->second;
}

HWND I18nManager::get_active_page_hwnd(HWND hTab) const {
    if (!hTab) return nullptr;
    std::lock_guard<std::mutex> lock(active_tab_mutex_);
    auto it = active_page_hwnd_.find(hTab);
    if (it == active_page_hwnd_.end()) return nullptr;
    return it->second;
}

void I18nManager::erase_active_tab_page(HWND hTab) {
    if (!hTab) return;
    std::lock_guard<std::mutex> lock(active_tab_mutex_);
    active_tab_page_.erase(hTab);
    active_page_hwnd_.erase(hTab);
}

bool I18nManager::claim_geometry_applied(HWND hWnd) {
    if (!hWnd) return false;
    std::lock_guard<std::mutex> lock(geometry_applied_mutex_);
    if (geometry_applied_.find(hWnd) != geometry_applied_.end()) return false;
    geometry_applied_.insert(hWnd);
    return true;
}

void I18nManager::clear_geometry_applied(HWND hWnd) {
    if (!hWnd) return;
    std::lock_guard<std::mutex> lock(geometry_applied_mutex_);
    geometry_applied_.erase(hWnd);
}

void I18nManager::record_caption_raw(HWND hWnd, std::wstring_view rawText) {
    if (!hWnd || rawText.empty()) return;
    std::lock_guard<std::mutex> lock(caption_raw_mutex_);
    caption_raw_cache_[hWnd] = std::wstring(rawText);
}

std::optional<std::wstring> I18nManager::get_caption_raw(HWND hWnd) const {
    if (!hWnd) return std::nullopt;
    std::lock_guard<std::mutex> lock(caption_raw_mutex_);
    auto it = caption_raw_cache_.find(hWnd);
    if (it != caption_raw_cache_.end()) {
        return it->second;
    }
    return std::nullopt;
}

void I18nManager::erase_caption_raw(HWND hWnd) {
    if (!hWnd) return;
    std::lock_guard<std::mutex> lock(caption_raw_mutex_);
    caption_raw_cache_.erase(hWnd);
}

void I18nManager::clear_caption_raw() {
    std::lock_guard<std::mutex> lock(caption_raw_mutex_);
    caption_raw_cache_.clear();
}

bool I18nManager::supports_caption_access_keys(std::string_view normClass) noexcept {
    // GroupBox 的 Win32 类名同样是 "Button"，一并覆盖；集合封闭，未知类不加工。
    return normClass == "Button" || normClass == "Static";
}

bool I18nManager::supports_widen(std::string_view normClass) noexcept {
    // 允许标准文本控件、编辑框与组合框调整宽度（加宽或收窄）；GroupBox 的 Win32 类名同样是 "Button"。
    // ComboBox 是独立 HWND，SetWindowPos 调宽时其内嵌 edit 与下拉按钮自适应。
    // 集合封闭，与 supports_move 同范围，未知类不调整。
    return normClass == "Button" || normClass == "Static" ||
           normClass == "Edit" || normClass == "ComboBox";
}

bool I18nManager::supports_move(std::string_view normClass) noexcept {
    // 整体平移白名单与 widen 一致；GroupBox 同为 "Button"，ComboBox 移动时其内嵌 edit 与下拉按钮整体跟随。
    // 集合封闭。
    return normClass == "Button" || normClass == "Static" ||
           normClass == "Edit" || normClass == "ComboBox";
}

bool I18nManager::has_mnemonic_amp(std::wstring_view text) noexcept {
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == L'&') {
            if (i + 1 < text.size() && text[i + 1] == L'&') {
                ++i;  // 转义的字面 "&&"，跳过
                continue;
            }
            return true;
        }
    }
    return false;
}

std::wstring I18nManager::finalize_caption_text(HWND hWnd,
                                                std::string_view normClass,
                                                std::wstring_view rawSource,
                                                const ControlTextResult& translated) {
    // 非 caption 助记符类（Edit/ComboBox/...）：保持各动态通道旧行为，译文原样输出。
    if (!supports_caption_access_keys(normClass)) {
        return translated.text;
    }

    // 仅在实时原文确实含单 '&' 时刷新缓存，避免宿主重设的无 '&' 文本污染原始英文缓存；
    // as_is 条目也照常记录（与 ui 枚举路径抽取前的行为一致），供后续二段兜底提取 key。
    if (has_mnemonic_amp(rawSource)) {
        record_caption_raw(hWnd, rawSource);
    }

    // 条目级 as_is：作者在 dst 中写就的内容全权保留，不套全局 access-key 模板。
    if (translated.as_is) {
        return translated.text;
    }

    return apply_access_key_format(rawSource, translated.text);
}

std::optional<std::wstring> I18nManager::translate_status_pane(const std::vector<const ControlRule*>& rules,
                                                               int paneIndex,
                                                               std::wstring_view widePaneText) const {
    if (widePaneText.empty()) return std::nullopt;
    std::wstring wInput(widePaneText);
    std::string u8Input = wide_to_utf8(wInput);

    // 1. 当状态栏更新第 0 格（或 Simple 模式 255）时，优先匹配菜单项的 Hint (hint_src -> hint_dst)
    if ((paneIndex == 0 || paneIndex == 255) && !menu_hint_map_.empty()) {
        auto hintIt = menu_hint_map_.find(u8Input);
        if (hintIt != menu_hint_map_.end()) {
            return hintIt->second;
        }
        std::string trimmedInput = trim_right_copy(u8Input);
        if (!trimmedInput.empty() && trimmedInput != u8Input) {
            auto trimIt = menu_hint_map_.find(trimmedInput);
            if (trimIt != menu_hint_map_.end()) {
                return trimIt->second;
            }
        }
    }

    // 2. 按 msctls_statusbar32 的 panes 规则匹配
    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;
        auto it = rule->status_panes.find(paneIndex);
        if (it == rule->status_panes.end()) continue;

        const auto& paneRule = it->second;
        if (!paneRule.translate) continue;

        for (const auto& pair : paneRule.texts) {
            if (pair.src == u8Input) {
                return pair.dst;
            }
        }

        if (paneRule.is_regex) {
            for (const auto& rx : paneRule.regex_rules) {
                if (SafeRegexMatch(rx.pattern, wInput)) {
                    std::wstring replaced = SafeRegexReplace(rx.pattern, wInput, rx.replace);
                    if (replaced != wInput) {
                        return replaced;
                    }
                }
            }
        } else if (!paneRule.src.empty()) {
            if (u8Input == paneRule.src) {
                return paneRule.dst;
            }
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_combo_item(const std::vector<const ControlRule*>& rules,
                                                              std::string_view utf8ItemText) const {
    if (utf8ItemText.empty()) return std::nullopt;
    for (const auto* rule : rules) {
        if (!rule || !rule->translate) continue;
        for (const auto& item : rule->combo_items) {
            if (item.src == utf8ItemText) {
                return item.dst;
            }
        }
    }
    return std::nullopt;
}

std::optional<std::wstring> I18nManager::translate_window_title(const WindowRule& winRule,
                                                                std::wstring_view wideTitle) const {
    if (!winRule.has_title_translation || wideTitle.empty()) return std::nullopt;

    const std::wstring wInput(wideTitle);

    // 第一遍：exact 类（translate=true）全等优先——精确映射先于正则，避免过宽 regex 抢先命中。
    for (const auto& tr : winRule.title_rules) {
        if (!tr.translate || tr.is_regex) continue;
        if (!tr.src.empty() && !tr.dst.empty() && wide_to_utf8(wInput) == tr.src) {
            return tr.dst;
        }
    }

    // 第二遍：regex 类（translate=true）按数组顺序匹配，命中且产生实际替换则返回。
    for (const auto& tr : winRule.title_rules) {
        if (!tr.translate || !tr.is_regex) continue;
        for (const auto& rx : tr.regex_rules) {
            if (SafeRegexMatch(rx.pattern, wInput)) {
                std::wstring replaced = SafeRegexReplace(rx.pattern, wInput, rx.replace);
                if (replaced != wInput) {
                    return replaced;
                }
            }
        }
    }
    return std::nullopt;
}

} // namespace bki18n