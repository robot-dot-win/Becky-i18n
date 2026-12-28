[English](Completed_Lists.md) ｜ [简体中文](Completed_Lists.zh-CN.md) ｜ [日本語](Completed_Lists.ja.md)

# 已完成本地化覆盖清单

本文档列出了 **Becky-i18n** 当前已完成并测试通过的界面区域、对话框、消息框、第三方插件 SDK 能力及内置语言包清单。关于项目介绍、部署说明与后续路线图，请参阅 [README](../README.zh-CN.md)。

---

## 常驻主窗口

* ✅ **主窗口（Main Window）**：
  * 系统文件夹目录树及动态根节点。
  * 邮件与配置方案列表视图表头列及单元格内容。
  * 邮件预览区信头标签与待办任务（Agent/Task）控制栏。
  * 邮件内容底部自绘 MIME 页签条。
  * 底部状态栏动态分格信息。
  * 任务视图（Tasks View）相关 UI 元素。
* ✅ **撰写邮件窗口（Compose Window）**：
  * 撰写（Compose）、回复（Reply）、转发（Forward）、预览（Preview）、模板（Template）模式下的标准控件、按钮标签及相关工具提示。
  * 窗口标题的数据驱动正则翻译。
  * **内联 HTML 编辑器工具栏**命令及状态栏提示。
* ✅ **地址簿窗口（Address Book Window）**：
  * 工具栏按钮常驻面文字。
  * 按钮、列表、下拉框与列表视图表头。
  * 底部状态栏分格。

---

## 菜单系统与工具栏

* ✅ 主窗口、撰写窗口（Compose）与地址簿（Address Book）的顶层及多级弹出菜单树。
* ✅ 全局命令池：覆盖固定命令、多变体命令、动态 ID 区间、工具栏悬停提示与状态栏帮助说明。
* ✅ 邮件头字段自绘弹出菜单与撰写窗口优先级自绘菜单。

---

## 对话框

* ✅ **常规设置（General Setup）**：全部 **12 个首选项标签页**及其子控件的完整本地化，包括编辑器页拼写检查语言状态的运行时动态更新。
* ✅ **邮箱设置（Mailbox Setup）**：全部 **5 个配置标签页**及其子控件的完整本地化。
* ✅ **查找 / 邮件查询（Find / Mail Query）**：搜索选项、筛选条件、结果列表表头与动态标题。
* ✅ **标题检索（Headlines Search）**：自绘占位提示文字与悬停提示。
* ✅ **添加到地址簿（Add to Address Book）**、**地址组（Address Group）** 与 **选择地址组（Choosing an Address Group）**：全部标签页、vCard 属性、搜索控件及分组对话框。
* ✅ **模板列表（List Of Templates）**：模板树分类与预览控件。
* ✅ **界面语言选择对话框（UI Language Picker）**：数据驱动的模态对话框，支持所选语言的**实时预览**。
* ✅ **新建邮箱（Creating New Mailbox）**：表单标签、协议指引说明以及编辑框占位提示（cue banner，灰色提示文字）。
* ✅ **压缩文件夹（Folder Compaction）**：压缩模式选项、邮件头清理说明及注意事项。
* ✅ **导入/导出（Import/Export）**：导入与导出格式选项及相关对话框控件。
* ✅ **安装插件（Installing Plug-in）**：插件安装对话框文本及相关控件。
* ✅ **注册提示（Registration Notification）**：共享软件声明、许可说明及订购/注册操作按钮。
* ✅ **用户注册（User Registration）**：注册表单字段、永久隐藏注册码选项及对话框按钮。
* ✅ **关于 Becky!（About Becky!）**：程序版本号行、授权归属、版权声明以及下载/注册信息按钮。
* ✅ **关于 Becky! I18n（About Becky! I18n）**：插件设置/关于对话框（含可点击主页链接的插件信息、当前语言包详情及插件 SDK 摘要）。

---

## 消息框（部分）

* ✅ `"Message from Becky!"` 标题下的确认、警告与操作结果类消息框。
* ✅ 通过正则表达式匹配的动态标题消息框。
* ✅ 当消息框命中标题规则但未命中任何正文规则时，支持标题独立翻译并保留正文原文。

---

## 第三方插件本地化服务（SDK）

* ✅ **纯 C ABI（`include/bk_locale_abi.h`）**：单一版本化导出入口（`BkLocale_GetApi`）、`BkLocaleApiV1` 函数表（`__stdcall`）、“槽位 + 代际”不透明句柄、状态码以及异常防火墙。
* ✅ **轻量 C++20 纯头文件封装（`include/bk_locale.hpp`）**：`bki18n::PluginLocale`，支持 `constexpr` 静态构造、`std::call_once` 懒绑定（仅 `GetModuleHandleW`，绝不调用 `LoadLibrary`）、零拷贝 UTF-16LE 查询以及带自动降级的 `std::vformat` 格式化。
* ✅ **服务核心与 Schema v1**：`DllMain`（`CBeckyAPI::InitAPI()`）宿主准入闸门（`BKC_OnPlugInInfo` 仅保留作幂等标记）、`BKA_GetUILanguage` → 注册表 `Locale` → `en_US` 生效语言判定、独立的 `locale\<domain>\<locale_id>.json` 扁平键值对语言包、注册期双文件叠合加载、严格 UTF-8 → UTF-16LE 转换以及集中式安全限额。

---

## 内置语言数据文件（`locale/*.json`，共 20 种语言）

* `en_US.json` — 英语（English，基线模板）
* `de_DE.json` — 德语（Deutsch）
* `es_ES.json` — 西班牙语（Español）
* `fr_FR.json` — 法语（Français）
* `id_ID.json` — 印尼语（Bahasa Indonesia）
* `it_IT.json` — 意大利语（Italiano）
* `ja_JP.json` — 日语（日本語）
* `ko_KR.json` — 韩语（한국어）
* `ms_MY.json` — 马来语（Bahasa Melayu）
* `nl_NL.json` — 荷兰语（Nederlands）
* `pl_PL.json` — 波兰语（Polski）
* `pt_BR.json` — 巴西葡萄牙语（Português do Brasil）
* `pt_PT.json` — 葡萄牙语（Português）
* `ru_RU.json` — 俄语（Русский）
* `th_TH.json` — 泰语（ไทย）
* `tr_TR.json` — 土耳其语（Türkçe）
* `uk_UA.json` — 乌克兰语（Українська）
* `vi_VN.json` — 越南语（Tiếng Việt）
* `zh_CN.json` — 简体中文
* `zh_TW.json` — 繁体中文
