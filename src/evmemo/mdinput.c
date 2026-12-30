#include	<windows.h>
#include	"mdinput.h"

/*
 * Markdown入力補助
 *
 * Enter（WM_CHAR '\r'）を押した行の行頭を調べ、次のいずれかなら
 * 改行と一緒に次の行の行頭記号を挿入する。インデント（スペース/TAB）はそのまま引き継ぐ。
 *
 *   リスト            "* " "+ " "- "          → 同じ記号
 *   チェックボックス  "- [ ] " "- [x] " など  → "- [ ] "（カッコ内は任意の1文字。次の行は空欄に戻す）
 *   番号付きリスト    "1. " "a. " "A. "        → 番号を+1（列挙の種類は Enumerators で拡張可能）
 *   引用              "> " "> > "              → 同じ記号
 *
 * 記号だけで本文が空の行で Enter を押した場合は、記号を消してリストを終える（改行はしない）。
 * 同じ行で Tab を押した場合は、引用以外のとき記号を消してインデントを残したままタブを入れる。
 * 同じ行で Backspace を押した場合は、引用以外のとき記号を消してインデントを残す。
 */

#define	MD_PREFIX_MAX	256		/* 次の行に付ける行頭（インデント＋記号）の最大長 */
#define	MD_TOKEN_MAX	16		/* 番号の最大長 */

/*---------------------
番号付きリストの列挙の種類
match : s から始まる番号の長さを返す（番号でなければ 0）
next  : 次の番号を out に作る（作れなければ FALSE。例：z の次）
種類を増やすときはこの表に追加する
  ---------------------*/
typedef struct
{
	int		( *match )( const WCHAR *s, int len ) ;
	BOOL	( *next )( const WCHAR *s, int n, WCHAR *out, int outmax ) ;
} MdEnumerator ;

/* 数字 1, 2, … 10, …（9桁まで。先頭の 0 は桁数ごと保つ：09 → 10、001 → 002） */
static int MatchDecimal( const WCHAR *s, int len )
{
	int	n = 0 ;
	while( n < len && s[ n ] >= L'0' && s[ n ] <= L'9' ) n ++ ;
	return ( n <= 9 ) ? n : 0 ;
}

static BOOL NextDecimal( const WCHAR *s, int n, WCHAR *out, int outmax )
{
	int	i ;
	if( n + 2 > outmax ) return FALSE ;
	for( i = 0 ; i < n ; i ++ ) out[ i ] = s[ i ] ;
	out[ n ] = L'\0' ;
	for( i = n - 1 ; i >= 0 ; i -- )
	{
		if( out[ i ] < L'9' )
		{
			out[ i ] ++ ;
			return TRUE ;
		}
		out[ i ] = L'0' ;
	}
	/* 全桁が繰り上がった（9 → 10、99 → 100） */
	for( i = n ; i > 0 ; i -- ) out[ i ] = out[ i - 1 ] ;
	out[ 0 ] = L'1' ;
	out[ n + 1 ] = L'\0' ;
	return TRUE ;
}

/* 英小文字 a, b, … z（1文字のみ。z の次は作らない） */
static int MatchLowerAlpha( const WCHAR *s, int len )
{
	return ( len >= 1 && s[ 0 ] >= L'a' && s[ 0 ] <= L'z' ) ? 1 : 0 ;
}

/* 英大文字 A, B, … Z（1文字のみ。Z の次は作らない） */
static int MatchUpperAlpha( const WCHAR *s, int len )
{
	return ( len >= 1 && s[ 0 ] >= L'A' && s[ 0 ] <= L'Z' ) ? 1 : 0 ;
}

static BOOL NextAlpha( const WCHAR *s, int n, WCHAR *out, int outmax )
{
	if( n != 1 || outmax < 2 ) return FALSE ;
	if( s[ 0 ] == L'z' || s[ 0 ] == L'Z' ) return FALSE ;
	out[ 0 ] = s[ 0 ] + 1 ;
	out[ 1 ] = L'\0' ;
	return TRUE ;
}

