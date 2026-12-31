#include	<windows.h>
#include	<commctrl.h>
#include	<shellapi.h>
#include	<objbase.h>
#include	"evmemo.h"
#include	"misc.h"
#include	"resource.h"
#include	"hotkey.h"
#include	"file.h"
#include	"taskbar.h"
#include	"card.h"
#include	"initialize.h"

/*---------------------
DLL のファイル名
データファイル（<EXE の名前>.DAT）と同じく、DLL も EXE の名前に合わせる。
EXE を MEMO.EXE に変えたら MEMO.DLL、MEMO.<言語>.DLL を使い、無ければ EVMEMO.DLL、EVMEMO.<言語>.DLL を使う。
ファイル名だけで読み込むと、EXE のフォルダに無い場合に System フォルダや PATH から
別の DLL を読み込んでしまうため、必ず EXE と同じフォルダのフルパスで指定する
  ---------------------*/

/* EXE と同じフォルダの <名前><suffix> のフルパスを作る。名前は bExeName なら EXE の名前（拡張子なし）、
   そうでなければ PROGRAM_NAME（EvMEMO。ファイル名の大文字と小文字は区別されないので、EVMEMO と同じ）。path は MAX_PATH 以上。失敗したら空にして FALSE */
static BOOL MakeSiblingPath( WCHAR *path, BOOL bExeName, const WCHAR *suffix )
{
	int	n = GetModuleFileName( NULL, path, MAX_PATH ) ;
	if( n > 0 && n < MAX_PATH )		/* MAX_PATH なら長すぎて収まっていない */
	{
		if( bExeName )
		{
			FilenameRemoveExt( path ) ;
		} else
		{
			while( n > 0 && path[ n - 1 ] != L'\\' ) n -- ;
			path[ n ] = L'\0' ;
			if( n > 0 && n + lstrlen( PROGRAM_NAME ) < MAX_PATH ) lstrcat( path, PROGRAM_NAME ) ;
			else n = 0 ;
		}
		if( n > 0 && lstrlen( path ) + lstrlen( suffix ) < MAX_PATH )
		{
			lstrcat( path, suffix ) ;
			return TRUE ;
		}
	}
	path[ 0 ] = L'\0' ;			/* 失敗：読み込ませない */
	return FALSE ;
}

/* EVMEMO.DLL のフルパス。<EXE の名前>.DLL が無ければ EVMEMO.DLL */
void GetEvDllPath( WCHAR *path )		/* path は MAX_PATH 以上 */
{
	if( MakeSiblingPath( path, TRUE, L".DLL" ) )
	{
		DWORD	attr = GetFileAttributes( path ) ;
		if( attr != INVALID_FILE_ATTRIBUTES && ( attr & FILE_ATTRIBUTE_DIRECTORY ) == 0 ) return ;
	}
	MakeSiblingPath( path, FALSE, L".DLL" ) ;
}

/*---------------------
言語 DLL（EVMEMO.<言語>.DLL）
ダイアログと画面の文字列、フォントの既定値を持つ、リソースだけの DLL。EXE と同じフォルダに置く。
起動時に Windows の表示言語のものを選び、無ければ英語（EVLANG_DEFAULT）を使う。
言語の名前は ja-JP なら EVMEMO.ja-JP.DLL → EVMEMO.ja.DLL の順に探す（zh-Hans-CN なども後ろから削っていく）。
EXE の名前を変えたときは、それぞれ <EXE の名前>.<言語>.DLL を先に探す（LangTryLoad）。
データとして読み込むだけでコードは実行しないので、終了まで読み込んだままにする
  ---------------------*/
static HMODULE	hLangModule ;

/* 言語 DLL の文字列。言語 DLL は文字列を NUL で終わらせてある（rc /n）ので、リソースを直接指す。無ければ空 */
LPCWSTR LangStr( UINT id )
{
	LPCWSTR	p = NULL ;
	if( hLangModule && LoadString( hLangModule, id, (LPWSTR)&p, 0 ) > 0 && p ) return p ;
	return L"" ;
}

