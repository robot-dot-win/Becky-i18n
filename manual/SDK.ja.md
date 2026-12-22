[English](SDK.md) ｜ [简体中文](SDK.zh-CN.md) ｜ [日本語](SDK.ja.md)

# サードパーティプラグイン向けローカライズ SDK（プラグイン開発者向け）

**Becky-i18n**（`locale.dll`）には、サードパーティ製 **Becky! Internet Mail** プラグイン向けに設計された独立した宣言型多言語化（i18n）サービスが含まれています。2 つの軽量ヘッダファイルをプラグインプロジェクトにコピーし、フラットな Key-Value 形式の JSON 言語ファイルを `PlugIns\locale\<domain>\` に配置するだけで、プラグインは Becky! の有効な UI 言語に自動で追従します。暗黙の DLL 依存ゼロ、プラグイン側の JSON パース処理ゼロ、さらに `locale.dll` が未インストールの場合でもシームレスにフォールバックします。

プロジェクト概要および一般ユーザー向けのインストール手順については、[README](../README.ja.md) をご覧ください。

---

## 1. アーキテクチャと主要な設計保証

`locale.dll` 内部では、**サードパーティプラグイン i18n サービス**（`PluginI18nService`）と**ホストパッチエンジン**（サブクラス化、WinEvent フック、MinHook により `B2.exe` を翻訳）が完全に独立して動作します：

| レイヤー | モジュール | 責務 |
| :--- | :--- | :--- |
| **共通基盤** | Locale Core + Logger + `limits.hpp` | 有効言語の解決、ホスト承認ゲート、診断ログ、および実行時の安全制限 |
| **ホストエンジン** | `I18nManager` + `UiTranslator` + `ApiHooks` | `PlugIns\locale\<locale>.json` を読み込み `B2.exe` をローカライズ |
| **プラグインサービス** | `PluginI18nService` | 独立した `PlugIns\locale\<domain>\` 辞書、不透明ハンドル、1 回限りの UTF-8 → UTF-16LE 読み込み、および読み取り専用 O(1) 参照を管理 |
| **公開 SDK** | `include/bk_locale_abi.h` + `include/bk_locale.hpp` | 単一のエクスポート C ABI エントリポイント（`BkLocale_GetApi`）とロジックを持たない軽量 C++20 ヘッダオンリーラッパー |

### プラグイン作成者向けの主な保証

* **ソフト依存とグレースフルデグラデーション**：`.lib` をリンクせず、`LoadLibrary("locale.dll")` も決して呼び出さないでください。SDK は `GetModuleHandleW(L"locale.dll")` で読み込み済みの `locale.dll` のみを検出します。`locale.dll` が存在しないか無効な場合、プラグインはディスク I/O を一切行わずに通常どおり動作し、内蔵のフォールバック文字列を出力します。
* **クロスコンパイラ／クロス言語対応の純粋な C ABI**：`locale.dll` は 32-bit x86（`Win32`）の静的 CRT（`/MT`）でコンパイルされているため、DLL 境界を越える呼び出しはすべて `__stdcall` を使用するバージョン管理された純粋な C 関数テーブル（`BkLocaleApiV1`）経由で行われます。C++ の型やヒープ割り当ては DLL 境界を越えません。
* **純粋な Unicode（UTF-16LE）・ゼロコピー借用**：`locale.dll` は読み込み時に 1 回だけ UTF-8 JSON 文字列を UTF-16LE（`std::wstring`）へ変換し、読み取り専用の `const wchar_t*` ポインタを返します。`locale.dll` は意図的に ANSI（`CP_ACP`）変換を行いません。旧式の Becky! ANSI SDK API を呼び出す側でのみ変換してください。
* **例外ファイアウォールとメモリ安全性**：エクスポートされたすべての C ABI 関数は内部で全例外を捕捉し、デリファレンス前に呼び出し元ポインタを検証するため、例外がモジュール境界を越えることはありません。

---

## 2. 配置レイアウト・有効言語の解決・フォールバック

### 2.1 ディレクトリ規約

サードパーティ製プラグインの言語パックは、`locale.dll` と同階層の `locale\` フォルダ内にあるドメインサブフォルダに配置します：

```text
<Becky! PlugIns フォルダ>\
├── locale.dll                  # Becky-i18n ホスト ＆ プラグイン i18n サービス
├── MailMerge.dll               # サードパーティ製プラグインの例
└── locale\
    ├── en_US.json              # Becky! ホスト用ベースライン言語パック
    ├── zh_CN.json              # Becky! ホスト用中国語言語パック
    └── mailmerge\              # "mailmerge" プラグイン用ドメインディレクトリ
        ├── en_US.json          # プラグイン用ベースライン言語パック
        └── zh_CN.json          # プラグイン用簡体字中国語言語パック
