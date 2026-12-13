[English](README.md) ｜ [简体中文](README.zh-CN.md) ｜ [日本語](README.ja.md)

<div align="center">

# ✉️ Becky-i18n

**Becky! Internet Mail 向け非侵襲型・多言語化（i18n）＆ローカライズプラグイン**

[![Release: v1.0.0](https://img.shields.io/badge/Release-v1.0.0-2e8b57.svg?style=flat-square)](https://github.com/robot-dot-win/Becky-i18n/releases) [![License: MIT](https://img.shields.io/badge/license-MIT-806000.svg?style=flat-square)](LICENSE) [![Platform](https://img.shields.io/badge/platform-Win32%20\(x86\)-404040.svg?style=flat-square)](https://www.rimarts.jp/becky.htm) [![C++20](https://img.shields.io/badge/std-C%2B%2B20-2b5b84.svg?style=flat-square)](https://en.cppreference.com/w/cpp/20) [![Sponsor](https://img.shields.io/badge/Sponsor-555555?style=flat-square&logo=githubsponsors)](https://github.com/sponsors/robot-dot-win) [![Patron](https://img.shields.io/badge/%E2%9D%A4%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.ja.md)

</div>

**Becky-i18n**（`locale.dll`）は、**Becky! Internet Mail** のために設計された、非侵襲型かつデータ駆動型の多言語化（i18n）・ローカライズプラグインです。C++20 で記述され、Becky! 公式 Plug-In SDK、Win32 ウィンドウのサブクラス化、WinEvent フック、および最小限のスコープに絞った API フック（Detour）を組み合わせることで、**実行ファイル（`B2.exe`）を一切書き換えることなく**、外部の UTF-8 JSON 言語パックを用いて実行時に Becky! のユーザーインターフェースを任意の言語へと翻訳します。

---

## 概要（About）

### ホストアプリケーション：Becky! Internet Mail

**[Becky! Internet Mail](https://www.rimarts.jp/becky.htm)**（**有限会社リムアーツ / RimArts, Inc.** 開発）は、30 年以上にわたり進化を続ける Windows 向けの伝説的なメールクライアントです。Visual C++ による純粋な Win32 ネイティブアプリケーションとして構築されており、その優れた特性から世界中のパワーユーザーに愛され続けています。

* **長年の実績と継続的なメンテナンス**：30 年以上にわたる高い信頼性を誇り、最新の Windows 環境でも快適に動作します。
* **純粋な Windows ネイティブ実装**：肥大化した Web フレームワークに頼らず、Win32/MFC 上で直接構築されています。
* **極めて少ないリソース消費と圧倒的な高速性**：瞬時に起動し、現代のメールクライアントのわずか数分の一のメモリ消費で、数十万通のメールも軽快に処理します。
* **抜群の安定性**：クラッシュはほぼ発生しません。
* **クラシックで洗練された直感的 UI**：作業を妨げないシンプルな画面構成と、キーボード操作に最適化された設計を備えています。

### なぜ Becky-i18n なのか？

Becky! は内部的に **ANSI（MBCS）エンコーディング**を使用しており、UI 文字列は実行ファイル内にハードコードされています。また、公式に提供されているのは**英語版**と**日本語版**の 2 種類のみです。そのため、これまでインターネット上で流通していた他言語版（中国語、フランス語、ドイツ語など）は、`B2.exe` を直接バイナリ改造（パッチ適用）して作られており、デジタル署名の破損や公式アップデートへの追従遅れ、安定性の懸念といった課題を抱えていました。

**Becky-i18n** は、この問題を根本から解決します：

1. **バイナリ改変ゼロ**：公式 Plug-In SDK を通じて読み込まれるインプロセスプラグイン（`locale.dll`）として動作するため、常に無改変の公式 `B2.exe`（英語版ベース）をそのまま利用できます。
2. **100% データ駆動型**：新しい言語の追加や翻訳テキストの調整は、人間が読み書きしやすい UTF-8 `.json` ファイルを編集するだけで完結し、再コンパイルは不要です。
3. **高度な UI 翻訳カバレッジ**：標準的なメニュー、ツールバー、ダイアログ、コントロール、システムメッセージボックス（`message_boxes`）だけでなく、複雑なオーナー描画メニュー（`ETO_GLYPH_INDEX`）、ダブルバッファリング描画されるカスタム MIME タブバー（`AfxWnd`）、動的なステータスバー領域、リストビューのセル内容（`column_data`）、コントロールの自己描画固定テキスト（`draw_texts`）、オーナー描画 GDI サーフェス（`dynamic_data`）まで幅広く対応し、文字切れを防ぐコントロールごとのジオメトリ微調整（`widen_by` / `move_by`）もサポートしています。

---

## 開発状況とロードマップ

**v1.0.0** は最初の正式安定版リリースです。コア翻訳エンジン、メモリ安全機構、UI 言語選択ダイアログ、メニューシステム、3 つの常駐ウィンドウ、9 つの主要ダイアログ、複数のシステムメッセージボックス、および 20 言語の言語パックが実装・検証済みです。

### v1.0.0 完了項目

* ✅ **メインウィンドウ（Main Window）**：
  * システムフォルダツリーおよび動的ルートノード。
  * メール／プロファイル一覧リストビューのカラムヘッダおよびセル内容。
  * メール表示ペインのヘッダラベルおよびタスク（Agent/Task）操作コントロール。
  * メール表示ペイン下部のオーナー描画 MIME タブバー。
  * ステータスバーの各動的ペイン。
  * タスクビュー（Tasks View）関連の UI 要素。
* ✅ **メニューシステム ＆ ツールバー（Menu System & Toolbars）**：
  * メインウィンドウ、メール作成ウィンドウ（Compose）、住所録（Address Book）におけるトップレベルおよび階層ポップアップメニュー。
  * 固定コマンド、複数バリアントを持つコマンド、動的 ID 範囲、ツールバーのツールチップ、ステータスバーのヘルプヒントを統合したグローバルコマンドプール。
  * メールヘッダ項目のオーナー描画ポップアップメニューおよびメール作成ウィンドウの優先度メニュー。
* ✅ **メール作成ウィンドウ（Compose Window）**：
  * 作成（Compose）、返信（Reply）、転送（Forward）、テンプレート（Template）各モードにおける標準コントロールおよびボタンのラベルとツールチップ。
  * ウィンドウタイトルのデータ駆動型正規表現翻訳。
  * **インライン HTML エディタツールバー**のコマンドとステータスヒント。
* ✅ **住所録ウィンドウ（Address Book Window）**：
  * ツールバーボタンに常時表示されるボタンフェイステキスト。
  * ボタン、リスト、コンボボックス、リストビューヘッダー。
  * 下部ステータスバーのペイン。
* ✅ **ダイアログ（全 9 ダイアログ）**：
  * **全般的な設定（General Setup）**：全 **12 個の設定タブ**および子コントロールの完全なローカライズ。
  * **メールボックス設定（Mailbox Setup）**：全 **5 個の設定タブ**および子コントロールの完全なローカライズ。
  * **検索 / メール検索（Find / Mail Query）**：検索オプション、フィルタ、結果一覧カラム、および動的タイトル。
  * **ヘッドライン検索（Headlines Search）**：自己描画プレースホルダテキストおよびホバーヒント。
  * **住所録に追加（Add to Address Book）**、**アドレスグループ（Address Group）**、**アドレスグループの選択（Choosing an Address Group）**：全タブ、vCard プロパティ、検索コントロール、グループダイアログ。
  * **テンプレート一覧（List Of Templates）**：テンプレートツリーのカテゴリおよびプレビューコントロール。
  * **UI 言語選択ダイアログ（UI Language Picker）**：選択した言語の**リアルタイムプレビュー**を備えたデータ駆動型モーダルダイアログ。
* ✅ **メッセージボックス（Message Boxes）**：
  * 複数の確認および警告メッセージボックス。
* ✅ **20 種類の国際言語データファイル（`locale/*.json`）**：
  * `en_US.json` — 英語（English / ベースラインテンプレート）
  * `de_DE.json` — ドイツ語（Deutsch）
  * `es_ES.json` — スペイン語（Español）
  * `fr_FR.json` — フランス語（Français）
  * `id_ID.json` — インドネシア語（Bahasa Indonesia）
  * `it_IT.json` — イタリア語（Italiano）
  * `ja_JP.json` — 日本語
  * `ko_KR.json` — 韓国語（한국어）
  * `ms_MY.json` — マレー語（Bahasa Melayu）
  * `nl_NL.json` — オランダ語（Nederlands）
  * `pl_PL.json` — ポーランド語（Polski）
  * `pt_BR.json` — ブラジルポルトガル語（Português do Brasil）
  * `pt_PT.json` — ポルトガル語（Português）
  * `ru_RU.json` — ロシア語（Русский）
  * `th_TH.json` — タイ語（ไทย）
  * `tr_TR.json` — トルコ語（Türkçe）
  * `uk_UA.json` — ウクライナ語（Українська）
  * `vi_VN.json` — ベトナム語（Tiếng Việt）
  * `zh_CN.json` — 中国語簡体字（简体中文）
  * `zh_TW.json` — 中国語繁体字（繁體中文）

### 今後の予定（To-Do）

* \[ \] **その他のダイアログとメッセージボックス**：追加のダイアログ（新着一覧、メールのプロパティ、タスクマネージャなど）およびさらなるメッセージボックス。
* \[ \] **ヘルプドキュメント（Help Documentation）**：ユーザーマニュアルおよびコンテキストヘルプのローカライズ。
* \[ \] **さらなる言語データファイルの追加**：コミュニティによる対応言語の拡充と翻訳品質の向上。

---

## クイックスタート＆導入手順（一般ユーザー向け）

### 1. 前提条件：`Becky! Internet Mail`（英語版）のインストール

本プラグインは英語版の UI 文字列をベースラインとしてマッチングを行います。Becky! Internet Mail の\*\*英語版（English edition）\*\*を RimArts 公式サイトよりダウンロードしてインストールしてください。

* **公式サイト ダウンロードページ**：<https://www.rimarts.jp/becky.htm#download>

> **ホストの組み込み言語に関する補足**：`Becky-i18n` はホスト側の組み込み UI 言語を尊重するため、ホスト自身がすでにローカライズされた UI を提供している場合（例：公式日本語版 Becky!）は非アクティブのまま動作しません。`Becky-i18n` を利用するには、公式**英語版**と組み合わせてご使用ください。

### 2. `Becky-i18n` の配置

1. [GitHub Releases](https://github.com/robot-dot-win/Becky-i18n/releases) ページより、最新の `Becky-i18n` リリースアーカイブをダウンロードします。
2. Becky! の **`PlugIns`** フォルダを開きます。Becky! の仕様により、以下のいずれかの場所にあります：
   * `[Becky! プログラムフォルダ]\PlugIns\`（例：`C:\Program Files (x86)\RimArts\B2\PlugIns\`）、**または**
   * `[Becky! データフォルダ]\PlugIns\`
3. `locale.dll` と `locale\` サブフォルダ（`.json` 言語ファイル群が含まれるフォルダ）を `PlugIns\` フォルダ内にコピーし、以下のような構成にします：

```text
PlugIns\
├── locale.dll          # Becky-i18n プラグイン本体
└── locale\             # 言語パック格納フォルダ
    ├── en_US.json      # 英語（デフォルト / ベースライン）
    ├── de_DE.json      # ドイツ語 (Deutsch)
    ├── es_ES.json      # スペイン語 (Español)
    ├── fr_FR.json      # フランス語 (Français)
    ├── id_ID.json      # インドネシア語 (Bahasa Indonesia)
    ├── it_IT.json      # イタリア語 (Italiano)
    ├── ja_JP.json      # 日本語
    ├── ko_KR.json      # 韓国語 (한국어)
    ├── ms_MY.json      # マレー語 (Bahasa Melayu)
    ├── nl_NL.json      # オランダ語 (Nederlands)
    ├── pl_PL.json      # ポーランド語 (Polski)
    ├── pt_BR.json      # ブラジルポルトガル語 (Português do Brasil)
    ├── pt_PT.json      # ポルトガル語 (Português)
    ├── ru_RU.json      # ロシア語 (Русский)
    ├── th_TH.json      # タイ語 (ไทย)
    ├── tr_TR.json      # トルコ語 (Türkçe)
    ├── uk_UA.json      # ウクライナ語 (Українська)
    ├── vi_VN.json      # ベトナム語 (Tiếng Việt)
    ├── zh_CN.json      # 中国語簡体字 (简体中文)
    └── zh_TW.json      # 中国語繁体字 (繁體中文)
```

> **補足**：`locale.dll` を配置した後に初めて Becky! を起動すると、新しいプラグイン `locale.dll` を読み込むか確認するダイアログが表示される場合があります。その際は **Yes（はい）** をクリックしてください。

### 3. 表示言語の切り替え

1. メニューバーの **Tools → UI Language**（または翻訳後の **ツール → 表示言語**）をクリックして言語選択ダイアログを開き、希望する言語を選択します。選択を変更すると、ダイアログ上で選択した言語が**リアルタイムにプレビュー**されます。
2. **OK** をクリックし、**Becky! を再起動**すると、アプリケーション全体に選択した言語が反映されます。
   * *技術的補足*：**OK** をクリックすると、選択されたロケール識別子（例：`ja_JP` や `zh_CN`）が Windows レジストリの `HKEY_CURRENT_USER\Software\RimArts\B2\Settings` 内の `Locale` 値（`REG_SZ` 型、既定値は `en_US`）に保存されます。動作の安定性を最優先するため、セッション途中で既存のウィンドウハンドルを無理に書き換えるのではなく、起動時にクリーンに翻訳を適用する設計としています。

> **⚠️ Windows システムロケールに関する重要な注意（メニューやフォルダツリーが `"?"` と表示される場合）**： Becky!（`B2.exe`）は内部的に ANSI/MBCS アプリケーションであるため、一部の Win32/MFC 描画パスは Windows の **Unicode 対応ではないプログラムの言語**（システム ANSI コードページ）に依存します。言語を切り替えた後にメニューやフォルダツリーが疑問符（`"?"`）になってしまう場合は、以下の手順でシステムロケールを変更してください：
>
> 1. Windows の **コントロール パネル → 時計と地域 → 地域 → 管理** タブを開きます。
> 2. **システム ロケールの変更...** をクリックし、表示したい UI 言語に対応する地域・言語を選択します。
> 3. PC を再起動します。

---

## 言語パック仕様（翻訳作成者・コントリビューター向け）

Becky! に新しい言語を追加したり既存の翻訳を調整したりするのに、**プログラミングの知識は不要**です。`PlugIns\locale\` 内の `en_US.json` をコピーして対象のロケールコード（例：`cs_CZ.json`）にリネームし、UTF-8 JSON ファイルを編集するだけで作成できます。言語ファイルで省略された UI 要素や一致しない UI 要素は、自動的に元の英語テキストのまま保持されます。

ファイル命名規則、インラインコメント（`__COMMENT__`）、メタデータおよびアクセスキー（`&`）規約、メニュープール（`menus`）、3 つのトップレベル UI セクション（`windows`、`dialogs`、`message_boxes`）、位置特定と翻訳を分離したタイトル照合（`match.title`）、ダイアログロケータ（`parent` および構造フィンガープリント `signature`）、コントロールテキストルール（`texts`、`draw_texts`、`items`、`column_data`、`dynamic_data`）、ジオメトリ微調整（`widen_by` / `move_by`）、および実行時の安全制限を含む完全なスキーマリファレンスについては、専用マニュアルをご覧ください：

👉 **[言語パック仕様マニュアル（`manual/LANG_PACK.ja.md`）](manual/LANG_PACK.ja.md)**

---

## 技術アーキテクチャとソースからのビルド（開発者向け）

### 1. コア翻訳エンジン

Becky! は UI 文字列をバイナリ内にハードコードしており、標準 Win32 コントロール、MFC ビュー、およびカスタム GDI オーナー描画サーフェスを組み合わせて使用しています。そのため、`locale.dll` では非侵襲型の 2 経路フックアーキテクチャを採用しています：

1. **SDK コールバック、WinEvent フック ＆ ウィンドウサブクラス化（`UiTranslator`）**：
   * Becky! がエクスポートする `BKC_On*` ライフサイクルコールバックをフックし、同一スレッド・アウトオブコンテキストの `SetWinEventHook`（`EVENT_OBJECT_CREATE`）をインストールすることで、ダイアログ作成 API をインラインフックせずに常駐ウィンドウおよびモーダルダイアログをバインドします。
   * 位置特定と翻訳を分離した `match.title` ルール、任意の `parent` 祖先ウィンドウ照合（単一クラス名または OR 配列）、および構造フィンガープリント `signature` によって、ダイアログを確実に特定します。
   * ウィンドウおよびダイアログの HWND 階層を再帰的に走査し、対象ウィンドウプロシージャをサブクラス化して通知メッセージをインターセプトし、標準コントロールやリストビューのセルの翻訳、および任意のジオメトリ微調整を適用します。静的アイテムのツリーについてはサブクラス化をスキップし、常駐フォルダツリーを分離して保護します。
   * 識別子を持たないコントロール（`65535` / `-1`）を一貫して照合する一方、Windows 標準ダイアログボタン（ID `1..11`）および内部識別子を保持するコントロールは変更せずにそのまま維持します。
2. **最小スコープの Win32/GDI API フック（MinHook による `ApiHooks`）**：
   * オーナー描画ヘッダポップアップメニュー（`ExtTextOutW` ＋ 拡張メタファイル `EMF` オフスクリーン再生）およびメール作成ウィンドウの優先度メニュー（`ETO_GLYPH_INDEX`）のフック。
   * オーナー描画 MIME タブバーのフック。同じ `DrawTextA` / `DrawTextW` 経路により、コントロールの自己描画固定テキスト（`draw_texts`）、ハンドルを持たないオーナー描画 GDI テキスト（`dynamic_data`）、およびオーナー描画仮想リストビューのセルも翻訳します。
   * タイトルごとにグループ化された完全一致および正規表現による本文ローカライズのためのメッセージボックスフック（`message_boxes`）。
   * 非対象パスのゼロオーバーヘッド通過とメモリ安全性：ルールに一致しない呼び出しはほぼゼロオーバーヘッドでそのまま通過します。フックやコールバック内で参照されるすべてのポインタに対してユーザーモードアドレス範囲チェックと SEH メモリ読み取りプローブを実施し、例外が `B2.exe` へ漏出することを完全に防ぎます。

### 2. 開発環境とサードパーティ依存関係

#### コンパイラおよびプラットフォーム要件

* **OS**：Windows 10 以降。
* **コンパイラ**：**Visual Studio 2022** 以降（**C++ によるデスクトップ開発** ワークロード / MSVC ツールチェーン）。
* **C++ 標準規格**：**C++20**（`CMAKE_CXX_STANDARD 20`, `CMAKE_CXX_EXTENSIONS OFF`, `/utf-8 /W3 /permissive- /EHsc`）。
* **ターゲットアーキテクチャ**：**32-bit x86（`Win32`）専用**。Becky!（`B2.exe`）は 32 ビットアプリケーションであるため、CMake は `CMAKE_SIZEOF_VOID_P` を厳密にチェックし、64 ビット構成が指定された場合は `FATAL_ERROR` で停止します。
* **CRT リンク方式**：**静的 CRT リンク**（Release 時は `/MT`、Debug 時は `/MTd`）。VC++ 再頒布可能パッケージがインストールされていない環境でもそのまま動作します。
* **ビルドシステム**：**CMake ≥ 3.15**

#### 公式 SDK および外部ライブラリ（オフラインローカルビルド）

設計上、`CMakeLists.txt` はビルド時にインターネットからコードを取得しません。公式の **Becky! Plug-In SDK** と 2 つのオープンソースライブラリを事前にローカルへ配置する必要があります：

1. **Becky! 公式 Plug-In SDK（`Becky-SDK`）**
   * **ダウンロード**：Becky! 公式ダウンロードページより入手可能：<https://www.rimarts.jp/becky.htm#download>
   * **必要なファイル**：`BeckyAPI.cpp` および `BeckyApi.h`
2. **nlohmann/json**（Modern C++ 向けヘッダオンリー JSON ライブラリ）
   * **リポジトリ**：<https://github.com/nlohmann/json>
3. **MinHook**（Windows 向け軽量 x86/x64 API フックライブラリ）
   * **リポジトリ**：<https://github.com/TsudaKageyu/minhook>

#### 推奨ディレクトリ構成

`Becky-SDK`、`nlohmann/json`、`minhook` を本リポジトリ `Becky-i18n` と同じ親ディレクトリ直下に並べて配置します：

```text
<workspace>/
├── Becky-i18n/          # 本リポジトリ
│   ├── CMakeLists.txt   # トップレベル CMake ビルドスクリプト
│   ├── locale.def       # モジュール定義ファイル
│   └── src/             # C++ ソースファイル群
├── Becky-SDK/           # Becky! Plug-In SDK（BeckyAPI.cpp と BeckyApi.h を格納）
├── nlohmann/
│   └── json/            # git clone https://github.com/nlohmann/json.git
└── minhook/             # git clone https://github.com/TsudaKageyu/minhook.git
```

### 3. `locale.dll` のビルド手順

#### 方法 A：デフォルトの同階層ディレクトリ構成を使用する場合

PowerShell またはコマンドプロンプトを開き、以下を実行します：

```powershell
# 1. 依存ライブラリを同階層ディレクトリにクローン
git clone https://github.com/nlohmann/json.git nlohmann/json
git clone https://github.com/TsudaKageyu/minhook.git minhook
# （BeckyAPI.cpp と BeckyApi.h を含む Becky-SDK/ も同じ親フォルダに配置してください）

# 2. Becky-i18n の構成とビルド（必ず -A Win32 を指定）
cd Becky-i18n
cmake -S . -B build -A Win32
cmake --build build --config Release
```

#### 方法 B：依存ライブラリのパスを個別に指定する場合

SDK やサードパーティリポジトリを別の場所に配置している場合は、`-D` オプションで絶対パスを指定します：

```powershell
cd Becky-i18n
cmake -S . -B build -A Win32 `
  -DBECKY_SDK_DIR="D:/sdk/Becky-SDK" `
  -DNLOHMANN_JSON_DIR="D:/third_party/json" `
  -DMINHOOK_DIR="D:/third_party/minhook"

cmake --build build --config Release
```

ビルドが完了すると、`build/Release/locale.dll` にプラグインバイナリが出力されます。

#### 任意：DLL バージョンリソースへのプレリリースサフィックス追加

正式リリースビルド（`1.0.0` など）では `BECKY_VERSION_SUFFIX` を空のままにします。メジャー／マイナー／パッチの各バージョンは最上位の `project(... VERSION ...)` から直接取得されます。プレリリースビルドでは、設定時に `-DBECKY_VERSION_SUFFIX=<識別子>` を指定すると、生成される DLL ファイルバージョンと `version.hpp` に SemVer のプレリリースサフィックスが追加されます（PowerShell でドットを含む値を指定する場合は引数全体を引用符で囲んでください）：

```powershell
cmake -S . -B build -A Win32 "-DBECKY_VERSION_SUFFIX=rc.1"
cmake --build build --config Release
```

上の例では、`VS_FF_PRERELEASE` フラグが設定されたバージョン `1.0.0-rc.1` が生成されます。

---

## 知的財産権・謝辞・サードパーティ表記

本プロジェクトは、すべての原著作者およびサードパーティ製オープンソースプロジェクトの知的財産権を尊重しています：

1. **Becky! Internet Mail & Becky! Plug-In SDK**
   * **Copyright © RimArts, Inc. All rights reserved** (<https://www.rimarts.jp/>)
   * *Becky! Internet Mail* は有限会社リムアーツ（RimArts, Inc.）の登録商標およびプロプライエタリソフトウェアであり、乗松 知博（Tomohiro Norimatsu）氏によって開発されています。
   * `Becky-i18n` はコミュニティ主導で開発されている独立したオープンソースプラグインであり、有限会社リムアーツとの提携、協賛、または公式な承認関係はありません。
2. **JSON for Modern C++ (`nlohmann/json`)**
   * **Copyright © 2013–2026 Niels Lohmann** (<https://github.com/nlohmann/json>)
   * **MIT License** の下で提供されています。
3. **MinHook — The Minimalistic x86/x64 API Hooking Library for Windows**
   * **Copyright © 2009–2017 Tsuda Kageyu. All rights reserved** (<https://github.com/TsudaKageyu/minhook>)
   * **BSD 2-Clause License** の下で提供されています。
4. **Becky-i18n (`locale.dll` & Language Packs)**
   * **Copyright © 2026 Martin Young & Becky-i18n Contributors**
   * **MIT License** の下で提供されています。

---

## ご支援・スポンサーシップ（Patronage & Sponsorship）

🙏本プロジェクトへの温かいご支援が、さらなる開発を進める直接の原動力となります：[![Patron](https://img.shields.io/badge/%E2%9D%A4%EF%B8%8F-Patron-8b2635?style=flat-square)](patron/PATRON.ja.md)

---

## ライセンス（License）

本プロジェクトは [MIT License](LICENSE) の下で公開されているオープンソースソフトウェアです。