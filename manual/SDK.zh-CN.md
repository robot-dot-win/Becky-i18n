[English](SDK.md) ｜ [简体中文](SDK.zh-CN.md) ｜ [日本語](SDK.ja.md)

# 第三方插件本地化 SDK（面向插件开发者）

**Becky-i18n**（`locale.dll`）内置了一套专为第三方 **Becky! Internet Mail** 插件打造的独立、声明式国际化（i18n）服务。只需将两个轻量头文件复制到你的插件工程中，并将扁平键值对 JSON 语言文件放入 `PlugIns\locale\<domain>\`，你的插件即可自动跟随 Becky! 当前生效的界面语言——零隐式 DLL 依赖、插件侧零 JSON 解析，且在未安装 `locale.dll` 时无缝回退。

关于项目概览与最终用户安装说明，请参阅 [README](../README.zh-CN.md)。

---

## 1. 架构与核心设计保证

在 `locale.dll` 内部，**第三方插件国际化服务**（`PluginI18nService`）与**宿主拦截引擎**（通过子类化、WinEvent 钩子与 MinHook 翻译 `B2.exe`）完全独立运行：

| 层级 | 模块 | 职责与边界 |
| :--- | :--- | :--- |
| **公共底座** | Locale Core + Logger + `limits.hpp` | 生效语言判定、宿主准入闸门、诊断日志与运行期安全限额 |
| **宿主引擎** | `I18nManager` + `UiTranslator` + `ApiHooks` | 加载 `PlugIns\locale\<locale>.json` 以本地化 `B2.exe` |
| **插件服务** | `PluginI18nService` | 管理独立的 `PlugIns\locale\<domain>\` 词典、不透明句柄、一次性 UTF-8 → UTF-16LE 加载与只读 O(1) 查表 |
| **对外 SDK** | `include/bk_locale_abi.h` + `include/bk_locale.hpp` | 单一导出 C ABI 入口（`BkLocale_GetApi`）以及零逻辑的 C++20 纯头文件瘦身封装 |

### 面向插件作者的关键保证

* **软依赖与优雅降级**：绝不链接 `.lib`，也绝不调用 `LoadLibrary("locale.dll")`。SDK 仅通过 `GetModuleHandleW(L"locale.dll")` 探测已加载的 `locale.dll`。若 `locale.dll` 缺失或被禁用，你的插件照常运行并直接输出内置兜底文本，不产生任何磁盘 I/O。
* **跨编译器 / 跨语言纯 C ABI**：由于 `locale.dll` 采用 32 位 x86（`Win32`）静态 CRT（`/MT`）编译，所有跨 DLL 调用均通过采用 `__stdcall` 的版本化纯 C 函数表（`BkLocaleApiV1`）完成，禁止任何 C++ 类型或堆内存分配跨越 DLL 边界。
* **纯 Unicode（UTF-16LE）、零拷贝借用**：`locale.dll` 在读盘时一次性将 UTF-8 JSON 字符串转换为 UTF-16LE（`std::wstring`），并返回只读 `const wchar_t*` 指针。`locale.dll` 刻意不做任何 ANSI（`CP_ACP`）转换——调用旧式 Becky! ANSI SDK 接口的插件仅在调用点自行转换。
* **异常防火墙与内存安全**：每个导出的 C ABI 函数都在内部捕获全部异常，并在解引用前校验调用方指针，确保异常绝不逃逸至其他模块。

---

## 2. 部署目录、生效语言判定与回退规则

### 2.1 目录约定

第三方插件语言包统一存放在 `locale.dll` 同级 `locale\` 目录下的对应域子目录中：

```text
<Becky! PlugIns 目录>\
├── locale.dll                  # Becky-i18n 宿主与插件 i18n 服务
├── MailMerge.dll               # 示例第三方插件
└── locale\
    ├── en_US.json              # Becky! 宿主基准语言包
    ├── zh_CN.json              # Becky! 宿主中文语言包
    └── mailmerge\              # "mailmerge" 插件的独立域目录
        ├── en_US.json          # 插件基准语言包
        └── zh_CN.json          # 插件简体中文语言包
