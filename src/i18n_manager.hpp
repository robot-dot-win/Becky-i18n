//  Declares the core I18nManager class and the locale data structures for menus, controls, and rules.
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
#pragma once

#include <windows.h>
#include <commctrl.h>
#include <string>
#include <string_view>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <optional>
#include <regex>
#include <mutex>
#include <filesystem>
#include <nlohmann/json.hpp>

namespace bki18n {

// 防递归重入哨兵（保护插件内部调用的 Win32 API 不被自身 Hook 二次拦截）
class ScopedHookGuard {
public:
    ScopedHookGuard() noexcept { ++s_depth_; }
    ~ScopedHookGuard() noexcept { --s_depth_; }

    ScopedHookGuard(const ScopedHookGuard&) = delete;
    ScopedHookGuard& operator=(const ScopedHookGuard&) = delete;

    static bool in_hook() noexcept { return s_depth_ > 0; }

private:
    static inline thread_local int s_depth_ = 0;
};

// 语言包元信息（用于 Tools -> UI Language 菜单及 About 窗口展示）
struct LocaleMeta {
    std::string id;             // 例如 "zh_CN"
    std::wstring display_name;  // 例如 L"简体中文 (zh_CN)"
    std::wstring version;       // 例如 L"1.0.0"
    std::wstring author;        // 例如 L"Martin Young"
};

// 树节点插入边界缓存：根身份与图标索引在 TVM_INSERTITEM 返回后记录，
// 供 TVN_GETDISPINFOA 只读查询，避免回调期间向树重发消息
struct TreeItemState {
    bool is_root = false;
    int image_index = -1;
};

// 正则替换规则
struct CompiledRegexRule {
    std::wregex pattern;
    std::wstring replace;
};

// 精确文本映射对
struct TextPair {
    std::string src;
    std::wstring dst;
};

// 菜单命令映射项（以 cmd_id 为唯一索引，支持普通模式、多规则变体模式与正则模式）
struct MenuCommandRule {
    UINT cmd_id{0};
    bool is_regex{false};
    bool as_is{false};
    std::wstring raw_dst_utf16;
    // regex 模式专用替换模板（JSON replace，含 $1 反向引用）；regex 节点不读 dst，与普通译文分离
    std::wstring replace_utf16;
    std::optional<std::wregex> regex_pattern;
    // 多规则固定命令（同 cmd_id 不同措辞，如 57604 Save As... / Save To Folder...）：
    // 按去 & 后的实时 src 在 variants 中选 dst；为空表示单 dst，直接用 raw_dst_utf16。
    std::vector<TextPair> variants;
};

// 状态栏分格规则
struct StatusPaneRule {
    int index{0};
    bool translate{false};
    bool is_regex{false};
    std::string src;
    std::wstring dst;
    std::vector<TextPair> texts;
    std::vector<CompiledRegexRule> regex_rules;
};

// ComboBox 列表项规则
struct ComboItemRule {
    int index{-1};
    std::string src;
    std::wstring dst;
};

// SysListView32 单列单元格内容翻译规则（JSON column_data 元素），以英文列名锚定
struct ColumnDataRule {
    std::string column_name;                  // APP 原始英文列名，列的唯一标识
    bool translate{true};
    bool is_regex{false};                     // mode == "regex"
    std::vector<TextPair> items;              // 精确模式：src/dst
    std::vector<CompiledRegexRule> rules;     // 正则模式：pattern/replace
};

// SysTabControl32 单个页签规则（按 index 定位，rules 内支持同一页签的多文本变体）
struct TabItemRule {
    int index{-1};
    bool translate{false};
    std::vector<TextPair> variants;
};

// 工具栏按钮规则（支持按钮表面文字 src/dst 与悬浮提示 tooltip_src/tooltip_dst）
struct ToolbarButtonRule {
    int cmd_id{0};
    bool translate{false};
    std::string src;
    std::wstring dst;
    std::string tooltip_src;
    std::wstring tooltip_dst;
};

// 菜单树节点规则（支持菜单项文字 src/dst 与状态栏提示 hint_src/hint_dst）
struct MenuNodeRule {
    bool is_popup{false};
    bool is_regex{false};
    bool is_ownerdraw{false};
    bool as_is{false};
    UINT cmd_id{0};
    // 动态命令范围：cmd_id_end > cmd_id 时本节点代表一个动态 ID 区间（如字符集/拨号/插件），
    // 具体子项的翻译由 dynamic_texts 按文本匹配；未在表中的文本保持原文。
    UINT cmd_id_end{0};
    bool translate{false};
    std::string src;
    std::string dst;
    std::wstring raw_dst_utf16;
    std::wstring dst_utf16;
    // regex 模式专用替换模板（JSON replace）；regex 节点不读 dst
    std::wstring replace_utf16;
    std::optional<std::wregex> regex_pattern;
    std::string hint_src;
    std::wstring hint_dst_utf16;
    std::string tooltip_src;
    std::wstring tooltip_dst_utf16;
    // 动态区间或自绘菜单内的文本映射（对应 JSON 的 rules）；存原始译文，access key 在
    // translate_menu_command 命中后按调用上下文（菜单/tooltip）再决定是否套用
    std::vector<TextPair> dynamic_texts;
    // 动态区间 rules 内各子项独立的状态栏提示（hint_src -> hint_dst）；区间节点顶层不再有 hint
    std::vector<TextPair> rule_hints;
    std::vector<MenuNodeRule> children;

