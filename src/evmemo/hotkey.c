#include	<windows.h>
#include	<commctrl.h>
#include	"resource.h"
#include	"evmemo.h"
#include	"hotkey.h"
#include	"file.h"
#include	"card.h"

/* HotKey 登録 */
int HotKeyRegist( HWND hwnd )
{
	HotKeyAtom = GlobalAddAtom( MAKEINTATOM( HOTKEY_START) ) ;
	if( pSettings->nHotKey != 0 )
	{
		int	ret = 0, hotmod = HIBYTE( pSettings->nHotKey ) ;

		if( hotmod & HOTKEYF_ALT )     ret |= MOD_ALT ;
		if( hotmod & HOTKEYF_SHIFT )   ret |= MOD_SHIFT ;
		if( hotmod & HOTKEYF_CONTROL ) ret |= MOD_CONTROL ;

		RegisterHotKey( hwnd, HotKeyAtom, ret, LOBYTE( pSettings->nHotKey ) ) ;	
	}
	return 0 ;
}

/* HotKey 解除 */
int HotKeyUnregist( HWND hwnd )
{
	UnregisterHotKey( hwnd, HotKeyAtom ) ;
	GlobalDeleteAtom( HotKeyAtom ) ;
	return 0 ;
}

/* HotKey 処理 */

int HotKeyFunc( HWND hwnd )
{
	HWND	hwndforeground = GetForegroundWindow();  //GetActiveWindow();
	WINDOWPLACEMENT	wp ;
	wp.length = sizeof( wp ) ;
	GetWindowPlacement( hwnd, &wp ) ;

	if (wp.showCmd == SW_SHOWMINIMIZED)
	{
		ShowWindow(hwnd, SW_RESTORE);
		SetForegroundWindow(hwnd);		/* 一度もアクティブになっていないと、表示しても前に出ないことがある */
	}
	else if( ShowWindow( hwnd, SW_SHOW ) == FALSE )
	{
		SetForegroundWindow(hwnd);		/* 同上（隠していたウィンドウを表示したとき） */
		SetFocus( hwnd_TabCtrl ) ;
	}
	else {
		if (hwndforeground == hwnd)
		{
			CardStoreContents();
			if (pSettings->bIconNotExist == FALSE)
			{
				ShowWindow(hwnd, SW_HIDE);
			}
			else {
				ShowWindow(hwnd, SW_MINIMIZE);		/* SW_SHOWMINIMIZED はアクティブのまま残るので、次のウィンドウをアクティブにする SW_MINIMIZE を使う */
			}
			if (CardGetModifyFlug() == TRUE) FileSave(hwnd);
		}
		else
		{
			SetForegroundWindow(hwnd);
		}
	}

	return TRUE ;
}

