#include	<windows.h>
#include	<shellapi.h>
#include	"url.h"
#include	"misc.h"

/*
 * クリッカブルURL
 *
 * 標準のEDITコントロールは部分的な色付けができないため、
 * EDITコントロールが描画した後に、URL部分だけを青色＋アンダーラインで上書き描画する。
 * EDITコントロールは WM_PAINT 以外（文字入力や選択操作時）にも直接描画するので、
 * 描画が発生しうるメッセージの処理後にも上書き描画を行う。
 */

#define	URL_COLOR		GetSysColor( COLOR_HOTLIGHT )		/* システムのハイパーリンク色 */

typedef struct
{
	int		urlStart ;		/* URL全体の開始位置 */
	int		urlLen ;		/* URL全体の長さ */
} UrlHit ;

/* 表示中のURL断片ごとに呼ばれる。FALSEを返すと列挙を中止する */
typedef BOOL ( *UrlSegProc )( const WCHAR *text, int segStart, int segLen, const POINT *org, const RECT *rc, int urlStart, int urlLen, void *ctx ) ;

static int		DownUrlStart = -1 ;
static int		DownUrlLen = 0 ;
static BOOL		InUrlProc = FALSE ;

/*---------------------
文字種の判定
  ---------------------*/
static BOOL IsAsciiAlnum( WCHAR c )
{
	return ( c >= L'0' && c <= L'9' ) || ( c >= L'A' && c <= L'Z' ) || ( c >= L'a' && c <= L'z' ) ;
}

static BOOL IsUrlChar( WCHAR c )
{
	if( c <= 0x20 || c >= 0x7F ) return FALSE ;
	switch( c )
	{
	case L'<' : case L'>' : case L'"' : case L'`' :
	case L'{' : case L'}' : case L'|' : case L'\\' : case L'^' :
		return FALSE ;
	}
	return TRUE ;
}

static BOOL MatchPrefix( const WCHAR *text, int len, int pos, const WCHAR *prefix )
{
	int	i ;
	for( i = 0 ; prefix[ i ] ; i ++ )
	{
		WCHAR c ;
		if( pos + i >= len ) return FALSE ;
		c = text[ pos + i ] ;
		if( c >= L'A' && c <= L'Z' ) c = c - L'A' + L'a' ;
		if( c != prefix[ i ] ) return FALSE ;
	}
	return TRUE ;
}

/*---------------------
from 以降で最初のURLを探す
  ---------------------*/
static BOOL UrlFind( const WCHAR *text, int len, int from, int *urlStart, int *urlLen )
{
	int	i ;
	for( i = from ; i < len ; i ++ )
	{
		int	body, end, open, close ;
		if( text[ i ] != L'h' && text[ i ] != L'H' ) continue ;
		if( i > 0 && IsAsciiAlnum( text[ i - 1 ] ) ) continue ;		/* "xhttp://" などは対象外 */
		if( MatchPrefix( text, len, i, L"https://" ) ) body = i + 8 ;
		else if( MatchPrefix( text, len, i, L"http://" ) ) body = i + 7 ;
		else continue ;

		end = body ;
		open = close = 0 ;
		while( end < len && IsUrlChar( text[ end ] ) )
		{
			if( text[ end ] == L'(' ) open ++ ;
			if( text[ end ] == L')' ) close ++ ;
			end ++ ;
		}
		/* 末尾の句読点や対応の取れない閉じ括弧はURLに含めない */
		while( end > body )
		{
			WCHAR c = text[ end - 1 ] ;
			if( c == L'.' || c == L',' || c == L';' || c == L':' || c == L'!' || c == L'?' || c == L'\'' || c == L'*' )
			{
				end -- ;
			} else if( c == L')' && close > open )
			{
				close -- ;
				end -- ;
			} else break ;
		}
		if( end > body )
		{
			*urlStart = i ;
			*urlLen   = end - i ;
			return TRUE ;
		}
		i = body - 1 ;
	}
	return FALSE ;
}

