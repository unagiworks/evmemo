#pragma once

/*
 * クリッカブルURL
 * EDITコントロール内の http:// / https:// で始まる文字列を
 * 青色＋アンダーラインで描画し、クリックで ShellExecute により開く。
 */

BOOL UrlPreProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result ) ;
void UrlPostProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam ) ;
BOOL UrlOpenAtCaret( HWND hwnd ) ;		/* Alt+Enter */
