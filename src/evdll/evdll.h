#include	"evdllres.h"

#if !defined( EVDLL )
#define	LINKAGE	__declspec(dllimport)
#else
#define	LINKAGE	__declspec(dllexport)
#endif	// !defined( EVDLL )

#include	"..\version.h"

/* EVMEMO.DLL の版。EXE は起動時に VERSION_INT と比べ、違えば終了する（initialize.c） */
#define	EVDLL_VERSION_INT	VERSION_INT

typedef enum { SERIALNUMBER, TOPLINE } TITLEMETHOD ;

/* 本文のフォントサイズ（FontSizePoint）は、96 DPI でのピクセル数（負の値は文字の高さ）。
   表示するときに DPI() でディスプレイの拡大率を掛ける */
#define	FONTMODE_MAX			3			/* FontSize は 0（カスタマイズ）〜 3（大） */
#define	FONTSIZE_CUSTOM_DEFAULT	(-16)		/* カスタマイズのサイズを決めていないとき（中と同じ 12pt） */

typedef	struct
{
	BOOL		nAlwayTop ;
//	BOOL		nWrapFlug ;
	UINT		nHotKey ;
	int			FontSize ;
	int			FontSizePoint[ 4 ] ;		/* [0]=カスタマイズのサイズ [1-3]=小中大のサイズ（96 DPI でのピクセル数）*/
	LOGFONT		LogFont ;
	BOOL		bEscClose ;
	BOOL		bIMEcontrol ;
	BOOL		bNoStayMode ;
	BOOL		bIconNotExist ;
	TITLEMETHOD	nGetTitleMethod ;
	int			TransparentLevel ;
	BOOL		bMarkdownInput ;		/* Markdown入力補助 */
	int			nTabWidth ;				/* TAB の表示幅（文字数：2 / 4 / 8） */
	BOOL		bOpaqueActive ;			/* 常に手前に表示のとき、アクティブな間は不透明にする */
} DIALOGSETTINGS ;

/* 検索（DialogSearch / SearchNext）
   ページの番号は、全インデックスを通した通し番号（先頭のインデックスの 1 ページ目が 0）。
   照合と検索ダイアログは DLL、ページの本文を渡す処理と見つかった場所を表示する処理は EXE が受け持つ。
   照合は大文字と小文字を区別せず、全角と半角も同じとみなす（固定、設定はない） */
#define	SEARCH_QUERY_MAX	128

typedef struct
{
	WCHAR	szQuery[ SEARCH_QUERY_MAX ] ;		/* 検索する文字列（前回の値を EXE が持ち続ける） */
	int			(WINAPI *GetPageCount)( void ) ;										/* 全ページ数 */
	void			(WINAPI *GetCurrent)( int *pPage, int *pSelStart, int *pSelEnd ) ;	/* 表示中のページと選択範囲 */
	const WCHAR *	(WINAPI *GetPageText)( int page ) ;										/* ページの本文（NULL は空） */
	void			(WINAPI *ShowMatch)( int page, int start, int len ) ;					/* そのページを表示して範囲を選択 */
} SEARCHPARAM ;


#if defined(__cplusplus)
extern "C" {
#endif

LINKAGE int  WINAPI DLLversion( void ) ;
LINKAGE BOOL WINAPI DialogAbout( HWND hwnd ) ;
LINKAGE BOOL WINAPI DialogSetting( HWND hwnd, DIALOGSETTINGS *pSettings ) ;
LINKAGE BOOL WINAPI DialogSearch( HWND hwnd, SEARCHPARAM *pSearch ) ;
LINKAGE BOOL WINAPI SearchNext( HWND hwnd, SEARCHPARAM *pSearch, BOOL bUp ) ;
LINKAGE void WINAPI SetLangModule( HMODULE h ) ;

#if defined(__cplusplus)
}
#endif

