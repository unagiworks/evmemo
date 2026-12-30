#include	<windows.h>
#include	<commctrl.h>
#include	"edit.h"
#include	"resource.h"
#include	"evmemo.h"
#include	"card.h"
#include	"status.h"
#include	"misc.h"
#include	"url.h"
#include	"mdinput.h"

static LONG_PTR	oldEditProc = 0 ;
static LONG_PTR	oldComboProc = 0 ;
static LONG_PTR	oldIndexProc = 0 ;
static LONG_PTR	oldTabProc = 0 ;

/*---------------------
自動インデント
Enter を押した行の行頭にスペース/TAB があれば、改行と一緒に同じインデントを次の行へ入れる。
（行頭のインデントの途中で押した場合は、キャレットより前の分だけ）
インデントだけの行で押した場合は、インデントを消して終える（改行はしない）。
Markdown入力補助のオン/オフに関係なく動く。インデントを入れた場合は TRUE
  ---------------------*/
static BOOL AutoIndentOnReturn( HWND hwnd )
{
	WCHAR	*text, *ins ;
	int		len, ls, le, p, n, i ;
	DWORD	selStart = 0, selEnd = 0 ;
	BOOL	done = FALSE ;

	len = GetWindowTextLength( hwnd ) ;
	if( len <= 0 ) return FALSE ;
	text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
	if( text == NULL ) return FALSE ;
	len = GetWindowText( hwnd, text, len + 1 ) ;
	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	if( (int)selStart > len ) goto finish ;

	/* 論理行（折り返しではなく改行で区切られた行）の範囲 */
	ls = selStart ;
	while( ls > 0 && text[ ls - 1 ] != L'\n' && text[ ls - 1 ] != L'\r' ) ls -- ;
	le = selStart ;
	while( le < len && text[ le ] != L'\r' && text[ le ] != L'\n' ) le ++ ;

	/* インデントだけの行なら、インデントを消して終える（改行はしない。Markdown入力補助と同じ） */
	if( selStart == selEnd && le > ls )
	{
		for( i = ls ; i < le && ( text[ i ] == L' ' || text[ i ] == L'\t' ) ; i ++ ) ;
		if( i == le )
		{
			SendMessage( hwnd, EM_SETSEL, (WPARAM)ls, (LPARAM)le ) ;
			SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)L"" ) ;
			done = TRUE ;
			goto finish ;
		}
	}

	/* インデントの終わり */
	p = ls ;
	while( p < (int)selStart && ( text[ p ] == L' ' || text[ p ] == L'\t' ) ) p ++ ;
	n = p - ls ;
	if( n == 0 ) goto finish ;		/* インデントなし：通常の改行 */

	/* 改行＋インデントを挿入（選択範囲があれば置き換え。Ctrl+Z で一度に戻せる） */
	ins = HeapAlloc( GetProcessHeap(), 0, ( n + 3 ) * sizeof( WCHAR ) ) ;
	if( ins == NULL ) goto finish ;
	ins[ 0 ] = L'\r' ;
	ins[ 1 ] = L'\n' ;
	for( i = 0 ; i < n ; i ++ ) ins[ 2 + i ] = text[ ls + i ] ;
	ins[ 2 + n ] = L'\0' ;
	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)ins ) ;
	HeapFree( GetProcessHeap(), 0, ins ) ;
	done = TRUE ;

finish :
	HeapFree( GetProcessHeap(), 0, text ) ;
	return done ;
}

/*---------------------
日付・時刻の入力（Ctrl+T：日付と時刻、Ctrl+D：日付だけ）
本文とページタイトルの欄で共通。形式は Windows の地域の設定（日付は短い形式、時刻は長い形式）で、
末尾に空白を 1 つ付ける。選択範囲があれば置き換える（Ctrl+Z で戻せる）。
入力欄の上限（EM_GETLIMITTEXT。タイトルは 127 文字）を超えるときは、何も入れない（一部だけ入れることはしない）
  ---------------------*/
