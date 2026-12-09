#pragma once

#include	"..\version.h"
#include	"..\evdll\evdll.h"

#define	EvMEMO_TOPBLANK			48
#define	EvMEMO_LEFTBLANK		3
#define	EvMEMO_STATUSBLANK		16

/* ES_NOHIDESEL : フォーカスがほかにあっても選択範囲を表示する（検索ダイアログを開いたまま、見つかった場所が見えるように） */
#define	EDITSTYLE_WRAPON	(ES_NOHIDESEL|ES_AUTOVSCROLL|ES_LEFT|ES_MULTILINE|ES_WANTRETURN|WS_TABSTOP|WS_CHILD|WS_VISIBLE|WS_VSCROLL)
#define	EDITSTYLE_WRAPOFF	(ES_NOHIDESEL|ES_AUTOVSCROLL|ES_AUTOHSCROLL|ES_LEFT|ES_MULTILINE|ES_WANTRETURN|WS_TABSTOP|WS_CHILD|WS_VISIBLE|WS_VSCROLL|WS_HSCROLL)

#define		DPI(p)		MulDiv((p), iDpi, 96)
#define		DPI96(p)	MulDiv((p), 96, iDpi)

HWND		hwnd_BaseWindow ;
HWND		hwnd_Edit ;
HWND		hwnd_IndexEdit ;
HWND		hwnd_TabCtrl ;
HWND		hwnd_ComboBox ;
HWND		hwnd_Button_New ;
HWND		hwnd_Button_Delete ;
HWND		hwnd_StatusBar ;
HWND		hwnd_UnagiWorks ;
HWND		hwnd_SpinButton ;
HWND		hwnd_Button_Sendto ;
HWND		hwnd_Button_Wrap ;
HWND		hwnd_Button_Search ;
HWND		hCurrentWnd ;

HICON		hIcon_EvMEMO_sml ;
HICON		hIcon_New ;
HICON		hIcon_Delete ;
HICON		hIcon_SendTo ;
HICON		hIcon_Search ;
HICON		hIcon_UnagiWorks ;
HICON		hIcon_WrapOn ;
HICON		hIcon_WrapOff ;
HCURSOR		hCursor_MovePointer ;

HFONT	hfont ;
HFONT	hFontEdit ;

HINSTANCE	hInstance ;

BOOL		nWrapFlug ;

int iDpi ;
ATOM	HotKeyAtom ;			/* ver 1.32 */

volatile DIALOGSETTINGS *pSettings ;
volatile DIALOGSETTINGS ParameterSettings ;

// BOOL		nAlwayTop ;
// UINT		HotKeyMod ;
// UINT		HotKeyCode ;

// int			FontSize ;
// int			FontSizePoint[ 4 ] ;		/* [0]=カスタマイズのサイズ [1-3]=小中大のサイズ（今の定義は evdll.h の SETTINGS）*/