    bool is_dynamic_range() const noexcept { return cmd_id_end > cmd_id; }
};

// 控件树节点规则
struct ControlRule {
    std::string class_name;       // 归一化后的类名
    int ctrl_id{0};
    std::string control_subtype;
    std::string active_tab_page;
    // 该控件所属属性页的 tab_page 值（加载后沿控件树由页面节点向子孙传播）。
    // 页面节点自身等于其 active_tab_page；非页面内控件（TabControl、顶层按钮等）为空。
    // 运行时翻译据此与当前活动页比对，把候选收窄到该页，不依赖窗口可见性或数组顺序。
    std::string owner_tab_page;
    bool translate{false};
    bool is_regex{false};
    // 条目级 as_is：命中后无视全局 access key，跳过 apply_access_key_format 原样输出
    bool as_is{false};

    // 普通控件（Button / Static / SysTreeView32 / AfxWnd 12562 等）精确匹配或多文本映射
    std::vector<TextPair> texts;

    // 正则匹配规则（动态文本等）
    std::vector<CompiledRegexRule> regex_rules;

    // SysTreeView32 图标索引白名单
    std::unordered_set<int> image_indices;

    // SysTreeView32 根级动态图标节点文本映射（JSON root_nodes，与 image_indices 并列）。
    // 仅对根级（无父节点）且图标不是通用文件夹图标(5)的节点生效，用于 Mail Query
    // 运行时动态分配图像索引、无法纳入静态 image_indices 的特殊节点（如 Query Result）。
    std::vector<TextPair> root_nodes;

    // 运行期动态绘制文本（DrawTextA 等无独立窗口控件的绘制）正则替换规则（JSON dynamic_data）。
    // 挂在承载该绘制的父对话框/控件节点下；数组非空即生效，不受节点顶层 translate 标志限制
    // （宿主常把该容器标为 translate=false，仅通过 children 翻译真实子控件）。
    std::vector<CompiledRegexRule> dynamic_data;

    // 控件自绘的固定运行期文本（JSON draw_texts，src/dst 精确匹配）：如 Edit 的灰体占位与
    // 悬停 hint。加载时汇总进全局 draw_text_by_src_，绘制拦截按文本精确查表，不依赖绘制 DC 归属。
    std::vector<TextPair> draw_texts;

    // SysHeader32 列名映射 (src_utf8 -> dst_wide)
    std::unordered_map<std::string, std::wstring> header_columns;

    // SysListView32 按列的单元格内容翻译（JSON column_data），以英文列名锚定；
    // 数组非空即生效，不受节点顶层 translate 限制（ListView 本身 translate=false）。
    std::vector<ColumnDataRule> column_data;

    // SysTabControl32 页签名映射 (src_utf8 -> dst_wide)，旧写法
    std::unordered_map<std::string, std::wstring> tab_items;

    // SysTabControl32 按 index 的页签规则（新写法，rules 内支持多文本变体）
    std::vector<TabItemRule> tab_rules;

    // SysTabControl32 逻辑索引 -> 英文页名。仅用于把运行时 TCM_GETCURSEL 索引映射到
    // 对应属性页（按 active_tab_page 字段匹配），不参与文本翻译；不依赖任何数组顺序。
    std::unordered_map<int, std::string> tab_index_names;

