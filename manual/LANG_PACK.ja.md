[English](LANG_PACK.md) ｜ [简体中文](LANG_PACK.zh-CN.md) ｜ [日本語](LANG_PACK.ja.md)

# 言語パック仕様（翻訳作成者・コントリビューター向け）

**Becky! Internet Mail** に新しい言語を追加したり既存の翻訳を調整したりするのに、**プログラミングの知識は不要**です。`PlugIns\locale\` 内の `en_US.json` をコピーして対象のロケールコード（例：`cs_CZ.json` や `sv_SE.json`）にリネームし、UTF-8 JSON ファイルを編集するだけで作成できます。

---

## 1. 基本コンセプト：特定 → 照合 → 置換

**Becky-i18n**（`locale.dll`）は 100% データ駆動型のローカライズプラグインです。DLL 自体は翻訳文字列を一切保持しておらず、すべての訳文は外部の JSON 言語ファイルに記述されます。実行時、プラグインは次の 3 ステップを厳密に実行します：

1. **特定（Locate）**：現在のウィンドウ、ダイアログ、またはメッセージボックスを識別し、言語ファイル内の対応するルールノードを探します。
2. **照合（Match）**：英語の原文（`src`）または正規表現パターン（`pattern`）で UI 要素を検索します。
3. **置換（Replace）**：一致すれば訳文（`dst` または `replace`）を出力します。一致しない場合は推測やフォールバックを行わず、元の英語テキストをそのまま保持します。

> **作成時の黄金律**：翻訳したい UI 要素だけを英語の `src` 原文（または `pattern`）でアンカーして記述してください。省略した要素や一致しない要素は、自動的に英語の原文のまま表示されます。

---

## 2. ファイル名・文字コード・トップレベル構造

* **ファイル名**：`<locale_id>.json`。`<locale_id>` は `^[A-Za-z0-9_-]{1,32}$` に一致する必要があります（例：`en_US`、`ja_JP`、`pt_BR`）。
* **文字コード**：必ず **BOM なし UTF-8（UTF-8 without BOM）** で保存してください。
* **インラインコメント（`__COMMENT__`）**：標準の JSON は `//` や `/* */` コメントをサポートしていません。翻訳者向けのメモを残す場合は、任意の JSON オブジェクトに `"__COMMENT__"` 文字列フィールドを追加できます（技術的な注釈は英語で記述し、翻訳しません）。ランタイムは `"__COMMENT__"` を完全に無視します：

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 1101,
  "translate": false,
  "__COMMENT__": "column_data: First letter of \"dst\" must be Y/N !!!",
  "column_data": [ ... ]
}
```

### トップレベルセクション

すべての言語ファイルは 5 つのトップレベルセクションで構成されます：

```json
{
  "meta": { },
  "menus": { },
  "windows": { },
  "dialogs": { },
  "message_boxes": [ ]
}
```

| トップレベルキー | 内容 | 特定方法 |
| :--- | :--- | :--- |
| `meta` | 言語パックのメタデータとアクセスキー規約 | — |
| `menus` | メニューバー、ポップアップメニュー、メニューコマンド | `cmd_id`（およびポップアップツリー） |
| `windows` | 3 つの常駐フレーム（メイン、メール作成、住所録） | `class_name` |
| `dialogs` | モーダル／モードレスおよびプラグイン独自ダイアログ | `match.title`（任意で `parent`・`signature`）、プラグイン独自ダイアログは正確なキー名で参照 |
| `message_boxes` | システムメッセージボックス（`MessageBox`） | `title`（完全一致または正規表現）でグループ化し、`message` 本文で照合 |

> **セマンティックキー**：`"windows"` および `"dialogs"` 直下のキー名（`"Main"`、`"Compose"`、`"General Setup"`、`"List Of Templates"` など）は通常、人間が読むためのラベルであり、実行時の自動照合には関与しません。**例外：** キー名で直接参照されるプラグイン独自ダイアログ（現在は `"About Becky! I18n"`）は正確なキー名が必要なため、リネームしないでください。

---

## 3. メタデータ（`meta`）とアクセスキー（`&`）の規約

```json
"meta": {
  "locale": "zh_CN",
  "name": "简体中文 (zh_CN)",
  "access_key": "$1(&2)$3",
  "version": "1.0.0",
  "author": "Martin Young"
}
```

| フィールド | 型 | 説明 |
| :--- | :--- | :--- |
| `locale` | `string` | ファイル名と一致する一意のロケール識別子（`^[A-Za-z0-9_-]{1,32}$`）。 |
| `name` | `string` | **UI Language** 選択ダイアログおよび **About** ダイアログに表示される名称。 |
| `access_key` | `string` | ニーモニック（`&`）整形モード：`"as_is"` または `$1`・`&2`・`$3` を使うテンプレート。 |
| `version` | `string` | 言語パックのバージョン文字列（例：`"1.0.0"`）。最新バージョンは同梱の `en_US.json` を参照してください。 |
| `author` | `string` | 作成者・メンテナ情報。 |

### 3.1 `src` 文字列の正規化

メニューおよびアクセスキーを持つコントロールの `src` 文字列は、以下の厳格な順序で正規化されます：

1. **末尾要素をループ除去（該当がなくなるまで繰り返す）**：
   * 末尾の ASCII スペース（`0x20`）を除去します。
   * 末尾の ASCII 三点リーダー（`...`）または半角コロン（`:`）を除去します。
   * 末尾の括弧付きアクセスキー表記 `(&X)` を、**`&` を含む場合に限り**除去します（`View Memo(D)` のように `&` を含まない通常の括弧は保持されます）。
2. **アンパサンド（`&`）の処理**：単独のニーモニック `&` を削除し、二重の `&&` を単一のリテラル `"&"` に畳み込みます。
3. **両端のトリム**：先頭および末尾の ASCII スペース（`0x20`）を除去します。文字列内部のスペースは保持されます。

### 3.2 実行時における `dst` の処理（`as_is` モード vs. テンプレートモード）

* **モード A — `"as_is"`**（`en_US.json` やアクセスキーを手動管理する言語で使用）：ランタイムはアクセスキーや末尾句読点の追加・削除を行わず、`dst` をそのまま出力します。`&` の配置、`&&` のエスケープ、末尾の `...` や `:` は作成者が管理します。
* **モード B — テンプレートモード**（例：`"$1(&2)$3"`）：`dst` には `&` や末尾の `...` / `:` を含まない**正規化プレーンテキスト**を記述します。実行時にプラグインがリテラル `&` のエスケープ、実行時の英語 `src` から抽出したアクセスキーの挿入、および末尾の ASCII `...` / `:` の復元を自動で行います（全角 `：` や `…` は自動復元されません）：
  * **`$1`**：翻訳された本文（`dst`）。
  * **`&2`**：実行時の Win32 `src` から抽出されたアクセスキー（例：`&A`）。
  * **`$3`**：実行時の `src` 末尾から引き継ぐ ASCII `...` または `:`（排他、なければ空文字）。`$3` は常にテンプレートの最末尾に配置してください。

| テンプレート（`meta.access_key`） | スタイル | 実行時 `"Save &As..."`（`dst`: `"另存为"`） | 実行時 `"&Cc:"`（`dst`: `"抄送"`） |
| :--- | :--- | :--- | :--- |
| `"$1(&2)$3"` | 末尾丸括弧（日中韓標準） | `"另存为(&A)..."` | `"抄送(&C):"` |
| `"[&2]$1$3"` | 先頭角括弧 | `"[&A]另存为..."` | `"[&C]抄送:"` |
| `"&2-$1$3"` | 先頭ハイフン | `"&A-另存为..."` | `"&C-抄送:"` |
| `"&2. $1$3"` | 先頭番号ドット | `"&A. 另存为..."` | `"&C. 抄送:"` |

### 3.3 エントリ単位の `"as_is": true`

個別のメニュー、ポップアップ、またはコントロールルールに `"as_is": true` を指定すると、`meta.access_key` による後処理をスキップし、そのエントリの `dst`（正規表現では `replace`）をそのまま逐語出力します：

```json
{
  "mode": "regex",
  "pattern": "^Related ML(: ?.*)?$",
  "replace": "关联邮件列表(&R)$1",
  "as_is": true
}
```

---

## 4. 共通規約

* **完全一致（`src` / `dst`）**：`src` は UI 上の英語原文と一字一句一致させる必要があります（読み込み時に両端の ASCII スペースはトリムされ、内部スペースは保持されます）：

  ```json
  { "src": "Subject", "dst": "主题" }
  ```
* **正規表現一致（`mode` / `pattern` / `replace`）**：ユーザー名・バージョン番号・年号・件数・フォルダパスなど動的な値を含む文字列に使用します。`pattern` は ECMAScript 正規表現構文、`replace` は `$1`、`$2` などのキャプチャグループ置換をサポートします。
* **`translate` スイッチ**：すべてのノードおよびテキストエントリは真偽値 `"translate"` を持てます（省略時は `true`）：
  * ノードレベルの `"translate": false` はそのノードの標準テキスト翻訳をスキップします（コンテナ、エディットボックス、署名コントロールなど）。
  * エントリレベルの `"translate": false` はその項目のみスキップします。
* **ID を持たないコントロール**：一部の静的ラベルやコンテナには標準の Win32 コントロール ID がありません（ホストのバージョンにより `65535` または `-1` として報告されます）。JSON では `"ctrl_id": 65535` と表記し、完全一致の `src` テキスト**または**正規表現ルール（`"mode": "regex"` ＋ `"pattern"`、例：*Becky! について* ダイアログの `^Copyright\b` ラベル）でアンカーします。同一階層に同じクラスの ID なし兄弟コントロールが複数存在する場合、完全一致が正規表現に優先され、それでも複数候補が一致する場合はウィンドウ順をタイブレーカーとして使用します。
* **Windows 標準ダイアログボタン**：ID `1..11` の標準ボタン（OK、キャンセル、はい、いいえ、ヘルプなど）は、ダイアログの種類によって扱いが異なります。カスタムダイアログ（アプリケーションまたはプラグインが独自に作成したダイアログ）では他のボタンと同様に扱われ、`"src"`/`"dst"` または `"texts"` で通常どおり翻訳できます（`"translate": false` で非翻訳のままにすることも可能）。一方、`MessageBox` などの Windows システムダイアログでは Windows の表示言語に自動的に従うため、言語パックでの宣言は不要です。

---

## 5. メニューシステム（`menus`）

メニューはウィンドウから分離され、トップレベルの `"menus"` 配下に 2 つのセクションとして定義されます：

### 5.1 `menus.popups`

固定の `cmd_id` を持たない純粋なポップアップメニューツリーです。`"main_frame"`、`"compose"`、`"address"` の 3 つのバケットに分かれ、各ノードは `translate`、`src`、`dst`、および任意の `children` を持ちます。

### 5.2 `menus.commands`

`cmd_id` 昇順に並んだフラットなコマンド配列です。このプールは**メニュー項目テキスト**、**ツールバーのツールチップ**（`tooltip_src` / `tooltip_dst`）、**ステータスバーのヘルプヒント**（`hint_src` / `hint_dst`）を同時に駆動します。

3 つのノード形式をサポートします：

1. **固定単一コマンド**：

   ```json
   { "cmd_id": 101, "translate": true, "src": "Display as Domestic Time", "dst": "显示为本地时间" }
   ```
2. **複数バリアントコマンド**（`cmd_id` + `rules`）：同一の `cmd_id` がウィンドウによって異なるテキストを表示する場合（例：`57636`）。
3. **動的コマンド ID 範囲**（`cmd_id` + `cmd_id_end` + `rules`）：実行時に ID が動的割り当てされる範囲に使用します。`rules` にない実行時テキスト（ユーザー作成のダイヤルアップ名など）は英語のまま保持されます：

   ```json
   {
     "cmd_id": 1,
     "cmd_id_end": 100,
     "ownerdraw": true,
     "translate": true,
     "rules": [
       { "src": "From:", "dst": "发件人：" },
       { "src": "To:", "dst": "收件人：" }
     ]
   }
   ```

   主な動的範囲：`1–100`（オーナー描画ヘッダポップアップ）、`10000–10099`（エディタ／整形／ツールバーコマンド）、`20000–31999`（プラグインコマンド）、`55001–55099`（View → Language）、`56001–56099`（ダイヤルアップ）、`56100–56199`（プラグイン設定）。

---

## 6. ウィンドウとダイアログ（`windows`、`dialogs`）

`"windows"` および `"dialogs"` の各エントリは `"class_name"` と `"match"` を指定し、`"children"` によって Win32 子コントロールツリー（中間の無タイトル `#32770` コンテナを含む）を再帰的に表現します。