static void InsertDateTime( HWND hwnd, BOOL bTime )
{
	WCHAR	szDate[ 128 ] ;
	WCHAR	szTime[ 128 ] ;
	WCHAR	szBuffer[ 260 ] ;
	DWORD	selStart = 0, selEnd = 0 ;
	DWORD	limit ;
	int		len ;

	szDate[ 0 ] = L'\0' ;
	szTime[ 0 ] = L'\0' ;
	if( GetDateFormat( LOCALE_USER_DEFAULT, DATE_SHORTDATE, NULL, NULL, szDate, 127 ) == 0 ) return ;
	if( bTime )
	{
		if( GetTimeFormat( LOCALE_USER_DEFAULT, 0, NULL, NULL, szTime, 127 ) == 0 ) return ;		/* 0：時刻の長い形式（LOCALE_STIMEFORMAT） */
		wsprintf( szBuffer, L"%s %s ", szDate, szTime ) ;
	} else
	{
		wsprintf( szBuffer, L"%s ", szDate ) ;
	}

	len = GetWindowTextLength( hwnd ) ;
	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	limit = (DWORD)SendMessage( hwnd, EM_GETLIMITTEXT, 0, 0L ) ;
	if( (DWORD)len - ( selEnd - selStart ) + (DWORD)lstrlen( szBuffer ) > limit )
	{
		MessageBeep( MB_OK ) ;		/* 上限を超える：入れない */
		return ;
	}
	SendMessage( hwnd, EM_REPLACESEL, TRUE, (LPARAM)szBuffer ) ;
}

/*---------------------
クリップボードからの貼り付け（WM_PASTE）の改行正規化
Microsoft Teams やブラウザーなど、改行コードが LF（\n）のみのテキストを標準 EDIT へ貼ると
改行が正しく扱われないため、単独の LF / CR および Unicode 行区切り（U+2028 / U+2029）を
CRLF（\r\n）へ変換して挿入する（クリップボードの中身自体は書き換えない）。
bSingleLine が TRUE（ページタイトル欄・インデックス名欄）のときは、最初の改行の手前までを貼る。
変換が不要（既に CRLF のみ、または改行なし）なら FALSE を返し、標準の WM_PASTE に任せる
  ---------------------*/
static BOOL PasteNormalizeNewlines( HWND hwnd, BOOL bSingleLine )
{
	HGLOBAL		hData ;
	const WCHAR	*src ;
	SIZE_T		maxChars, i, outLen ;
	BOOL		needConv = FALSE ;
	WCHAR		*buf ;

	if( !IsClipboardFormatAvailable( CF_UNICODETEXT ) ) return FALSE ;
	if( !OpenClipboard( hwnd ) ) return FALSE ;
	hData = GetClipboardData( CF_UNICODETEXT ) ;
	if( hData == NULL )
	{
		CloseClipboard() ;
		return FALSE ;
	}
	maxChars = GlobalSize( hData ) / sizeof( WCHAR ) ;
	src = (const WCHAR *)GlobalLock( hData ) ;
	if( src == NULL || maxChars == 0 )
	{
		if( src ) GlobalUnlock( hData ) ;
		CloseClipboard() ;
		return FALSE ;
	}

	outLen = 0 ;
	if( bSingleLine )
	{
		for( i = 0 ; i < maxChars && src[ i ] != L'\0' ; i ++ )
		{
			WCHAR	c = src[ i ] ;
			if( c == L'\r' ) break ;							/* CRLF / CR は標準 EDIT が 1 行目で切る */
			if( c == L'\n' || c == 0x2028 || c == 0x2029 )
			{
				needConv = TRUE ;
				break ;
			}
		}
		outLen = i ;
	} else
	{
		for( i = 0 ; i < maxChars && src[ i ] != L'\0' ; i ++ )
		{
			WCHAR	c = src[ i ] ;
			if( c == L'\r' )
			{
				if( i + 1 < maxChars && src[ i + 1 ] == L'\n' )
				{
					outLen += 2 ;
					i ++ ;
				} else
				{
					needConv = TRUE ;
					outLen += 2 ;
				}
			} else if( c == L'\n' || c == 0x2028 || c == 0x2029 )
			{
				needConv = TRUE ;
				outLen += 2 ;
			} else
			{
				outLen ++ ;
			}
		}
	}

	if( !needConv || outLen > ( (SIZE_T)-1 ) / sizeof( WCHAR ) - 1 )
	{
		GlobalUnlock( hData ) ;
		CloseClipboard() ;
		return FALSE ;
	}

	buf = (WCHAR *)HeapAlloc( GetProcessHeap(), 0, ( outLen + 1 ) * sizeof( WCHAR ) ) ;
	if( buf == NULL )
	{
		GlobalUnlock( hData ) ;
		CloseClipboard() ;
		return FALSE ;
	}

	if( bSingleLine )
	{
		EvCopyMemory( buf, src, outLen * sizeof( WCHAR ) ) ;
		buf[ outLen ] = L'\0' ;
	} else
	{
		SIZE_T	dst = 0 ;
		for( i = 0 ; i < maxChars && src[ i ] != L'\0' ; i ++ )
		{
			WCHAR	c = src[ i ] ;
			if( c == L'\r' )
			{
				buf[ dst ++ ] = L'\r' ;
				buf[ dst ++ ] = L'\n' ;
				if( i + 1 < maxChars && src[ i + 1 ] == L'\n' ) i ++ ;
			} else if( c == L'\n' || c == 0x2028 || c == 0x2029 )
			{
				buf[ dst ++ ] = L'\r' ;
				buf[ dst ++ ] = L'\n' ;
			} else
			{
				buf[ dst ++ ] = c ;
			}
		}
		buf[ dst ] = L'\0' ;
	}

	GlobalUnlock( hData ) ;
	CloseClipboard() ;

	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)buf ) ;
	HeapFree( GetProcessHeap(), 0, buf ) ;
	return TRUE ;
}