    // ToolbarWindow32 按钮映射
    std::vector<ToolbarButtonRule> toolbar_buttons;

    // ComboBox 选项映射
    std::vector<ComboItemRule> combo_items;

    // msctls_statusbar32 分格映射 (pane_index -> StatusPaneRule)
    std::unordered_map<int, StatusPaneRule> status_panes;

    // 控件窗口宽度调整像素数（JSON widen_by），0 表示不调整；正值向右加宽、负值向右边界收窄，
    // 仅改宽度，不动位置与 Z 序
    int widen_by{0};

    // 整体平移像素数（JSON move_by；move 适用对象额外含 Edit）：正值向右、负值向左，
    // 只改位置不改宽度，0 表示不移动。与 widen_by 正交。
    int move_by{0};

    // 子控件树
    std::vector<ControlRule> children;
};

// 普通控件文本翻译结果：text 为译文，as_is 标记命中条目是否要求无视全局 access key 原样输出
struct ControlTextResult {
    std::wstring text;
    bool as_is{false};
};

// 顶级窗口类别：Frame 按 class_name 匹配，Dialog 按 match.title 匹配
enum class WindowKind {
    Frame,
    Dialog
};

// 对话框子控件指纹条目（match.signature）：仅含稳定结构特征，不含任何文本
struct SignatureEntry {
    std::string class_name;  // 归一化类名
    int ctrl_id{0};
};

// 标题规则条目（match.title 数组中的一个元素）：定位与翻译解耦。
// use_in_match（数据键 match）决定是否参与窗口定位；translate 决定是否输出标题译文。
struct TitleRule {
    bool use_in_match{true};
    bool translate{true};
    bool is_regex{false};
    // exact 模式：src 全等 -> dst
    std::string src;
    std::wstring dst;
    // regex 模式：pattern 匹配并按 replace（含捕获组）替换
    std::vector<CompiledRegexRule> regex_rules;
};

// 顶级窗口/对话框规则
struct WindowRule {
    WindowKind kind{WindowKind::Frame};
    std::string window_key;
    std::string class_name;
    std::string sdk_role;

    // 标题规则数组（windows/dialogs 统一，哪怕一条也用数组；定位看 use_in_match，翻译看 translate）
    std::vector<TitleRule> title_rules;
    // 派生标志：是否存在 translate=true 的标题条目，加载后计算，供 hook 快速判断
    bool has_title_translation{false};

    // parent 定位：父/owner 祖先链中须出现的归一化类名，任一命中即通过（OR 语义）；
    // 空数组表示不约束。JSON 中 parent 可写单个字符串或字符串数组。
    std::vector<std::string> parent_classes;
    // 子控件指纹：直接子控件指纹（严格子集包含，额外控件不参与判定）
    std::vector<SignatureEntry> signature;

    // 顶级窗口的子控件树
    std::vector<ControlRule> children;
};

// 消息框内单条正文规则（title 分组下 message 数组元素）：exact 用 src/dst，regex 用 pattern/replace
struct MessageBoxMessageRule {
    bool is_regex{false};
    // exact
    std::string src;
    std::wstring dst;
    // regex
    std::optional<std::wregex> regex;
    std::wstring replace;
};

// 消息框规则（message_boxes 数组中的一条，即一个 title 分组）：先按 title 命中分组，
// 再在 message 数组内顺序匹配，第一条正文命中即返回。标准按钮由 Windows 按系统语言本地化，不在此处理。
struct MessageBoxRule {
    std::string title_src;          // UTF-8：exact 时为锚点，regex 时为 pattern
    std::wstring title_dst;         // exact 标题译文
    bool translate_title{false};
    bool title_is_regex{false};                 // title 模式：true=正则，false=精确
    std::optional<std::wregex> title_regex;     // regex 编译结果
    std::wstring title_replace;                 // regex 替换模板，空=只定位、标题保留原文
    std::vector<MessageBoxMessageRule> messages;
};

class I18nManager {
public:
    static I18nManager& instance();

    // 初始化：扫描 PlugIns\locale\*.json 并加载当前语言包
    void init(HINSTANCE hDll);

    // 当前是否需要执行界面翻译（当启动语言为非 en_US 且成功加载 JSON 时返回 true）
    bool is_active() const noexcept { return active_; }

    // 启动时生效的语言标识（用于 About 窗口展示）
    const std::string& startup_locale_id() const noexcept { return startup_locale_; }

