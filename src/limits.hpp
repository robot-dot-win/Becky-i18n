// Defines the centralized hardening limits used when loading and validating locale packages.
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

// 产品级加固限额集中定义。
// 所有数值均为当前开发阶段的保守默认值，正式发行前按实际语言包规模再调整。
//
// 约定：
// - 字符串类限额（JSON 字节串）按 UTF-8 字节数计；
// - 正则运行期输入按 UTF-16 字符数计；
// - 任一限额触发即拒绝整个语言包（或单条规则），并回退到 en_US 原生界面。

#include <cstddef>

namespace bki18n::limits {

// 单个 locale JSON 文件最大字节数（当前语言包约 100 KB 量级）
inline constexpr std::size_t kMaxJsonFileBytes = 2u * 1024u * 1024u; // 2 MB

// JSON 结构最大嵌套深度（菜单/控件树实际深度小于 15）
inline constexpr unsigned kMaxNestingDepth = 20;

// 单条 JSON 字符串最大 UTF-8 字节数
inline constexpr std::size_t kMaxStringBytes = 4096;

// 正则 pattern 最大 UTF-8 字节数
inline constexpr std::size_t kMaxRegexPatternBytes = 256;

// 运行期送入正则引擎的最大 UTF-16 字符数，超出则跳过正则匹配
inline constexpr std::size_t kMaxRegexInputChars = 1024;

// 单个数组允许的最大元素数（rules/texts/children/buttons/commands 等）
inline constexpr std::size_t kMaxArrayElements = 512;

// 运行时 ComboBox 实际条目数上限。字体下拉随机器安装的字体数量可达数百项，
// 与数据侧 kMaxArrayElements（只约束语言包内数组）不同；此限额仅用于防御异常控件返回值，
// 真实字体数量远低于此值，不能用 256 限制，否则字体较多的机器上整个下拉会被跳过、不翻译。
inline constexpr int kMaxComboItemsRuntime = 4096;

// locale 目录允许扫描的最大语言包数量
inline constexpr std::size_t kMaxLocaleFiles = 32;

// locale 标识最大长度（白名单 ^[A-Za-z0-9_-]{1,32}$）
inline constexpr std::size_t kMaxLocaleIdLength = 32;

// 日志文件大小上限，超过则在下一次插件启动时截断重建
inline constexpr std::size_t kMaxLogFileBytes = 1u * 1024u * 1024u; // 1 MB

// 正则冒烟测试合成输入的字符数
inline constexpr std::size_t kRegexSmokeTestLength = 256;

// 控件几何调整的像素边界：widen_by（宽度调整，带符号，正=向右加宽、负=向右边界收窄）与
// move_by（整体平移，带符号）均允许 [-此值, 此值]。对话框控件实际调整量均在数十像素内，
// 超出边界的取值视为乱填、在解析时直接忽略（不截断到边界，而是该调整项作废）。
inline constexpr int kMaxGeometryAdjustPixels = 100;

// 控件几何调整后允许的最小窗口宽度（像素）。窄化不得把控件收到此宽度以下，
// 否则控件会消失或不可用；应用时按此值兜底，属于运行时几何安全约束而非数据格式兜底。
inline constexpr int kMinControlWidth = 12;

// ---------------------------------------------------------------------------
// 第三方插件国际化服务（PluginI18nService）安全限额
// ---------------------------------------------------------------------------

// 第三方插件语言包当前支持的 Schema 版本
inline constexpr int kPluginSchemaVersion = 1;

// 允许同时注册的最大第三方插件域数量（同时作为句柄槽位表容量，须 <= 255）
inline constexpr std::size_t kMaxPluginDomains = 64;

// 插件 domain 标识最大长度（白名单 ^[A-Za-z0-9_-]{1,64}$）
inline constexpr std::size_t kMaxPluginDomainLength = 64;

// 插件词条扁平 Key 最大长度（白名单 ^[A-Za-z0-9_.-]{1,128}$）
inline constexpr std::size_t kMaxPluginKeyLength = 128;

// 单个插件语言包 JSON 文件最大 UTF-8 字节数
inline constexpr std::size_t kMaxPluginJsonFileBytes = 1u * 1024u * 1024u; // 1 MB

// 插件语言包 JSON 最大嵌套深度（扁平 Schema 实际深度 <= 2，预留余量防栈溢出）
inline constexpr unsigned kMaxPluginJsonNestingDepth = 4;

// 单个插件域允许加载的最大词条数
inline constexpr std::size_t kMaxPluginEntriesPerDomain = 8192;

} // namespace bki18n::limits