/* 言語 DLL を 1 つ読み込む。形式（IDS_LANG_VERSION）が違えば使わない */
static HMODULE LangLoadPath( const WCHAR *path )
{
	WCHAR	ver[ 8 ] ;
	WCHAR	str[ 8 ] ;
	HMODULE	h ;

	if( path[ 0 ] == L'\0' ) return NULL ;
	h = LoadLibraryEx( path, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE ) ;
	if( h == NULL ) return NULL ;
	wsprintf( ver, L"%d", EVLANG_VERSION ) ;
	if( LoadString( h, IDS_LANG_VERSION, str, 8 ) <= 0 || lstrcmp( str, ver ) != 0 )
	{
		FreeLibrary( h ) ;
		return NULL ;
	}
	return h ;
}

/* EXE と同じフォルダの <EXE の名前>.<tag>.DLL を、無ければ EVMEMO.<tag>.DLL を読み込む */
static HMODULE LangTryLoad( const WCHAR *tag )
{
	WCHAR	suffix[ LOCALE_NAME_MAX_LENGTH + 8 ] ;
	WCHAR	path[ MAX_PATH ] ;
	WCHAR	pathdef[ MAX_PATH ] ;
	HMODULE	h ;

	if( lstrlen( tag ) >= LOCALE_NAME_MAX_LENGTH ) return NULL ;
	wsprintf( suffix, L".%s.DLL", tag ) ;
	MakeSiblingPath( path, TRUE, suffix ) ;
	h = LangLoadPath( path ) ;
	if( h ) return h ;
	MakeSiblingPath( pathdef, FALSE, suffix ) ;
	if( lstrcmpi( path, pathdef ) == 0 ) return NULL ;		/* EXE の名前が EVMEMO なら同じファイル */
	return LangLoadPath( pathdef ) ;
}

BOOL LangInit( void )
{
	WCHAR	tag[ LOCALE_NAME_MAX_LENGTH ] ;

	if( LCIDToLocaleName( MAKELCID( GetUserDefaultUILanguage(), SORT_DEFAULT ), tag, LOCALE_NAME_MAX_LENGTH, 0 ) > 0 )
	{
		for( ;; )
		{
			int		n ;
			hLangModule = LangTryLoad( tag ) ;
			if( hLangModule ) return TRUE ;
			for( n = lstrlen( tag ) ; n > 0 && tag[ n - 1 ] != L'-' ; n -- ) ;
			if( n <= 1 ) break ;
			tag[ n - 1 ] = L'\0' ;		/* ja-JP → ja */
		}
	}
	hLangModule = LangTryLoad( EVLANG_DEFAULT ) ;
	return hLangModule != NULL ;
}

typedef void (WINAPI *fnSetLangModule)( HMODULE ) ;

/* EVMEMO.DLL を読み込み、言語 DLL を渡す。古い EVMEMO.DLL（SetLangModule が無い）は使わない */
HMODULE LoadEvDll( void )
{
	WCHAR	path[ MAX_PATH ] ;
	HMODULE	h ;
	fnSetLangModule	fp ;

	GetEvDllPath( path ) ;
	if( path[ 0 ] == L'\0' ) return NULL ;
	h = LoadLibrary( path ) ;
	if( h == NULL ) return NULL ;
	fp = (fnSetLangModule)GetProcAddress( h, (LPCSTR)6 ) ;		/* SetLangModule */
	if( fp == NULL )
	{
		FreeLibrary( h ) ;
		return NULL ;
	}
	fp( hLangModule ) ;
	return h ;
}

/*---------------------
ShellExecute の前に COM を初期化する（Microsoft 推奨）
常駐時の負担を増やさないよう、最初に必要になったときに 1 度だけ行い、終了時に解放する
初期化に失敗しても ShellExecute はそのまま呼ぶ
  ---------------------*/
static BOOL	bComInitialized = FALSE ;

void EvComInit( void )
{
	if( bComInitialized ) return ;
	if( SUCCEEDED( CoInitializeEx( NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE ) ) ) bComInitialized = TRUE ;
}

