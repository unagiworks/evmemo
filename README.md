# EvMEMO

[![Release: immutable](https://img.shields.io/badge/release-immutable-2ea44f?logo=github)](https://github.com/unagiworks/evmemo/releases/latest)

ホットキーひとつで呼び出せる、Windows 用の超小型常駐メモです。
マウスに触れずに、思いついたときにすぐメモがとれます。

- ホットキーでいつでも呼び出せ、メモの読み込みと保存は自動
- キーボードだけですべての操作ができる
- インデックス（タブ）とページでメモを分類できる
- URL のクリックでブラウザを開く、Markdown の入力補助、検索
- Win32 API と C で書かれたコンパクトなプログラム（ランタイムの DLL は不要）
- x86 / x64 / ARM64 に対応。日本語と英語で表示

## ダウンロード

- 配布ページ：<https://www.unagiworks.net/evmemo/>
- リポジトリ：<https://github.com/unagiworks/evmemo>

使い方と更新履歴は、[EVMEMO.TXT](EVMEMO.TXT) を見てください。

## ダウンロードしたファイルの検証 / Verifying downloads

[Releases](https://github.com/unagiworks/evmemo/releases) で配布している配布 zip には、次の証明（attestation）が付いています。[GitHub CLI](https://cli.github.com/)（`gh`）で検証できます。

> The distribution zip files on the Releases page carry the following attestation. You can verify them with the GitHub CLI.

- **Release attestations**（Immutable releases）: Release に添付されたファイルそのものであり、公開後に差し替えられていないことを証明します。

```powershell
# Release の添付ファイルと一致するかを検証 / Verify the file matches the release asset
gh release verify-asset v2.00 EVMM200M.zip -R unagiworks/evmemo
```

ファイル名とバージョンは、ダウンロードしたものに合わせて読み替えてください。

## ビルド

Visual Studio 2026（MSBuild、C++ によるデスクトップ開発）でビルドします。

```
MSBuild EvMemo.sln /p:Configuration=Release /p:Platform=x64
```

- 構成：`Release` / `Debug`
- プラットフォーム：`x86` / `x64` / `ARM64`
- 出力先：EXE と DLL は `bin\<アーキテクチャ>\<構成>\`（例：`bin\x64\Release\`。アーキテクチャは `x86` / `x64` / `ARM64`）、中間ファイルは `obj\`

GitHub Actions の「Build EvMEMO」ワークフローを手動で実行すると、Release の 3 構成（x86 / x64 / ARM64）をビルドし、配布 zip を Artifacts として作れます。`v*` のタグを push したときは、さらに下書きの GitHub Release を作り、配布 zip と `SHA256SUMS.txt` を添付します（公開は手動）。

## フォルダーの構成

| パス | 内容 |
|---|---|
| `src/version.h` | 版（本体と DLL の共通） |
| `src/evmemo/` | 本体（EVMEMO.EXE） |
| `src/evdll/` | 常駐しない部分（EVMEMO.DLL。設定ダイアログ、検索など） |
| `src/lang/` | 言語ファイル（EVMEMO.ja.DLL、EVMEMO.en.DLL） |
| `help/` | オンラインヘルプ |

開発の決まりは [AGENTS.md](AGENTS.md) にまとめています。

## 協力のしかた

不具合の報告や要望は、Issue で受け付けています。プルリクエストは原則として受け付けていません。機能を足したいときは、fork して自由にお楽しみください。詳しくは [CONTRIBUTING.md](CONTRIBUTING.md) を見てください。

## ライセンス

ソースコードは [MIT ライセンス](LICENSE) で公開しています。
Copyright (c) 1998-2026 Takamasa IMAMURA

- 公式の配布 zip の再配布・転載の条件は、[EVMEMO.TXT](EVMEMO.TXT) の「転載等について」を見てください。
- 改造したものを配布するときは、公式版と取り違えられないよう、改造版であることがわかるようにしてください（お願い）。
- データファイル（EVMEMO.DAT）の形式を変えて公式版と互換でなくした場合は、データファイルの `MAGICKEY`（`src/evmemo/file.c` の `MAGICKEY_STRING`）を公式版と違う値にしてください（お願い）。公式版は `MAGICKEY` が違うデータファイルを読み込まず、書き込みもしないので、取り違えて起動してもデータが壊れません。
