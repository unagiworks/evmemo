# EvMEMO 開発ガイド（AI エージェント向け）

EvMEMO は Win32 API と C で書かれた、常駐型のメモアプリです。
本体（EVMEMO.EXE）と、常駐しない部分をまとめた DLL（EVMEMO.DLL、`src/evdll/`）でできています。

- 版は `src/version.h` の `VERSION_NUMBER`（例：`2.00`）と `VERSION_SUFFIX`（ベータ版では `beta5` など。正式版では空）で決まります。`VERSION_INT`（例：`200`）も一緒に直します。
  - `src/version.h` は EXE（`src/evmemo/evmemo.h` 経由）と DLL（`src/evdll/evdll.h` 経由）の両方が読むので、版を書くのはここだけです。EXE は起動時に DLL の版（`EVDLL_VERSION_INT`）と `VERSION_INT` を比べ、違えば終了します。
  - GitHub Actions のワークフローも `src/version.h` から配布 zip の名前を決め、タグと照らし合わせます。
  - rc の VERSIONINFO（エクスプローラーのプロパティの版）は別に直します（「多言語化」の節）。
  - アーキテクチャ名（x86 / x64 / ARM64）も `src/version.h` で決めます。`VERSION_ARCH` は About ダイアログの版の表示（例：`2.00 (ARM64)`）に、`FILEDESC_EXE` / `FILEDESC_DLL` は EXE と DLL の VERSIONINFO の `FileDescription`（例：`EvMEMO (ARM64)`。タスクマネージャーにも出る）に使います。C では `_M_ARM64` などで、rc では `src/evmemo/EvMemo.vcxproj` と `src/evdll/evdll.vcxproj` が定義する `EV_PLATFORM_<Platform>` で見分けます。言語 DLL はどのアーキテクチャでも共通なので、アーキテクチャ名を入れません。

## フォルダーの構成

トップの階層には、文書と設定（`README.md`、`LICENSE`、`CONTRIBUTING.md`、`EVMEMO.TXT`、`AGENTS.md`、`CLAUDE.md`、`.editorconfig`、`.gitattributes`、`.gitignore`、`.github/`）、ソリューション（`EvMemo.sln`）、出力先と PDB の名前の設定（`Directory.Build.props`、`Directory.Build.targets`）、`help/` だけを置きます。ソースは `src/` にまとめます。

- `src/version.h`：版（EXE と DLL の共通）
- `src/evmemo/`：本体（EVMEMO.EXE）。`*.c` / `*.h`（main.c、card.c、edit.c、file.c、hotkey.c など）、リソース（`EvMemo.rc` / `resource.h`、`evmemo.ico`、`movepoin.cur`、`EvMemo.manifest`）、プロジェクト（`EvMemo.vcxproj`）
- `src/evdll/`：DLL（設定ダイアログ、検索など）。リソースは `evdll.rc` / `evdllres.h`
- `src/lang/`：言語 DLL（`EVMEMO.<言語>.DLL`）。`src/lang/evlang.h` が文字列の ID、`src/lang/<言語>/lang.rc` が各言語のダイアログと文字列
- `help/`：オンラインヘルプ（言語ごとに `help/<言語>/evmemo-help2.html`）
- `EVMEMO.TXT`：配布用の説明書と更新履歴
- `.github/workflows/build.yml`：Release（x86 / x64 / ARM64）のビルドと配布 zip を作る GitHub Actions（手動実行と、タグの push で動く）
- 出力先は `Directory.Build.props` で、すべてのプロジェクトに共通に決めています（各 vcxproj には `OutDir` / `IntDir` を書きません）。ビルドした EXE、EVMEMO.DLL、言語 DLL は `bin\<アーキテクチャ>\<構成>\`（例：`bin\x86\Release\`、`bin\ARM64\Debug\`）に、中間ファイルは `obj\<アーキテクチャ>\<構成>\<プロジェクト>\` に出ます。アーキテクチャの名前は、Win32 を `x86` にして配布 zip のフォルダー名にそろえています。リンカーの PDB は、`Directory.Build.targets` で拡張子まで含めた名前（`EVMEMO.EXE.pdb`、`EVMEMO.DLL.pdb`）にしています（EXE と DLL が同じ名前で同じフォルダーに出るため）。`bin/` と `obj/` は Git に入れません（`.gitignore`）。
- フォルダーをまたぐ `#include` は相対パスで書いています（`src/evmemo/evmemo.h` の `..\version.h`、`..\evdll\evdll.h` など）。フォルダーを動かすときは、`#include`、`EvMemo.sln` のプロジェクトのパス、`Directory.Build.props`、`build.yml` の `src\version.h` と出力先（`$archMap`）を一緒に直してください。