static const MdEnumerator Enumerators[] =
{
	{ MatchDecimal,    NextDecimal },
	{ MatchLowerAlpha, NextAlpha },
	{ MatchUpperAlpha, NextAlpha },
} ;

/*---------------------
文字列の追加（溢れたら FALSE）
  ---------------------*/
static BOOL Append( WCHAR *buf, int *pos, int max, const WCHAR *s, int n )
{
	int	i ;
	if( buf == NULL ) return TRUE ;
	if( *pos + n >= max ) return FALSE ;
	for( i = 0 ; i < n ; i ++ ) buf[ ( *pos ) ++ ] = s[ i ] ;
	buf[ *pos ] = L'\0' ;
	return TRUE ;
}

/*---------------------
チェックボックス "[?]" の判定
text[q] が '[' で、任意の1文字（サロゲートペアも1文字）、']' が続き、その後ろが空白
（allowEol なら行末でも可）なら ']' の位置を返し、*w にカッコ内の WCHAR 数（1 か 2）を入れる。
違えば -1。
  ---------------------*/
static int MatchCheckbox( const WCHAR *text, int q, int le, int *w, BOOL allowEol )
{
	int	cb ;
	if( q + 2 >= le || text[ q ] != L'[' || text[ q + 1 ] == L']' ) return -1 ;
	*w = ( q + 3 < le && IS_HIGH_SURROGATE( text[ q + 1 ] ) && IS_LOW_SURROGATE( text[ q + 2 ] ) ) ? 2 : 1 ;
	cb = q + 1 + *w ;
	if( cb >= le || text[ cb ] != L']' ) return -1 ;
	if( cb + 1 < le ? text[ cb + 1 ] != L' ' : !allowEol ) return -1 ;
	return cb ;
}

/*---------------------
行頭記号の解析
text[p] から行末 le までを調べ、記号なら次の行の記号を out に追加し（out が NULL なら省略）、
記号の終わり（後ろの空白を含む）を返す。記号でなければ -1。
  ---------------------*/
static int ParseMarker( const WCHAR *text, int p, int le, WCHAR *out, int *pl, int max )
{
	WCHAR	c ;
	int		q, k ;

	if( p >= le ) return -1 ;
	c = text[ p ] ;

	/* 引用 "> "（"> > " のような入れ子もそのまま引き継ぐ） */
	if( c == L'>' )
	{
		q = p ;
		while( q < le && ( text[ q ] == L'>' || text[ q ] == L' ' ) ) q ++ ;
		if( text[ q - 1 ] != L' ' ) return -1 ;
		return Append( out, pl, max, text + p, q - p ) ? q : -1 ;
	}

	/* リスト "* " "+ " "- " */
	if( ( c == L'*' || c == L'+' || c == L'-' ) && p + 1 < le && text[ p + 1 ] == L' ' )
	{
		q = p + 1 ;
		while( q < le && text[ q ] == L' ' ) q ++ ;
		/* チェックボックス "- [?] "（カッコ内は任意の1文字） */
		if( c == L'-' )
		{
			int	w ;
			int	cb = MatchCheckbox( text, q, le, &w, FALSE ) ;		/* ']' の位置 */
			if( cb >= 0 )
			{
				int	r = cb + 1 ;
				while( r < le && text[ r ] == L' ' ) r ++ ;
				if( !Append( out, pl, max, text + p, q - p ) ) return -1 ;
				if( !Append( out, pl, max, L"[ ]", 3 ) ) return -1 ;
				if( !Append( out, pl, max, text + cb + 1, r - ( cb + 1 ) ) ) return -1 ;
				return r ;
			}
		}
		return Append( out, pl, max, text + p, q - p ) ? q : -1 ;
	}

	/* 番号付きリスト "1. " "a. " "A. " */
	for( k = 0 ; k < sizeof( Enumerators ) / sizeof( Enumerators[ 0 ] ) ; k ++ )
	{
		WCHAR	token[ MD_TOKEN_MAX ] ;
		int		n = Enumerators[ k ].match( text + p, le - p ) ;
		if( n <= 0 || p + n + 1 >= le || text[ p + n ] != L'.' || text[ p + n + 1 ] != L' ' ) continue ;
		if( !Enumerators[ k ].next( text + p, n, token, MD_TOKEN_MAX ) ) return -1 ;
		q = p + n + 1 ;
		while( q < le && text[ q ] == L' ' ) q ++ ;
		if( !Append( out, pl, max, token, lstrlen( token ) ) ) return -1 ;
		if( !Append( out, pl, max, text + p + n, q - ( p + n ) ) ) return -1 ;
		return q ;
	}
	return -1 ;
}