### 6.1 特定と翻訳を分離したタイトルルール（`match.title` 配列）

ウィンドウおよびダイアログのタイトルは常に **`title` 配列**で記述します（1 件のみでも配列にします）。各要素は **特定（`match`）** と **翻訳（`translate`）** を分離する 2 つの独立した真偽値を持ちます：

```json
{
  "match": true,
  "translate": true,
  "mode": "exact",
  "src": "General Setup",
  "dst": "常规设置"
}
```

* **`match`**：このエントリをウィンドウの特定に使うかどうか。
* **`translate`**：一致した際にタイトル訳文を出力するかどうか。
* **`mode`**：`"exact"`（`src` / `dst`）または `"regex"`（`pattern`、任意で `replace`）。

**`windows` と `dialogs` の違い**：

* **常駐フレーム（`windows`）** はタイトルではなく `class_name` でバインドされるため、`title` エントリは `"match": false`（翻訳のみ）とします。
* **ダイアログ（`dialogs`）** はタイトルで特定されるため、特定用エントリは `"match": true` とします。
* **キー参照のプラグイン独自ダイアログ**（`"About Becky! I18n"` など）は `"dialogs"` 配下に `"match": false` かつ `"translate": true`（`parent` や `signature` なし）として格納されます。特定用アンカーを持たないため、自動ダイアログ照合はホストダイアログとの衝突を避けてこのエントリをスキップし、プラグインが正確なキー名で直接取得します。

