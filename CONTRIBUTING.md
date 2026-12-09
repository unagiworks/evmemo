# EvMEMO への協力のしかた

EvMEMO に関心を持っていただき、ありがとうございます。
EvMEMO は作者ひとりで開発している個人のプロジェクトです。次の決まりで、ご協力をお受けしています。

（[English follows the Japanese text.](#contributing-to-evmemo-english)）

## 受け付けているもの

- **Issue（不具合の報告、要望、質問）を受け付けています。**（<https://github.com/unagiworks/evmemo/issues>）
- **プルリクエスト（PR）は、原則として受け付けていません。** コードの変更は作者が行います。直し方の案があれば、Issue に書いてください（コードの断片を貼ってもかまいません）。
- 例外として PR を取り入れる場合は、そのコードを、このプロジェクトと同じ MIT ライセンス（[LICENSE](LICENSE)）で提供されたものとして扱います。

## Issue の書き方

- 1 つの Issue には、1 つの話題だけを書いてください。
- 同じ内容の Issue がすでに無いか、先に探してください。

### 不具合の報告

次のことを書いてください。わかる範囲でかまいません。

- EvMEMO のバージョン（バージョン情報か、ステータスバーに出ます。例：2.00）
- 使っているビルドの種類（x86 / x64 / ARM64。バージョン情報に出ます）
- Windows のバージョン（例：Windows 11 24H2）と、表示言語
- ディスプレイの拡大率（例：150%）。複数のディスプレイを使っているときは、それぞれの拡大率
- 再現する手順、期待した動作、実際の動作
- 画面のようすが関係するときは、スクリーンショット

**データファイル（EVMEMO.DAT）は、そのまま添付しないでください。** メモの内容がそのまま公開されてしまいます。データが関係する不具合のときは、テスト用に作ったデータで再現できるか確かめてから、そのデータを添付してください。

### 要望

- 何をしたいのか（困っていること）と、どうなるとうれしいかを書いてください。
- EvMEMO は「キーボードだけで素早くメモをとる、小さな常駐メモ」を目指しています。この方針に合わないものや、作者が「対応しない」と決めたものは、お受けできないことがあります。

## セキュリティの問題

悪用できるおそれのある問題は、Issue に書かず、作者へメールで知らせてください（連絡先はバージョン情報のメールアドレスか、[EVMEMO.TXT](EVMEMO.TXT) の「連絡先」にあります）。

## 自分で機能を足したいとき（fork のすすめ）

公式版に入れられる機能には限りがあります。足したい機能や、自分好みの変更があれば、ぜひリポジトリを fork して、自由にお楽しみください。ソースコードは MIT ライセンスなので、自分用に改造するのも、改造したものを公開するのも自由です。

- 作者への連絡や許可は要りません。
- バージョン情報（About ダイアログ）のクレジットや連絡先などは、書き換えても消してもかまいません（[LICENSE](LICENSE) の著作権表示とライセンス文だけ残してください）。
- fork した版についてのお問い合わせには、作者はお答えできません。

## 改造版の配布について

改造したものを配布するときは、MIT ライセンスの条件（著作権表示とライセンス文を残すこと）を守ってください。また、公式版と取り違えられないよう、改造版であることがわかるようにしてください（作者からのお願いです）。

---

# Contributing to EvMEMO (English)

Thank you for your interest in EvMEMO. EvMEMO is a personal project developed by a single author.

## What is accepted

- **Issues (bug reports, feature requests, questions) are welcome.** (<https://github.com/unagiworks/evmemo/issues>)
- **Pull requests are generally not accepted.** All code changes are made by the author. If you have an idea for a fix, please describe it in an issue (code snippets are fine).
- If a pull request is accepted as an exception, its code is treated as contributed under the project's MIT License ([LICENSE](LICENSE)).

## Filing an issue

- Please search existing issues first and keep one topic per issue.
- For bug reports, please include your EvMEMO version, build (x86 / x64 / ARM64, shown in the About dialog), Windows version, display language, display scaling, and steps to reproduce.
- **Do not attach your data file (EVMEMO.DAT)** as it contains your memos. Reproduce the problem with test data instead.
- For feature requests, EvMEMO aims to be an ultra-lightweight, keyboard-driven resident memo pad, so requests that do not fit this goal may be declined.

## Security issues

- Please report security issues by email rather than in a public issue (see the email address in the About dialog, or "連絡先" in [EVMEMO.TXT](EVMEMO.TXT)).

## Forking and distributing modified versions

- **Want a new feature? Feel free to fork and enjoy!** The source code is under the MIT License, so you are free to modify it for yourself and to publish your changes. No permission is needed. The author cannot answer questions about forked versions.
- You are free to edit or remove the credits and contact details in the About dialog (just keep the copyright notice and license text in [LICENSE](LICENSE) as required by the MIT License).
- If you distribute a modified version, please follow the MIT License (keep the copyright notice and license text) and make it clear that it is a modified version so that it is not mistaken for the official version (a request from the author, not a license condition).