```

* `<domain>` 必须符合 `^[A-Za-z0-9_-]{1,64}$`（例如 `mailmerge`、`my-plugin_2`）。
* `<locale_id>.json` 必须符合 `^[A-Za-z0-9_-]{1,32}$`（例如 `en_US.json`、`ja_JP.json`、`zh_CN.json`）。

### 2.2 生效语言判定优先级

`PluginI18nService` 在首次被请求时按严格优先级一次性解析当前生效语言：

1. **宿主原生界面语言（`BKA_GetUILanguage`）**：动态探测 `GetProcAddress(GetModuleHandleA(NULL), "BKA_GetUILanguage")`（适用于 Becky! Ver.2.85.01+，用户可在 **Tools → General Setup → Advanced → UI Language** 中选择 Becky! 原生支持的界面语言）。返回的代码经静态映射表归一化（`"en"` → `"en_US"`，`"ja"` → `"ja_JP"`）。
   * 若 Becky! 返回**非基准**原生语言（例如将 Becky! 原生界面语言设为日语时的 `"ja"`），`active_locale()` 立即解析为 `"ja_JP"`。尽管 Becky-i18n 的宿主拦截引擎在非英语原生界面下保持休眠，但**插件 i18n 服务仍保持激活**，以便第三方插件匹配宿主语言。
2. **注册表设置（`Locale`）**：若 `BKA_GetUILanguage()` 返回基准语言（`"en"`）、返回无法识别/空字符串，或不存在（旧版 Becky!），`PluginI18nService` 将读取 `HKEY_CURRENT_USER\Software\RimArts\B2\Settings\Locale`（通过 **Tools → UI Language** 配置）。
3. **基准默认值**：若注册表项缺失、为空或未通过 `^[A-Za-z0-9_-]{1,32}$` 校验，则默认回退为 `"en_US"`。

> **重要说明（`en_US` 下的行为）**：当生效语言解析为 `en_US` 时，宿主拦截引擎保持休眠，但**插件 i18n 服务仍保持激活**，依然会加载 `locale\<domain>\en_US.json`（仅在文件或键缺失时回退到代码默认值）。这使插件无需重新编译即可在外部润色英文文案。

### 2.3 严格一步回退与双文件叠合加载

`PluginI18nService` 执行**严格一步回退**，不做同语系中间回退（例如 `zh_TW` 直接回退到 `en_US`，不会回退到 `zh_CN`）：

```text
目标语言（<target>.json）  →  基准语言（en_US.json）  →  插件代码默认兜底串
```

在注册域时（**Eager Load**）：

1. 若存在且合法，先加载 `locale\<domain>\en_US.json` 作为基础词典。
2. 若生效语言不是 `en_US`，再加载 `locale\<domain>\<target_locale>.json` 并逐条覆盖到词典中：同名键覆盖 `en_US`，缺失键继承 `en_US`，`<target_locale>.json` 独有的键则自然保留。

---

## 3. 宿主准入闸门与生命周期规则

### 3.1 宿主准入闸门

为防止未经授权的外部进程或私自 `LoadLibrary("locale.dll")` 调用滥用服务，`locale.dll` 实施与 `CBeckyAPI::InitAPI()` 绑定的宿主准入闸门：

* 在 `DllMain(DLL_PROCESS_ATTACH)` 中，`locale.dll` 通过 `CBeckyAPI::InitAPI()` 校验宿主进程（该函数从主进程模块解析 Becky! 导出函数，仅在 `B2.exe` 内成功）。`InitAPI()` 成功后，`locale.dll` 初始化 `PluginI18nService` 并原子置位 `host_admitted` 标志。在 `B2.exe` 之外，`DllMain` 返回 `FALSE`，`LoadLibrary` 会立即失败。
* `BKC_OnPlugInInfo` 仍会幂等地置位 `host_admitted`，但不再是唯一的准入路径（Becky! 在启动时不会对已登记插件再次调用 `BKC_OnPlugInInfo`，包括覆盖升级场景）。
* 若 `host_admitted` 未置位（例如初始化完成前或关闭后），`BkLocale_GetApi()` 返回 `NULL`，`register_domain()` 返回 `BKLOCALE_INVALID_HANDLE` 且状态码为 `BKLOCALE_ERR_NOT_ADMITTED`。

### 3.2 插件加载顺序与懒绑定

Becky! 枚举加载 `PlugIns\` 下各 DLL 的顺序是不确定的——你的插件可能在 `locale.dll` 加载或完成准入**之前**就进入 `DllMain`。

* **严禁**在 `DllMain` 内调用 `BkLocale_GetApi()`、`register_domain()` 或 `PluginLocale` 的任何查询方法。
* 将 `bki18n::PluginLocale` 声明为全局/静态对象（其 `constexpr` 构造函数不执行任何 Win32 或堆操作），让首次调用在安全的 Becky! 回调中（如 `BKC_OnMenuInit`、`BKC_OnStart`、命令处理器或对话框初始化）通过 `std::call_once` 触发线程安全懒绑定。

### 3.3 域注册语义

* **同步急加载（Eager Load）**：`register_domain()` 在注册时（于内部槽位写锁之外）同步读取并解析该域的 JSON 文件。后续 `get_wstr()` / `has_key()` 均为 `std::shared_mutex` 共享锁保护下的纯内存 O(1) 哈希查表。
* **幂等注册**：对已注册的同一域重复调用 `register_domain()` 会返回既有的 `BkLocaleHandle` 及已记录的 `BkLocaleStatus`。去重采用 ASCII 大小写不敏感匹配，与 Windows NTFS 目录语义保持一致。
* **无语言文件时（`BKLOCALE_ERR_NO_FILES`）**：若 `locale\<domain>\` 不存在或不含任何合法 JSON 文件，`register_domain()` 仍会注册一个空词典、返回有效的非零句柄，并将 `*out_status` 设为 `BKLOCALE_ERR_NO_FILES`。后续查词会干净地返回 `NULL`（回退到代码默认值），不会每次调用都重复探测磁盘。

### 3.4 卸载与进程退出安全

* `locale.dll` 刻意**不在** `BKC_OnExit` 中销毁插件词典，确保晚于本回调收尾的其他插件依然可以安全查词。
* **严禁在 `DllMain(DLL_PROCESS_DETACH)` 且 `lpvReserved != NULL`（进程终止）阶段调用 `unregister_domain()` 或 `PluginLocale::release()`**。进程退出时模块卸载顺序未定义，`locale.dll` 可能已先一步反初始化；此时应交由操作系统回收进程内存。
* `bki18n::PluginLocale::~PluginLocale()` 刻意**不**调用 `unregister_domain()`，因此全局/静态 `PluginLocale` 实例在进程退出时绝对安全。
* 仅当你的插件在 Becky! 持续运行期间被显式动态卸载（`lpvReserved == NULL`）时，才可调用 `unregister_domain()` / `release()`。

---

## 4. C++20 插件快速上手（`include/bk_locale.hpp`）

### 4.1 前提条件与集成方式

* **编译器**：C++20 或更高版本（`_MSVC_LANG >= 202002L` 或 `__cplusplus >= 202002L`），32 位 x86（`Win32`）。
* **需复制的文件**：将本仓库中的 `include/bk_locale_abi.h` 与 `include/bk_locale.hpp` 复制到你的插件头文件目录。
* **无需修改链接器**：**不要**为 `locale.dll` 链接任何 `.lib`，也**不要**在插件工程中定义 `BKLOCALE_BUILDING_DLL`。

### 4.2 `bki18n::PluginLocale` 参考

所有查询方法均为 `const`、线程安全（`std::call_once` 懒绑定）且 `noexcept`（`format()` 除外，因其会构造 `std::wstring`，但内部会捕获 `std::format_error`）：

| 方法 | 返回类型 | 行为说明 |
| :--- | :--- | :--- |
| `explicit constexpr PluginLocale(const char* domain)` | — | 保存具有静态生命周期的 ASCII 域指针（`^[A-Za-z0-9_-]{1,64}$`）。在 `DllMain` 中零运行期开销。 |
| `is_available()` | `bool` | 触发懒绑定；若已找到并准入 `locale.dll` 且获得有效句柄则返回 `true`（注意：`status()` 为 `BKLOCALE_ERR_NO_FILES` 时同样返回 `true`）。 |
| `status()` | `BkLocaleStatus` | 触发懒绑定并返回注册状态（`BKLOCALE_OK`、`BKLOCALE_ERR_NO_FILES`、`BKLOCALE_ERR_NOT_ADMITTED` 等）。 |
| `active_locale()` | `const char*` | 返回当前生效语言标识（如 `"zh_CN"`、`"ja_JP"`、`"en_US"`）；若 `locale.dll` 不可用则返回 `"en_US"`。 |
| `get(const char* key, const wchar_t* fallback)` | `const wchar_t*` | 返回由 `locale.dll` 拥有的以 `\0` 结尾的 UTF-16LE 字符串；不可用或键缺失时原样返回 `fallback`（若 `fallback == nullptr` 则返回 `L""`）。 |
| `view(const char* key, std::wstring_view fallback)` | `std::wstring_view` | 使用 `get_wstr()` 返回的精确长度实现 O(1) 查询；不可用或键缺失时返回 `fallback`。 |
| `has(const char* key)` | `bool` | 若 `key` 存在于已加载的域词典中则返回 `true`，否则返回 `false`。 |
| `format(const char* key, std::wstring_view fallback, Args&&... args)` | `std::wstring` | 使用 C++20 `std::vformat` 格式化本地化模板。若 `locale.dll` 不可用、`key` 缺失或外部译文模板格式错误（`std::format_error`），则自动回退格式化 `fallback`（若 `fallback` 自身也失败则返回原始 `fallback`）。 |
| `release()` | `void` | 仅用于运行期动态卸载场景的可选手工释放。**严禁**在 `DllMain(DLL_PROCESS_DETACH)` 且 `lpvReserved != nullptr` 时调用。 |

### 4.3 完整 C++20 示例（MailMerge 插件）

```cpp
#include "bk_locale.hpp"

