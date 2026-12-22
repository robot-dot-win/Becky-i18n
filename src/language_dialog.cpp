//  Implements the modal UI-language picker dialog with built-in restart and system-locale guidance.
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
#include "language_dialog.hpp"

#include "config_reg.hpp"
#include "dialog_icon.hpp"
#include "i18n_manager.hpp"
#include "logger.hpp"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace bki18n {

namespace {

constexpr WORD IDC_LANG_COMBO = 2100;

// 英文文案写死在代码中，仅作为内存模板初始文本、无 ID 控件锚点与缺失译文时的兜底；
// 实际译文运行期从各语言 JSON 现取，本文件不含任何非英文译文。
constexpr const wchar_t* kTitleW = L"UI Language";
constexpr const wchar_t* kRestartPart =
    L"The selected language will take effect after you restart Becky!.";
constexpr const wchar_t* kSystemPart =
    L"Your current system locale (the language for non-Unicode programs) may not display every "
    L"language correctly. If menus or the folder tree appear as question marks (\"?\"), open "
    L"Control Panel > Region > Administrative tab > Change system locale, select the language "
    L"matching your choice, and then restart the computer.";
constexpr const wchar_t* kCurrentLanguageLabel = L"Current language:";

// 合并后的说明文本（重启说明 + 空行 + 系统 locale 指引），用 CRLF 保证对话框 Static 可靠换行。
const std::wstring kInfoText =
    std::wstring(kRestartPart) + L"\r\n\r\n" + kSystemPart;

// 单个语言下本对话框所需的全部译文
struct UiLanguageTexts {
    std::wstring title;
    std::wstring info;
    std::wstring label;
};

// 对话框 Session：随 show 栈帧存活、对话框关闭即销毁，不残留任何全局状态。
struct DialogSession {
    std::vector<LocaleMeta>* locales{nullptr};
    std::filesystem::path localeDir;
    // 按语言 id 缓存已解析译文，来回切换不重复读文件；缓存期严格限定本对话框 Session。
    std::unordered_map<std::string, UiLanguageTexts> cache;
    HWND hInfo{nullptr};   // 合并说明 Static
    HWND hLabel{nullptr};  // Current language Static
};

// 把 JSON 文本中的换行统一成 CRLF（兼容已带 CR、仅 LF、CRLF 混用等情况）
std::wstring normalize_newlines(std::wstring_view in) {
    std::wstring out;
    out.reserve(in.size() + 8);
    for (std::size_t i = 0; i < in.size(); ++i) {
        if (in[i] == L'\r') {
            out += L"\r\n";
            if (i + 1 < in.size() && in[i + 1] == L'\n') ++i;
        } else if (in[i] == L'\n') {
            out += L"\r\n";
        } else {
            out += in[i];
        }
    }
    return out;
}

// 按需加载某语言的 UI Language 译文：缓存命中直接返回；否则读取该语言 JSON 轻量解析，
// 只提取本对话框字段、不触碰全局已加载规则；任何缺失/异常均由英文常量兜底。
UiLanguageTexts load_texts_for_locale(DialogSession& session,
                                     const std::string& localeId) {
    if (auto it = session.cache.find(localeId); it != session.cache.end()) {
        return it->second;
    }

    UiLanguageTexts texts{kTitleW, kInfoText, kCurrentLanguageLabel};

    // en_US 直接使用英文兜底（en_US.json 是主模板，不依赖其内容）。
    if (localeId != "en_US") {
        try {
            const auto path = session.localeDir / (localeId + ".json");
            std::error_code ec;
            if (std::filesystem::exists(path, ec)) {
                std::ifstream in(path, std::ios::binary);
                if (in) {
                    nlohmann::json root;
                    in >> root;
                    if (root.is_object() && root.contains("dialogs") &&
                        root["dialogs"].is_object() &&
                        root["dialogs"].contains("UI Language")) {
                        const auto& node = root["dialogs"]["UI Language"];

                        // 标题：取 title 数组中第一个 translate=true 的 dst
                        if (node.contains("match") && node["match"].is_object() &&
                            node["match"].contains("title") &&
                            node["match"]["title"].is_array()) {
                            for (const auto& tr : node["match"]["title"]) {
                                if (tr.is_object() &&
                                    tr.value("translate", true) &&
                                    tr.contains("dst") && tr["dst"].is_string()) {
                                    texts.title = I18nManager::utf8_to_wide(
                                        tr["dst"].get<std::string>());
                                    break;
                                }
                            }
                        }

                        // 两个 Static：靠英文 src 锚定，取 dst
                        if (node.contains("children") && node["children"].is_array()) {
                            for (const auto& child : node["children"]) {
                                if (!child.is_object() ||
                                    child.value("class_name", "") != "Static" ||
                                    !child.contains("src") || !child.contains("dst")) {
                                    continue;
                                }
                                const std::string src = child["src"].get<std::string>();
                                const std::wstring dst = normalize_newlines(
                                    I18nManager::utf8_to_wide(
                                        child["dst"].get<std::string>()));
                                if (src.rfind("The selected language", 0) == 0) {
                                    texts.info = dst;
                                } else if (src == "Current language") {
                                    texts.label = dst;
                                }
                            }
                        }
                    }
                }
            }
        } catch (const std::exception& e) {
            BKI_LOG_WARN("UI Language preview fallback to English: "
                         << localeId << " " << e.what());
        }
    }

    session.cache.emplace(localeId, texts);
    return texts;
}

// 该对话框顶层在 B2 主线程被创建为 ANSI 窗口，直接 SetWindowTextW 会经 ANSI thunk
// 把 ACP 外字符打成问号。临时换成 DefWindowProcW，让 WM_SETTEXT 以 UTF-16 直达内核
// 窗名，再换回原 ANSI 过程；窗口 IsWindowUnicode 仍为 0，但标题栏读内核 UTF-16 正常显示。
void force_unicode_caption(HWND hwnd, const std::wstring& text) {
    const auto prev = reinterpret_cast<WNDPROC>(
        ::GetWindowLongPtrA(hwnd, GWLP_WNDPROC));
    ::SetWindowLongPtrW(hwnd, GWLP_WNDPROC,
                        reinterpret_cast<LONG_PTR>(::DefWindowProcW));
    ::SetWindowTextW(hwnd, text.c_str());
    ::SetWindowLongPtrA(hwnd, GWLP_WNDPROC,
                        reinterpret_cast<LONG_PTR>(prev));
}

// 把标题与两个 Static 同步成指定语言（combo 与标准按钮不在此列，保持原样）
void apply_locale(HWND hDlg, DialogSession& session, const std::string& localeId) {
    const UiLanguageTexts texts = load_texts_for_locale(session, localeId);
    force_unicode_caption(hDlg, texts.title);
    if (session.hInfo) ::SetWindowTextW(session.hInfo, texts.info.c_str());
    if (session.hLabel) {
        // 抓取规范统一去掉末尾冒号，译文末尾无半角冒号时补英文半角冒号
        std::wstring label = texts.label;
        if (label.empty() || label.back() != L':') {
            label.push_back(L':');
        }
        ::SetWindowTextW(session.hLabel, label.c_str());
    }
}

// 内存对话框构建器（按 DWORD 对齐写入 DLGTEMPLATE 与 DLGITEMTEMPLATE）
class DialogTemplateBuilder {
public:
    void align_dword() {
        while (buf_.size() % 4 != 0) {
            buf_.push_back(0);
        }
    }

