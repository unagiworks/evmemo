#include	<windows.h>
#include	<commctrl.h>
#include	"evmemo.h"
#include	"card.h"
#include	"status.h"


int UpdateStatusBar( STATUSENUM mode )
{
	STATUSENUM StatMode = UNKNOWN ;
	WCHAR	buff[16] ;
	int		modflug = (int)SendMessage( hwnd_Edit, EM_GETMODIFY, 0, 0L ) ;
	int		pagemax ;
	HWND	hfocuswnd = GetFocus() ;
	WCHAR	*modestr[]={ L"", L"INDEX", L"TITLE", L"EDIT", L"RENAME" } ;
	WCHAR	*fontstr[]={ L"U", L"S", L"M", L"L" } ;

	if( hfocuswnd == hwnd_TabCtrl )	StatMode = INDEX ;
	if( hfocuswnd == hwnd_Edit )	StatMode = EDIT ;
	if( hfocuswnd == hwnd_IndexEdit )	StatMode = RENAME ;
	if( hfocuswnd == GetTopWindow( hwnd_ComboBox ) || hfocuswnd == hwnd_ComboBox )	StatMode = TITLE ;
	if( StatMode != UNKNOWN ) hCurrentWnd = hfocuswnd ; else hCurrentWnd = NULL ;
	lstrcpy( buff, modestr[ StatMode ] ) ;
	SendMessage( hwnd_StatusBar, SB_SETTEXT, (WPARAM)1, (LPARAM)buff ) ;
	pagemax = CardGetPageMaxNum() ;
	if( pagemax == 0 ) lstrcpy( buff, L"--/--" ) ;
	else wsprintf( buff, L"%02d/%02d", CardGetActivePageNum() + 1, pagemax ) ;
	SendMessage( hwnd_StatusBar, SB_SETTEXT, (WPARAM)2, (LPARAM)buff ) ;
	SendMessage( hwnd_StatusBar, SB_SETTEXT, (WPARAM)3, (LPARAM)(modflug == TRUE ? L"MODIFY" : L"" ) ) ;
	SendMessage( hwnd_StatusBar, SB_SETTEXT, (WPARAM)4, (LPARAM)fontstr[ pSettings->FontSize ] ) ;
	return 0 ;
}


/***
int UpdateStatusLineNumber( CHARRANGE* cr )
{
   int nLineMin, nLineMax;
   WCHAR buff[16] ;

   // 各位置の行番号を取得する。
   //...........................
   nLineMin = SendMessage( hwnd_Edit, EM_LINEFROMCHAR,
                           cr->cpMin, 0 );
   nLineMax = SendMessage( hwnd_Edit, EM_LINEFROMCHAR,
                           cr->cpMax, 0 );
	wsprintf( buff, L"%04d/%04d", nLineMin, nLineMax ) ;
	SendMessage( hwnd_StatusBar, SB_SETTEXT, (WPARAM)2, (LPARAM)buff ) ;
	return 0 ;
}
***/
#define STATUSPARTSNUM	5

int ResizeStatusBar( void )
{
	int StatParts[ STATUSPARTSNUM ] ;
	RECT	statrect ;
	GetClientRect( hwnd_StatusBar, &statrect ) ;
	StatParts[ 0 ] = statrect.right - DPI(174 + 25 ) ;
	StatParts[ 1 ] = statrect.right - DPI(119 + 25 ) ;
	StatParts[ 2 ] = statrect.right - DPI(81  + 25 ) ;
	StatParts[ 3 ] = statrect.right - DPI(30  + 25 ) ;
	StatParts[ 4 ] = statrect.right - DPI(16  + 25 ) ;
	SendMessage( hwnd_StatusBar, SB_SETPARTS, (WPARAM)STATUSPARTSNUM, (LPARAM)StatParts ) ;
	return 0 ;
}