/*---------------------
EDITのフォント（URLは同じフォントで描き、下線は自分で引く）
  ---------------------*/
static HFONT GetEditFont( HWND hwnd )
{
	HFONT	font = (HFONT)SendMessage( hwnd, WM_GETFONT, 0, 0L ) ;
	return font ? font : (HFONT)GetStockObject( SYSTEM_FONT ) ;
}

static WCHAR *GetEditText( HWND hwnd, int *plen )
{
	int		len = GetWindowTextLength( hwnd ) ;
	WCHAR	*text ;
	if( len <= 0 ) return NULL ;
	text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
	if( text == NULL ) return NULL ;
	*plen = GetWindowText( hwnd, text, len + 1 ) ;
	return text ;
}

/*---------------------
表示範囲内のURL断片を列挙する
splitsel : TRUEなら選択範囲の部分を除外する（選択表示を上書きしないため）
  ---------------------*/
static void UrlEnumVisible( HWND hwnd, HDC hdc, const WCHAR *text, int len, BOOL splitsel, UrlSegProc proc, void *ctx )
{
	RECT		fmt, client ;
	TEXTMETRIC	tm ;
	int			firstLine, lastLine, lineCount ;
	int			visStart, visEnd ;
	DWORD		selStart = 0, selEnd = 0 ;
	int			urlStart, urlLen, pos ;

	SendMessage( hwnd, EM_GETRECT, 0, (LPARAM)&fmt ) ;
	GetClientRect( hwnd, &client ) ;
	if( !IntersectRect( &fmt, &fmt, &client ) ) return ;
	GetTextMetrics( hdc, &tm ) ;
	if( tm.tmHeight <= 0 ) return ;

	lineCount = (int)SendMessage( hwnd, EM_GETLINECOUNT, 0, 0L ) ;
	firstLine = (int)SendMessage( hwnd, EM_GETFIRSTVISIBLELINE, 0, 0L ) ;
	lastLine  = firstLine + ( fmt.bottom - fmt.top ) / tm.tmHeight + 1 ;
	if( lastLine > lineCount - 1 ) lastLine = lineCount - 1 ;
	if( lastLine < firstLine ) return ;
	visStart = (int)SendMessage( hwnd, EM_LINEINDEX, firstLine, 0L ) ;
	visEnd   = (int)SendMessage( hwnd, EM_LINEINDEX, lastLine, 0L ) ;
	visEnd  += (int)SendMessage( hwnd, EM_LINELENGTH, visEnd, 0L ) ;

	if( splitsel && GetFocus() == hwnd ) SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;

	pos = 0 ;
	while( pos < visEnd && UrlFind( text, len, pos, &urlStart, &urlLen ) )
	{
		int urlEnd = urlStart + urlLen ;
		pos = urlEnd ;
		if( urlStart >= visEnd ) break ;
		if( urlEnd <= visStart ) continue ;
		{
			int	from = urlStart > visStart ? urlStart : visStart ;
			int	to   = urlEnd < visEnd ? urlEnd : visEnd ;
			int	line = (int)SendMessage( hwnd, EM_LINEFROMCHAR, from, 0L ) ;
			while( from < to && line <= lastLine )
			{
				int	li = (int)SendMessage( hwnd, EM_LINEINDEX, line, 0L ) ;
				int	le = li + (int)SendMessage( hwnd, EM_LINELENGTH, li, 0L ) ;
				int	s = from > li ? from : li ;
				int	e = to < le ? to : le ;
				/* 選択範囲で分割（最大2つの断片） */
				int	pieces[ 2 ][ 2 ] ;
				int	np = 0, k ;
				if( s < e )
				{
					if( selStart < selEnd && (int)selStart < e && (int)selEnd > s )
					{
						if( s < (int)selStart ) { pieces[ np ][ 0 ] = s ; pieces[ np ][ 1 ] = selStart ; np ++ ; }
						if( (int)selEnd < e )   { pieces[ np ][ 0 ] = selEnd ; pieces[ np ][ 1 ] = e ; np ++ ; }
					} else
					{
						pieces[ 0 ][ 0 ] = s ; pieces[ 0 ][ 1 ] = e ; np = 1 ;
					}
				}
				for( k = 0 ; k < np ; k ++ )
				{
					LRESULT	p = SendMessage( hwnd, EM_POSFROMCHAR, pieces[ k ][ 0 ], 0L ) ;
					int		x = (short)LOWORD( p ) ;
					int		y = (short)HIWORD( p ) ;
					SIZE	sz ;
					RECT	rc ;
					POINT	org ;
					GetTextExtentPoint32( hdc, text + pieces[ k ][ 0 ], pieces[ k ][ 1 ] - pieces[ k ][ 0 ], &sz ) ;
					org.x = x ;
					org.y = y ;
					SetRect( &rc, x, y, x + sz.cx, y + tm.tmHeight ) ;
					if( !IntersectRect( &rc, &rc, &fmt ) ) continue ;
					if( !proc( text, pieces[ k ][ 0 ], pieces[ k ][ 1 ] - pieces[ k ][ 0 ], &org, &rc, urlStart, urlLen, ctx ) ) return ;
				}
				if( le <= from ) break ;		/* 念のため無限ループ防止 */
				from = le ;
				/* 行末の改行(CRLF)を飛ばす */
				while( from < to && ( text[ from ] == L'\r' || text[ from ] == L'\n' ) ) from ++ ;
				line ++ ;
			}
		}
	}
}