static void EvComCleanup( void )
{
	if( !bComInitialized ) return ;
	CoUninitialize() ;
	bComInitialized = FALSE ;
}

/* URL やファイルを既定のアプリケーションで開く。失敗しても何もしない */
void EvShellOpen( HWND hwnd, const WCHAR *target, int show )
{
	EvComInit() ;
	ShellExecute( hwnd, L"open", target, NULL, NULL, show ) ;
}

/* ============================================== */
/*  テキスト清浄化（データファイルの設定行用）    */
/*  空白・タブ・改行を取り除き、; から後ろを捨てる */
/*  < と > で囲んだところは文字リテラルとして、    */
/*  空白や ; も含めてそのまま残す（< と > は取り除く）*/
/*  例：HOTKEY=ALT+< >  →  HOTKEY=ALT+（空白）      */
/*  リテラルの中に > は書けない                    */
/* ---------------------------------------------- */
/* text : ソーステキスト（直接書き換えられる）    */
/* ---------------------------------------------- */
/* WCHAR* :  text（NULL は返さない）              */
/* ============================================== */
WCHAR *StringSimplification( WCHAR *text )
{
	WCHAR	*dp, *sp ;
	BOOL	literal = FALSE ;

	for( dp = sp = text ; *sp ; sp ++ )
	{
		if( literal )
		{
			if( *sp == '>' ) literal = FALSE ;		/* 文字リテラル完結 */
			else *dp ++ = *sp ;
			continue ;
		}
		switch( *sp )
		{
		case ';' :		/* Comment-out */
			*dp = '\0' ;
			return text ;
		case ' ' :		/* SPACE */
		case '\t' :		/* TAB */
		case '\r' :		/* CR */
		case '\n' :		/* NewLine */
			break ;
		case '<' :		/* 文字リテラル開始 */
			literal = TRUE ;
			break ;
		default :
			*dp ++ = *sp ;
			break ;
		}
	}
	*dp = '\0' ;

	return text ;
}

/* ============================================== */
/*  テキスト分離                                  */
/*  テキストを指定キャラクタで２分する            */
/* ---------------------------------------------- */
/* text : ソーステキスト（指定ｷｬﾗｸﾀ部が0ｺｰﾄﾞに）  */
/* code : デミリタキャラクター                    */
/* ---------------------------------------------- */
/* WCHAR* :  第２テキストポインタ  NULL＝区切りが無い */
/* ============================================== */
WCHAR *StringSeparate( WCHAR *text, WCHAR code )
{
	WCHAR	*tp ;
	
	/* 検索ルーチンの名前忘れてしまった。 */
	
	for( tp = text ; *tp != code ; tp ++ )
	{
//		if( _ismbblead( *tp ) ) tp ++ ;
		if( *tp == '\0' ) return NULL ;
	}
	
	*tp = '\0' ;
	return tp + 1 ;
}


/*----------------------------
  文字列から最初の空でない行を抜き出す
  （空行と空白だけの行は飛ばし、行頭と行末の空白を取り除く。タブは空白にする）
  buff : 抜き出した文字列を収納するバッファ
  data : 目的の文字列
  len  : 抜き出す最大の文字数
  ----------------------------*/
WCHAR *GetFirstLine( WCHAR *buff, WCHAR *data, int len )
{
	WCHAR *base, *p, *buffptr = buff ;
	int	i = 0 ;
	for( base = p = data ; *p ; p ++ )
	{
		if( *p == '\r' && *( p + 1 ) == '\n' )
		{
			if( buffptr == buff )
			{
				p ++ ;
				continue ;
			}
			break ;
		}
		/* 行頭の空白は飛ばす（空白だけの行は空行と同じに扱い、次の行を見る） */
		if( buffptr == buff && ( *p == ' ' || *p == '\t' || *p == 0x3000 ) ) continue ;
		if( i >= len ) break ;
		*buffptr = ( *p == '\t' ) ? ' ' : *p ;		/* タブは空白にする */
		buffptr ++ ;
		i ++ ;
	}
	if( buffptr > buff && IS_HIGH_SURROGATE( *( buffptr - 1 ) ) ) buffptr -- ;		/* サロゲートペアの途中で切らない */
	/* 行末の空白を取り除く。設定行用の StringSimplification は空白を消し、; から後ろを捨てるので、タイトルには使わない */
	while( buffptr > buff && ( *( buffptr - 1 ) == ' ' || *( buffptr - 1 ) == 0x3000 ) ) buffptr -- ;
	*buffptr = '\0' ;
	return buff ;
}