## 文字コード（必ず守る）

ファイルによって文字コードが違います。書き換える前に先頭のバイトを確かめ、同じ文字コードで書き戻してください。

| ファイル | 文字コード |
|---|---|
| `*.c`、`*.h` | UTF-8（BOM 付き） |
| `*.rc`（`src/evmemo/EvMemo.rc`、`src/evdll/evdll.rc`、`src/lang/<言語>/lang.rc`） | UTF-8（BOM 付き、`#pragma code_page(65001)`） |
| `EVMEMO.TXT` | UTF-8（BOM 付き） |
| `*.sln`、`*.vcxproj`、`*.vcxproj.filters`、`Directory.Build.props`、`Directory.Build.targets` | UTF-8（BOM 付き。Visual Studio が保存するときと同じ） |
| `EvMemo.manifest` | UTF-8（BOM なし） |

- 改行は、ソース、rc、`EVMEMO.TXT`、プロジェクトのファイル（`Directory.Build.props`、`Directory.Build.targets` を含む）が CRLF、`*.md`、`help/`、`.github/` などが LF です。今の改行を変えないでください。`.gitattributes` の `* -text` で、Git が改行を変換しないようにしています（`core.autocrlf` の設定にかかわらず、コミットしたときのまま）。新しいファイルも、同じ種類のファイルに改行を合わせてください。
- rc はテキストとして直接編集してください。Visual Studio のリソースエディターでは保存しないでください（保存すると rc が壊れ、`src/lang/<言語>/resource.h` などの不要なファイルもできます）。見た目を確かめるために開くのはかまいません。
- rc を UTF-16 で保存しないでください（Git の差分が見えなくなります）。
- `*.c` と `*.h` は、ハードタブでインデントします。タブの幅は 4 です。型と変数名の間や行末のコメントも、タブの幅 4 で桁をそろえています。rc は、スペース 4 つでインデントします。どちらも `.editorconfig` に書いてあります（GitHub やエディターがこの幅で表示します）。

- 先頭 3 バイトが `EF BB BF` なら UTF-8（BOM 付き）です。
- ASCII として書き戻すと、日本語のコメントが `?` に化け、BOM も消えます。
- 書いたあとは `git diff` で、意図しない行が変わっていないかを確かめてください。

## ビルド

Visual Studio 2026（v18）の MSBuild で、ソリューションをビルドします。

```
"C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" EvMemo.sln /p:Configuration=Release /p:Platform=x64
```

- 構成は Release / Debug、プラットフォームは x86（Win32）/ x64 / ARM64 の計 6 通りです。変更したら 6 通りともビルドが通ることを確かめてください。
- Debug x86 で LNK1000 が出たときは `/t:Rebuild` を付けて再ビルドします。
- LNK1104（EXE を開けない）は、EvMEMO が起動中で EXE がロックされているためです。作者が使っている EvMEMO は勝手に終了させず、作者に終了を頼んでください。

## 動作確認のときの注意

- 作者が実際に使っているデータファイル（EVMEMO.DAT）には触らないでください。テストではコピーしたデータファイルを使い、コマンドラインでそのパスを渡します。
- テストで起動したプロセスは、PID を指定して終了させてください（プロセス名で一括終了しない）。
- 「ほかのアプリ」の役のウィンドウには、テスト用に自分で作ったウィンドウ（PowerShell の WinForms など）を使ってください。Windows 11 のメモ帳は、すでに開いているメモ帳のタブになることがあり、作者のメモ帳に影響します。
- EvMEMO は既定ではウィンドウを隠して常駐します。データファイルの `FLAGS` の 8（常駐しない）を付けるかどうかで、起動時の状態が変わります。ホットキーまわりを試すときは、両方の場合を確かめてください。ただし、データファイルを新しく作ったとき（`FileLoad` が `FILELOAD_NEW` を返したとき）は、設定にかかわらずウィンドウを表示して起動します。
- `FLAGS` の 16（通知領域にアイコンを置かない）を付けると、ウィンドウを隠さずに最小化して常駐します（起動したときと、ホットキーで引っ込めたとき）。アイコンから呼び出せないので、設定ダイアログではホットキーの指定が必須になります。

## フットプリント（常駐部分を小さく保つ）