    // 启动时生效的语言元信息（用于 About 窗口展示）
    const LocaleMeta& active_locale_meta() const noexcept { return active_meta_; }

    // 按语义键取 dialog 规则（如本插件自身的 About 对话框）；不存在返回 nullptr
    const WindowRule* find_dialog_by_key(std::string_view key) const;

    // 扫描 locale 目录得到当前可用语言包列表（含 en_US）。每次打开 UI Language 对话框时调用，
    // 不做常驻缓存，因此运行期间增删语言文件可立即生效。
    std::vector<LocaleMeta> scan_available_locales(const std::filesystem::path& localeDir);

    // 根据 meta.access_key 模板（如 "as_is", "$1(&2)$3", "[&2]$1$3"）格式化译文
    std::wstring apply_access_key_format(std::wstring_view rawSrcWide, std::wstring_view rawDstWide) const;

    // 仅这些 Win32 控件类把 '&' 解释为有效助记符（与 inspector rev8 同口径）；GroupBox 的类名也是
    // "Button"。集合封闭，未知类默认 false、不做 caption 加工，避免误剥离。ui 枚举路径与
    // api_hooks 动态 WM_SETTEXT detour 必须共用此判定（#131）。
    static bool supports_caption_access_keys(std::string_view normClass) noexcept;

    // 仅这些 Win32 控件类允许按 widen_by 调整宽度（加宽或收窄；含 Edit 与 ComboBox，GroupBox 类名同为 "Button"）。
    // 集合封闭，未知类即使数据填了 widen_by 也不调整几何。
    static bool supports_widen(std::string_view normClass) noexcept;

    // 仅这些 Win32 控件类允许按 move_by 整体平移，白名单与 widen 一致。
    // 集合封闭，未知类不移动。
    static bool supports_move(std::string_view normClass) noexcept;

    // caption 文本是否含单个助记符 '&'（"&&" 为转义的字面 &，不计入）
    static bool has_mnemonic_amp(std::wstring_view text) noexcept;

    // caption 控件文本写入前的唯一最终化出口（ui 枚举翻译与 A 版控件消息 detour 共用，#131）：
    //  - 非 Button/Static：原样返回 translated.text（Edit/ComboBox 等不施加助记符/标点加工）；
    //  - Button/Static：rawSource 含单 '&' 时先 record_caption_raw（即使条目 as_is 也记录，保持
    //    与枚举路径历史行为一致，供二段兜底）；条目非 as_is 时以未归一实时原文 rawSource（从中提取
    //    助记字母与尾部 ":"/"..."）调 apply_access_key_format，as_is 时译文原样返回。
    // rawSource 必须是写入前的实时控件文本（枚举路径为 GetWindowTextW；A detour 由 ANSI 代码页转宽）。
    std::wstring finalize_caption_text(HWND hWnd,
                                       std::string_view normClass,
                                       std::wstring_view rawSource,
                                       const ControlTextResult& translated);

    // 根据菜单所属窗口句柄，返回该窗口对应的 popup 菜单骨架（rev12 三窗口分桶）；
    // 窗口类无法识别时返回 nullptr（调用方回退到全局 popup 匹配）
    const std::vector<MenuNodeRule>* find_window_popup_tree(HWND hOwner) const;

    // 根据菜单命令 ID 查找翻译（以 cmd_id 为唯一索引，保留原快捷键后缀 \t...）
    std::optional<std::wstring> translate_menu_command(UINT cmdId, std::string_view rawAnsiOrUtf8Text, bool isUtf8 = false) const;

    // rev18：按固定 cmd_id 取自绘命令的 hint 译文（仅 translate=true 且 hint 成对的节点命中），供颜色菜单 DrawTextA 调用
    std::optional<std::wstring> translate_fixed_cmd_hint(UINT cmdId) const;

    // 翻译邮件头自绘弹出菜单 (FromToSubjDate_popup_menu, cmd_id: 1..100) 的左栏标签或前缀行。
    // 入参为 UTF-8 明文（由图元文件离屏重放提取），命中返回完整宽字符译文，未命中返回 nullopt。
    std::optional<std::wstring> translate_ownerdraw_menu_text(std::string_view utf8Text) const;

    // 翻译邮件内容面板底部自绘页签条 (AfxWnd, ctrl_id: 12562) 的页签标题，自动保留序号、MIME 前缀与首尾空格
    std::optional<std::wstring> translate_mail_tab_text(std::string_view rawAnsiText) const;