動的タイトルを**特定のみ行い翻訳しない**正規表現ルールも記述できます（例：実行時に角括弧プレフィックスが付く検索ダイアログ）：

```json
"title": [
  { "match": true, "translate": true, "mode": "exact", "src": "Search Messages", "dst": "搜索邮件" },
  { "match": true, "translate": false, "mode": "regex", "pattern": "^\\[.*\\] " }
]
```

### 6.2 ダイアログの親ウィンドウ特定（`match.parent`）

同じダイアログが異なる親ウィンドウから開かれる場合や、似たタイトルの別ダイアログと区別したい場合、`match.parent` で親ウィンドウを制限できます。

3 つの書き方をサポートします：

1. **省略**：親ウィンドウを制限せず、どの親から開かれても一致します。
2. **単一文字列**：特定の親ウィンドウの**クラス名**（タイトルではない）を指定：

   ```json
   "parent": "Becky2MainFrame"
   ```
3. **配列（OR 評価）**：ダイアログの祖先チェーンに列挙したいずれかのクラス名が現れれば一致：

   ```json
   "match": {
     "parent": [ "Becky2MainFrame", "Becky2ComposeFrame" ],
     "title": [
       { "match": true, "translate": true, "mode": "exact", "src": "List Of Templates", "dst": "模板列表" }
     ]
   }
   ```