```

* `<domain>` は `^[A-Za-z0-9_-]{1,64}$` に一致する必要があります（例：`mailmerge`、`my-plugin_2`）。
* `<locale_id>.json` は `^[A-Za-z0-9_-]{1,32}$` に一致する必要があります（例：`en_US.json`、`ja_JP.json`、`zh_CN.json`）。

### 2.2 有効言語の解決優先順位

`PluginI18nService` は初回要求時に厳格な優先順位チェーンに従って有効言語を 1 回だけ解決します：

1. **ホストのネイティブ UI 言語（`BKA_GetUILanguage`）**：`GetProcAddress(GetModuleHandleA(NULL), "BKA_GetUILanguage")` を動的に検出します（Becky! Ver.2.85.01+ で利用可能。ユーザーは **Tools → General Setup → Advanced → UI Language** から Becky! がネイティブにサポートする UI 言語を選択できます）。返されたコードは静的マッピングテーブルで正規化されます（`"en"` → `"en_US"`、`"ja"` → `"ja_JP"`）。
   * Becky! が**非ベースライン**のネイティブ言語を返した場合（例：ネイティブ UI 言語に日本語が選択されているときの `"ja"`）、`active_locale()` は即座に `"ja_JP"` へ解決されます。英語以外のネイティブ UI 言語では Becky-i18n のホストパッチエンジンは非アクティブのままですが、**プラグイン i18n サービスはアクティブのまま維持**されるため、サードパーティ製プラグインはホスト言語に一致します。
2. **レジストリ設定（`Locale`）**：`BKA_GetUILanguage()` がベースライン言語（`"en"`）を返した場合、未認識／空文字列を返した場合、または関数が存在しない場合（旧版 Becky!）、`PluginI18nService` は `HKEY_CURRENT_USER\Software\RimArts\B2\Settings\Locale`（**Tools → UI Language** で設定）を読み取ります。
3. **ベースライン既定値**：レジストリ値が未設定・空、または `^[A-Za-z0-9_-]{1,32}$` の検証に失敗した場合、既定値として `"en_US"` が使用されます。

> **重要（`en_US` 時の動作）**：有効言語が `en_US` に解決された場合、ホストパッチエンジンは休止状態になりますが、**プラグイン i18n サービスはアクティブのまま** `locale\<domain>\en_US.json` を読み込みます（ファイルやキーが存在しない場合のみコードの既定値へフォールバック）。これにより、再コンパイルなしでプラグインの英語文言を外部から調整できます。

### 2.3 厳格な 1 段階フォールバックとオーバーレイマージ

`PluginI18nService` は、同一言語圏の中間フォールバックを行わない**厳格な 1 段階フォールバック**を適用します（例：`zh_TW` は `zh_CN` を経由せず直接 `en_US` へフォールバックします）：

```text
対象ロケール（<target>.json）  →  ベースライン（en_US.json）  →  プラグインコード内のフォールバック文字列
```

ドメイン登録時（**Eager Load**）：

1. 存在かつ有効であれば、最初に `locale\<domain>\en_US.json` をベース辞書として読み込みます。
2. 有効言語が `en_US` でない場合、次に `locale\<domain>\<target_locale>.json` を読み込み、エントリ単位で上書き（オーバーレイ）します。一致するキーは `en_US` を上書きし、欠落しているキーは `en_US` を継承し、`<target_locale>.json` 固有のキーはそのまま保持されます。

---

## 3. ホスト承認ゲートとライフサイクル規約

### 3.1 ホスト承認ゲート

外部の未承認プロセスや不正な `LoadLibrary("locale.dll")` 呼び出しによるサービス悪用を防ぐため、`locale.dll` は `CBeckyAPI::InitAPI()` に連動したホスト承認ゲートを設けています：

* `DllMain(DLL_PROCESS_ATTACH)` で `CBeckyAPI::InitAPI()`（ホストプロセスモジュールから Becky! のエクスポート関数を解決し、`B2.exe` 内部でのみ成功します）によりホストを検証します。`InitAPI()` が成功すると、`locale.dll` は `PluginI18nService` を初期化し、アトミックな `host_admitted` フラグをセットします。`B2.exe` 外部では `DllMain` が `FALSE` を返し、`LoadLibrary` は即座に失敗します。
* `BKC_OnPlugInInfo` でも引き続き `host_admitted` をべき等にセットしますが、唯一の承認経路ではなくなりました（Becky! は上書きアップグレードを含む登録済みプラグインに対して、起動時に `BKC_OnPlugInInfo` を再呼び出ししません）。
* `host_admitted` が未設定の場合（初期化完了前やシャットダウン後など）、`BkLocale_GetApi()` は `NULL` を返し、`register_domain()` はステータス `BKLOCALE_ERR_NOT_ADMITTED` とともに `BKLOCALE_INVALID_HANDLE` を返します。

### 3.2 プラグインの読み込み順と遅延バインド

Becky! が `PlugIns\` 内の DLL を列挙・読み込む順序は不定であり、あなたのプラグインが `locale.dll` の読み込みや承認**より前**に `DllMain` へ入る可能性があります。

* `DllMain` 内では `BkLocale_GetApi()`、`register_domain()`、および `PluginLocale` のいかなる参照メソッドも**絶対に呼び出さないでください**。
* `bki18n::PluginLocale` をグローバル／静的オブジェクトとして宣言し（`constexpr` コンストラクタは Win32 やヒープ操作を一切行いません）、安全な Becky! コールバック（`BKC_OnMenuInit`、`BKC_OnStart`、コマンドハンドラ、ダイアログ初期化など）での初回呼び出し時に `std::call_once` 経由でスレッドセーフな遅延バインドを行わせてください。

### 3.3 ドメイン登録のセマンティクス

* **Eager Load（即時読み込み）**：`register_domain()` は登録時に（内部スロットの書き込みロック外で）ドメインの JSON ファイルを同期的に読み込み・パースします。以降の `get_wstr()` / `has_key()` は `std::shared_mutex` 共有ロック下での純粋なインメモリ O(1) ハッシュ参照です。
* **べき等登録**：すでに登録済みのドメインに対して `register_domain()` を再呼び出しすると、既存の `BkLocaleHandle` と記録済みの `BkLocaleStatus` を返します。重複排除は Windows NTFS のディレクトリ仕様に合わせて ASCII 大文字・小文字を区別しません。
* **ファイルが存在しない場合（`BKLOCALE_ERR_NO_FILES`）**：`locale\<domain>\` が存在しないか有効な JSON ファイルが含まれていない場合でも、`register_domain()` は空の辞書を登録し、有効な非ゼロハンドルを返して `*out_status = BKLOCALE_ERR_NO_FILES` を設定します。以降の参照は毎回ディスクを再探索することなく `NULL`（コードの既定値へフォールバック）を返します。

### 3.4 アンロードとプロセス終了時の安全性

* `locale.dll` は意図的に `BKC_OnExit` でプラグイン辞書を破棄しません。これにより、後から `BKC_OnExit` が実行される他のプラグインも安全に文字列を参照できます。
* **`DllMain(DLL_PROCESS_DETACH)` において `lpvReserved != NULL`（プロセス終了時）の間は、`unregister_domain()` や `PluginLocale::release()` を絶対に呼び出さないでください**。プロセス終了時はモジュールのアンロード順が未定義であり、`locale.dll` がすでに終了処理済みである可能性があります。メモリ回収は OS に任せてください。
* `bki18n::PluginLocale::~PluginLocale()` は意図的に `unregister_domain()` を呼び出さないため、グローバル／静的 `PluginLocale` インスタンスはプロセス終了時も完全に安全です。
* `unregister_domain()` / `release()` は、Becky! の実行中にプラグインが明示的に動的アンロードされる場合（`lpvReserved == NULL`）にのみ呼び出してください。

---

## 4. C++20 プラグイン クイックスタート（`include/bk_locale.hpp`）

### 4.1 前提条件と統合手順

* **コンパイラ**：C++20 以降（`_MSVC_LANG >= 202002L` または `__cplusplus >= 202002L`）、32-bit x86（`Win32`）。
* **コピーするファイル**：本リポジトリの `include/bk_locale_abi.h` と `include/bk_locale.hpp` をプラグインのインクルードディレクトリにコピーします。
* **リンカ変更不要**：`locale.dll` 用の `.lib` は**リンクせず**、プラグインプロジェクトで `BKLOCALE_BUILDING_DLL` も**定義しないでください**。

### 4.2 `bki18n::PluginLocale` リファレンス

すべての参照メソッドは `const`、スレッドセーフ（`std::call_once` 遅延バインド）、かつ `noexcept` です（`format()` を除く。`std::wstring` の確保を行いますが、内部で `std::format_error` を捕捉します）：

| メソッド | 戻り値型 | 動作 |
| :--- | :--- | :--- |
| `explicit constexpr PluginLocale(const char* domain)` | — | 静的寿命を持つ ASCII ドメインポインタ（`^[A-Za-z0-9_-]{1,64}$`）を保持します。`DllMain` での実行時処理はゼロです。 |
| `is_available()` | `bool` | 遅延バインドを実行し、`locale.dll` が検出・承認され有効なハンドルを取得できた場合に `true` を返します（`status()` が `BKLOCALE_ERR_NO_FILES` の場合も `true`）。 |
| `status()` | `BkLocaleStatus` | 遅延バインドを実行し、登録ステータス（`BKLOCALE_OK`、`BKLOCALE_ERR_NO_FILES`、`BKLOCALE_ERR_NOT_ADMITTED` など）を返します。 |
| `active_locale()` | `const char*` | 有効なロケール ID（`"zh_CN"`、`"ja_JP"`、`"en_US"` など）を返します。`locale.dll` が利用不可の場合は `"en_US"` を返します。 |
| `get(const char* key, const wchar_t* fallback)` | `const wchar_t*` | `locale.dll` が所有する NULL 終端 UTF-16LE 文字列を返します。利用不可またはキー未登録の場合は `fallback` をそのまま（`nullptr` の場合は `L""`）返します。 |
| `view(const char* key, std::wstring_view fallback)` | `std::wstring_view` | `get_wstr()` が返す正確な長さを用いた O(1) 参照。利用不可またはキー未登録の場合は `fallback` を返します。 |
| `has(const char* key)` | `bool` | 読み込み済みのドメイン辞書に `key` が存在すれば `true`、そうでなければ `false` を返します。 |
| `format(const char* key, std::wstring_view fallback, Args&&... args)` | `std::wstring` | C++20 `std::vformat` でローカライズ済みテンプレートを整形します。`locale.dll` が利用不可、`key` 未登録、または外部訳文の書式文字列が不正（`std::format_error`）な場合、自動的に `fallback` を整形して返します（`fallback` 自体も失敗した場合は元の `fallback` を返します）。 |
| `release()` | `void` | 実行時アンロード専用の任意の手動解放。`DllMain(DLL_PROCESS_DETACH)` で `lpvReserved != nullptr` の場合は**絶対に**呼び出さないでください。 |

### 4.3 完全な C++20 サンプル（MailMerge プラグイン）

```cpp
#include "bk_locale.hpp"