#define	MD_KEY_RETURN		0
#define	MD_KEY_TAB			1
#define	MD_KEY_BACKSPACE	2

/*---------------------
Enter（WM_CHAR '\r'）、Tab（WM_CHAR '\x09'）、Backspace（WM_CHAR '\x08'）の共通処理
MD_KEY_RETURN    ：次の行の記号を挿入（本文が空なら記号を消してリストを終える）
MD_KEY_TAB       ：本文が空の列挙行（引用を除く）なら記号を消し、行頭のインデントを残してタブを入れる
MD_KEY_BACKSPACE ：本文が空の列挙行（引用を除く）なら記号を消し、行頭のインデントを残す
補助を行った場合は TRUE（呼び出し元は EDIT に WM_CHAR を渡さない）
  ---------------------*/
static BOOL HandleListKey( HWND hwnd, int mode )
{
	WCHAR	*text ;
	WCHAR	prefix[ MD_PREFIX_MAX ] ;
	int		len, ls, le, p, markEnd, pl = 0, i ;
	DWORD	selStart = 0, selEnd = 0 ;
	BOOL	bKeepIndent = ( mode != MD_KEY_RETURN ) ;
	BOOL	done = FALSE ;

	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	if( bKeepIndent && selStart != selEnd ) return FALSE ;
	len = GetWindowTextLength( hwnd ) ;
	if( len <= 0 || selStart > (DWORD)len ) return FALSE ;
	text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
	if( text == NULL ) return FALSE ;
	len = GetWindowText( hwnd, text, len + 1 ) ;
	if( selStart > (DWORD)len ) goto finish ;

	/* 論理行（折り返しではなく改行で区切られた行）の範囲 */
	ls = selStart ;
	while( ls > 0 && text[ ls - 1 ] != L'\n' && text[ ls - 1 ] != L'\r' ) ls -- ;
	le = selStart ;
	while( le < len && text[ le ] != L'\r' && text[ le ] != L'\n' ) le ++ ;

	/* インデント */
	p = ls ;
	while( p < le && ( text[ p ] == L' ' || text[ p ] == L'\t' ) ) p ++ ;
	if( bKeepIndent && p < le && text[ p ] == L'>' ) goto finish ;		/* 引用行は Tab / Backspace の対象外 */
	if( !bKeepIndent )
	{
		if( !Append( prefix, &pl, MD_PREFIX_MAX, L"\r\n", 2 ) ) goto finish ;
		if( !Append( prefix, &pl, MD_PREFIX_MAX, text + ls, p - ls ) ) goto finish ;
	}

	markEnd = ParseMarker( text, p, le, bKeepIndent ? NULL : prefix, &pl, MD_PREFIX_MAX ) ;
	if( markEnd < 0 ) goto finish ;
	if( (int)selStart < markEnd ) goto finish ;		/* キャレットが記号の途中なら通常通り */

	/* 本文が空なら記号を消す（Enter：リストを終える、Tab：タブを入れる、Backspace：インデントを残す） */
	if( selStart == selEnd )
	{
		for( i = markEnd ; i < le && ( text[ i ] == L' ' || text[ i ] == L'\t' ) ; i ++ ) ;
		if( i == le )
		{
			SendMessage( hwnd, EM_SETSEL, (WPARAM)( bKeepIndent ? p : ls ), (LPARAM)le ) ;
			SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)( ( mode == MD_KEY_TAB ) ? L"\t" : L"" ) ) ;
			done = TRUE ;
			goto finish ;
		}
	}

	if( bKeepIndent ) goto finish ;		/* 本文がある行での Tab / Backspace は通常のまま */

	/* 改行＋次の行の記号を挿入（選択範囲があれば置き換え。Ctrl+Z で一度に戻せる） */
	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)prefix ) ;
	done = TRUE ;