/*---------------------
描画
  ---------------------*/
typedef struct
{
	HDC		hdc ;
	int		ulTop ;			/* 行の上端から下線の上端まで */
	int		ulSize ;		/* 下線の太さ */
} DrawCtx ;

/* 下線の位置と太さ。フォントの下線（lfUnderline）は、BIZ UDゴシックなどでは 1 行の高さの外に
   描かれ、行の矩形で切り取ると消えるので、自分で引く。はみ出すときは行の下端の内側に寄せる */
static void UrlUnderlineMetrics( HDC hdc, DrawCtx *dc )
{
	TEXTMETRIC			tm ;
	OUTLINETEXTMETRIC	otm ;
	GetTextMetrics( hdc, &tm ) ;
	if( GetOutlineTextMetrics( hdc, sizeof( otm ), &otm ) && otm.otmsUnderscoreSize > 0 )
	{
		dc->ulTop  = tm.tmAscent - otm.otmsUnderscorePosition ;
		dc->ulSize = otm.otmsUnderscoreSize ;
	} else		/* TrueType でないフォント */
	{
		dc->ulTop  = tm.tmAscent + 1 ;
		dc->ulSize = tm.tmHeight / 16 + 1 ;
	}
	if( dc->ulSize > tm.tmHeight ) dc->ulSize = tm.tmHeight ;
	if( dc->ulTop + dc->ulSize > tm.tmHeight ) dc->ulTop = tm.tmHeight - dc->ulSize ;
}

static BOOL DrawSegProc( const WCHAR *text, int segStart, int segLen, const POINT *org, const RECT *rc, int urlStart, int urlLen, void *ctx )
{
	DrawCtx		*dc = (DrawCtx *)ctx ;
	RECT		ul ;
	UNREFERENCED_PARAMETER( urlStart ) ;
	UNREFERENCED_PARAMETER( urlLen ) ;
	ExtTextOut( dc->hdc, org->x, org->y, ETO_OPAQUE|ETO_CLIPPED, rc, text + segStart, segLen, NULL ) ;
	/* 下線：背景色を URL の色にして、文字なしの ETO_OPAQUE で塗る（ブラシを作らない） */
	SetRect( &ul, rc->left, org->y + dc->ulTop, rc->right, org->y + dc->ulTop + dc->ulSize ) ;
	if( IntersectRect( &ul, &ul, rc ) )
	{
		COLORREF	bk = SetBkColor( dc->hdc, URL_COLOR ) ;
		ExtTextOut( dc->hdc, 0, 0, ETO_OPAQUE, &ul, NULL, 0, NULL ) ;
		SetBkColor( dc->hdc, bk ) ;
	}
	return TRUE ;
}