// グローバル静的インスタンス：constexpr 構築のため DllMain でのコストはゼロ。
static bki18n::PluginLocale g_i18n("mailmerge");

// プラグイン独自の ANSI 変換（旧式 Becky! ANSI SDK API の呼び出し時のみ使用）。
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

// 1. BKC_OnMenuInit：初回参照で遅延検出と辞書の即時読み込みが実行される。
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

// 2. ネイティブ Unicode ダイアログと C++20 std::format による動的ステータス表示。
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

## 5. 純粋な C ABI リファレンス（`include/bk_locale_abi.h`）

**C**、C++20 より前の **C++**、**Rust**、**Delphi** など、Win32 呼び出し規約に対応した言語で記述されたプラグインは `include/bk_locale_abi.h` を直接利用できます。

### 5.1 エクスポートシンボルと検出プロトコル

`locale.dll` は単一の C ABI 関数のみをエクスポートします（`locale.def` 序数 `@17`）：

```c
#define BKLOCALE_ABI_VERSION_1  ((uint32_t)1u)
#define BKLOCALE_INVALID_HANDLE ((BkLocaleHandle)0u)
#define BKLOCALE_GET_API_SYMBOL "BkLocale_GetApi"

typedef const BkLocaleApiV1* (BKLOCALE_CALL* PFN_BkLocale_GetApi)(uint32_t abi_version);
```

