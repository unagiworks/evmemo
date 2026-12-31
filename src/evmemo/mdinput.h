#pragma once

/*
 * Markdown入力補助
 * リスト・チェックボックス・番号付きリスト・引用の行で Enter を押したとき、
 * 次の行の行頭に同じ記号（番号は+1、チェックボックスは空欄の [ ]）とインデントを自動で追加する。
 * 本文が空の列挙行で Tab を押したときは記号を消してインデントし、
 * Backspace を押したときは記号を消す（引用を除く）。
 */

BOOL MdInputOnReturn( HWND hwnd ) ;
BOOL MdInputOnTab( HWND hwnd ) ;
BOOL MdInputOnBackspace( HWND hwnd ) ;

/* チェックボックス "[?]" のクリック切替（EDIT のサブクラスプロシージャから呼ぶ） */
BOOL MdInputPreProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result ) ;
void MdInputPostProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam ) ;

/* チェックボックス行のチェック切替／それ以外の行のチェックボックス化（Ctrl+Enter）。処理したら TRUE */
BOOL MdInputToggleCheckbox( HWND hwnd ) ;