> **補足**：親ウィンドウを持たないダイアログ（`GetParent() == NULL`）の照合は現在未対応（保留事項）です。

### 6.3 ダイアログの構造フィンガープリント（`match.signature`）

タイトルが動的または一意でない場合、`"signature"` で**安定した子コントロールの集合**を構造フィンガープリントとして宣言できます：

```json
"signature": [
  { "class_name": "Button", "ctrl_id": 106 },
  { "class_name": "Button", "ctrl_id": 1470 },
  { "class_name": "Button", "ctrl_id": 119 }
]
```

* 各要素は `class_name` と `ctrl_id` のみで構成され、テキストは含みません。
* **部分集合包含**：候補ダイアログはここに列挙された**すべて**のコントロールを含んでいる必要があります（それ以外の追加コントロールは無視されます）。
* 変化しやすいコントロールは避け、安定した代表的なコントロールを少数選んでください。

---

## 7. コントロール翻訳ルール

### 7.1 標準コントロールテキスト（`texts` / `src` & `dst` / 正規表現ルール）

ボタンや静的ラベルなどは完全一致および正規表現テキストルールの両方に対応しており、初回生成時だけでなく ANSI およびワイド文字 `WM_SETTEXT` 経路による実行時更新もカバーします：

* **完全一致テキスト**：インラインの `"src"` / `"dst"` または複数バリアントの `"texts"` 配列を使用します：

  ```json
  {
    "class_name": "Button",
    "ctrl_id": 110,
    "translate": true,
    "texts": [
      { "translate": true, "src": "Search Entirely in the Folder", "dst": "在文件夹中完全搜索" }
    ]
  }
  ```

