#include	<windows.h>
#include	"evmemo.h"
#include	"taskbar.h"
#include	"resource.h"
#include	"misc.h"



BOOL	TaskBarAdd( HWND hwnd )
{
	NOTIFYICONDATA	tnid ;

	tnid.cbSize = sizeof( NOTIFYICONDATA ) ;
	tnid.hWnd   = hwnd ;
	tnid.uID    = ID_TASKBAR ;
	tnid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP ;
	tnid.uCallbackMessage = WM_TASKTRAY ;
	tnid.hIcon  = hIcon_EvMEMO_sml ;
	lstrcpyn( tnid.szTip, PROGRAM_NAME, ARRAYSIZE(tnid.szTip) ) ;
	Shell_NotifyIcon(NIM_DELETE, &tnid);		// majinai
	if (! Shell_NotifyIcon(NIM_ADD, &tnid) ) {	// ERROR_TIMEOUT
		int retrycount = 0;
		while(! Shell_NotifyIcon(NIM_MODIFY, &tnid) ) {
			Sleep(1000);
			if ( Shell_NotifyIcon(NIM_ADD, &tnid) ) break;
			if ( ++retrycount > 5 ) return FALSE;
		}
	}
	return TRUE ;
}

BOOL	TaskBarDelete( HWND hwnd )
{
	NOTIFYICONDATA	tnid ;
	tnid.cbSize = sizeof( NOTIFYICONDATA ) ;
	tnid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
	tnid.hWnd   = hwnd ;
	tnid.uID    = ID_TASKBAR ;
	Shell_NotifyIcon( NIM_DELETE, &tnid ) ;
	return TRUE ;
}


int	TaskBarClick( HWND hwnd, WPARAM wParam, LPARAM lParam )
{
	HMENU	hmenu = CreatePopupMenu() ;
	POINT	pt ;
//	AppendMenu( hmenu, (pSettings->nAlwayTop == TRUE ? MFT_STRING|MFS_CHECKED|MFS_GRAYED : MFT_STRING|MFS_GRAYED), IDM_ALWAYTOP, "常に手前に表示(&T)" ) ;
	AppendMenu( hmenu, MFT_STRING, IDA_PROP, LangStr( IDS_MENU_SETTING ) ) ;
	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_HELP, LangStr( IDS_MENU_HELP ) ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_ABOUT, LangStr( IDS_MENU_ABOUT ) ) ;
	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_EXIT, LangStr( IDS_MENU_EXIT ) ) ;
	GetCursorPos( &pt ) ;
	TrackPopupMenu( hmenu, TPM_RIGHTBUTTON|TPM_TOPALIGN|TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, NULL ) ;
	/* 通知領域のメニューは、SetForegroundWindow（呼び出し元）の後に何かメッセージを送らないと、
	   メニューの外をクリックしても閉じなかったり、2 回目にすぐ閉じたりする（Microsoft が案内している対策） */
	PostMessage( hwnd, WM_NULL, 0, 0L ) ;
	DestroyMenu( hmenu ) ;
	return 0 ;
}