* **呼び出し規約**：`BKLOCALE_CALL` は Win32 上で `__stdcall` に展開されます（`WINAPI` と同一）。
* **`BKLOCALE_BUILDING_DLL` ガード**：`BkLocale_GetApi` のプロトタイプは `BKLOCALE_BUILDING_DLL` が定義されている場合（`locale.dll` 自身の CMake ターゲット専用）にのみ宣言され、サードパーティ製プラグインによる誤った暗黙インポートを防止します。
* **必須の検出手順**：
  1. `GetModuleHandleW(L"locale.dll")` を呼び出します（**絶対に** `LoadLibrary` しない）。`NULL` ならフォールバックモードで動作します。
  2. `GetProcAddress(hMod, "BkLocale_GetApi")` を呼び出します。`NULL` ならフォールバックモードで動作します。
  3. `get_api(BKLOCALE_ABI_VERSION_1)` を呼び出します。`NULL`（未承認または未対応 ABI バージョン）ならフォールバックモードで動作します。
  4. `api->abi_version == BKLOCALE_ABI_VERSION_1` および `api->struct_size >= sizeof(BkLocaleApiV1)` を検証します。

### 5.2 ハンドルとステータスコード

* **`BkLocaleHandle`**（`typedef uint32_t BkLocaleHandle`）：下位 8 ビットにスロットインデックス、上位 24 ビットに世代タグを格納する 32 ビット不透明ハンドル（`0` は `BKLOCALE_INVALID_HANDLE`）。ポインタとしてキャスト・使用しないでください。`unregister_domain()` 後の古いハンドルは世代チェックで安全に失敗し、ダングリングポインタ参照を防ぎます。
* **`BkLocaleStatus`**：

