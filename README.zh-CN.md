[English](README.md) ｜ [简体中文](README.zh-CN.md) ｜ [日本語](README.ja.md)

<div align="center">

# ✉️ Becky-i18n

**Becky! Internet Mail 非侵入式多语言国际化（i18n）与本地化插件**

[![Release: v2.0.1](https://img.shields.io/badge/Release-v2.0.1-2e8b57.svg?style=flat-square)](https://github.com/robot-dot-win/Becky-i18n/releases)
[![License: MIT](https://img.shields.io/badge/license-MIT-806000.svg?style=flat-square)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Win32%20(x86)-404040.svg?style=flat-square)](https://www.rimarts.jp/becky.htm)
[![C++20](https://img.shields.io/badge/std-C%2B%2B20-2b5b84.svg?style=flat-square)](https://en.cppreference.com/w/cpp/20)
[![Sponsor](https://img.shields.io/badge/Sponsor-555555?style=flat-square&logo=githubsponsors)](https://github.com/sponsors/robot-dot-win)
[![Patron](https://img.shields.io/badge/❤%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.zh-CN.md)

</div>

**Becky-i18n**（`locale.dll`）是一款专为 **Becky! Internet Mail** 打造的现代化、非侵入式、数据驱动的国际化（i18n）与本地化插件，同时也是**面向第三方 Becky! 插件的共享进程内本地化服务**。本项目采用 C++20 编写，基于 Becky! 官方插件 SDK、Win32 窗口子类化（Subclassing）、WinEvent 钩子以及窄范围 API 钩子（Detour）技术，在运行期通过外部 UTF-8 JSON 语言包将 Becky! 的用户界面动态翻译为任意语言——**全程无需修改或硬改补丁 `B2.exe` 可执行文件**——同时对外提供纯 C ABI 与轻量化 C++20 SDK，让其他插件也能使用相互隔离的语言文件实现自身界面本地化。

---

## 关于本项目

### 宿主软件：Becky! Internet Mail

由 **RimArts, Inc.** 开发的 **[Becky! Internet Mail](https://www.rimarts.jp/becky.htm)** 是 Windows 平台上一款极具传奇色彩的经典邮件客户端，历经三十多年持续演进，至今依然深受全球资深用户青睐：

* **历经时间检验，持续维护演进**：三十余载久经考验的可靠性，完美兼容最新版本的 Windows 系统。
* **纯正 Windows 原生应用**：基于原生 Win32/MFC 构建，拒绝臃肿的 Web 框架套壳。
* **资源占用极低，响应迅速**：毫秒级启动，内存占用仅为现代邮件客户端的零头，轻松管理数十万封海量邮件。
* **极致的稳定性**：几乎从不出现崩溃的情况。
* **界面经典、简洁、直观**：专注高效办公的无干扰设计与全键盘快捷操作体验。

### 为什么要做 Becky-i18n？

Becky! 内部采用 **ANSI MBCS 编码**，界面字符串全部硬编码在可执行文件中。Becky! 将原生语言资源打包在单一可执行文件中，并允许用户在常规设置（General Setup）中选择原生界面语言。目前仅原生支持**英语**（`en`）与**日语**（`ja`）。长期以来，网络上流传的中文版、法文版、德文版等第三方本地化版本，均通过直接二进制硬改 `B2.exe` 实现——这种方式不仅会破坏原版数字签名、难以跟进官方版本更新，还容易埋下稳定性隐患。与此同时，第三方 Becky! 插件也一直缺乏统一、共享的机制来跟随 Becky! 当前生效的界面语言，往往不得不各自内置解析器，或将字符串耦合进同一个庞大的文件中。

**Becky-i18n** 从根本上同时解决了这两个痛点：

1. **零二进制修改**：严格遵循官方插件机制，以进程内插件（`locale.dll`）形式运行，让你始终使用原汁原味的官方原版 `B2.exe`。
2. **100% 数据驱动**：新增语种或润色译文只需编辑人类可读的 UTF-8 `.json` 语言文件，无需重新编译代码。
3. **深度宿主界面覆盖**：不仅支持标准菜单、工具栏、对话框、常规控件与系统消息框（`message_boxes`），还覆盖复杂的自绘菜单（`ETO_GLYPH_INDEX`）、双缓冲自绘 MIME 页签条（`AfxWnd`）、动态状态栏分格、列表视图单元格内容（`column_data`）、控件自绘固定文本与编辑框占位提示（cue banner，`draw_texts`）以及自绘 GDI 文本（`dynamic_data`），并支持按控件微调几何尺寸与位置（`widen_by` / `move_by`），防止译文被截断。
4. **面向第三方插件的共享本地化服务**：导出轻量的声明式进程内 i18n 服务（`BkLocale_GetApi`），并提供零依赖的 C++20 纯头文件封装（`bk_locale.hpp`）。第三方插件可在 `PlugIns\locale\<domain>\` 下分发独立的扁平键值对 JSON 语言包，自动跟随 Becky! 当前界面语言，并在未安装 `locale.dll` 时平滑降级为插件内置默认文本。

---

## 项目进度与路线图

Becky-i18n 持续积极维护，已可用于日常使用。核心宿主翻译引擎、第三方插件本地化服务（`BkLocale_GetApi` C ABI 与 C++20 SDK）、内存安全防护、菜单系统、三个常驻主窗口、16 个对话框、持续扩充的系统消息框以及 **20 个内置国际语种语言包**均已完成并测试通过。

### 已完成内容

👉 **[已完成本地化覆盖清单（`manual/Completed_Lists.zh-CN.md`）](manual/Completed_Lists.zh-CN.md)**

### 后续计划（To-Do）

* [ ] **其余对话框与消息框**：更多对话框（如“新到邮件”列表、邮件属性、任务管理器等）及更多系统消息框。
* [ ] **帮助文档（Help Documentation）**：本地化用户手册与上下文帮助文档。
* [ ] **更多国际语言数据文件**：持续扩充社区贡献的新语种并完善现有译文。

---

## 快速上手与安装部署（面向最终用户）

### 1. 前提条件：安装 `Becky! Internet Mail`

如果你尚未安装 Becky! Internet Mail，请先从 RimArts 官方网站下载并安装最新官方版本：

* **官方网站下载页**：<https://www.rimarts.jp/becky.htm#download>

> **关于宿主内置语言的说明**：从 Ver.2.85.01 起，用户可在 **Tools → General Setup → Advanced → UI Language**（工具 → 常规设置 → 高级 → 界面语言）中选择 Becky! 原生支持的界面语言（目前为英语和日语）。对于 Becky! 自身界面，`Becky-i18n` 会尊重该设置；当选择了非英语的原生界面语言（例如日语）时，宿主翻译引擎将保持静默不介入。如需使用 `Becky-i18n` 本地化 Becky! 本身，请将 Becky! 的原生界面语言设为**英语**（*若使用 Ver.2.85.01 之前的版本，请安装英文版*）。
>
> **原生本地化界面下的第三方插件服务**：即使宿主翻译引擎处于静默状态（例如在 Ver.2.85.01+ 上将 Becky! 原生界面语言设为日语，或选择了 `en_US`），**第三方插件本地化服务**仍保持激活并自动解析当前生效语言（例如设为日语时解析为 `ja_JP`），让第三方插件能够无缝跟随宿主语言。

### 2. 部署 `Becky-i18n` 插件

1. 从本仓库的 [GitHub Releases](https://github.com/robot-dot-win/Becky-i18n/releases) 页面下载最新的 `Becky-i18n` 发布压缩包。
2. 找到 Becky! 的 **`PlugIns`** 插件目录。根据 Becky! 官方规范，该目录通常位于以下两处之一：
   * `[Becky! 程序安装目录]\PlugIns\`（例如 `C:\Program Files (x86)\RimArts\B2\PlugIns\`），**或**
   * `[Becky! 数据存储目录]\PlugIns\`
3. 将压缩包内的 `locale.dll` 以及包含 `.json` 语言文件的 `locale\` 子文件夹复制到 `PlugIns\` 目录下，最终目录结构如下：

```text
PlugIns\
├── locale.dll          # Becky-i18n 插件程序
└── locale\             # 语言包目录
    ├── en_US.json      # 英语（默认 / 基线模板）
    ├── de_DE.json      # 德语 (Deutsch)
    ├── es_ES.json      # 西班牙语 (Español)
    ├── fr_FR.json      # 法语 (Français)
    ├── id_ID.json      # 印尼语 (Bahasa Indonesia)
    ├── it_IT.json      # 意大利语 (Italiano)
    ├── ja_JP.json      # 日语 (日本語)
    ├── ko_KR.json      # 韩语 (한국어)
    ├── ms_MY.json      # 马来语 (Bahasa Melayu)
    ├── nl_NL.json      # 荷兰语 (Nederlands)
    ├── pl_PL.json      # 波兰语 (Polski)
    ├── pt_BR.json      # 巴西葡萄牙语 (Português do Brasil)
    ├── pt_PT.json      # 葡萄牙语 (Português)
    ├── ru_RU.json      # 俄语 (Русский)
    ├── th_TH.json      # 泰语 (ไทย)
    ├── tr_TR.json      # 土耳其语 (Türkçe)
    ├── uk_UA.json      # 乌克兰语 (Українська)
    ├── vi_VN.json      # 越南语 (Tiếng Việt)
    ├── zh_CN.json      # 简体中文
    ├── zh_TW.json      # 繁体中文
    └── <domain>\       # 可选的第三方插件独立语言包目录
        ├── en_US.json
        └── zh_CN.json
```

> **提示**：首次放入 `locale.dll` 并启动 Becky! 时，软件可能会弹窗询问是否加载新发现的插件 `locale.dll`，请点击 **Yes（是）**。

### 3. 切换界面语言

1. 点击顶部菜单栏的 **Tools → UI Language**（或 **工具 → 界面语言**）打开语言选择对话框，选择你希望使用的语言。切换选项时，对话框会**实时预览**所选语言的效果。
2. 点击 **OK（确定）** 并**重启 Becky!**，使新语言在整个应用程序中生效（包括所有接入 `locale.dll` 的第三方插件）。
   * *技术说明*：点击 **OK** 后，插件会将所选语言标识（如 `zh_CN`）保存在 Windows 注册表 `HKEY_CURRENT_USER\Software\RimArts\B2\Settings` 下的 `Locale` 键值中（`REG_SZ` 类型，默认值为 `en_US`）。为确保界面状态绝对干净稳定，`Becky-i18n` 采用启动时一次性初始化翻译的策略，不在运行中途强行热替换已创建的窗口句柄。

> **⚠️ 关于 Windows 非 Unicode 程序语言（系统区域设置）的重要提示（若菜单或目录树显示为 `"?"`）**：
> 由于 Becky!（`B2.exe`）内部是 ANSI/MBCS 应用程序，部分原生 Win32/MFC 控件依赖当前 Windows 的**非 Unicode 程序的语言**（即系统 ANSI 代码页）。切换语言后，如果你发现菜单或左侧文件夹树变成问号（`"?"`）：
> 1. 打开 Windows **控制面板 → 区域 → 管理** 选项卡。
> 2. 点击 **更改系统区域设置...**，选择与你所选界面语言相匹配的区域/语言。
> 3. 重启计算机即可正常显示。

---

## 语言包编写规范（面向语言翻译贡献者）

为 Becky! 宿主界面添加一门新语言或润色现有译文**不需要任何编程基础**。你只需复制 `PlugIns\locale\` 目录下的 `en_US.json`，重命名为目标语言代码（如 `cs_CZ.json`），然后编辑该 UTF-8 JSON 文件即可。语言文件中省略或未命中的任何界面元素都会自动保留英文原文。

完整的宿主语言包数据结构说明——包括文件命名、内联注释（`__COMMENT__`）、元数据与快捷键助记符（`&`）契约、菜单池（`menus`）、三类顶层界面分区（`windows`、`dialogs`、`message_boxes`）、定位与翻译解耦的标题规则（`match.title`）、对话框定位器（`parent` 与结构指纹 `signature`）、控件文本规则（`texts`、含编辑框 cue banner 的 `draw_texts`、`items`、`column_data`、`dynamic_data`）、支持正则标题与正文的消息框规则、控件几何微调（`widen_by` / `move_by`）以及运行期安全限额——请参阅专门的手册文档：

👉 **[语言包编写规范（`manual/LANG_PACK.zh-CN.md`）](manual/LANG_PACK.zh-CN.md)**

---

## 第三方插件本地化 SDK（面向插件开发者）

如果你正在为 **Becky! Internet Mail** 开发第三方插件，无需自行编写 JSON 解析器、维护独立的语言切换入口，也不必将字符串混入 Becky! 的宿主语言包。`locale.dll` 提供了专为第三方插件设计的**声明式、按域隔离的 i18n 服务**：

* **零隐式耦合**：插件绝不链接 `.lib`，也不调用 `LoadLibrary("locale.dll")`。只需在运行期通过 `GetModuleHandleW` + `GetProcAddress("BkLocale_GetApi")` 探测进程内已加载的 `locale.dll`；若未安装或被禁用，则自动透明回退到内置默认文本。
* **纯 C ABI + 轻量 C++20 封装**：任意语言（C、C++、Rust、Delphi）均可直接引用 `include/bk_locale_abi.h`；C++20 插件还可直接引入 `include/bk_locale.hpp`（`bki18n::PluginLocale`），开箱即得 `constexpr` 静态构造、`std::call_once` 懒绑定、零拷贝 `std::wstring_view` 查询，以及在外部模板格式错误时自动降级的 `std::vformat` 格式化能力。
* **独立的扁平键值对语言包（Schema v1）**：将插件译文存放在 `PlugIns\locale\<domain>\<locale_id>.json`，采用严格一步叠合回退（`<target>` → `en_US` → 代码内置默认值）。

完整开发指南——涵盖架构分层、生效语言判定优先级、宿主准入与生命周期规则、C++20 `PluginLocale` 封装参考、`BkLocaleApiV1` C ABI 参考、插件语言包 Schema v1 规范、运行期安全限额以及集成示例——请参阅专门的 SDK 手册：

👉 **[第三方插件本地化 SDK（`manual/SDK.zh-CN.md`）](manual/SDK.zh-CN.md)**

---

## 技术架构与源码编译（面向开发者）

### 1. 核心架构

由于 Becky! 将界面字符串硬编码在二进制中，且混合使用了标准 Win32 控件、MFC 视图以及自定义 GDI 自绘表面，而第三方插件拥有源码且需要干净的原生接口，`locale.dll` 内部采用共享语言判定、日志与安全加固底座的双引擎隔离架构：

1. **宿主引擎 — SDK 回调、WinEvent 钩子与窗口子类化（`UiTranslator`）**：
   * 挂载 Becky! 导出的 `BKC_On*` 生命周期回调，并安装同线程 `WINEVENT_OUTOFCONTEXT` 的 `SetWinEventHook`（`EVENT_OBJECT_CREATE`），在不内联挂钩对话框创建 API 的前提下绑定常驻主窗口与模态对话框。
   * 通过定位与翻译解耦的 `match.title` 规则、可选的 `parent` 祖先窗口匹配（单类名字符串或 OR 语义数组）以及结构指纹 `signature`，稳定可靠地识别目标对话框。
   * 递归遍历窗口与对话框的 HWND 树并对目标窗口过程进行子类化（Subclassing），实时拦截通知消息，翻译标准控件与列表视图单元格，并按需应用控件几何微调；同时跳过静态条目树的子类化，确保常驻文件夹树保持隔离不受干扰。
   * 同时通过精确文本与正则表达式锚定一致匹配无标识符控件（`65535` / `-1`），默认保持 Windows 标准对话框按钮（ID `1..11`）不翻译，并确保承载内部标识符的控件不被修改。
2. **宿主引擎 — 窄范围 Win32/GDI API 钩子（基于 MinHook 的 `ApiHooks`）**：
   * 自绘邮件头弹出菜单拦截（`ExtTextOutW` + 增强图元文件 `EMF` 离屏预重放）与撰写窗口优先级自绘菜单拦截（`ETO_GLYPH_INDEX`）。
   * 自绘 MIME 页签条拦截；同一 `DrawTextA` / `DrawTextW` 通道还负责翻译控件自绘固定文本（`draw_texts`）、无独立句柄的自绘 GDI 文本（`dynamic_data`）以及自绘虚拟列表视图单元格。
   * 编辑框占位提示（cue banner）拦截（经由 `SendMessageA` 拦截 `EM_SETCUEBANNER`，复用 `draw_texts`），以及面向动态更新的 `Static` 与 `Button` 控件的宽字符 `WM_SETTEXT` 翻译。
   * 系统消息框拦截（`message_boxes`），支持精确匹配与正则表达式标题匹配（精确分组优先）、正文翻译，以及正文未命中时的标题独立翻译。
   * 未命中路径零开销直通与内存安全防护：未命中任何规则的调用均以近零开销直通放行。所有钩子与回调中解引用的指针均经过用户态地址范围校验与 SEH 内存可读性探针保护，确保任何异常绝不逃逸至宿主进程 `B2.exe`。
3. **第三方插件国际化服务（`PluginI18nService`）**：
   * 独立的声明式本地化子系统，仅导出单一版本化 C ABI 入口（`BkLocale_GetApi`，`locale.def` 序号 `@17`）。
   * 由在 `DllMain`（`DLL_PROCESS_ATTACH`）中 `CBeckyAPI::InitAPI()` 成功后置位的宿主准入闸门保护（`BKC_OnPlugInInfo` 仅保留作幂等标记），使 Becky! 之外未经授权的 `LoadLibrary` 调用在加载阶段即失败。
   * 优先探测 `BKA_GetUILanguage()`（Becky! Ver.2.85.01+）判定生效语言（非基准宿主语言优先），否则回退读取注册表 `Locale` 设置，最终默认 `en_US`。
   * 通过固定容量“槽位 + 代际”不透明句柄表（`std::shared_mutex` 并发读）、注册期双文件叠合加载（`en_US.json` + `<target>.json`）以及加载时一次性严格 UTF-8 → UTF-16LE 转换管理各域只读词典（`locale\<domain>\`）。

### 2. 开发环境与第三方依赖

#### 编译器与平台要求

* **操作系统**：Windows 10（或更高版本）。
* **编译器**：**Visual Studio 2022**（或更高版本），需安装 **使用 C++ 的桌面开发** 工作负载（MSVC 工具链）。
* **C++ 标准**：**C++20**（`CMAKE_CXX_STANDARD 20`、`CMAKE_CXX_EXTENSIONS OFF`、`/utf-8 /W3 /permissive- /EHsc`）。
* **目标架构**：**仅限 32 位 x86（`Win32`）**。由于 Becky!（`B2.exe`）是 32 位程序，CMake 会强制检查 `CMAKE_SIZEOF_VOID_P`，若以 64 位配置会直接报错中止。
* **CRT 链接方式**：**静态链接 CRT**（Release 下为 `/MT`，Debug 下为 `/MTd`），确保编译出的 `locale.dll` 在任何 Windows 机器上均可开箱即用，无需额外安装 VC++ 运行库。
* **构建工具**：**CMake ≥ 3.15**

#### 官方 SDK 与第三方库（纯本地离线构建）

`CMakeLists.txt` 构建过程**不会**从网络拉取代码，需提前在本地准备好 **Becky! 官方插件 SDK** 及两个开源库：

1. **Becky! 官方插件 SDK（`Becky-SDK`）**
   * **下载地址**：<https://www.rimarts.jp/becky.htm#download>
   * **所需文件**：`BeckyAPI.cpp` 与 `BeckyApi.h`
2. **nlohmann/json**（现代 C++ 单头文件 JSON 库）
   * **仓库地址**：<https://github.com/nlohmann/json>
3. **MinHook**（轻量级 Windows x86/x64 API 钩子库）
   * **仓库地址**：<https://github.com/TsudaKageyu/minhook>

#### 推荐目录布局

建议将 `Becky-SDK`、`nlohmann/json` 和 `minhook` 放置在与本工程 `Becky-i18n` **同级**的父目录下：

```text
<workspace>/
├── Becky-i18n/          # 本仓库目录
│   ├── CMakeLists.txt   # 顶层 CMake 构建脚本
│   ├── locale.def       # 模块导出符号定义（BKC_On* + BkLocale_GetApi）
│   ├── include/         # 公开 SDK 头文件（bk_locale_abi.h、bk_locale.hpp）
│   ├── res/             # 内嵌图标与资源脚本
│   └── src/             # C++ 源代码目录
├── Becky-SDK/           # Becky! 官方插件 SDK（含 BeckyAPI.cpp 和 BeckyApi.h）
├── nlohmann/
│   └── json/            # git clone https://github.com/nlohmann/json.git
└── minhook/             # git clone https://github.com/TsudaKageyu/minhook.git
```

### 3. 编译 `locale.dll`

#### 方式 A：使用默认的同级目录布局

打开 PowerShell 或命令提示符执行：

```powershell
# 1. 将依赖库克隆到同级目录
git clone https://github.com/nlohmann/json.git nlohmann/json
git clone https://github.com/TsudaKageyu/minhook.git minhook
# （请确保包含 BeckyAPI.cpp 与 BeckyApi.h 的 Becky-SDK/ 也放在同一父目录下）

# 2. 配置并编译 Becky-i18n（必须指定 -A Win32）
cd Becky-i18n
cmake -S . -B build -A Win32
cmake --build build --config Release
```

#### 方式 B：显式指定自定义依赖路径

如果你的 SDK 或第三方库存放在其他位置，可通过 `-D` 参数传入绝对路径：

```powershell
cd Becky-i18n
cmake -S . -B build -A Win32 `
  -DBECKY_SDK_DIR="D:/sdk/Becky-SDK" `
  -DNLOHMANN_JSON_DIR="D:/third_party/json" `
  -DMINHOOK_DIR="D:/third_party/minhook"

cmake --build build --config Release
```

编译完成后，生成的插件文件位于 `build/Release/locale.dll`。

#### 可选：在 DLL 版本资源中追加预发布后缀

正式发布构建将 `BECKY_VERSION_SUFFIX` 留空，主/次/修订版本号直接来自顶层 `project(... VERSION ...)`。如需构建预发布版本，可在配置阶段传入 `-DBECKY_VERSION_SUFFIX=<标识>`，在生成的 DLL 文件版本与 `version.hpp` 中追加 SemVer 预发布后缀（在 PowerShell 中，当参数值包含点号时请用双引号包裹）：

```powershell
cmake -S . -B build -A Win32 "-DBECKY_VERSION_SUFFIX=rc.1"
cmake --build build --config Release
```

上例会在所配置的项目版本号后追加 `-rc.1`（生成 `<major>.<minor>.<patch>-rc.1`），并置位 `VS_FF_PRERELEASE` 标志。

---

## 知识产权、致谢与第三方声明

本项目严格尊重所有原作者及第三方开源项目的知识产权：

1. **Becky! Internet Mail & Becky! Plug-In SDK**
   * **Copyright © RimArts, Inc. All rights reserved** (<https://www.rimarts.jp/>)
   * *Becky! Internet Mail* 是 RimArts, Inc. 的注册商标与专有软件，由乘松知博（Tomohiro Norimatsu）先生开发。
   * `Becky-i18n` 是由社区独立开发的开源插件，与 RimArts, Inc. 不存在任何隶属、赞助或官方背书关系。
2. **JSON for Modern C++ (`nlohmann/json`)**
   * **Copyright © 2013–2026 Niels Lohmann** (<https://github.com/nlohmann/json>)
   * 基于 **MIT License** 授权发布。
3. **MinHook — The Minimalistic x86/x64 API Hooking Library for Windows**
   * **Copyright © 2009–2017 Tsuda Kageyu. All rights reserved** (<https://github.com/TsudaKageyu/minhook>)
   * 基于 **BSD 2-Clause License** 授权发布。
4. **Becky-i18n (`locale.dll` & Language Packs)**
   * **Copyright © 2026 Martin Young & Becky-i18n Contributors**
   * 基于 **MIT License** 授权发布。

---

## 赞赏与支持

🙏 您的赞赏与支持将直接化作推进本项目的动力：[![Patron](https://img.shields.io/badge/❤%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.zh-CN.md)

---

## 开源协议

本项目采用 [MIT License](LICENSE) 开源协议授权。