* **正規表現テキスト**：`"mode": "regex"` を指定し、単一の `"pattern"` / `"replace"` ペア（ID なしの `ctrl_id: 65535` コントロールを含む）または順序付きの `"rules"` 配列（先頭一致優先）を記述します：

  ```json
  {
    "class_name": "Static",
    "ctrl_id": 1592,
    "control_subtype": "TextStatic",
    "translate": true,
    "mode": "regex",
    "rules": [
      { "pattern": "^Auto: (.*?)(Unknown Locale)(.*)$", "replace": "自动: $1未知区域$3" },
      { "pattern": "^Auto: (.*)$", "replace": "自动: $1" },
      { "pattern": "^(.*?)(Unknown Locale)(.*)$", "replace": "$1未知区域$3" }
    ]
  }
  ```

### 7.2 コントロール自己描画テキスト ＆ エディットキューバナー（`draw_texts`）

`SetWindowText` で設定されないコントロールテキストには、コントロール自身が GDI の `DrawText` で直接描画するもの（*ヘッドライン検索* の独自プレースホルダやホバーヒントなど）と、標準 Win32 の**エディットコントロール・キューバナー**（`EM_SETCUEBANNER`、*新規メールボックス作成* などの空の `Edit` 欄に表示される灰色プレースホルダテキスト）があります。いずれの仕組みもホストコントロールノードの `"draw_texts"` 配列を再利用し、`src` の完全一致で照合します：

```json
{
  "class_name": "Edit",
  "ctrl_id": 111,
  "translate": false,
  "draw_texts": [
    { "translate": true, "src": "Headlines Search", "dst": "标题检索" },
    {
      "translate": true,
      "src": "Quickly searches in Subject, From, To, and Cc and shows in the list.",
      "dst": "在主题、发件人、收件人和抄送中快速搜索，并在列表过滤"
    }
  ]
}
```

エディットコントロール・キューバナー（`EM_SETCUEBANNER`）の例：

```json
{
  "class_name": "Edit",
  "ctrl_id": 1313,
  "control_subtype": "Edit",
  "translate": false,
  "draw_texts": [
    { "translate": true, "src": "Input your E-mail address. (mandatory)", "dst": "输入您的电子邮件地址（必填）" }
  ]
}
```

> **重要**：`draw_texts` は**コントロールノード自体が `"translate": false` であっても有効**です（これにより `Edit` 内のユーザー入力を一切翻訳せず、プレースホルダやキューバナーだけを翻訳できます）。

### 7.3 ComboBox と静的 TreeView の項目（`items`）

* **`ComboBox`**：ドロップダウン項目を `"items"` に記述し、`src` の完全一致で照合します（インデックスに依存しません）。未記載の項目（システムフォント名など）はそのまま残ります：

  ```json
  {
    "class_name": "ComboBox",
    "ctrl_id": 1532,
    "translate": true,
    "items": [
      { "src": "Active", "dst": "进行中" },
      { "src": "Done", "dst": "已完成" },
      { "src": "Suspended", "dst": "已挂起" }
    ]
  }
  ```

  内部識別子を保持するコントロール（署名セレクタなど）は `"translate": false` のままにしてください。
* **`SysTreeView32`**：テンプレートカテゴリなどの固定ツリーノードも `"items"` で `src` 完全一致により翻訳します。未記載のノード（アカウント名、ユーザー作成フォルダ／テンプレート名）は英語のまま保持されます：

  ```json
  {
    "class_name": "SysTreeView32",
    "ctrl_id": 1071,
    "translate": true,
    "items": [
      { "src": "[For Replying]", "dst": "[用于回复]" },
      { "src": "[For Forwarding]", "dst": "[用于转发]" }
    ]
  }
  ```

  メインのフォルダツリー（`ctrl_id: 1000`）は、システムフォルダ保護のため追加で `"image_indices"` と `"root_nodes"` を使用します。

### 7.4 リストビューのセル内容（`column_data`）

`SysListView32` のセルを翻訳するには（リストビューノード自体は `"translate": false` のまま）、英語のヘッダ列名（`"column_name"`）を基準とする `"column_data"` を追加します。各列では完全一致の `"items"` または `"mode": "regex"` + `"rules"` を使用できます：