finish :
	HeapFree( GetProcessHeap(), 0, text ) ;
	return done ;
}

BOOL MdInputOnReturn( HWND hwnd )
{
	return HandleListKey( hwnd, MD_KEY_RETURN ) ;
}

BOOL MdInputOnTab( HWND hwnd )
{
	return HandleListKey( hwnd, MD_KEY_TAB ) ;
}

BOOL MdInputOnBackspace( HWND hwnd )
{
	return HandleListKey( hwnd, MD_KEY_BACKSPACE ) ;
}

/*=====================
チェックボックスのクリック切替
"- [?]" の "[?]" をクリックすると、空欄なら "x" に、文字が入っていれば空欄に戻す
  =====================*/

typedef struct
{
	int		open ;		/* '[' の位置 */
	int		w ;			/* カッコ内の WCHAR 数（1 か 2） */
	BOOL	blank ;		/* カッコ内が空欄か */
} MdCheckbox ;

static int	DownCheckbox = -1 ;		/* 左ボタンを押したチェックボックスの '[' の位置（なしは -1） */

/*
 * 文字位置 ci を含む論理行がチェックボックス行（インデント → "-" と空白 → "[?]"）か調べる。
 * そうなら ']' の位置を返し、*open に '[' の位置、*w にカッコ内の WCHAR 数を入れる。違えば -1。
 */
static int FindLineCheckbox( const WCHAR *text, int len, int ci, int *open, int *w )
{
	int	ls, le, p, q ;
	ls = ci ;
	while( ls > 0 && text[ ls - 1 ] != L'\n' && text[ ls - 1 ] != L'\r' ) ls -- ;
	le = ci ;
	while( le < len && text[ le ] != L'\r' && text[ le ] != L'\n' ) le ++ ;
	p = ls ;
	while( p < le && ( text[ p ] == L' ' || text[ p ] == L'\t' ) ) p ++ ;
	if( p + 1 >= le || text[ p ] != L'-' || text[ p + 1 ] != L' ' ) return -1 ;
	q = p + 1 ;
	while( q < le && text[ q ] == L' ' ) q ++ ;
	*open = q ;
	return MatchCheckbox( text, q, le, w, TRUE ) ;
}

/* チェックボックスのカッコ内を置き換える（Ctrl+Z で戻せる）。選択範囲は元の位置に戻す */
static void ToggleCheckbox( HWND hwnd, int open, int w, BOOL blank, DWORD selStart, DWORD selEnd )
{
	SendMessage( hwnd, EM_SETSEL, (WPARAM)( open + 1 ), (LPARAM)( open + 1 + w ) ) ;
	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)( blank ? L"x" : L" " ) ) ;
	if( (int)selStart > open + 1 ) selStart -= w - 1 ;		/* サロゲートペア（2）→ 1 文字になった分 */
	if( (int)selEnd   > open + 1 ) selEnd   -= w - 1 ;
	SendMessage( hwnd, EM_SETSEL, (WPARAM)selStart, (LPARAM)selEnd ) ;
}

/*---------------------
キーボードでのチェック切替／TODO 化（Ctrl+Enter）
チェックボックス行なら、空欄は "x" に、文字が入っていれば空欄に戻す。
リスト行（"- " / "* " / "+ "）は "- [ ] " に置き換え、それ以外の行はインデントの後ろに "- [ ] " を挿入する。
  ---------------------*/