    // 对 DrawTextA 动态绘制文本应用所属控件规则的 dynamic_data。ANSI 入参先按系统代码页转宽字符，
    // 再顺序做 regex 子串替换（仅改动 pattern 命中的固定标签，保留日期/数字/用户正文）；无变化返回 nullopt。
    std::optional<std::wstring> translate_dynamic_data_text(const std::vector<const ControlRule*>& rules,
                                                             std::string_view rawAnsiText) const;

    // 对 DrawTextA 自绘文本应用所属控件 column_data 的 regex 规则。DrawTextA 不携带列序号，
    // 故遍历该控件所有列的 regex 规则顺序替换；仅处理 regex 列，无变化返回 nullopt。
    std::optional<std::wstring> translate_column_data_drawtext(
        const std::vector<const ControlRule*>& rules,
        std::string_view rawAnsiText) const;

    // 自绘固定文本（draw_texts）精确查找：入参为 UTF-8 明文，命中返回宽字符译文，未命中返回 nullopt
    std::optional<std::wstring> translate_draw_text(std::string_view utf8Text) const;

    // SysListView32 单元格翻译：按英文列名在 column_data 定位列规则，精确模式按 src 匹配、
    // 正则模式顺序 regex 替换；无命中返回 nullopt。
    std::optional<std::wstring> translate_listview_cell(
        const std::vector<const ControlRule*>& rules,
        const std::string& columnName,
        std::wstring_view rawWideText) const;

    // header 列名在翻译下发前，记录逻辑列 index 对应的 APP 原始英文列名；
    // 单元格写入时按逻辑 iSubItem 取回英文原名，避免读到已翻译的列名。
    void remember_header_original_name(HWND hHeader, int colIndex,
                                       const std::string& englishName);
    bool lookup_header_original_name(HWND hHeader, int colIndex,
                                     std::string& out) const;

    // 根据弹出菜单标题查找匹配的菜单树节点
    const MenuNodeRule* find_popup_menu_node(std::string_view baseUtf8Text,
                                             const std::vector<MenuNodeRule>* currentLevelNodes = nullptr) const;

    // 查找工具栏按钮或控件的悬浮提示（Tooltip）翻译
    std::optional<std::wstring> translate_tooltip(UINT cmdId,
                                                  std::string_view rawText,
                                                  bool isUtf8 = false,
                                                  bool allowAlreadyTranslated = false) const;

    // 匹配并绑定顶级窗口规则
    // candidateTitle：WM_SETTEXT 拦截点传入“即将设置的新标题”，使动态标题在设置瞬间即可
    // 参与定位，而非依赖 GetWindowText 读到旧值后再等后续消息；默认 nullptr 走 GetWindowText。
    const WindowRule* find_or_bind_window_rule(HWND hTop,
                                               const std::wstring* candidateTitle = nullptr);

    // 按控件树路径精确查找指定 HWND 对应的控件规则集合（带 HWND 缓存，含空结果负缓存）
    std::vector<const ControlRule*> find_control_rules(HWND hWnd);

    // 窗口销毁通知：仅清除与该 HWND 一一对应的顶级/控件/caption 缓存（精确失效）。
    // 不会因某个顶级窗口销毁而清空跨窗口共享的树节点缓存，避免误伤仍存活的主窗口文件夹树。
    void on_window_destroyed(HWND hWnd);

    // 当前活动属性页状态（以运行时 TabControl HWND 为键，值为数据 tab_page 英文名）。
    // 切换分支在 WM_INITDIALOG / TCN_SELCHANGE 调用 refresh 更新；翻译分支用 get 读取，
    // 把候选控件收窄到该页，不依赖窗口可见性。
    void refresh_active_tab_page(HWND hParent);
    std::string get_active_tab_page(HWND hTab) const;
    HWND get_active_page_hwnd(HWND hTab) const;
    void erase_active_tab_page(HWND hTab);

    // 几何幂等：同一控件的 move/widen 只允许应用一次，避免 WM_INITDIALOG 与 TCN_SELCHANGE
    // 多次整树处理导致重复累加。claim 首次返回 true（执行），之后返回 false（跳过）。
    bool claim_geometry_applied(HWND hWnd);
    void clear_geometry_applied(HWND hWnd);