/*----------------------------
  ファイル名から拡張子を取り除く
  file : ファイル名（直接書き換わる)
  ----------------------------*/
WCHAR *FilenameRemoveExt( WCHAR *file )
{
	int		i = lstrlen( file ) ;
	do
	{
		if( file[ i ] == '\\' ) break ;
		if( file[ i ] == '.'  )
		{
			file[ i ] = '\0' ;
			break ;
		}
	} while ( i -- ) ;
	return file ;
}


int LogoRemove( void )
{
	HWND			hwndchild ;
	RECT			logorect ;
	TC_HITTESTINFO	tchit ;
	WCHAR			classname[ 31 ] ;
	int				tabspinflug = FALSE ;

	hwndchild = GetWindow( hwnd_TabCtrl, GW_CHILD ) ;
	do
	{
		GetClassName( hwndchild, classname, 30 ) ;
		if( lstrcmp( classname, L"msctls_updown32" ) == 0 && IsWindowVisible( hwndchild ) == TRUE ) tabspinflug = TRUE ;
		hwndchild = GetWindow( hwndchild, GW_HWNDNEXT ) ;
	} while( hwndchild ) ;

	GetWindowRect( hwnd_UnagiWorks, &logorect ) ;
	tchit.pt.x = logorect.left - DPI(2) ;
	tchit.pt.y = logorect.top  + DPI(18) ;		// タブにちゃんと被る位置
	ScreenToClient( GetParent( hwnd_TabCtrl ), &tchit.pt ) ;
	ShowWindow( hwnd_UnagiWorks, ( TabCtrl_HitTest( hwnd_TabCtrl, &tchit ) >= 0 || tabspinflug == TRUE ) ? SW_HIDE : SW_SHOW ) ;
	RedrawWindow( hwnd_UnagiWorks, NULL, NULL, RDW_INVALIDATE ) ;
	return TRUE ;
}


int DoHelp( HWND hwnd )
{
	/* 言語 DLL の URL（IDS_HELP_URL）に版のパラメーターを付けて開く。無い（古い言語 DLL）か長すぎるときは、何もしない */
	{
		WCHAR	url[ 256 ] ;
		LPCWSTR	base = LangStr( IDS_HELP_URL ) ;
		if( base[ 0 ] == L'\0' || lstrlen( base ) > 200 ) return 0 ;
		wsprintf( url, L"%s?v="VERSION_NUMBER VERSION_SUFFIX, base ) ;
		EvShellOpen( hwnd, url, SW_SHOWDEFAULT ) ;
	}
	return 0 ;
}


int CleanUpMisc( HWND hwnd )
{
	
	if (pSettings->bIconNotExist == FALSE) TaskBarDelete(hwnd);
	HotKeyUnregist( hwnd ) ;
//	CardStoreContents() ;
//	FileSave(hwnd);
	CleanWindowObject() ;
	FileClose() ;		/* データファイルのロックを解除 */
	EvComCleanup() ;
//	UnmapViewOfFile( (const void*)pSettings ) ;
//	CloseHandle( hMapFile ) ;
	return 0 ;
}


/* 保存して終了する（WM_CLOSE とメニューの「終了」から呼ぶ）。
   保存に失敗して「キャンセル」を選んだときは終了せず、FALSE を返す */