    void append_bytes(const void* data, size_t size) {
        const auto* bytes = static_cast<const uint8_t*>(data);
        buf_.insert(buf_.end(), bytes, bytes + size);
    }

    void append_word(WORD w) {
        append_bytes(&w, sizeof(WORD));
    }

    void append_wstring(const wchar_t* wstr) {
        const size_t len = wcslen(wstr) + 1;
        append_bytes(wstr, len * sizeof(wchar_t));
    }

    void begin_dialog(short width, short height, const wchar_t* title,
                      const wchar_t* fontName, WORD fontSize) {
        DLGTEMPLATE dlg{};
        dlg.style = DS_SETFONT | DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION |
                    WS_SYSMENU;
        dlg.cdit = 0;
        dlg.x = 0;
        dlg.y = 0;
        dlg.cx = width;
        dlg.cy = height;

        append_bytes(&dlg, sizeof(dlg));
        append_word(0); // 无菜单
        append_word(0); // 默认对话框类
        append_wstring(title);
        append_word(fontSize);
        append_wstring(fontName);
    }

    void add_item(WORD classAtom, DWORD style, short x, short y, short cx, short cy,
                  WORD id, const wchar_t* text) {
        align_dword();

        DLGITEMTEMPLATE item{};
        item.style = WS_CHILD | WS_VISIBLE | style;
        item.dwExtendedStyle = 0;
        item.x = x;
        item.y = y;
        item.cx = cx;
        item.cy = cy;
        item.id = id;

        append_bytes(&item, sizeof(item));
        append_word(0xFFFF);
        append_word(classAtom);
        append_wstring(text);
        append_word(0); // 无附加数据

        auto* hdr = reinterpret_cast<DLGTEMPLATE*>(buf_.data());
        hdr->cdit++;
    }