    // 文件夹树控件自身 WM_NCDESTROY 时调用：该树全部 HTREEITEM 随之失效，
    // 清空以 HTREEITEM 为键的树节点原文/状态缓存；其他窗口（Compose/对话框）销毁不得调用。
    void on_folder_tree_destroyed();

    // caption 控件（Button/Static）原始带 & 文本缓存：首次成功翻译时记录，重译时若实时
    // 文本丢失 & 则用缓存兜底以提取助记符；窗口销毁时清理，避免 HWND 复用与泄漏
    void record_caption_raw(HWND hWnd, std::wstring_view rawText);
    std::optional<std::wstring> get_caption_raw(HWND hWnd) const;
    void erase_caption_raw(HWND hWnd);
    void clear_caption_raw();

    // 使用控件规则集合翻译普通控件文本（Button / Static / GroupBox 等），
    // 同时返回命中条目的 as_is 标记
    std::optional<ControlTextResult> translate_control_text(const std::vector<const ControlRule*>& rules,
                                                            std::string_view utf8Text) const;

    // 使用控件规则翻译表头列名（SysHeader32）
    std::optional<std::wstring> translate_header_column(const std::vector<const ControlRule*>& rules,
                                                        std::string_view utf8ColText) const;

    // 使用控件规则翻译选项卡标题（SysTabControl32）
    std::optional<std::wstring> translate_tab_item(const std::vector<const ControlRule*>& rules,
                                                   int index,
                                                   std::string_view utf8TabText) const;

    // 使用控件规则翻译树视图节点（SysTreeView32，含图标索引校验，支持非正则精确匹配与正则匹配）
    std::optional<std::wstring> translate_tree_item(const std::vector<const ControlRule*>& rules,
                                                    int imageIndex,
                                                    std::wstring_view wideItemText) const;

    // 翻译根级动态图标节点（SysTreeView32）：调用方已确认该节点为根级且图像非通用文件夹
    // 图标(5)，本方法仅在 root_nodes 中做精确文本匹配，不做图像白名单与正则处理
    std::optional<std::wstring> translate_root_item(const std::vector<const ControlRule*>& rules,
                                                    std::wstring_view wideItemText) const;

    // 记录与查询树节点原始英文文本（供 TVM_GETITEMA 还原给 B2.exe）
    void record_tree_item_orig_text(HTREEITEM hItem, std::string_view origText);
    std::optional<std::string> get_tree_item_orig_text(HTREEITEM hItem) const;

    // 插入返回后记录节点根身份与图标；查询不到返回 nullopt，调用方据此放弃本次翻译，
    // 绝不回头发 TVM_* 消息；forget 在 TVN_DELETEITEM 通知时移除该句柄的全部缓存
    void record_tree_item_state(HTREEITEM hItem, bool isRoot, int imageIndex);
    std::optional<TreeItemState> get_tree_item_state(HTREEITEM hItem) const;
    void forget_tree_item(HTREEITEM hItem);
    // 带 TVIF_IMAGE 的回调拿到真实图标时回写：仅当缓存图标仍为无效(-1)时更新，
    // 使后续仅 TVIF_TEXT 的回调也能按真实图标通过 image_indices 闸门
    void update_tree_item_image(HTREEITEM hItem, int imageIndex);

    // 使用控件规则翻译状态栏分格文本（msctls_statusbar32，含 Pane 0 菜单 Hint 匹配）
    std::optional<std::wstring> translate_status_pane(const std::vector<const ControlRule*>& rules,
                                                      int paneIndex,
                                                      std::wstring_view widePaneText) const;

    // 使用控件规则翻译下拉框选项（ComboBox）
    std::optional<std::wstring> translate_combo_item(const std::vector<const ControlRule*>& rules,
                                                     std::string_view utf8ItemText) const;

    // 翻译顶级窗口标题
    std::optional<std::wstring> translate_window_title(const WindowRule& winRule,
                                                       std::wstring_view wideTitle) const;

    // 字符集与类名工具函数
    static std::string normalize_class_name(std::string_view rawClass);
    // 校验 locale 标识是否匹配白名单 ^[A-Za-z0-9_-]{1,32}$（零分配，防路径穿越）
    static bool is_valid_locale_id(std::string_view id) noexcept;
    static std::string wide_to_utf8(std::wstring_view wstr);
    static std::wstring utf8_to_wide(std::string_view u8str);
    static std::string ansi_to_utf8(std::string_view astr);
    static std::wstring ansi_to_wide(std::string_view astr);
    static std::string wide_to_ansi(std::wstring_view wstr);
    static std::string normalize_newlines(std::string_view s);
    static std::string trim_right_copy(std::string_view s);