BOOL QuitEvmemo( HWND hwnd )
{
	static BOOL	quitting = FALSE ;

	if( quitting ) return FALSE ;		/* 保存のエラーを表示している間に、もう一度 WM_CLOSE が来たとき */
	quitting = TRUE ;
	CardEditIndexTitle( CANCEL, 0 ) ;
	CardStoreContents() ;
	if( FileSave( hwnd ) == FALSE )
	{
		quitting = FALSE ;
		return FALSE ;
	}
	DestroyWindow( hwnd ) ;		/* WM_DESTROY で CleanUpMisc と PostQuitMessage を呼ぶ */
	return TRUE ;
}

int EndOfEvmemo( HWND hwnd )
{
	CardStoreContents() ;

	if( pSettings->bNoStayMode == TRUE )
	{
		/* 本文などの子ウィンドウの処理の途中から呼ばれることがあるので、ここでは壊さず、
		   WM_CLOSE（QuitEvmemo）で保存して終了する */
		PostMessage( hwnd, WM_CLOSE, 0, 0L ) ;
	} else
	{
		if (pSettings->bIconNotExist == FALSE) {
			ShowWindow(hwnd, SW_HIDE);
		}
		else {
			ShowWindow(hwnd, SW_MINIMIZE);		/* 次のウィンドウをアクティブにする（hotkey.c と同じ） */
		}
		if( CardGetModifyFlug() == TRUE ) FileSave( hwnd ) ;
	}
	return TRUE ;
}

/*---------------------
メモリコピー（CRTの memcpy を使わない）
ARM64ではCRTの memcpy がCRT初期化コード一式を引き込むため自前で行う。
volatile はコンパイラがループを memcpy 呼び出しに置き換えるのを防ぐため。
  ---------------------*/
void EvCopyMemory( void *dst, const void *src, SIZE_T len )
{
	volatile BYTE	*d = (volatile BYTE *)dst ;
	const BYTE		*s = (const BYTE *)src ;
	while( len -- ) *d ++ = *s ++ ;
}

/*=====================
EDIT の本文を扱う共通処理（自動インデント、Markdown入力補助、クリッカブルURL）
  =====================*/

/* 本文をヒープに読み込む（HeapFree で解放）。*plen に文字数を入れる。本文が空か、確保に失敗したら NULL */
WCHAR *GetEditText( HWND hwnd, int *plen )
{
	int		len = GetWindowTextLength( hwnd ) ;
	WCHAR	*text = NULL ;
	*plen = len ;
	if( len > 0 )
	{
		text = HeapAlloc( GetProcessHeap(), 0, ( len + 1 ) * sizeof( WCHAR ) ) ;
		if( text != NULL ) *plen = GetWindowText( hwnd, text, len + 1 ) ;
	}
	return text ;
}

/* 文字位置 ci を含む論理行（折り返しではなく改行で区切られた行）の範囲を *ls 〜 *le に入れ、
   行頭のインデント（スペース/TAB）の終わりを返す */
int GetEditLine( const WCHAR *text, int len, int ci, int *ls, int *le )
{
	int	s = ci, e = ci ;
	while( s > 0 && text[ s - 1 ] != L'\n' && text[ s - 1 ] != L'\r' ) s -- ;
	while( e < len && text[ e ] != L'\r' && text[ e ] != L'\n' ) e ++ ;
	*ls = s ;
	*le = e ;
	return SkipBlank( text, s, e ) ;
}

/* text[p] から le まで、スペースと TAB を飛ばした位置を返す */
int SkipBlank( const WCHAR *text, int p, int le )
{
	while( p < le && ( text[ p ] == L' ' || text[ p ] == L'\t' ) ) p ++ ;
	return p ;
}

/* start 〜 end を str に置き換える（Ctrl+Z で戻せる） */
void ReplaceEditRange( HWND hwnd, int start, int end, const WCHAR *str )
{
	SendMessage( hwnd, EM_SETSEL, (WPARAM)start, (LPARAM)end ) ;
	SendMessage( hwnd, EM_REPLACESEL, (WPARAM)TRUE, (LPARAM)str ) ;
}