BOOL MdInputToggleCheckbox( HWND hwnd )
{
	WCHAR	*text = NULL ;
	int		len = 0, ls, le, p, open, w, cb ;
	DWORD	selStart = 0, selEnd = 0 ;
	int		repStart, repEnd, repLen, delta ;
	const WCHAR	*rep = L"- [ ] " ;

	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	len = GetWindowTextLength( hwnd ) ;
	if( len > 0 )
	{
		text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
		if( text == NULL ) return FALSE ;
		len = GetWindowText( hwnd, text, len + 1 ) ;
	}
	if( (int)selStart > len )
	{
		if( text != NULL ) HeapFree( GetProcessHeap(), 0, text ) ;
		return FALSE ;
	}

	if( len > 0 )
	{
		cb = FindLineCheckbox( text, len, (int)selStart, &open, &w ) ;
		if( cb >= 0 )
		{
			ToggleCheckbox( hwnd, open, w, ( w == 1 && text[ open + 1 ] == L' ' ), selStart, selEnd ) ;
			HeapFree( GetProcessHeap(), 0, text ) ;
			return TRUE ;
		}

		ls = selStart ;
		while( ls > 0 && text[ ls - 1 ] != L'\n' && text[ ls - 1 ] != L'\r' ) ls -- ;
		le = selStart ;
		while( le < len && text[ le ] != L'\r' && text[ le ] != L'\n' ) le ++ ;
		p = ls ;
		while( p < le && ( text[ p ] == L' ' || text[ p ] == L'\t' ) ) p ++ ;
		repStart = p ;
		repEnd = ( p + 1 < le && ( text[ p ] == L'-' || text[ p ] == L'*' || text[ p ] == L'+' ) && text[ p + 1 ] == L' ' ) ? p + 2 : p ;
		HeapFree( GetProcessHeap(), 0, text ) ;
	} else
	{
		repStart = 0 ;
		repEnd = 0 ;
	}

	repLen = 6 ;
	delta = repLen - ( repEnd - repStart ) ;
	SendMessage( hwnd, EM_SETSEL, (WPARAM)repStart, (LPARAM)repEnd ) ;
	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)rep ) ;
	if( (int)selStart >= repEnd ) selStart += delta ;
	else if( (int)selStart > repStart ) selStart = repStart + repLen ;
	if( (int)selEnd >= repEnd ) selEnd += delta ;
	else if( (int)selEnd > repStart ) selEnd = repStart + repLen ;
	SendMessage( hwnd, EM_SETSEL, (WPARAM)selStart, (LPARAM)selEnd ) ;
	return TRUE ;
}