static void UrlDraw( HWND hwnd )
{
	WCHAR	*text ;
	int		len = 0 ;
	HDC		hdc ;
	HFONT	oldfont ;
	BOOL	caretHidden ;
	DrawCtx	dc ;

	if( !IsWindowVisible( hwnd ) ) return ;
	text = GetEditText( hwnd, &len ) ;
	if( text == NULL ) return ;
	hdc = GetDC( hwnd ) ;
	oldfont = SelectObject( hdc, GetEditFont( hwnd ) ) ;
	/* EDITコントロールと同じ背景色を親から取得する */
	SendMessage( GetParent( hwnd ), WM_CTLCOLOREDIT, (WPARAM)hdc, (LPARAM)hwnd ) ;
	SetTextColor( hdc, URL_COLOR ) ;
	SetBkMode( hdc, OPAQUE ) ;
	dc.hdc = hdc ;
	UrlUnderlineMetrics( hdc, &dc ) ;
	caretHidden = HideCaret( hwnd ) ;
	UrlEnumVisible( hwnd, hdc, text, len, TRUE, DrawSegProc, &dc ) ;
	if( caretHidden ) ShowCaret( hwnd ) ;
	SelectObject( hdc, oldfont ) ;
	ReleaseDC( hwnd, hdc ) ;
	HeapFree( GetProcessHeap(), 0, text ) ;
}

/*---------------------
ヒットテスト
  ---------------------*/
typedef struct
{
	POINT	pt ;
	UrlHit	hit ;
} HitCtx ;

static BOOL HitSegProc( const WCHAR *text, int segStart, int segLen, const POINT *org, const RECT *rc, int urlStart, int urlLen, void *ctx )
{
	HitCtx	*hc = (HitCtx *)ctx ;
	UNREFERENCED_PARAMETER( org ) ;
	UNREFERENCED_PARAMETER( text ) ;
	UNREFERENCED_PARAMETER( segStart ) ;
	UNREFERENCED_PARAMETER( segLen ) ;
	if( PtInRect( rc, hc->pt ) )
	{
		hc->hit.urlStart = urlStart ;
		hc->hit.urlLen   = urlLen ;
		return FALSE ;
	}
	return TRUE ;
}

/* pt(クライアント座標)の下にあるURLを返す。url != NULL ならURL文字列を確保して返す（呼び出し側でHeapFree） */
static BOOL UrlHitTest( HWND hwnd, POINT pt, UrlHit *hit, WCHAR **url )
{
	WCHAR	*text ;
	int		len = 0 ;
	HDC		hdc ;
	HFONT	oldfont ;
	HitCtx	hc ;

	hc.pt = pt ;
	hc.hit.urlStart = -1 ;
	hc.hit.urlLen   = 0 ;
	text = GetEditText( hwnd, &len ) ;
	if( text == NULL ) return FALSE ;
	hdc = GetDC( hwnd ) ;
	oldfont = SelectObject( hdc, GetEditFont( hwnd ) ) ;
	UrlEnumVisible( hwnd, hdc, text, len, FALSE, HitSegProc, &hc ) ;
	SelectObject( hdc, oldfont ) ;
	ReleaseDC( hwnd, hdc ) ;
	if( hc.hit.urlStart >= 0 && url != NULL )
	{
		*url = HeapAlloc( GetProcessHeap(), 0, ( hc.hit.urlLen + 1 ) * sizeof( WCHAR ) ) ;
		if( *url )
		{
			EvCopyMemory( *url, text + hc.hit.urlStart, hc.hit.urlLen * sizeof( WCHAR ) ) ;
			( *url )[ hc.hit.urlLen ] = L'\0' ;
		}
	}
	HeapFree( GetProcessHeap(), 0, text ) ;
	if( hc.hit.urlStart < 0 ) return FALSE ;
	if( hit ) *hit = hc.hit ;
	return TRUE ;
}