static LRESULT	EditWndProcMain( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	if( message == WM_SETFOCUS ) UpdateStatusBar( EDIT ) ;
	switch( message )
	{
	case WM_PASTE :
		if( PasteNormalizeNewlines( hwnd, FALSE ) ) return 0 ;
		break ;
	case WM_KEYUP :		// 本来の意味を失わせる
		UpdateStatusBar( EDIT ) ;
		switch( wParam )
		{
			case VK_ESCAPE :
				return 0 ;
			case VK_INSERT :
				return 0 ;
		}
		break ;
	case WM_KEYDOWN :
		switch( wParam )
		{
			case VK_ESCAPE :
				if( pSettings->bEscClose == TRUE )
				{
					EndOfEvmemo( hwnd_BaseWindow ) ;
				} else 
				{
					SetFocus( hwnd_TabCtrl ) ;
				}
				return 0 ;
			case VK_INSERT :
				if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
				{
					CardNewPage( NULL ) ;
					return 0 ;
				}
				break ;
		}
		break ;
	case WM_CHAR :
		switch( wParam )
		{
			case '\x01' :
				SendMessage( hwnd_Edit, EM_SETSEL, 0, -1L ) ;
				return 0 ;
			case '\r' :		// Markdown入力補助（Shift+Enter は記号を付けない）→ 自動インデント
				if( pSettings->bMarkdownInput && ( GetKeyState( VK_SHIFT ) & 0x8000 ) == 0 )
				{
					if( MdInputOnReturn( hwnd ) ) return 0 ;
				}
				if( AutoIndentOnReturn( hwnd ) ) return 0 ;
				break ;
			case '\x09' :
				if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) != 0 )
				{
					SetFocus( hwnd_ComboBox ) ;
					return 0 ;
				}
				if( pSettings->bMarkdownInput && MdInputOnTab( hwnd ) ) return 0 ;
				break ;
			case '\x08' :
				if( pSettings->bMarkdownInput && MdInputOnBackspace( hwnd ) ) return 0 ;
				break ;
			case (('T'-'A')+1) :		/* Ctrl+T：日付と時刻 */
			case (('D'-'A')+1) :		/* Ctrl+D：日付 */
				InsertDateTime( hwnd, wParam == (('T'-'A')+1) ) ;
				return 0 ;
		}
	}
	return CallWindowProc((WNDPROC)oldEditProc, hwnd, message, wParam, lParam ) ;
}