// 全局静态实例：constexpr 构造，DllMain 零开销。
static bki18n::PluginLocale g_i18n("mailmerge");

// 插件自备的 ANSI 转换（仅用于调用旧式 Becky! ANSI SDK 接口）。
static std::string wide_to_acp(std::wstring_view ws) {
    if (ws.empty()) return {};
    int len = ::WideCharToMultiByte(
        CP_ACP, 0, ws.data(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    std::string out(len > 0 ? static_cast<std::size_t>(len) : 0, '\0');
    if (len > 0) {
        ::WideCharToMultiByte(
            CP_ACP, 0, ws.data(), static_cast<int>(ws.size()), out.data(), len, nullptr, nullptr);
    }
    return out;
}

// 1. BKC_OnMenuInit：首次查词触发懒绑定与词典同步加载。
int WINAPI BKC_OnMenuInit(HWND hWnd, HMENU hMenu, int nType) {
    if (nType == BKC_MENU_MAIN) {
        std::string hint  = wide_to_acp(g_i18n.view(
            "menu.tools.mail_merge.hint", L"Create and send personalized batch emails"));
        std::string label = wide_to_acp(g_i18n.view(
            "menu.tools.mail_merge", L"&Mail Merge..."));
        UINT cmdId = bka.RegisterCommand(hint.c_str(), nType, OnMailMergeCmd);
        ::AppendMenuA(::GetSubMenu(hMenu, 4), MF_STRING, cmdId, label.c_str());
    }
    return 0;
}

// 2. 原生 Unicode 对话框与 C++20 std::format 动态状态文本。
void UpdateSendStatus(HWND hDlg, int sent, int total, std::wstring_view addr) {
    ::SetWindowTextW(hDlg, g_i18n.get("dialog.main.title", L"Mail Merge"));
    std::wstring status = g_i18n.format(
        "status.sending_progress",
        L"Generating message {0} of {1} for {2}...",
        sent, total, addr
    );
    ::SetDlgItemTextW(hDlg, IDC_STATUS_LABEL, status.c_str());
}
```

---

## 5. 纯 C ABI 参考（`include/bk_locale_abi.h`）

使用 **C**、C++20 之前的 **C++**、**Rust**、**Delphi** 或其他支持 Win32 调用约定的语言编写的插件，可直接引用 `include/bk_locale_abi.h`。

### 5.1 导出符号与探测协议

`locale.dll` 仅导出单一 C ABI 函数（`locale.def` 序号 `@17`）：

```c
#define BKLOCALE_ABI_VERSION_1  ((uint32_t)1u)
#define BKLOCALE_INVALID_HANDLE ((BkLocaleHandle)0u)
#define BKLOCALE_GET_API_SYMBOL "BkLocale_GetApi"

typedef const BkLocaleApiV1* (BKLOCALE_CALL* PFN_BkLocale_GetApi)(uint32_t abi_version);
```

* **调用约定**：`BKLOCALE_CALL` 在 Win32 下展开为 `__stdcall`（与 `WINAPI` 一致）。
* **`BKLOCALE_BUILDING_DLL` 保护宏**：仅在定义了 `BKLOCALE_BUILDING_DLL`（`locale.dll` 自身 CMake 目标私有）时才声明 `BkLocale_GetApi` 原型，防止第三方插件误产生隐式导入依赖。
* **标准探测流程**：
  1. 调用 `GetModuleHandleW(L"locale.dll")`（**严禁**调用 `LoadLibrary`）。若返回 `NULL`，则进入回退模式。
  2. 调用 `GetProcAddress(hMod, "BkLocale_GetApi")`。若返回 `NULL`，则进入回退模式。
  3. 调用 `get_api(BKLOCALE_ABI_VERSION_1)`。若返回 `NULL`（未准入或 ABI 版本不支持），则进入回退模式。
  4. 校验 `api->abi_version == BKLOCALE_ABI_VERSION_1` 且 `api->struct_size >= sizeof(BkLocaleApiV1)`。

### 5.2 句柄与状态码

* **`BkLocaleHandle`**（`typedef uint32_t BkLocaleHandle`）：32 位不透明句柄，低 8 位为槽位索引、高 24 位为代际号（`0` 表示 `BKLOCALE_INVALID_HANDLE`）。切勿将句柄强转或当作指针使用。调用 `unregister_domain()` 后的过期句柄会安全触发代际校验失败，不会导致悬空指针读取。
* **`BkLocaleStatus`**：

| 枚举值 | 数值 | 含义 |
| :--- | :---: | :--- |
| `BKLOCALE_OK` | `0` | 域注册成功，且至少加载了一个合法语言文件（`en_US.json` 和/或 `<target>.json`）。 |
| `BKLOCALE_ERR_NOT_ADMITTED` | `1` | `locale.dll` 尚未通过宿主准入（在 `PluginLocale` 中也用于表示未找到 `locale.dll`）。 |
| `BKLOCALE_ERR_INVALID_ARG` | `2` | `domain` 为 `NULL`、不可读、为空或不符合 `^[A-Za-z0-9_-]{1,64}$`。 |
| `BKLOCALE_ERR_LIMIT` | `3` | 已达到最大同时注册插件域数量上限（`64`）。 |
| `BKLOCALE_ERR_NO_FILES` | `4` | 域已注册（返回**有效的非零句柄**与空词典），但 `locale\<domain>\` 下未找到任何合法 JSON 文件。 |

### 5.3 `BkLocaleApiV1` 函数表

```c
typedef struct BkLocaleApiV1 {
    uint32_t abi_version; /* 恒为 BKLOCALE_ABI_VERSION_1 */
    uint32_t struct_size; /* 恒为 sizeof(BkLocaleApiV1) */

    const char*    (BKLOCALE_CALL* get_active_locale)(void);
    BkLocaleHandle (BKLOCALE_CALL* register_domain)(const char* domain, BkLocaleStatus* out_status);
    void           (BKLOCALE_CALL* unregister_domain)(BkLocaleHandle handle);
    const wchar_t* (BKLOCALE_CALL* get_wstr)(BkLocaleHandle handle, const char* key, uint32_t* out_len);
    int            (BKLOCALE_CALL* has_key)(BkLocaleHandle handle, const char* key);
} BkLocaleApiV1;
```

* **`get_active_locale()`**：返回以 `\0` 结尾的 ASCII 语言标识（如 `"zh_CN"`、`"ja_JP"`、`"en_US"`）。静态生命周期，切勿释放。未准入时返回 `"en_US"`。
* **`register_domain(domain, out_status)`**：校验 `domain`（`^[A-Za-z0-9_-]{1,64}$`），按需解析生效语言，同步加载并叠合 `en_US.json` 与 `<target>.json`，返回 `BkLocaleHandle`（失败返回 `BKLOCALE_INVALID_HANDLE`）。`out_status` 可选（允许传 `NULL`）。线程安全且幂等。
* **`unregister_domain(handle)`**：推进槽位代际号并释放域词典。传入 `BKLOCALE_INVALID_HANDLE` 或已释放句柄时为空操作。**严禁**在 `DllMain(DLL_PROCESS_DETACH)` 且 `lpvReserved != NULL` 时调用。
* **`get_wstr(handle, key, out_len)`**：按扁平 ASCII 键查询以 `\0` 结尾的 UTF-16LE 字符串。句柄无效/过期、`key` 为空或超长、或键不存在时返回 `NULL`。若 `out_len` 非 `NULL`，则写入不含末尾空字符的 `wchar_t` 长度（未命中写 `0`）。返回指针为只读，由 `locale.dll` 拥有，在调用 `unregister_domain(handle)` 前恒有效。
* **`has_key(handle, key)`**：若 `key` 存在于域词典中返回 `1`，否则返回 `0`。

### 5.4 最小纯 C 示例

```c
#include <windows.h>
#include "bk_locale_abi.h"

static const BkLocaleApiV1* g_api = NULL;
static BkLocaleHandle g_handle = BKLOCALE_INVALID_HANDLE;

void InitMyPluginI18n(void) {
    HMODULE hMod = GetModuleHandleW(L"locale.dll");
    if (!hMod) return;

    PFN_BkLocale_GetApi pfn = (PFN_BkLocale_GetApi)GetProcAddress(hMod, BKLOCALE_GET_API_SYMBOL);
    if (!pfn) return;

    const BkLocaleApiV1* api = pfn(BKLOCALE_ABI_VERSION_1);
    if (!api || api->abi_version != BKLOCALE_ABI_VERSION_1 || api->struct_size < sizeof(BkLocaleApiV1)) {
        return;
    }

    BkLocaleStatus st = BKLOCALE_ERR_NOT_ADMITTED;
    BkLocaleHandle h = api->register_domain("mailmerge", &st);
    if (h != BKLOCALE_INVALID_HANDLE) {
        g_api = api;
        g_handle = h;
    }
}

const wchar_t* Tr(const char* key, const wchar_t* fallback) {
    if (g_api && g_handle != BKLOCALE_INVALID_HANDLE) {
        const wchar_t* s = g_api->get_wstr(g_handle, key, NULL);
        if (s) return s;
    }
    return fallback;
}
```

---

## 6. 插件语言包规范（Schema v1）

与 Becky! 宿主语言包（用于建模 Win32 控件树与钩子）不同，第三方插件语言包采用**极简的扁平键值对 JSON 结构**。

### 6.1 文件格式与编码

* **路径**：`<locale.dll 所在目录>\locale\<domain>\<locale_id>.json`
* **编码**：**无 BOM 的 UTF-8**（带 UTF-8 BOM `0xEF 0xBB 0xBF` 的文件将被拒绝）。
* **顶层结构**：必须为包含 `"meta"` 与 `"strings"` 的 JSON 对象。JSON 最大嵌套深度为 `4`。

### 6.2 `meta` 节

| 字段 | 必填 | 类型 | 校验与行为 |
| :--- | :---: | :--- | :--- |
| `schema_version` | 是 | `integer` | 必须等于 `1`（拒绝布尔值）。不匹配将拒绝整个文件。 |
| `domain` | 可选 | `string` | 若填写，必须与注册时的 `domain` **严格区分大小写完全一致**。不匹配将拒绝整个文件（防止误放其他插件语言包）。 |
| `locale` | 可选 | `string` | 说明性语言标识。若与文件名中的 `<locale_id>` 不一致，仅记录警告日志，不阻断加载。 |
| `name` | 可选 | `string` | 便于阅读的语言显示名（例如 `"English (en_US)"`、`"简体中文 (zh_CN)"`）。 |
| `version` | 可选 | `string` | 插件语言包版本字符串。 |
| `author` | 可选 | `string` | 作者或译者署名信息。 |

### 6.3 `strings` 节

* **扁平点分键**：键名必须符合 `^[A-Za-z0-9_.-]{1,128}$`（如 `"menu.tools.mail_merge"`、`"dialog.main.title"`、`"error.file_open_failed"`）。不支持嵌套对象、数组与复数语法块。
* **注释键**：所有以 `"__"` 开头的键（如 `"__COMMENT__"`、`"__COMMENT_MENU__"`、`"__COMMENT_DIALOG__"`）都会被加载器静默忽略。
* **值**：必须为非空、合法的 UTF-8 字符串，单条上限 `4096` 个 UTF-8 字节。
* **占位符**：统一使用 C++20 `std::format` 语法（`{0}`、`{1}`、`{2}` 等）。强烈建议使用显式位置索引，以便译者按目标语言语序自由调整参数顺序（参见下文 `status.sending_progress` 示例）。
* **快捷键助记符（`&`）**：直接在译文中书写 Win32 助记符 `&`（如英文 `"&Mail Merge..."`、中文 `"邮件合并(&M)..."`）。与宿主语言包不同，此处不执行 `meta.access_key` 模板后处理。

### 6.4 校验与容错规则

* **整包拒绝**（回退到 `en_US.json` 或代码默认值，并记录警告日志）：
  * 文件大小为 `0` 或超过 `1 MB`。
  * 文件包含 UTF-8 BOM。
  * JSON 嵌套深度超过 `4` 或 JSON 语法错误。
  * 缺少 `"meta"` 或 `"strings"` 对象、缺少或不支持 `meta.schema_version != 1`，或 `meta.domain` 不匹配。
* **单条跳过**（同文件内其余合法词条正常加载，并记录警告日志）：
  * 键名不符合 `^[A-Za-z0-9_.-]{1,128}$`。
  * 值不是字符串、为空、超过 `4096` 个 UTF-8 字节，或包含非法 UTF-8 字节序列（`MB_ERR_INVALID_CHARS`）。
  * 达到单域词条总数上限（`8192` 个唯一键；叠合加载时覆盖既有基线键不计入新增）。

### 6.5 示例语言包

**`PlugIns\locale\mailmerge\en_US.json`**

```json
{
  "meta": {
    "schema_version": 1,
    "domain": "mailmerge",
    "locale": "en_US",
    "name": "English (en_US)",
    "version": "1.0.0",
    "author": "Martin Young"
  },
  "strings": {
    "__COMMENT_MENU__": "Becky! main & compose menu entries",
    "menu.tools.mail_merge": "&Mail Merge...",
    "menu.tools.mail_merge.hint": "Create and send personalized batch emails from a data source",
    "menu.compose.insert_field": "Insert Merge &Field",

    "__COMMENT_DIALOG__": "Main Mail Merge dialog",
    "dialog.main.title": "Mail Merge",
    "dialog.main.btn_start": "&Start Merge",
    "dialog.main.btn_cancel": "Cancel",

    "__COMMENT_STATUS__": "Runtime status & prompts (C++20 std::format placeholders)",
    "status.records_loaded": "Loaded {0} records ({1} columns).",
    "status.sending_progress": "Generating message {0} of {1} for {2}...",
    "status.completed": "Mail Merge completed: {0} succeeded, {1} failed.",

    "__COMMENT_ERROR__": "Validation & error messages",
    "error.file_open_failed": "Failed to open data source file:\n{0}",
    "confirm.cancel_merge": "Mail Merge is still running ({0}/{1} processed). Stop now?"
  }
}
```

**`PlugIns\locale\mailmerge\zh_CN.json`**

```json
{
  "meta": {
    "schema_version": 1,
    "domain": "mailmerge",
    "locale": "zh_CN",
    "name": "简体中文 (zh_CN)",
    "version": "1.0.0",
    "author": "Martin Young"
  },
  "strings": {
    "__COMMENT_MENU__": "Becky! 主窗口与撰写窗口菜单项",
    "menu.tools.mail_merge": "邮件合并(&M)...",
    "menu.tools.mail_merge.hint": "从数据源批量生成并发送个性化邮件",
    "menu.compose.insert_field": "插入合并字段(&F)",

    "__COMMENT_DIALOG__": "邮件合并主对话框",
    "dialog.main.title": "邮件合并",
    "dialog.main.btn_start": "开始合并(&S)",
    "dialog.main.btn_cancel": "取消",

    "__COMMENT_STATUS__": "运行状态与提示（C++20 std::format 占位符）",
    "status.records_loaded": "已加载 {0} 条记录（共 {1} 列）。",
    "status.sending_progress": "正在为 {2} 生成第 {0} / {1} 封邮件...",
    "status.completed": "邮件合并完成：成功 {0} 封，失败 {1} 封。",

    "__COMMENT_ERROR__": "校验与错误提示",
    "error.file_open_failed": "无法打开数据源文件：\n{0}",
    "confirm.cancel_merge": "邮件合并仍在进行中（已处理 {0}/{1}），确定要停止吗？"
  }
}
```

---

## 7. 运行期安全限额

第三方插件服务的全部限额均集中定义在 `src/limits.hpp` 中：

| 约束 | 上限值 | 说明 |
| :--- | :--- | :--- |
| Schema 版本（`kPluginSchemaVersion`） | `1` | 当前支持的 `meta.schema_version` 整数值。 |
| 注册域数量（`kMaxPluginDomains`） | `64` | 允许同时注册的最大第三方插件域数量（槽位表容量）。 |
| 域标识长度（`kMaxPluginDomainLength`） | `64` 字符 | `domain` 最大长度（`^[A-Za-z0-9_-]{1,64}$`）。 |
| 扁平键长度（`kMaxPluginKeyLength`） | `128` 字符 | `strings` 键名最大长度（`^[A-Za-z0-9_.-]{1,128}$`）。 |
| 插件 JSON 文件大小（`kMaxPluginJsonFileBytes`） | `1 MB` | 单个插件 `.json` 文件的最大 UTF-8 字节数。 |
| JSON 嵌套深度（`kMaxPluginJsonNestingDepth`） | `4` | 插件 JSON 文件的对象/数组最大嵌套层数。 |
| 单域词条数（`kMaxPluginEntriesPerDomain`） | `8192` | 单个已注册域允许存储的最大唯一键数。 |
| 单条值长度（`kMaxStringBytes`） | `4096` 字节 | 单条译文字符串的最大 UTF-8 字节长度。 |
| 语言标识长度（`kMaxLocaleIdLength`） | `32` 字符 | `<locale_id>` 最大长度（`^[A-Za-z0-9_-]{1,32}$`）。 |

---

## 8. 集成验收清单

在发布已接入 `locale.dll` 的第三方插件前，建议逐项验证以下场景：

1. **无 `locale.dll` 优雅降级**：移除或禁用 `locale.dll` 后启动 Becky!。插件必须正常启动、显示全部内置兜底文本，且不产生任何磁盘 I/O 或崩溃。
2. **宿主准入闸门**：从外部非 Becky! 可执行文件调用 `LoadLibraryW(L"locale.dll")` 必须失败（因 `DllMain` 中 `CBeckyAPI::InitAPI()` 失败并返回 `FALSE` 而返回 `NULL`），从而阻止访问 `BkLocale_GetApi(1)`。
3. **宿主原生语言优先**：在 Becky! Ver.2.85.01+ 中将原生界面语言设为日语（**Tools → General Setup → Advanced → UI Language**），`active_locale()` 必须返回 `"ja_JP"` 并加载 `locale\<domain>\ja_JP.json`（缺失项按 `en_US.json` → 代码默认值一步回退）。
4. **注册表语言切换**：将 Becky! 原生界面语言设为英语，通过 **Tools → UI Language** 切换至其他语言（如 `zh_CN`）并重启 Becky!。确认 `active_locale()` 返回 `"zh_CN"`，覆盖键正确翻译，缺失键回退 `en_US.json`，且目标语言独有键得以保留。
5. **畸形格式串容错**：临时破坏外部 `.json` 语言包中的 `{0}` 占位符（例如改为 `{99}` 或未闭合的 `{`）。确认 `PluginLocale::format()` 捕获 `std::format_error` 并干净地渲染内置 `fallback` 模板。
6. **导出表检查（构建 `locale.dll` 时）**：运行 `dumpbin /EXPORTS build\Release\locale.dll`，确认导出表中包含原有 16 个 `BKC_On*` 回调以及 `BkLocale_GetApi`（`@17`）。
