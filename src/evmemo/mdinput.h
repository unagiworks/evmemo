#pragma once

/*
 * Markdown入力補助
 * リスト・チェックボックス・番号付きリスト・引用の行で Enter を押したとき、
 * 次の行の行頭に同じ記号（番号は+1、チェックボックスは空欄の [ ]）とインデントを自動で追加する。
 * 本文が空の列挙行で Tab を押したときは記号を消してインデントし、
 * 行頭の "- [" の後ろにスペースを入力したときは "- [ ] " に補完する。
 */

BOOL MdInputOnReturn( HWND hwnd ) ;
BOOL MdInputOnTab( HWND hwnd ) ;
BOOL MdInputOnSpace( HWND hwnd ) ;

/* チェックボックス "[?]" のクリック切替（EDIT のサブクラスプロシージャから呼ぶ） */
BOOL MdInputPreProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result ) ;
void MdInputPostProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam ) ;

/* チェックボックス行のキーボードでのチェック切替（Ctrl+Enter）。切り替えたら TRUE */
BOOL MdInputToggleCheckbox( HWND hwnd ) ;