- プログラム本体（EVMEMO.EXE）のフットプリントは、最小限に抑える方針です。本体は常駐するので、コードとメモリーを増やさないようにしてください。
- 一時的にしか使わない処理や、大きくなる処理（ダイアログ、検索など）は、DLL（EVMEMO.DLL、`src/evdll/`）に書きます。DLL は使うときだけ読み込み（`misc.c` の `LoadEvDll`）、終わったら `FreeLibrary` で解放します。
- ビルドするたびに、各ファイルのサイズの増減を報告してください。
  - 対象は、Release の x86 / x64 / ARM64 それぞれの EVMEMO.EXE と EVMEMO.DLL、言語 DLL（`EVMEMO.<言語>.DLL`）です。
  - 変更前のサイズ（変更前のビルドか、直前のコミットのビルド）と比べ、バイト数と増減を表にします。

## 仕様上の決まり

- URL を開く処理（ShellExecute）が失敗しても、何も通知しません（確定した仕様）。
- `SetDefaultDllDirectories` は使いません。
- URL は Ctrl なしの単純なクリックで開きます（キーボード主体のツールのため）。

## 多言語化（言語 DLL）

- 画面に出る文字列とダイアログは、言語 DLL（`EVMEMO.<言語>.DLL`、リソースだけの DLL）に置きます。ソースに日本語や英語の文字列を直接書かないでください。
  - EXE は `LangStr( IDS_xxx )`（misc.c）、EVMEMO.DLL は `LangStr` と `LangDialogBox`（evdll.c）で読みます。
  - 文字列を足すときは、`src/lang/evlang.h` に ID を足し、**すべての言語**の `lang.rc` に同じ ID の文字列を書きます。
  - ダイアログを変えるときも、すべての言語の `lang.rc` を直します。ダイアログの中のアイコンは EVMEMO.DLL のものが使われます。
  - フォントの既定値（`IDS_FONT_UI`、`IDS_FONT_EDIT`）も言語 DLL が持ちます。
- 言語は Windows の表示言語で自動的に選びます（設定で選ぶ機能はありません）。`ja-JP` なら `EVMEMO.ja-JP.DLL`、`EVMEMO.ja.DLL` の順に探し、無ければ英語（`EVMEMO.en.DLL`）を使います。英語の DLL も無ければ、英語のメッセージを出して終了します。
- 古い言語 DLL と組み合わせられない変更（ID の意味を変えるなど）をしたら、`EVLANG_VERSION` と各 `lang.rc` の `IDS_LANG_VERSION` を上げます。合わない言語 DLL は使われません。
- 言語 DLL のバージョン情報（エクスプローラーのプロパティ）の版は、`src/lang/evlang.h` の `EVLANG_FILEVERSION` / `EVLANG_FILEVERSION_STR` にまとめてあります。版を上げるときは、`EvMemo.rc` と `src/evdll/evdll.rc` の VERSIONINFO と一緒に直してください。正式版では、プレリリースのフラグ（`EVLANG_FILEFLAGS` と各 rc の `FILEFLAGS 0x2L`）を外します。`EVLANG_VERSION` とは別のものです。
- DLL のファイル名は、データファイル（`<EXE の名前>.DAT`）と同じく EXE の名前に合わせます。EXE が `MEMO.EXE` なら `MEMO.DLL`、`MEMO.<言語>.DLL` を探し、無ければ `EVMEMO.DLL`、`EVMEMO.<言語>.DLL` を使います（`misc.c` の `MakeSiblingPath`、`GetEvDllPath`、`LangTryLoad`）。どれも EXE と同じフォルダーのフルパスで読み込みます。
- 言語を足すときは、`src/lang/en` をコピーして `src/lang/<言語>` を作り、プロジェクト名、`TargetName`（`EVMEMO.<言語>`）、`ProjectGuid` を変えてソリューションに加えます。
- 言語 DLL のプロジェクトでは、文字列を NUL で終わらせる設定（`NullTerminateStrings`）を外さないでください。`LangStr` はリソースの文字列を直接指しています。
- 配布 zip の各アーキテクチャのフォルダーには、EXE と EVMEMO.DLL に加えて言語 DLL（今は `EVMEMO.en.DLL` と `EVMEMO.ja.DLL`）を入れます。
  - 言語 DLL は、どのフォルダーにも **x86 のビルド（`bin\x86\Release\EVMEMO.<言語>.DLL`）** を入れ、中身をそろえます。本体は言語 DLL をデータファイル（`LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE`）として読むので、アーキテクチャが違っても使えます。この読み方を変えないでください。
  - ソリューションでは、手元で各構成をそのまま実行できるよう、言語 DLL を今までどおり構成ごとにビルドします。
- オンラインヘルプは日本語と英語のページがあります（「オンラインヘルプ」の節）。`EVMEMO.TXT` は、今は日本語だけです（英語版は保留）。