/*---------------------
EDITコントロールの元プロシージャを呼ぶ前の処理
TRUEを返したら *result を返してメッセージ処理を終える
  ---------------------*/
BOOL UrlPreProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result )
{
	POINT	pt ;
	UrlHit	hit ;

	if( InUrlProc ) return FALSE ;
	switch( message )
	{
	case WM_SETCURSOR :
		if( (HWND)wParam == hwnd && LOWORD( lParam ) == HTCLIENT && ( GetKeyState( VK_LBUTTON ) & 0x8000 ) == 0 )
		{
			BOOL	over ;
			GetCursorPos( &pt ) ;
			ScreenToClient( hwnd, &pt ) ;
			InUrlProc = TRUE ;
			over = UrlHitTest( hwnd, pt, NULL, NULL ) ;
			InUrlProc = FALSE ;
			if( over )
			{
				SetCursor( LoadCursor( NULL, IDC_HAND ) ) ;
				*result = TRUE ;
				return TRUE ;
			}
		}
		break ;
	case WM_LBUTTONDOWN :
		DownUrlStart = -1 ;
		if( ( wParam & ( MK_SHIFT|MK_CONTROL ) ) == 0 )
		{
			pt.x = (short)LOWORD( lParam ) ;
			pt.y = (short)HIWORD( lParam ) ;
			InUrlProc = TRUE ;
			if( UrlHitTest( hwnd, pt, &hit, NULL ) )
			{
				DownUrlStart = hit.urlStart ;
				DownUrlLen   = hit.urlLen ;
			}
			InUrlProc = FALSE ;
		}
		break ;
	case WM_CONTEXTMENU :
		/* URL の上で右クリックしたら URL 全体を選択してから標準メニューを出す（「コピー」で URL をコピーできる）。
		   キーボードから出したとき（lParam が -1）は何もしない。
		   すでに URL 全体を含む範囲を選択しているときは、その選択を優先する */
		if( (HWND)wParam == hwnd && lParam != -1 )
		{
			BOOL	over ;
			pt.x = (short)LOWORD( lParam ) ;
			pt.y = (short)HIWORD( lParam ) ;
			ScreenToClient( hwnd, &pt ) ;
			InUrlProc = TRUE ;
			over = UrlHitTest( hwnd, pt, &hit, NULL ) ;
			InUrlProc = FALSE ;
			if( over )
			{
				DWORD	selStart = 0, selEnd = 0 ;
				SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
				if( !( selStart < selEnd && (int)selStart <= hit.urlStart && (int)selEnd >= hit.urlStart + hit.urlLen ) )
				{
					SendMessage( hwnd, EM_SETSEL, hit.urlStart, hit.urlStart + hit.urlLen ) ;	/* 後処理で URL の上書き描画もされる */
				}
			}
		}
		break ;
	}
	return FALSE ;
}

/*---------------------
EDITコントロールの元プロシージャを呼んだ後の処理
  ---------------------*/
void UrlPostProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	if( InUrlProc ) return ;
	if( !IsWindow( hwnd ) ) return ;
	switch( message )
	{
	case WM_LBUTTONUP :
		if( DownUrlStart >= 0 )
		{
			DWORD	selStart = 0, selEnd = 0 ;
			POINT	pt ;
			UrlHit	hit ;
			WCHAR	*url = NULL ;
			int		downStart = DownUrlStart, downLen = DownUrlLen ;
			DownUrlStart = -1 ;
			pt.x = (short)LOWORD( lParam ) ;
			pt.y = (short)HIWORD( lParam ) ;
			InUrlProc = TRUE ;
			SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
			/* ドラッグして範囲選択した場合は開かない */
			if( selStart == selEnd && UrlHitTest( hwnd, pt, &hit, &url ) && hit.urlStart == downStart && hit.urlLen == downLen && url )
			{
				EvShellOpen( hwnd, url, SW_SHOWNORMAL ) ;
			}
			if( url ) HeapFree( GetProcessHeap(), 0, url ) ;
			InUrlProc = FALSE ;
		}
		break ;
	case WM_MOUSEMOVE :
		if( ( wParam & MK_LBUTTON ) == 0 ) return ;
		break ;
	case WM_PAINT :
	case WM_CHAR :
	case WM_KEYDOWN :
	case WM_KEYUP :
	case WM_LBUTTONDOWN :
	case WM_LBUTTONDBLCLK :
	case WM_RBUTTONDOWN :
	case WM_TIMER :
	case WM_SETFOCUS :
	case WM_KILLFOCUS :
	case WM_IME_CHAR :
	case WM_IME_COMPOSITION :
	case WM_IME_ENDCOMPOSITION :
	case WM_CUT :
	case WM_PASTE :
	case WM_CLEAR :
	case WM_UNDO :
	case EM_UNDO :
	case EM_REPLACESEL :
	case EM_SETSEL :
	case WM_SETTEXT :
	case WM_VSCROLL :
	case WM_HSCROLL :
	case WM_MOUSEWHEEL :
	case WM_MOUSEHWHEEL :
	case EM_SCROLL :
	case EM_LINESCROLL :
	case EM_SCROLLCARET :
		break ;
	default :
		return ;
	}
	if( message == WM_PAINT && wParam != 0 ) return ;		/* WM_PAINTにHDCが渡された場合は対象外 */
	InUrlProc = TRUE ;
	UrlDraw( hwnd ) ;
	InUrlProc = FALSE ;
}

/*---------------------
キャレット位置の URL を開く（Alt+Enter）。開いたら TRUE
キャレットが URL の先頭から末尾の直後までにあれば対象。
範囲選択中は、選択範囲全体が 1 つの URL に収まっているときだけ開く
  ---------------------*/
BOOL UrlOpenAtCaret( HWND hwnd )
{
	WCHAR	*text, *url ;
	int		len = 0, from, urlStart, urlLen ;
	DWORD	selStart = 0, selEnd = 0 ;
	BOOL	found = FALSE ;

	text = GetEditText( hwnd, &len ) ;
	if( text == NULL ) return FALSE ;
	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	if( (int)selEnd > len ) selEnd = (DWORD)len ;
	if( selStart > selEnd ) selStart = selEnd ;

	/* URL は改行をまたがないので、キャレットのある論理行の先頭から探す */
	from = (int)selStart ;
	while( from > 0 && text[ from - 1 ] != L'\n' ) from -- ;
	while( UrlFind( text, len, from, &urlStart, &urlLen ) && urlStart <= (int)selStart )
	{
		if( (int)selEnd <= urlStart + urlLen )
		{
			found = TRUE ;
			break ;
		}
		from = urlStart + urlLen ;
	}
	if( found )
	{
		url = HeapAlloc( GetProcessHeap(), 0, ( urlLen + 1 ) * sizeof( WCHAR ) ) ;
		if( url )
		{
			EvCopyMemory( url, text + urlStart, urlLen * sizeof( WCHAR ) ) ;
			url[ urlLen ] = L'\0' ;
			EvShellOpen( hwnd, url, SW_SHOWNORMAL ) ;
			HeapFree( GetProcessHeap(), 0, url ) ;
		} else found = FALSE ;
	}
	HeapFree( GetProcessHeap(), 0, text ) ;
	return found ;
}