    // 消息框运行时：按正文在 message_box_rules_ 中找第一条命中（数组顺序），分别给出
    // 正文/标题的可选译文。返回是否命中规则；outMessage/outTitle 仅在该部分需替换时被赋值。
    bool translate_message_box(const std::wstring& srcMessage,
                               const std::wstring* srcTitle,
                               std::optional<std::wstring>& outMessage,
                               std::optional<std::wstring>& outTitle) const;

private:
    I18nManager() = default;

    // 语言包加载结果：不可用（文件缺失/无法打开）与数据错误（语法/结构/限额问题）语义不同，
    // 日志须区分，不能笼统称为 unavailable。
    enum class LocaleLoadStatus {
        Success,
        Unavailable,
        DataError
    };

    LocaleLoadStatus load_locale_json(const std::filesystem::path& jsonPath);

    MenuNodeRule parse_menu_node(const nlohmann::json& j, unsigned depth, bool defaultIsPopup = false) const;
    ControlRule parse_control_node(const nlohmann::json& j, unsigned depth) const;
    // 顶级 Frame/Dialog 节点解析（标题改从 match.title 读取），kind 标明类别
    WindowRule parse_window_rule(const nlohmann::json& j, const std::string& key, WindowKind kind) const;
    // 消息框单条规则解析（match.message 定位 + title/message/button 译文）
    MessageBoxRule parse_message_box_rule(const nlohmann::json& j) const;
    // 多定位器（title/parent/signature，AND）匹配对话框，唯一命中才返回，0 条放行、多条记 error 返回 nullptr
    const WindowRule* match_dialog(HWND hTop,
                                   const std::wstring* candidateTitle = nullptr) const;
    // 单条对话框规则的全部已给定位器是否都满足
    bool dialog_locators_match(HWND hTop, const WindowRule& rule,
                               const std::wstring* candidateTitle = nullptr) const;
    // parent 定位：父/owner 祖先链中是否出现指定类名
    bool parent_chain_has_class(HWND hTop, const std::string& targetClass) const;
    // signature 定位：实际直接子控件与期望指纹是否严格全等
    bool signature_matches(HWND hTop, const std::vector<SignatureEntry>& expected) const;
    // find_control_rules 的实际计算部分（不含缓存）：重建祖先链并沿控件树匹配
    std::vector<const ControlRule*> compute_control_rules(HWND hWnd);
    static void parse_regex_rules(const nlohmann::json& j, std::vector<CompiledRegexRule>& outRules);
    void index_menu_tree_recursive(const std::vector<MenuNodeRule>& nodes);
    void index_control_tree_recursive(const std::vector<ControlRule>& controls);

    bool active_{false};
    std::string startup_locale_{"en_US"};
    LocaleMeta active_meta_{
        "en_US",
        L"English (en_US)",
        L"(Becky! native)",
        L"(Becky! native)"
    };

    // 全局热键格式化配置（如 "as_is", "$1(&2)$3", "[&2]$1$3"）
    bool access_key_as_is_{true};
    std::wstring access_key_pattern_{L"as_is"};

    // Frame 窗口（windows 节点），键为语义名（不参与匹配）；定位靠 frame_by_class_
    std::unordered_map<std::string, WindowRule> windows_;
    // Dialog 对话框（dialogs 节点），键为语义名；定位靠 match.title 遍历匹配
    std::unordered_map<std::string, WindowRule> dialogs_;
    // Frame 内部索引：归一化 class_name -> 规则，加载完成后建立、运行期只读
    std::unordered_map<std::string, const WindowRule*> frame_by_class_;
    // 消息框规则（message_boxes 节点），本版可空
    std::vector<MessageBoxRule> message_box_rules_;