LPARAM CALLBACK	EditWndProc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	LRESULT	result ;
	BOOL	md = pSettings->bMarkdownInput ;
	if( md && MdInputPreProcess( hwnd, message, wParam, lParam, &result ) ) return result ;
	if( UrlPreProcess( hwnd, message, wParam, lParam, &result ) ) return result ;
	result = EditWndProcMain( hwnd, message, wParam, lParam ) ;
	UrlPostProcess( hwnd, message, wParam, lParam ) ;		// URL部分を青色＋下線で上書き描画、クリックで開く
	if( md ) MdInputPostProcess( hwnd, message, wParam, lParam ) ;		// チェックボックスのクリック切替
	return result ;
}

LPARAM CALLBACK	IndexWndProc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	if( message == WM_PASTE && PasteNormalizeNewlines( hwnd, TRUE ) ) return 0 ;
	if( message == WM_KEYUP || message == WM_CHAR )		// 本来の意味を失わせる
	{
		switch( wParam )
		{
			case VK_ESCAPE :
			case VK_RETURN :
			case VK_TAB :
				return 0 ;
		}
	}
	if( message == WM_SETFOCUS ) UpdateStatusBar( RENAME ) ;

	if( message == WM_KEYDOWN )
	{
		switch( wParam )
		{
			case VK_TAB :
				CardEditIndexTitle( CORRECT, 0 ) ;
				SetFocus( hwnd_ComboBox ) ;
				return 0 ;
			case VK_ESCAPE :
				if( pSettings->bEscClose == TRUE )
				{
					EndOfEvmemo( hwnd_BaseWindow ) ;
				} else 
				{
					CardEditIndexTitle( CANCEL, 0 ) ;
				}
				return 0 ;
			case VK_RETURN :
				CardEditIndexTitle( CORRECT, 0 ) ;
				return 0 ;
		}
	}
	if( message == WM_KILLFOCUS || ( message == WM_ACTIVATE && LOWORD(wParam) == WA_INACTIVE ) )
	{
		CardEditIndexTitle( CANCEL, 0 ) ;
		// このメッセージは大元のプロシージャへ回してやる
	}
	return CallWindowProc((WNDPROC)oldIndexProc, hwnd, message, wParam, lParam ) ;
}

LPARAM CALLBACK	ComboWndProc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	if( message == WM_PASTE && PasteNormalizeNewlines( hwnd, TRUE ) ) return 0 ;
	if( message == WM_KEYUP )		// 本来の意味を失わせる
	{
		switch( (TCHAR)wParam )
		{
			case VK_ESCAPE :
			case VK_RETURN :
			case VK_INSERT :
			case VK_DELETE :
			case VK_TAB :
				return 0 ;
		}
	}else
	if( message == WM_CHAR )
	{
		switch( (TCHAR)wParam )
		{
			case VK_ESCAPE :
			case VK_RETURN :
			case VK_TAB :
				return 0 ;
			case (('T'-'A')+1) :		/* Ctrl+T / Ctrl+D：日付・時刻（本文と同じ） */
			case (('D'-'A')+1) :
				InsertDateTime( hwnd, wParam == (('T'-'A')+1) ) ;
				return 0 ;
		}
	}
	if( message == WM_SETFOCUS ) UpdateStatusBar( TITLE ) ;
	if( message == WM_KEYDOWN )
	{
		switch( wParam )
		{
			case VK_TAB :
				if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
				{
					SetFocus( hwnd_Edit ) ;
				}else
				{
					SetFocus( hwnd_TabCtrl ) ;
				}
				return 0 ;
			case VK_ESCAPE :
				if( pSettings->bEscClose == TRUE )
				{
					EndOfEvmemo( hwnd_BaseWindow ) ;
				} else
				{
					SetFocus( hwnd_TabCtrl ) ;
				}
				return 0 ;
			case VK_RETURN :
				SetFocus( hwnd_Edit ) ;
				return 0 ;
			case VK_INSERT :
				if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
				{
					CardNewPage( NULL ) ;
					return 0 ;
				}
				break ;
			case VK_DELETE :
				if( SendMessage( hwnd_ComboBox, CB_GETDROPPEDSTATE, 0, 0L ) == TRUE )
				{
					CardDeletePage( hwnd ) ;
					return 0 ;
				}
				break ;
		}
	}
	return CallWindowProc((WNDPROC)oldComboProc, hwnd, message, wParam, lParam ) ;
}
LPARAM CALLBACK	TabWndProc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	if( message == WM_SETFOCUS ) UpdateStatusBar( INDEX ) ;
	if( message == WM_LBUTTONDBLCLK )		/* タブのダブルクリックでインデックス名の変更（F2 と同じ） */
	{
		TCHITTESTINFO	tchit ;
		int				hitindex ;
		tchit.pt.x = (short)LOWORD( lParam ) ;
		tchit.pt.y = (short)HIWORD( lParam ) ;
		hitindex = TabCtrl_HitTest( hwnd, &tchit ) ;
		if( hitindex >= 0 )
		{
			CardEditIndexTitle( START, hitindex ) ;
			return 0 ;
		}
	}
	return CallWindowProc((WNDPROC)oldTabProc, hwnd, message, wParam, lParam ) ;
}