/* pt（クライアント座標）の下にあるチェックボックスを探す */
static BOOL CheckboxHitTest( HWND hwnd, POINT pt, MdCheckbox *cbx )
{
	WCHAR		*text ;
	int			len, ci, q, cb ;
	LRESULT		r ;
	BOOL		hit = FALSE ;

	r = SendMessage( hwnd, EM_CHARFROMPOS, 0, MAKELPARAM( pt.x, pt.y ) ) ;
	if( r == -1 ) return FALSE ;
	/* EM_CHARFROMPOS は文字の位置を下位 16 ビットでしか返さないので、
	   画面の一番上の行の先頭位置から、65536 文字を超える本文での本当の位置を求める */
	{
		int		base = (int)SendMessage( hwnd, EM_LINEINDEX, SendMessage( hwnd, EM_GETFIRSTVISIBLELINE, 0, 0L ), 0L ) ;
		if( base < 0 ) base = 0 ;
		ci = ( base & ~0xFFFF ) | LOWORD( r ) ;
		if( ci < base ) ci += 0x10000 ;
	}

	len = GetWindowTextLength( hwnd ) ;
	if( len <= 0 ) return FALSE ;
	text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
	if( text == NULL ) return FALSE ;
	len = GetWindowText( hwnd, text, len + 1 ) ;
	if( ci > len ) goto finish ;

	cb = FindLineCheckbox( text, len, ci, &q, &cbx->w ) ;
	if( cb < 0 ) goto finish ;

	/* "[?]" が描かれている矩形にマウスがあるか */
	{
		LRESULT		p1 = SendMessage( hwnd, EM_POSFROMCHAR, q, 0L ) ;
		LRESULT		p2 = SendMessage( hwnd, EM_POSFROMCHAR, cb, 0L ) ;
		int			x = (short)LOWORD( p1 ), y = (short)HIWORD( p1 ) ;
		HDC			hdc ;
		HFONT		oldfont ;
		SIZE		sz ;
		TEXTMETRIC	tm ;
		RECT		rc ;
		if( (short)HIWORD( p2 ) != y ) goto finish ;		/* 折り返しで "[?]" が 2 行に分かれている */
		hdc = GetDC( hwnd ) ;
		oldfont = SelectObject( hdc, (HFONT)SendMessage( hwnd, WM_GETFONT, 0, 0L ) ) ;
		GetTextExtentPoint32( hdc, text + q, cb + 1 - q, &sz ) ;
		GetTextMetrics( hdc, &tm ) ;
		SelectObject( hdc, oldfont ) ;
		ReleaseDC( hwnd, hdc ) ;
		SetRect( &rc, x, y, x + sz.cx, y + tm.tmHeight ) ;
		if( !PtInRect( &rc, pt ) ) goto finish ;
	}
	cbx->open  = q ;
	cbx->blank = ( cbx->w == 1 && text[ q + 1 ] == L' ' ) ;
	hit = TRUE ;

finish :
	HeapFree( GetProcessHeap(), 0, text ) ;
	return hit ;
}

/* EDIT の元の処理の前（TRUE なら *result を返して処理を終える） */
BOOL MdInputPreProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam, LRESULT *result )
{
	POINT		pt ;
	MdCheckbox	cbx ;

	switch( message )
	{
	case WM_SETCURSOR :
		if( (HWND)wParam == hwnd && LOWORD( lParam ) == HTCLIENT && ( GetKeyState( VK_LBUTTON ) & 0x8000 ) == 0 )
		{
			GetCursorPos( &pt ) ;
			ScreenToClient( hwnd, &pt ) ;
			if( CheckboxHitTest( hwnd, pt, &cbx ) )
			{
				SetCursor( LoadCursor( NULL, IDC_HAND ) ) ;
				*result = TRUE ;
				return TRUE ;
			}
		}
		break ;
	case WM_LBUTTONDOWN :
		DownCheckbox = -1 ;
		if( ( wParam & ( MK_SHIFT|MK_CONTROL ) ) == 0 )
		{
			pt.x = (short)LOWORD( lParam ) ;
			pt.y = (short)HIWORD( lParam ) ;
			if( CheckboxHitTest( hwnd, pt, &cbx ) ) DownCheckbox = cbx.open ;
		}
		break ;
	}
	return FALSE ;
}

/* EDIT の元の処理の後：押したときと同じチェックボックスで離したら切り替える */
void MdInputPostProcess( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	POINT		pt ;
	MdCheckbox	cbx ;
	DWORD		selStart = 0, selEnd = 0 ;
	int			down ;

	UNREFERENCED_PARAMETER( wParam ) ;
	if( message != WM_LBUTTONUP || DownCheckbox < 0 ) return ;
	down = DownCheckbox ;
	DownCheckbox = -1 ;
	pt.x = (short)LOWORD( lParam ) ;
	pt.y = (short)HIWORD( lParam ) ;
	SendMessage( hwnd, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	if( selStart != selEnd ) return ;		/* ドラッグして範囲選択した */
	if( !CheckboxHitTest( hwnd, pt, &cbx ) || cbx.open != down ) return ;

	/* カッコ内を置き換える（Ctrl+Z で戻せる）。キャレットはクリックした位置に戻す */
	ToggleCheckbox( hwnd, cbx.open, cbx.w, cbx.blank, selStart, selStart ) ;
}