| 値 | コード | 意味 |
| :--- | :---: | :--- |
| `BKLOCALE_OK` | `0` | ドメインが登録され、少なくとも 1 つの有効な言語ファイル（`en_US.json` および／または `<target>.json`）が読み込まれました。 |
| `BKLOCALE_ERR_NOT_ADMITTED` | `1` | `locale.dll` がホスト承認を通過していません（`PluginLocale` では `locale.dll` 未検出時にも返されます）。 |
| `BKLOCALE_ERR_INVALID_ARG` | `2` | `domain` が `NULL`、読み取り不可、空、または `^[A-Za-z0-9_-]{1,64}$` に違反しています。 |
| `BKLOCALE_ERR_LIMIT` | `3` | 同時登録可能な最大プラグインドメイン数（`64`）に達しました。 |
| `BKLOCALE_ERR_NO_FILES` | `4` | ドメインは登録されましたが（空辞書を持つ**有効な非ゼロハンドル**を返します）、`locale\<domain>\` に有効な JSON ファイルが見つかりませんでした。 |

### 5.3 `BkLocaleApiV1` 関数テーブル

```c
typedef struct BkLocaleApiV1 {
    uint32_t abi_version; /* 常に BKLOCALE_ABI_VERSION_1 */
    uint32_t struct_size; /* 常に sizeof(BkLocaleApiV1) */

    const char*    (BKLOCALE_CALL* get_active_locale)(void);
    BkLocaleHandle (BKLOCALE_CALL* register_domain)(const char* domain, BkLocaleStatus* out_status);
    void           (BKLOCALE_CALL* unregister_domain)(BkLocaleHandle handle);
    const wchar_t* (BKLOCALE_CALL* get_wstr)(BkLocaleHandle handle, const char* key, uint32_t* out_len);
    int            (BKLOCALE_CALL* has_key)(BkLocaleHandle handle, const char* key);
} BkLocaleApiV1;
```

* **`get_active_locale()`**：NULL 終端 ASCII ロケール識別子（`"zh_CN"`、`"ja_JP"`、`"en_US"` など）を返します。静的寿命のため解放しないでください。未承認時は `"en_US"` を返します。
* **`register_domain(domain, out_status)`**：`domain`（`^[A-Za-z0-9_-]{1,64}$`）を検証し、必要に応じて有効言語を解決して `en_US.json` と `<target>.json` を即時読み込み・オーバーレイし、`BkLocaleHandle`（エラー時は `BKLOCALE_INVALID_HANDLE`）を返します。`out_status` は任意（`NULL` 可）。スレッドセーフかつべき等です。
* **`unregister_domain(handle)`**：スロットの世代を進めてドメイン辞書を解放します。`BKLOCALE_INVALID_HANDLE` や解放済みハンドルを渡した場合は何もしません。`DllMain(DLL_PROCESS_DETACH)` で `lpvReserved != NULL` の場合は**絶対に**呼び出さないでください。
* **`get_wstr(handle, key, out_len)`**：フラット ASCII キーで NULL 終端 UTF-16LE 文字列を参照します。ハンドルが無効／古い、`key` が `NULL`／空／サイズ超過、またはキーが存在しない場合は `NULL` を返します。`out_len` が非 `NULL` の場合、NULL 終端を除く `wchar_t` 単位の長さを書き込みます（未一致時は `0`）。返却ポインタは読み取り専用で `locale.dll` が所有し、`unregister_domain(handle)` が呼ばれるまで有効であることが保証されます。
* **`has_key(handle, key)`**：ドメイン辞書に `key` が存在すれば `1`、そうでなければ `0` を返します。

### 5.4 最小限の純粋な C サンプル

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

## 6. プラグイン言語パック仕様（Schema v1）

Becky! のホスト用言語パック（Win32 コントロールツリーやフックをモデル化）とは異なり、サードパーティ製プラグインの言語パックは**最小限のフラット Key-Value JSON スキーマ**を採用しています。

### 6.1 ファイル形式と文字コード

* **パス**：`<locale.dll フォルダ>\locale\<domain>\<locale_id>.json`
* **文字コード**：**BOM なし UTF-8**（UTF-8 BOM `0xEF 0xBB 0xBF` で始まるファイルは拒否されます）。
* **トップレベル構造**：`"meta"` と `"strings"` を含む JSON オブジェクトである必要があります。JSON の最大ネスト深度は `4` です。

### 6.2 `meta` セクション

| フィールド | 必須 | 型 | 検証と動作 |
| :--- | :---: | :--- | :--- |
| `schema_version` | はい | `integer` | `1` である必要があります（真偽値は拒否）。不一致の場合はファイル全体が拒否されます。 |
| `domain` | 任意 | `string` | 指定する場合、登録時の `domain` と**大文字・小文字を含め完全一致**する必要があります。不一致の場合はファイル全体が拒否されます（誤配置防止）。 |
| `locale` | 任意 | `string` | 情報用のロケール ID。ファイル名の `<locale_id>` と異なる場合、警告ログを記録しますが読み込みはブロックしません。 |
| `name` | 任意 | `string` | 人間が読むための言語表示名（例：`"English (en_US)"`、`"简体中文 (zh_CN)"`）。 |
| `version` | 任意 | `string` | プラグイン言語パックのバージョン文字列。 |
| `author` | 任意 | `string` | 作成者または翻訳者のクレジット。 |

### 6.3 `strings` セクション

* **フラットなドット区切りキー**：キーは `^[A-Za-z0-9_.-]{1,128}$` に一致する必要があります（例：`"menu.tools.mail_merge"`、`"dialog.main.title"`、`"error.file_open_failed"`）。ネストされたオブジェクト、配列、複数形ブロックは非対応です。
* **コメントキー**：`"__"` で始まるすべてのキー（`"__COMMENT__"`、`"__COMMENT_MENU__"`、`"__COMMENT_DIALOG__"` など）はローダーによって無視されます。
* **値**：空でない有効な UTF-8 文字列であり、最大 `4096` UTF-8 バイト以内である必要があります。
* **プレースホルダ**：C++20 `std::format` 構文（`{0}`、`{1}`、`{2}` など）を使用します。翻訳者が対象言語の語順に合わせて自由に引数を並べ替えられるよう、明示的な位置インデックスの使用を強く推奨します（下記の `status.sending_progress` を参照）。
* **アクセスキー（`&`）**：Win32 のニーモニック `&` を翻訳文字列内に直接記述してください（英語では `"&Mail Merge..."`、中国語では `"邮件合并(&M)..."` など）。ホスト用言語パックとは異なり、`meta.access_key` テンプレートによる後処理は行われません。

### 6.4 検証とフォールトトレランス

* **ファイル全体の拒否**（警告ログを記録し、`en_US.json` またはコードの既定値へフォールバック）：
  * ファイルサイズが `0` または `1 MB` を超過している。
  * ファイルに UTF-8 BOM が含まれている。
  * JSON のネスト深度が `4` を超えている、または JSON 構文が不正。
  * `"meta"` または `"strings"` オブジェクトが欠落している、`meta.schema_version != 1`、または `meta.domain` が一致しない。
* **エントリ単位のスキップ**（警告ログを記録し、同一ファイル内の有効なエントリは継続して読み込み）：
  * キーが `^[A-Za-z0-9_.-]{1,128}$` に違反している。
  * 値が文字列でない、空である、`4096` UTF-8 バイトを超えている、または不正な UTF-8 バイト列（`MB_ERR_INVALID_CHARS`）を含んでいる。
  * ドメインのエントリ上限（一意なキー `8192` 件）に達した（オーバーレイ時の既存ベースラインキーの上書きは新規件数にカウントされません）。

### 6.5 サンプル言語パック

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

## 7. 実行時の安全制限（セーフティリミット）

サードパーティプラグイン向けサービスのすべての制限は `src/limits.hpp` に一元定義されています：

| 制限項目 | 上限値 | 説明 |
| :--- | :--- | :--- |
| スキーマバージョン（`kPluginSchemaVersion`） | `1` | サポートされる `meta.schema_version` の整数値。 |
| 登録ドメイン数（`kMaxPluginDomains`） | `64` | 同時登録可能な最大プラグインドメイン数（スロットテーブル容量）。 |
| ドメイン ID 長（`kMaxPluginDomainLength`） | `64` 文字 | `domain` の最大文字長（`^[A-Za-z0-9_-]{1,64}$`）。 |
| フラットキー長（`kMaxPluginKeyLength`） | `128` 文字 | `strings` キーの最大文字長（`^[A-Za-z0-9_.-]{1,128}$`）。 |
| プラグイン JSON ファイルサイズ（`kMaxPluginJsonFileBytes`） | `1 MB` | 単一プラグイン `.json` ファイルの最大 UTF-8 バイト数。 |
| JSON ネスト深度（`kMaxPluginJsonNestingDepth`） | `4` | プラグインファイルの JSON オブジェクト／配列の最大ネスト階層。 |
| ドメインあたりエントリ数（`kMaxPluginEntriesPerDomain`） | `8192` | 登録ドメインあたりに保持できる最大一意キー数。 |
| 単一文字列長（`kMaxStringBytes`） | `4096` バイト | 単一の翻訳文字列値の最大 UTF-8 バイト長。 |
| ロケール ID 長（`kMaxLocaleIdLength`） | `32` 文字 | `<locale_id>` の最大文字長（`^[A-Za-z0-9_-]{1,32}$`）。 |

---

## 8. 統合検証チェックリスト

`locale.dll` と統合したサードパーティ製プラグインをリリースする前に、以下のシナリオを確認してください：

1. **`locale.dll` 未導入時のグレースフルデグラデーション**：`locale.dll` を削除または無効にして Becky! を起動します。プラグインが正常に起動し、すべての内蔵フォールバック文字列を表示し、ディスク I/O やクラッシュが発生しないことを確認します。
2. **ホスト承認ゲート**：外部の非 Becky! 実行ファイルから `LoadLibraryW(L"locale.dll")` を呼び出した場合に失敗すること（`DllMain` で `CBeckyAPI::InitAPI()` が失敗して `FALSE` を返すため `NULL` になること）を確認し、`BkLocale_GetApi(1)` へアクセスできないことを検証します。
3. **ネイティブホスト言語の優先**：Becky! Ver.2.85.01+ でネイティブ UI 言語を日本語に設定（**Tools → General Setup → Advanced → UI Language**）し、`active_locale()` が `"ja_JP"` を返して `locale\<domain>\ja_JP.json` を読み込むこと（欠落キーは `en_US.json` → コード既定値へ 1 段階フォールバック）を確認します。
4. **レジストリによる言語切り替え**：Becky! のネイティブ UI 言語を英語に設定した状態で、**Tools → UI Language** から別ロケール（例：`zh_CN`）へ切り替えて Becky! を再起動します。`active_locale()` が `"zh_CN"` を返し、上書きキーが翻訳され、欠落キーが `en_US.json` にフォールバックし、対象言語固有キーが保持されることを確認します。
5. **不正な書式文字列への耐性**：外部 `.json` パック内の `{0}` プレースホルダを一時的に破損（例：`{99}` や閉じ括弧なしの `{`）させ、`PluginLocale::format()` が `std::format_error` を捕捉して内蔵の `fallback` テンプレートを正しく描画することを確認します。
6. **エクスポートテーブルの確認（`locale.dll` ビルド時）**：`dumpbin /EXPORTS build\Release\locale.dll` を実行し、16 個の `BKC_On*` コールバックに加えて `BkLocale_GetApi`（`@17`）がエクスポートされていることを確認します。