int EditWndInit( void )
{
	oldEditProc  = SetWindowLongPtr( hwnd_Edit, GWLP_WNDPROC, (LONG_PTR)EditWndProc ) ;
	oldIndexProc = SetWindowLongPtr( hwnd_IndexEdit, GWLP_WNDPROC, (LONG_PTR)IndexWndProc ) ;
	oldComboProc = SetWindowLongPtr( GetTopWindow( hwnd_ComboBox ), GWLP_WNDPROC, (LONG_PTR)ComboWndProc ) ;
	oldTabProc = SetWindowLongPtr( hwnd_TabCtrl, GWLP_WNDPROC, (LONG_PTR)TabWndProc ) ;
	return 0 ;
}

int EditWndClean( void )
{
	SetWindowLongPtr( hwnd_Edit, GWLP_WNDPROC, oldEditProc ) ;
	SetWindowLongPtr( hwnd_IndexEdit, GWLP_WNDPROC, oldIndexProc ) ;
	SetWindowLongPtr( GetTopWindow( hwnd_ComboBox ), GWLP_WNDPROC, oldComboProc ) ;
	SetWindowLongPtr( hwnd_TabCtrl, GWLP_WNDPROC, oldTabProc ) ;
	return 0 ;
}

int EditReCreate( int wrapmode )
{
	RECT	rect ;
	LONG	style = ( wrapmode == TRUE ? EDITSTYLE_WRAPON : EDITSTYLE_WRAPOFF ) ;
	if( wrapmode == nWrapFlug ) return -1 ;
	nWrapFlug = wrapmode ;
	GetWindowRect( hwnd_Edit, &rect ) ;
	MapWindowPoints( NULL, hwnd_TabCtrl, (LPPOINT)&rect, 2 ) ;
	SetWindowLongPtr( hwnd_Edit, GWLP_WNDPROC, oldEditProc ) ;
	DestroyWindow( hwnd_Edit ) ;
	hwnd_Edit = CreateWindowEx( 0,	/* 枠なし（initialize.c の作成と同じ） */
				L"EDIT",						/* Window class name */
				L"",							/* Titlebar name */
				style,		/* Window style */
				rect.left,						/* ResizeWindow で決めた位置をそのまま引き継ぐ */
				rect.top,
				rect.right-rect.left,				/* 幅 */
				rect.bottom-rect.top,			/* 高さ */
				hwnd_TabCtrl,				/* 親ウィンドウ */
				(HMENU)IDC_CONTENTSEDIT,						/* 子ウィンドウの ID */
				hInstance,					/* This program instance handle */
				NULL						/* Extra information */
			) ;
	SendMessage( hwnd_Edit, WM_SETFONT, (WPARAM)hFontEdit, (LPARAM)TRUE ) ;
	SendMessage( hwnd_Edit, EM_SETLIMITTEXT, 0, 0L ) ;		/* initialize.c と同じ */
	EditSetTabWidth() ;
	oldEditProc  = SetWindowLongPtr( hwnd_Edit, GWLP_WNDPROC, (LONG_PTR)EditWndProc ) ;
	CardSelectPage( -1 ) ;
	SendMessage( hwnd_Button_Wrap, BM_SETIMAGE, (WPARAM)IMAGE_ICON, (LPARAM)(wrapmode == TRUE ? hIcon_WrapOn : hIcon_WrapOff ) ) ;
	return 0 ;
}

