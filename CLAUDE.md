@AGENTS.md

## Claude Code 向けの補足

- ファイルの編集には、文字コードを保てる Edit ツールを優先して使ってください。PowerShell の .NET IO で書き戻すときは、元と同じ文字コード（BOM の有無も含む）を指定します。
- Windows PowerShell 5.1 では、コミットメッセージをパイプで渡すと文字化けします。メッセージを一時ファイル（UTF-8、BOM なし。BOM を付けると件名の先頭に残ります）に書き、`git commit -F <ファイル>` でコミットしてください。