```json
{
  "class_name": "SysListView32",
  "ctrl_id": 59648,
  "translate": false,
  "column_data": [
    {
      "column_name": "Profile Name",
      "translate": true,
      "items": [ { "src": "(Default)", "dst": "(默认)" } ]
    }
  ]
}
```

`"column_data": []` を指定すると、そのリストビューのセル翻訳を明示的に無効化できます。

### 7.5 オーナー描画 GDI テキスト（`dynamic_data`）

独立したウィンドウハンドルを持たず、親コンテナが `DrawTextA` で直接描画する行テキスト（タスクペインの `Task:`、`Deadline:`、`Comment:` 行など）には、コンテナノードに `"dynamic_data"` を追加します。ルールは配列順に正規表現の部分置換として実行され、**コンテナが `"translate": false` であっても有効**です：

```json
{
  "class_name": "#32770",
  "ctrl_id": 59664,
  "translate": false,
  "dynamic_data": [
    { "pattern": "^Task:\\s", "replace": "任务：" }
  ]
}
```

### 7.6 コントロールのジオメトリ微調整（`widen_by` / `move_by`）

訳文が元の英語コントロールより広くなる場合、`Button`（GroupBox を含む）、`Static`、`Edit`、または `ComboBox` ノードに符号付きピクセル調整（範囲 `[-100, 100]`）を追加できます：

* **`widen_by`**：幅のみ調整（正で右へ拡張、負で右端を縮小。最小幅 `12` px を保護）。
* **`move_by`**：水平位置のみ移動（正で右へ、負で左へ移動）。
* 両者は併用可能で、**`"translate": false` のノードにも適用**されます。範囲外の値や対象外クラスは無視されます。

```json
{ "class_name": "Static", "ctrl_id": 1544, "translate": true, "src": "Status", "dst": "状态", "widen_by": 6 }
```

### 7.7 その他のコントロール

* **`SysHeader32`**：`SysListView32` 内のカラムヘッダ。
* **`SysTabControl32`**：タブの `index` で特定。単一の `src`/`dst` または複数バリアントの `"rules"` に対応。
* **`AfxWnd`（`ctrl_id: 12562`）**：メール表示ペイン下部のオーナー描画 MIME タブバー。
* **`ToolbarWindow32`（`ctrl_id: 59392`）**：ボタンフェイステキストはメニューコマンド訳を自動再利用します。
* **`msctls_statusbar32`（`ctrl_id: 59393`）**：`index` ごとの `"panes"` に分かれ、完全一致 `src`/`dst` または正規表現ルールに対応。

---

## 8. メッセージボックス（`message_boxes`）

Becky! のシステムメッセージボックスの 9 割以上はタイトルが `"Message from Becky!"` で共通しており、一部は実行時に Windows フォルダパスのような動的タイトルを使用します。そのため、メッセージボックスは完全一致・正規表現の両タイトルに対応する**タイトルでグループ化した 2 階層構造**を採用しています：

```json
"message_boxes": [
  {
    "title": { "src": "Message from Becky!", "dst": "Becky! 提示信息" },
    "message": [
      {
        "mode": "exact",
        "src": "Are you sure you want to empty Trash box?",
        "dst": "确认要清空垃圾箱吗？"
      },
      {
        "mode": "regex",
        "pattern": "^Do you want to delete the following entry from the address book\\?\\nName: (.*)\\nE-mail: (.*)$",
        "replace": "确认要从地址簿中删除这个条目？\n\n姓名：$1\n邮件：$2"
      }
    ]
  },
  {
    "title": {
      "__COMMENT__": "[File→System→Change Data Folder]",
      "mode": "regex",
      "pattern": "^[A-Za-z]:\\\\(?:[^\\\\/:*?\"<>|\\r\\n]+\\\\)*$"
    },
    "message": [
      {
        "mode": "exact",
        "src": "The program will be terminated to change the data folder.\nPlease restart the program and specify a new location of the data folder.\n\n!!! WARNING !!!\nIf you change the data folder, you will no more be able to see the data you are currently viewing including e-mail messages and address books. You will have to set up mailbox settings from scratch.",
        "dst": "程序将关闭以更改数据文件夹。\n请重新启动程序，并指定新的数据文件夹位置。\n\n!!! 警告 !!!\n更改数据文件夹后，将无法再查看当前数据（包括邮件和地址簿），且需重新配置所有邮箱设置。"
      }
    ]
  }
]
```