/*---------------------
本文のフォントを、今のサイズ（pSettings->FontSize）で作り直して EDIT に設定する
  ---------------------*/

int SetEditFont(void)
{
	/* 新しいフォントを作って EDIT に設定してから、古いフォントを解放する（DPI が変わったときも漏らさない） */
	HFONT	hOld = hFontEdit ;
	if (pSettings->FontSize)
	{
		hFontEdit = CreateFont(DPI(pSettings->FontSizePoint[pSettings->FontSize]), 0, 0, 0, FW_NORMAL,
			0, 0, 0, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			DEFAULT_QUALITY,
			DEFAULT_PITCH,
			LangStr( IDS_FONT_EDIT ));
	}
	else
	{
		hFontEdit = CreateFont(DPI(pSettings->FontSizePoint[pSettings->FontSize]) /* pSettings->LogFont.lfHeight*/, 0, 0, 0, 0,
			0, 0, 0, DEFAULT_CHARSET,
			OUT_DEFAULT_PRECIS,
			CLIP_DEFAULT_PRECIS,
			DEFAULT_QUALITY,
			DEFAULT_PITCH,
			(LPCWSTR)pSettings->LogFont.lfFaceName);/**/
/*		hFontEdit = CreateFontIndirect( &(pSettings->LogFont) ) ;/**/
	}
	SendMessage(hwnd_Edit, WM_SETFONT, (WPARAM)hFontEdit, (LPARAM)TRUE);
	if (hOld && hOld != hFontEdit) DeleteObject(hOld);
	EditSetTabWidth();		// TAB幅はフォントの平均文字幅が基準なので、フォント変更後に設定し直す
	return 0;
}

/*---------------------
TAB の表示幅（2 / 4 / 8 文字）
EM_SETTABSTOPS はダイアログ単位（1文字 = 4単位）で指定する
EDIT を作り直したとき、フォントを変えたとき、設定を変えたときに呼ぶ
  ---------------------*/
int EditSetTabWidth( void )
{
	int	tab = pSettings->nTabWidth ;
	if( tab != 2 && tab != 4 && tab != 8 ) tab = 8 ;
	tab *= 4 ;
	SendMessage( hwnd_Edit, EM_SETTABSTOPS, 1, (LPARAM)&tab ) ;
	InvalidateRect( hwnd_Edit, NULL, TRUE ) ;
	return 0 ;
}

/*---------------------
フォントサイズの調整
size : 1,小 2,中 3,大
       0 = カスタマイズのサイズ（フォントを選んでいなければ何もしない）
       FONT_INC（-1）= 1 段大きく（3 の次は 0）
       FONT_DEC（-2）= 1 段小さく（0 の次は 3）
       FONT_INITIALIZE（-3）= サイズを変えずにフォントを作り直す
  ---------------------*/
int SetFontSize( int size )
{
	if( size == 0 && pSettings->LogFont.lfFaceName[0] == '\0' ) return -1 ;
	if( size != FONT_INITIALIZE )
	{
		if( size == FONT_INC )
		{
			pSettings->FontSize = (pSettings->FontSize + 1) % 4 ;
		}else if( size == FONT_DEC )
		{
			if( (-- pSettings->FontSize) < 0 ) pSettings->FontSize = 3 ;
		} else pSettings->FontSize = size ;
	}

	/*if( pSettings->FontSizePoint[ pSettings->FontSize ] < 0 ) pSettings->FontSize ++ ;*/

	SetEditFont();

	UpdateStatusBar( UNKNOWN ) ;
	return 0 ;
}