## オンラインヘルプ

- 本文は言語ごとに `help/<言語>/evmemo-help2.html`（UTF-8、BOM なし。今は `ja` と `en`）で、それぞれ WordPress の固定ページの本文になります。ページの URL は `https://www.unagiworks.net/evmemo/help2/<言語>/`（親ページ `help2` の子ページ）で、言語のコードは言語 DLL（`EVMEMO.<言語>.DLL`）と同じです。
- 内容を変えたときは、すべての言語のページを直してください。見出しの `id`（ページ内リンクの行き先）は、どの言語でもそろえます。画面の言葉（メニュー、設定、メッセージ）は、その言語の `lang.rc` の文字列に合わせます。
- 親ページ `help2` の本文は `help/evmemo-help2-top.html`（言語を選ぶページ）です。
- 本体の F1（オンラインヘルプ）は、言語 DLL の `IDS_HELP_URL`（その言語のページの URL。`https://www.unagiworks.net/evmemo/help2/<言語>/`）の末尾に `?v=<版>` を付けて開きます（`misc.c` の `DoHelp`）。言語を足すときは、その言語のページを作り、`lang.rc` の `IDS_HELP_URL` をそのページの URL にします（まだページが無ければ、英語のページなどの URL を書きます）。`IDS_HELP_URL` が無い言語 DLL（古い言語 DLL など）では、F1 を押しても何もしません。
- 書き換えたら `help` フォルダーで `perl make-wxr.pl` を実行し、`evmemo-help2.wxr.xml`（すべての言語のページのインポート用）と `<言語>/help-preview.html`（確認用）を作り直してください。言語を足すときは、`make-wxr.pl` の `@LANGS` にも足します。
- 配布用のランディングページ（EvMEMO の紹介、ダウンロード、その版で追加・変更された機能、ソースコード）の本文は `help/<言語>/evmemo-landing.html` です。URL は、日本語が `https://www.unagiworks.net/evmemo/`、英語が `https://www.unagiworks.net/evmemo/en/` です。WXR には入れず、WordPress の固定ページに本文を貼り付けます。`perl make-wxr.pl` で、確認用の `<言語>/landing-preview.html` もできます。
  - 紹介と追加・変更された機能は、ヘルプには書かず、ランディングページに書きます。ランディングページからヘルプの項目へは、ヘルプのページの URL に `#<見出しの id>` を付けてリンクします。見出しの `id` を変えるときは、ランディングページのリンクも直してください。
  - ダウンロードのリンクは、サイトの配布のプラグイン（Simple Download Monitor）の項目を、プラグインのショートコード（`[sdm_download id="<番号>" fancy="0"]`。行の先頭から単独で書く）で出します。プラグインの項目が GitHub の Release へリンクします。版を上げるときは、ランディングページの版と日付を直し、項目を作り直したときは `id` も直します。
- スクリーンショットは `help/img/` に置きます（日本語は `evmemo-<名前>.png`、英語は `evmemo-<名前>-en.png`）。本文では WordPress のメディアライブラリの URL で参照しています。撮り直すときはファイル名を変えないでください。
- スクリーンショットは、表示スケール 200% で撮ります（高 DPI の画面でもくっきり見せるため）。`<img>` の `width` / `height` には、実際の大きさの半分を書きます。英語の画面は、テスト用のコピーから `EVMEMO.ja.DLL` を外して撮ります。
- スクリーンショットは、テスト用のデータファイルで起動したテスト用のコピーから撮ります。作者のデータは写さないでください。

## Git とリリース

- URL の書き方：ディレクトリで終わる URL は `/` で終えます（例：`https://www.unagiworks.net/evmemo/`）。ドメイン名で終わる URL（`https://www.unagiworks.net`）には `/` を付けません。GitHub のリポジトリのページのように、サービスが公式に使う形があるものは、その形のままにします（`https://github.com/unagiworks/evmemo`）。
- リポジトリの URL は `https://github.com/unagiworks/evmemo` です。About ダイアログ（`src/evdll/evdll.c` の `aboutLink`）、`EVMEMO.TXT`（更新履歴、「ソースコードについて」、「連絡先」）、`README.md`、`CONTRIBUTING.md`（Issue の URL）、ランディングページ（`help/<言語>/evmemo-landing.html` の「ソースコード」）に載せているので、変えるときはそろえてください。