* **`title`**：2 つのモードをサポートします：
  * **完全一致モード**（`src` / `dst`、既定）：タイトルを完全一致で照合し、`dst` へ翻訳します。
  * **正規表現モード**（`"mode": "regex"`、`"pattern"`、任意で `"replace"`）：実行時に変化するタイトル（Windows ディレクトリパスなど）を照合します。`"replace"` を省略または空にすると、タイトルを書き換えずにメッセージボックスの特定のみを行います。
* **`message`**：そのタイトル配下の順序付き本文ルール配列：
  * **`mode: "exact"`**：動的な値を含まない固定本文用。
  * **`mode: "regex"`**：動的な値（名前、メールアドレス、件数、パスなど）を含む本文用。キャプチャグループ（`$1`、`$2` など）で動的な値をそのまま保持します。JSON 内の改行は `\n` で表記し、正規表現メタ文字（`\?`、`\.` など）は適切にエスケープしてください。
* **照合フロー**：
  1. **2 段階タイトル照合**：まずすべての**完全一致タイトル**グループを配列順に評価し、一致するものがなかった場合にのみ**正規表現タイトル**グループを配列順に評価します。これにより汎用的な正規表現タイトルが完全一致グループを誤って飲み込むのを防ぎます。
  2. **本文照合**：一致したタイトルグループ内の `message` 配列を**先頭から順に照合し、最初に一致したルールを適用**します。より具体的なルールを前方に配置してください。
  3. **タイトル単独翻訳**：翻訳可能なタイトルグループに一致したものの `message` 内のどのルールも本文に一致しない場合、プラグインはタイトルのみを翻訳し、本文は元のテキストのまま保持します。
* **対象外**：
  * 標準ボタン（OK / キャンセル / はい / いいえ）は Windows の表示言語に自動的に従うため、データに記述する必要はありません。
  * タイトルが `NULL`（無タイトル）のメッセージボックスは処理対象外です。

---

## 9. 実行時の安全制限（セーフティリミット）

`B2.exe` の安定性を保護するため、`locale.dll` は読み込み時に厳格な制限（`src/limits.hpp`）を検証します。いずれかを超過した場合、そのファイルまたはルールは拒否され、安全に英語 UI へフォールバックします：

| 制限項目 | 上限値 | 説明 |
| :--- | :--- | :--- |
| 単一ファイルサイズ（`kMaxJsonFileBytes`） | `2 MB` | 単一 `.json` 言語ファイルの最大 UTF-8 バイト数。 |
| ネスト深度（`kMaxNestingDepth`） | `20` | JSON オブジェクト／配列の最大ネスト階層。 |
| 文字列長（`kMaxStringBytes`） | `4096` バイト | 単一 JSON 文字列の最大 UTF-8 バイト長。 |
| 正規表現パターン長（`kMaxRegexPatternBytes`） | `256` バイト | 単一正規表現 `pattern` の最大 UTF-8 バイト長。 |
| 正規表現入力長（`kMaxRegexInputChars`） | `1024` 文字 | 実行時に正規表現で評価される最大 UTF-16 文字数。 |
| 配列要素数（`kMaxArrayElements`） | `512` | 任意の JSON 配列（`commands`、`items`、`message` など）の最大要素数。 |
| 実行時 ComboBox 項目数（`kMaxComboItemsRuntime`） | `4096` | 実行時に `ComboBox` で処理される最大項目数。 |
| 言語ファイル数（`kMaxLocaleFiles`） | `32` | `PlugIns\locale\` でスキャンされる `.json` ファイルの最大数。 |
| ロケール ID 長（`kMaxLocaleIdLength`） | `32` 文字 | `locale` の最大文字長（`^[A-Za-z0-9_-]{1,32}$`）。 |
| ジオメトリ調整幅（`kMaxGeometryAdjustPixels`） | `[-100, 100]` px | `widen_by` / `move_by` の許容符号付きピクセル範囲。 |
| 最小コントロール幅（`kMinControlWidth`） | `12` px | 負の `widen_by` で縮小する際に保護される最小幅。 |

---

## 10. 配置方法

* `locale.dll` を Becky! の `PlugIns\` フォルダに配置します。
* `<locale_id>.json` を `PlugIns\locale\` フォルダに配置します。
* **Tools → UI Language** から言語を選択し、Becky! を再起動します。ルールに一致しない UI 要素は英語原文のまま保持されます。