    // rev12：三窗口各自的 popup 菜单骨架（顶层 menus.popups，键为 main_frame/compose/address）
    std::unordered_map<std::string, std::vector<MenuNodeRule>> window_popup_trees_;
    // rev12：全局命令池节点的稳定存储（顶层 menus.commands），dynamic_cmd_ranges_ 指针指向此处
    std::vector<MenuNodeRule> menu_command_nodes_;
    std::unordered_map<UINT, std::vector<MenuCommandRule>> menu_cmd_map_;
    std::vector<const MenuNodeRule*> all_popup_nodes_;
    // 动态命令 ID 区间节点表（数量极少，线性扫描即可）
    std::vector<const MenuNodeRule*> dynamic_cmd_ranges_;
    // 邮件头自绘弹出菜单 (FromToSubjDate_popup_menu) 文本映射表
    std::vector<TextPair> ownerdraw_menu_rules_;
    // 邮件内容面板底部自绘页签条 (AfxWnd, ctrl_id: 12562) 文本映射表
    std::vector<TextPair> mail_tab_rules_;

    // 菜单项状态栏提示 (Menu Hint: hint_src -> hint_dst_wide)
    std::unordered_map<std::string, std::wstring> menu_hint_map_;

    // rev18：固定 cmd_id 自绘命令的 hint 译文（仅收录 translate=true 且 hint 成对的节点）。
    // 供 DrawTextA 在颜色菜单 WM_DRAWITEM 作用域内按 cmd_id 取用；与 menu_hint_map_ 互相独立、受 translate 控制。
    std::unordered_map<UINT, std::wstring> fixed_cmd_hint_by_cmd_id_;

    // 工具栏按钮悬浮提示 (Tooltip: cmd_id / tooltip_src -> tooltip_dst_wide)
    std::unordered_map<UINT, std::vector<TextPair>> tooltip_by_cmd_id_;
    std::unordered_map<std::string, std::wstring> tooltip_by_src_;
    std::unordered_map<std::string, std::wstring> tooltip_by_dst_u8_;

    // 控件自绘固定文本（draw_texts）全局索引：UTF-8 src -> 宽字符 dst，加载后只读
    std::unordered_map<std::string, std::wstring> draw_text_by_src_;

    // 已识别顶级窗口句柄缓存及树节点原始英文名缓存
    mutable std::mutex hwnd_cache_mutex_;
    mutable std::unordered_map<HWND, const WindowRule*> top_window_cache_;
    // HWND -> 控件规则集合缓存；仅缓存确定的非空结果（空结果可能是创建期规则未就绪的
    // 临时状态，不做负缓存以免固化）。指针指向 windows_ 内节点，运行期只读、地址稳定
    mutable std::unordered_map<HWND, std::vector<const ControlRule*>> control_rule_cache_;
    std::unordered_map<HTREEITEM, std::string> tree_item_orig_text_;
    // HTREEITEM -> 插入边界缓存的根身份与图标索引
    std::unordered_map<HTREEITEM, TreeItemState> tree_item_state_;

    // HWND -> caption 控件最近一次成功翻译时的原始带 & 文本（改造四兜底）
    mutable std::mutex caption_raw_mutex_;
    std::unordered_map<HWND, std::wstring> caption_raw_cache_;

    // 运行时 TabControl HWND -> 当前活动页 tab_page 值。切换分支写、翻译分支读，
    // 独立于窗口可见性，故页面首次创建尚未显示时也能正确收敛。
    mutable std::mutex active_tab_mutex_;
    std::unordered_map<HWND, std::string> active_tab_page_;
    // 运行时 TabControl HWND -> 当前活动页 #32770 窗口 HWND。页面层据此精确拒绝非活动页，
    // 避免 class/id 相同的多个页面在节点匹配时被张冠李戴。
    std::unordered_map<HWND, HWND> active_page_hwnd_;
    // 页面 #32770 HWND -> 其 tab_page 名。页面 WM_INITDIALOG 时按当时 curSel 建立，
    // 仅依赖显式索引语义、不依赖窗口可见性，从根本上消除切换瞬间的时序竞争。
    std::unordered_map<HWND, std::string> page_hwnd_to_name_;

    // header HWND -> (逻辑列 index -> APP 原始英文列名)。列名翻译下发前记录，
    // 供单元格写入按逻辑 iSubItem 反查英文列名，不依赖 header 当前显示文本。
    mutable std::mutex header_original_mutex_;
    std::unordered_map<HWND, std::unordered_map<int, std::string>> header_original_names_;

    // 已应用几何调整的控件 HWND 集合，保证 move/widen 对同一控件只执行一次。
    mutable std::mutex geometry_applied_mutex_;
    std::unordered_set<HWND> geometry_applied_;
};

} // namespace bki18n