- 配布 zip（`EVMM*.zip`）は、GitHub Actions のワークフロー（Build EvMEMO）で作ります。リポジトリにはコミットしません（`.gitignore` で除外）。
- ワークフローは、`SHA256SUMS.txt` に載せたファイル（配布 zip と、zip の中の `EVMEMO.TXT`、EXE、DLL）に、ビルドの来歴の attestation（`actions/attest`）を付けます。確かめるときは `gh attestation verify <ファイル> -R unagiworks/evmemo` を使います。Release の attestation（`gh release verify`）は、Release を immutable にしているので GitHub が自動で付けます（別のものです）。
- `.github/FUNDING.yml` で、リポジトリに Sponsor ボタンを出します（GitHub Sponsors は組織 `unagiworks` で設定済み。`custom` はランディングページの URL）。

## 外部からの協力（CONTRIBUTING.md）

- 外部からの協力の決まりは `CONTRIBUTING.md`（日本語と英語）にあります。Issue（不具合の報告、要望、質問）だけを受け付け、PR は原則として受け付けません。機能を足したい人には、fork して自由に楽しんでもらうよう案内しています。
- fork した版では、About ダイアログ（`IDS_ABOUT_CREDIT` と `src/evdll/evdll.c` の `aboutLink`）のクレジット（著作権表示やアイコンのデザイナーの表示）や連絡先などを、書き換えても消してもかまわない、と `CONTRIBUTING.md`（日本語と英語）に書いています。残してもらうのは、`LICENSE` の著作権表示とライセンス文だけです（MIT ライセンスの条件）。
- 例外として PR を取り入れる場合は、そのコードを MIT ライセンスで提供されたものとして扱います（CLA や DCO の署名は求めません）。

## ライセンス

- ソースコードは MIT ライセンスです（`LICENSE`。Copyright (c) 1998-2026 Takamasa IMAMURA (EvMEMO)。末尾の「(EvMEMO)」は、どの作品のライセンスかを示す表示上のもの）。`LICENSE` の本文と著作権表示は、作者に頼まれないかぎり変えないでください。
- 著作権表示の名前は「Takamasa IMAMURA」にそろえています。About ダイアログ（`IDS_ABOUT_CREDIT`）、各 rc の VERSIONINFO の `LegalCopyright`、`EVMEMO.TXT` の冒頭では、後ろにハンドル名を付けて「Takamasa IMAMURA [UNAGI]」と書きます（`LICENSE` と `README.md` は付けません）。
- 各 rc の VERSIONINFO の `LegalCopyright`（エクスプローラーのプロパティ）の年は「1998」だけにしています（毎年の更新を要らなくするため）。About ダイアログは「1998-2026」のような範囲です。
- About ダイアログと `EVMEMO.TXT` では、「本プログラムは MIT ライセンス」とは書かず、「ソースコードは MIT ライセンスで公開しています」と書きます。公式の配布 zip には、別の条件（「転載等について」の「配布アーカイブについて」）があるためです。
- EvMEMO のアイコン（`src/evmemo/evmemo.ico` と、同じ中身の `src/evdll/evmemo.ico`。小アイコンも `evmemo.ico` から読みます）は、作者とは別のデザイナーがデザインしたものです。デザイナーから、MIT ライセンスで配布することの同意を得ています。ライセンスの表記は求められていないので、`LICENSE` には書いていません。
  - ほかのアイコン（`src/evdll/` のボタンなどのアイコン、`movepoin.cur`）は対象外です。
- 公式の配布 zip の再配布・転載の条件は、ソースコードとは別に `EVMEMO.TXT` の「転載等について」で決めています（「配布アーカイブについて」と「ソースコードについて」に分けて書いてあります）。
- **お願い：** 改造したものを配布するときは、公式版と取り違えられないよう、改造版であることがわかるようにしてもらいます（README やバージョン情報に書くなど）。名前を変えるかどうかは自由です（変えるよう求めないのは、本流への追従が難しくなるため）。データファイルの形式を変えて本流と互換でなくするときは、データファイルの `MAGICKEY`（`file.c` の `MAGICKEY_STRING`）を本流と違う値にしてもらいます（本流は MAGICKEY が違うデータファイルを読み込まず、書き込みもしないので、取り違えて起動してもデータが壊れない）。どちらも MIT ライセンスの条件ではなく、作者からのお願いです（MAGICKEY のお願いは `README.md` と `file.c` のコメントにだけ書きます。本流への協力の決まりである `CONTRIBUTING.md` と、実装の詳細を書かない `EVMEMO.TXT` には書きません）。改造版であることがわかるようにするお願いは、同じ内容を `README.md`、`EVMEMO.TXT`、`CONTRIBUTING.md`（日本語と英語）にも書いているので、変えるときはそろえてください。