    const DLGTEMPLATE* data() const {
        return reinterpret_cast<const DLGTEMPLATE*>(buf_.data());
    }

private:
    std::vector<uint8_t> buf_;
};

INT_PTR CALLBACK LanguageDlgProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    try {
        switch (uMsg) {
            case WM_INITDIALOG: {
                apply_dialog_icon(hDlg);
                auto* session = reinterpret_cast<DialogSession*>(lParam);
                ::SetWindowLongPtrW(hDlg, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(session));
                if (!session || !session->locales) return FALSE;
                auto& locales = *session->locales;

                HWND hCombo = ::GetDlgItem(hDlg, IDC_LANG_COMBO);
                const std::string current = read_reg_locale();

                int selected = 0;
                for (size_t i = 0; i < locales.size(); ++i) {
                    ::SendMessageW(hCombo, CB_ADDSTRING, 0,
                                   reinterpret_cast<LPARAM>(locales[i].display_name.c_str()));
                    if (locales[i].id == current) {
                        selected = static_cast<int>(i);
                    }
                }
                // 下拉框关闭态直接显示当前语言，无需用户展开即可确认
                ::SendMessageW(hCombo, CB_SETCURSEL, static_cast<WPARAM>(selected), 0);

                // 无 ID Static 靠初始英文文本锚定，持有 HWND 供后续切换语言时更新
                for (HWND c = ::GetWindow(hDlg, GW_CHILD); c != nullptr;
                     c = ::GetWindow(c, GW_HWNDNEXT)) {
                    wchar_t cls[64]{};
                    ::GetClassNameW(c, cls, 64);
                    if (wcscmp(cls, L"Static") != 0) continue;
                    wchar_t txt[512]{};
                    ::GetWindowTextW(c, txt, 512);
                    const std::wstring w(txt);
                    if (w.rfind(kRestartPart, 0) == 0) {
                        session->hInfo = c;
                    } else if (w == kCurrentLanguageLabel) {
                        session->hLabel = c;
                    }
                }

                // onShow 自动触发一次，按当前语言初始化全部译文
                if (selected >= 0 && static_cast<size_t>(selected) < locales.size()) {
                    apply_locale(hDlg, *session, locales[selected].id);
                }
                return TRUE;
            }

            case WM_COMMAND: {
                auto* session = reinterpret_cast<DialogSession*>(
                    ::GetWindowLongPtrW(hDlg, GWLP_USERDATA));

                // 列表框切换：实时把标题与 Static 同步译成所选语言
                if (HIWORD(wParam) == CBN_SELCHANGE &&
                    LOWORD(wParam) == IDC_LANG_COMBO) {
                    if (session && session->locales) {
                        HWND hCombo = ::GetDlgItem(hDlg, IDC_LANG_COMBO);
                        const int sel = static_cast<int>(
                            ::SendMessageW(hCombo, CB_GETCURSEL, 0, 0));
                        if (sel >= 0 &&
                            static_cast<size_t>(sel) < session->locales->size()) {
                            apply_locale(hDlg, *session,
                                        (*session->locales)[sel].id);
                        }
                    }
                    return TRUE;
                }

                const WORD id = LOWORD(wParam);
                if (id == IDOK) {
                    HWND hCombo = ::GetDlgItem(hDlg, IDC_LANG_COMBO);
                    const int sel = static_cast<int>(
                        ::SendMessageW(hCombo, CB_GETCURSEL, 0, 0));
                    if (session && session->locales && sel >= 0 &&
                        static_cast<size_t>(sel) < session->locales->size()) {
                        write_reg_locale((*session->locales)[sel].id);
                    }
                    ::EndDialog(hDlg, IDOK);
                    return TRUE;
                }
                if (id == IDCANCEL) {
                    ::EndDialog(hDlg, IDCANCEL);
                    return TRUE;
                }
                break;
            }

            default:
                break;
        }
    } catch (...) {
        // 对话框回调边界：异常绝不允许逃逸到 CRT，返回 FALSE 走系统默认处理
        BKI_LOG_ERROR("unhandled exception in language dialog proc, skip");
    }
    return FALSE;
}

} // namespace

void LanguageDialog::show(HINSTANCE hInstance, HWND hParent) {
    ScopedHookGuard guard;

    // 每次打开都重新扫描 locale 目录，运行期间增删语言文件立即生效
    std::vector<LocaleMeta> locales =
        I18nManager::instance().scan_available_locales(get_locale_dir(hInstance));

    // 即使当前语言文件已被删除，列表也要保证至少包含英文与当前语言，
    // 否则下拉框会因找不到当前项而退化显示为第一项（英文）。
    const std::string current = read_reg_locale();
    const bool hasCurrent = std::any_of(locales.begin(), locales.end(),
        [&](const LocaleMeta& m) { return m.id == current; });
    if (!hasCurrent) {
        // 当前语言文件在运行期间被删除：init 已成功加载并缓存其 meta，
        // 直接复用内存中的 display_name，避免退化成裸 id；对用户自行新增的
        // 语言同样成立，无需在代码里维护任何静态名称映射表。
        LocaleMeta placeholder = I18nManager::instance().active_locale_meta();
        placeholder.id = current;
        placeholder.version = L"(file missing)";
        placeholder.author = L"(file missing)";
        locales.push_back(std::move(placeholder));
    }

    DialogSession session;
    session.locales = &locales;
    session.localeDir = get_locale_dir(hInstance);

    DialogTemplateBuilder builder;
    builder.begin_dialog(300, 129, kTitleW, L"MS Shell Dlg", 9);

    // 合并说明（重启说明 + 系统 locale 指引）为单个 Static
    builder.add_item(0x0082, SS_LEFT, 7, 7, 286, 64, 0xFFFF, kInfoText.c_str());

    // 当前语言标签 + 只读下拉框（W 通道，display_name 不被系统代码页损坏；名称本身不翻译）
    builder.add_item(0x0082, SS_LEFT, 7, 72, 286, 8, 0xFFFF, kCurrentLanguageLabel);
    builder.add_item(0x0085,
                     CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP,
                     7, 83, 286, 86, IDC_LANG_COMBO, L"");

    // 操作按钮（标准 ID，自定义模板不自动本地化，保持英文）
    builder.add_item(0x0080, BS_DEFPUSHBUTTON | WS_TABSTOP,
                     187, 108, 50, 14, IDOK, L"OK");
    builder.add_item(0x0080, WS_TABSTOP,
                     243, 108, 50, 14, IDCANCEL, L"Cancel");

    ::DialogBoxIndirectParamW(hInstance, builder.data(), hParent, LanguageDlgProc,
                              reinterpret_cast<LPARAM>(&session));
}

} // namespace bki18n
