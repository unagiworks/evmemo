#include	<windows.h>
#include	<commctrl.h>
#include	"evmemo.h"
#include	"data.h"
#include	"card.h"
#include	"edit.h"
#include	"status.h"
#include	"misc.h"
#include	"file.h"

static int	ActiveIndex ;
static int	ActivePage ;
static int	ModifyFlug = FALSE ;


int CardNewIndex( int inspoint, WCHAR *title )
{
	TC_ITEM		tci ;

	CardStoreContents() ;

	/* inspoint がインデックスの数と同じときは DataGetNumIndex が NULL を返し、DataNewIndex は最後尾に追加する */
	tci.pszText = DataGetIndexTitle( DataNewIndex( DataGetNumIndex( inspoint ), title ) ) ;
	tci.mask = TCIF_TEXT ;
	tci.iImage = -1 ;
	TabCtrl_InsertItem( hwnd_TabCtrl, inspoint, &tci ) ;
	TabCtrl_SetCurSel( hwnd_TabCtrl, inspoint ) ;
	CardSelectIndex( inspoint ) ;
	LogoRemove() ;
	return inspoint ;
}

int CardNewPage( WCHAR *title )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	int			selpage ;

	SendMessage( hwnd_ComboBox, CB_SHOWDROPDOWN, FALSE, 0L ) ;
	CardStoreContents() ;
	index = DataGetNumIndex( ActiveIndex ) ;
	if( title == NULL && pSettings->nGetTitleMethod == TOPLINE ) title = L"" ;
	page = DataNewPage( index, NULL, title ) ;
	selpage = (int)SendMessage( hwnd_ComboBox, CB_ADDSTRING, 0, (LPARAM)DataGetPageTitle( page ) ) ;
	CardSelectPage( selpage ) ;
	SetFocus( pSettings->nGetTitleMethod == TOPLINE ? hwnd_Edit : hwnd_ComboBox ) ;
	return 0 ;
}

int CardDeleteIndex( HWND hwnd, int delindex )
{
	if( TabCtrl_GetItemCount( hwnd_TabCtrl ) <= 1 )	return FALSE ;
	if( MessageBox( hwnd, LangStr( IDS_MSG_INDEXDELETE ), DataGetIndexTitle( DataGetNumIndex( delindex ) ), MB_YESNO|MB_APPLMODAL|MB_DEFBUTTON2|MB_ICONQUESTION ) != IDYES ) return FALSE ;
	CardStoreContents() ;
	TabCtrl_DeleteItem( hwnd_TabCtrl, delindex ) ;
	DataDeleteIndex( DataGetNumIndex( delindex ) ) ;
	if( TabCtrl_GetItemCount( hwnd_TabCtrl ) <= delindex ) delindex -- ;
	TabCtrl_SetCurSel( hwnd_TabCtrl, delindex ) ;
	CardSelectIndex( delindex ) ;
	SetFocus( hwnd_TabCtrl ) ;
	LogoRemove() ;
	return TRUE ;
}

int CardDeletePage( HWND hwnd )
{
	int	remainpage ;
	IndexStruct	*index ;
	PageStruct	*page ;
	CardStoreContents() ;
	index = DataGetNumIndex( ActiveIndex ) ;
	page = DataGetNumPage( index, ActivePage ) ;
	if( page == NULL ) return FALSE ;
	if( MessageBox( hwnd, LangStr( IDS_MSG_PAGEDELETE ), DataGetPageTitle( page ), MB_YESNO|MB_APPLMODAL|MB_DEFBUTTON2|MB_ICONQUESTION ) != IDYES ) return FALSE ;
	DataDeletePage( index, page ) ;
	remainpage = (int)SendMessage( hwnd_ComboBox, CB_DELETESTRING, ActivePage, 0L ) ;
	CardSelectPage( ActivePage >= remainpage ? remainpage-1 : ActivePage ) ;
	SetFocus( hwnd_TabCtrl ) ;
	return 0 ;
}

/***
CardMoveIndex
------------
int distindex	移動先（-1 : 最後尾へ）
int srcindex	移動するインデックス
***/
int CardMoveIndex( int distindex, int srcindex )
{
	TC_ITEM		tci ;
	if( distindex == srcindex ) return FALSE ;
	if( distindex > srcindex ) distindex ++ ;		// 右方向への移動は挿入位置をずらす
	CardStoreContents() ;
	tci.pszText = DataGetIndexTitle( DataGetNumIndex( srcindex ) ) ;
	tci.mask = TCIF_TEXT ;
	tci.iImage = -1 ;
	if( distindex == -1 ) distindex = TabCtrl_GetItemCount( hwnd_TabCtrl ) ;		// distindexが-1の時、indexの最大数+1をポイントするため、DataGetNumIndex()がNULLを返すのが味噌
	DataMoveIndex( DataGetNumIndex( distindex ), DataGetNumIndex( srcindex ) ) ;
	TabCtrl_InsertItem( hwnd_TabCtrl, distindex, &tci ) ;
	TabCtrl_DeleteItem( hwnd_TabCtrl, ( distindex < srcindex ) ? srcindex + 1 : srcindex ) ;
	if( distindex > srcindex ) distindex -- ;
	TabCtrl_SetCurSel( hwnd_TabCtrl, distindex ) ;
	CardSelectIndex( distindex ) ;
	LogoRemove() ;
	return TRUE ;
}
/***
CardMovePage
------------
int srcpagenum	-1 : ActivePageを利用
***/
int CardMovePage( int distpagenum, int srcpagenum )
{
	IndexStruct *index = DataGetNumIndex( ActiveIndex ) ;
	if( distpagenum < 0 || distpagenum >= SendMessage( hwnd_ComboBox, CB_GETCOUNT, 0, 0L ) ) return FALSE ;
	if( srcpagenum == -1 ) srcpagenum = ActivePage ;
	if( distpagenum == srcpagenum ) return FALSE ;
	if( distpagenum > srcpagenum ) distpagenum ++ ;		// 右方向への移動は挿入位置をずらす
	CardStoreContents() ;
	SendMessage( hwnd_ComboBox, CB_DELETESTRING, srcpagenum, 0L ) ;
	SendMessage( hwnd_ComboBox, CB_INSERTSTRING, ( srcpagenum < distpagenum ) ? distpagenum - 1 : distpagenum, (LPARAM)DataGetPageTitle( DataGetNumPage( index, srcpagenum ) ) ) ;
	DataMovePage( index, DataGetNumPage( index, distpagenum ), index, DataGetNumPage( index, srcpagenum ) ) ;
	CardSelectPage( ( distpagenum > srcpagenum ) ? distpagenum - 1 : distpagenum ) ;
	return TRUE ;
}

int CardMovePageToIndex( int distindexnum )
{
	int	remainpage ;
	IndexStruct *srcindex = DataGetNumIndex( ActiveIndex ) ;
	IndexStruct *distindex = DataGetNumIndex( distindexnum ) ;
	if( distindex == NULL || SendMessage( hwnd_ComboBox, CB_GETCOUNT, 0, 0L ) <=0 ) return FALSE ;
	if( distindexnum == ActiveIndex ) return FALSE ;
	CardStoreContents() ;
	DataMovePage( distindex, NULL, srcindex, DataGetNumPage( srcindex, ActivePage ) ) ;
	remainpage = (int)SendMessage( hwnd_ComboBox, CB_DELETESTRING, ActivePage, 0L ) ;
	CardSelectPage( ActivePage >= remainpage ? remainpage-1 : ActivePage ) ;
	SetFocus( hwnd_TabCtrl ) ;
	return TRUE ;
}

int CardInit( void )
{
	TC_ITEM		tci ;
	int			tabnum = 0 ;
	IndexStruct *p = DataGetTopIndex() ;
	ActiveIndex = 0 ;
	ActivePage  = 0 ;
	ModifyFlug  = FALSE ;
	do
	{
		tci.mask = TCIF_TEXT ;
		tci.iImage = -1 ;
		tci.pszText = DataGetIndexTitle( p ) ;
		TabCtrl_InsertItem( hwnd_TabCtrl, tabnum++, &tci ) ;
		p = DataGetNextIndex( p ) ;
	}while( p ) ;
	{
		int	sel = FileGetActiveIndex() ;		/* 前回アクティブだったタブ（DAT の #index*）を復帰する */
		if( sel < 0 || sel >= tabnum ) sel = 0 ;
		TabCtrl_SetCurSel( hwnd_TabCtrl, sel ) ;
		CardSelectIndex( sel ) ;
	}
//	CardSelectPage( 0 ) ;
	UpdateStatusBar( UNKNOWN ) ;
	return 0 ;
}

int	CardSelectNextIndex( void )
{
	CardStoreContents() ;
	if( TabCtrl_SetCurSel( hwnd_TabCtrl, ActiveIndex + 1 ) != -1 )
	{
		CardSelectIndex( ActiveIndex + 1 ) ;
	}
	return 0 ;
}

int	CardSelectPrevIndex( void )
{
	CardStoreContents() ;
	if( ActiveIndex > 0 )
	{
		TabCtrl_SetCurSel( hwnd_TabCtrl, ActiveIndex - 1 ) ;
		CardSelectIndex( ActiveIndex - 1 ) ;
	}
	return 0 ;
}

int	CardSelectNextPage( void )
{
	CardStoreContents() ;
	if( ActivePage < CardGetPageMaxNum() - 1 )
	{
		CardSelectPage( ActivePage + 1 ) ;
	}
	return 0 ;
}

int	CardSelectPrevPage( void )
{
	CardStoreContents() ;
	if( ActivePage > 0 )
	{
		CardSelectPage( ActivePage - 1 ) ;
		return 0 ;
	}
	return -1 ;
}


int CardSelectIndex( int selindex )
{
	IndexStruct *index ;
	PageStruct  *page ;

	index = DataGetNumIndex( selindex ) ;
	page  = DataGetNumPage( index, 0 ) ;
	SendMessage( hwnd_ComboBox, CB_RESETCONTENT, 0, 0L ) ;
	SendMessage( hwnd_ComboBox, CB_SETCURSEL, -1, 0L ) ;
	while( page )
	{
		SendMessage( hwnd_ComboBox, CB_ADDSTRING, 0, (LPARAM)DataGetPageTitle( page ) ) ;
		page = DataGetNextPage( index, page ) ;
	} ;
	ActiveIndex = selindex ;
	CardSelectPage( index->current_page ) ;
	UpdateStatusBar( UNKNOWN ) ;
	return 0 ;
}

int CardSelectPage( int pagenum )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	WCHAR		*contents ;
	int			selpage = pagenum ;

	if( selpage == -1 ) selpage = ActivePage ;

	index = DataGetNumIndex( ActiveIndex ) ;
	page  = DataGetNumPage( index, selpage ) ;

	contents = DataGetPageContents( page ) ;
	if( contents == NULL ) contents = L"" ;
	SetWindowText( hwnd_Edit, contents ) ;
	SendMessage( hwnd_Edit, EM_SETMODIFY, FALSE, 0L ) ;
	ActivePage = selpage ;
	SendMessage( hwnd_ComboBox, CB_SETCURSEL, selpage, 0L ) ;
	CardClearTitleSel() ;
	index->current_page = selpage ;
	UpdateStatusBar( UNKNOWN ) ;
	if( pagenum != -1 ) EditReCreate( DataGetPageWrapmode( page ) ) ;
	return 0 ;
}

/* ページタイトルの欄（コンボボックスの入力欄）の選択を外す。
   コンボボックスは CB_SETCURSEL や大きさの変更で入力欄の文字を全選択し、入力欄はフォーカスがなくても選択を表示するため。
   タイトルの欄にフォーカスがあるときは何もしない（フォーカスを移したときは、コンボボックスが改めて全選択する） */
void CardClearTitleSel( void )
{
	HWND	focus = GetFocus() ;
	if( focus == hwnd_ComboBox || ( focus != NULL && GetParent( focus ) == hwnd_ComboBox ) ) return ;
	SendMessage( hwnd_ComboBox, CB_SETEDITSEL, 0, MAKELPARAM( -1, 0 ) ) ;
}

int CardStoreContents( void )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	HANDLE		hheap ;
	int			nLen ;
	WCHAR		*mem ;
	WCHAR		title[ PAGE_TITLE_MAX ] ;
	GetWindowText( hwnd_ComboBox, title, PAGE_TITLE_MAX ) ;		/* 入力欄の上限（PAGE_TITLE_MAX - 1 文字）まで取る */
	index = DataGetNumIndex( ActiveIndex ) ;
	page  = DataGetNumPage( index, ActivePage ) ;
	hheap = HeapCreate( 0, 1024, 0 ) ;
	nLen = GetWindowTextLength( hwnd_Edit ) ;
	mem = HeapAlloc( hheap, 0, ( nLen + 1 ) * sizeof( WCHAR ) ) ;
	GetWindowText( hwnd_Edit, mem, nLen + 1 ) ;
	if( lstrlen( title ) == 0 ) GetFirstLine( title, mem, PAGE_TITLE_MAX - 1 ) ;
	if( page == NULL )
	{
		if( lstrlen( title ) > 0 )
		{
			page = DataNewPage( index, NULL, title ) ;
			CardSetModifyFlug( TRUE ) ;
			SendMessage( hwnd_ComboBox, CB_ADDSTRING, 0, (LPARAM)title ) ;
		}
	}else
	{
		if( lstrcmp( DataGetPageTitle( page ), title ) != 0 )
		{
			DataSetPageTitle( page, title ) ;
			CardSetModifyFlug( TRUE ) ;
			SendMessage( hwnd_ComboBox, CB_DELETESTRING, ActivePage, 0L ) ;
			SendMessage( hwnd_ComboBox, CB_INSERTSTRING, ActivePage, (LPARAM)title ) ;
		}
	}
	if( SendMessage( hwnd_Edit, EM_GETMODIFY, 0, 0L ) == TRUE )
	{
		if( page == NULL )
		{
			page = DataNewPage( index, NULL, title ) ;		/* 本文が空白だけのときは、タイトルが空のページになる（許容する） */
			CardSetModifyFlug( TRUE ) ;
			SendMessage( hwnd_ComboBox, CB_ADDSTRING, 0, (LPARAM)title ) ;
		}
		DataPageContents( page, mem ) ;
		SendMessage( hwnd_Edit, EM_SETMODIFY, FALSE, 0L ) ;
		CardSetModifyFlug( TRUE ) ;
	}
	HeapFree( hheap, 0, mem ) ;
	HeapDestroy( hheap ) ;
	DataSetPageWrapmode( page, nWrapFlug ) ;
	return 0 ;
}

int CardSetModifyFlug( int flug )
{
	ModifyFlug = flug ;
	UpdateStatusBar( UNKNOWN ) ;
	return 0 ;
}

int CardGetModifyFlug( void )
{
	return ModifyFlug ;
}

int CardGetActiveIndexNum( void )
{
	return ActiveIndex ;
}

int CardGetActivePageNum( void )
{
	return ActivePage ;
}

int CardGetPageMaxNum( void )
{
	return (int)SendMessage( hwnd_ComboBox, CB_GETCOUNT, 0, 0L ) ;
}

/*---- 検索（EVMEMO.DLL の DialogSearch / SearchNext から呼ばれる） ----
  ページは全インデックスを通した通し番号で扱う。
  表示中のページの本文は、呼ぶ前に CardStoreContents でデータへ書き戻しておく */

/* 通し番号 n のページ。*pIndex / *pPage にインデックスの番号とその中のページの番号を入れる */
static PageStruct *CardGetSerialPage( int n, int *pIndex, int *pPage )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	int			i, p ;

	if( n < 0 ) return NULL ;
	for( index = DataGetTopIndex(), i = 0 ; index ; index = DataGetNextIndex( index ), i ++ )
	{
		for( page = DataGetNumPage( index, 0 ), p = 0 ; page ; page = DataGetNextPage( index, page ), p ++ )
		{
			if( n -- == 0 )
			{
				if( pIndex ) *pIndex = i ;
				if( pPage  ) *pPage  = p ;
				return page ;
			}
		}
	}
	return NULL ;
}

int WINAPI CardSearchPageCount( void )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	int			n = 0 ;

	for( index = DataGetTopIndex() ; index ; index = DataGetNextIndex( index ) )
	{
		for( page = DataGetNumPage( index, 0 ) ; page ; page = DataGetNextPage( index, page ) ) n ++ ;
	}
	return n ;
}

/* 表示中のページの通し番号（ページがなければ -1）と、本文の選択範囲 */
void WINAPI CardSearchGetCurrent( int *pPage, int *pSelStart, int *pSelEnd )
{
	IndexStruct	*index ;
	PageStruct	*page ;
	int			n = 0, i, p ;
	DWORD		selStart = 0, selEnd = 0 ;

	*pPage = -1 ;
	for( index = DataGetTopIndex(), i = 0 ; index ; index = DataGetNextIndex( index ), i ++ )
	{
		for( page = DataGetNumPage( index, 0 ), p = 0 ; page ; page = DataGetNextPage( index, page ), p ++, n ++ )
		{
			if( i == ActiveIndex && p == ActivePage ) *pPage = n ;
		}
	}
	SendMessage( hwnd_Edit, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	*pSelStart = (int)selStart ;
	*pSelEnd   = (int)selEnd ;
}

const WCHAR * WINAPI CardSearchGetPageText( int n )
{
	return DataGetPageContents( CardGetSerialPage( n, NULL, NULL ) ) ;
}

/* 通し番号 n のページを表示し、本文の [start, start+len) を選択してキャレットの位置まで動かす */
void WINAPI CardSearchShowMatch( int n, int start, int len )
{
	int		i, p ;

	if( CardGetSerialPage( n, &i, &p ) == NULL ) return ;
	if( i != ActiveIndex || p != ActivePage )
	{
		CardStoreContents() ;
		if( i != ActiveIndex )
		{
			TabCtrl_SetCurSel( hwnd_TabCtrl, i ) ;
			CardSelectIndex( i ) ;
		}
		if( p != ActivePage ) CardSelectPage( p ) ;
	}
	SendMessage( hwnd_Edit, EM_SETSEL, (WPARAM)start, (LPARAM)( start + len ) ) ;
	SendMessage( hwnd_Edit, EM_SCROLLCARET, 0, 0L ) ;
}

/* 本文で選択している文字列を buf にコピーする（検索ダイアログの初期値）。
   選択がない、改行を含む、長すぎるときは何もせず FALSE */
BOOL CardGetSelectedText( WCHAR *buf, int max )
{
	const WCHAR	*text = DataGetPageContents( DataGetNumPage( DataGetNumIndex( ActiveIndex ), ActivePage ) ) ;
	DWORD		selStart = 0, selEnd = 0, k ;

	if( text == NULL ) return FALSE ;
	SendMessage( hwnd_Edit, EM_GETSEL, (WPARAM)&selStart, (LPARAM)&selEnd ) ;
	if( selEnd <= selStart || (int)( selEnd - selStart ) >= max || (int)selEnd > lstrlen( text ) ) return FALSE ;
	for( k = selStart ; k < selEnd ; k ++ )
	{
		if( text[ k ] == L'\r' || text[ k ] == L'\n' ) return FALSE ;
	}
	lstrcpyn( buf, text + selStart, (int)( selEnd - selStart ) + 1 ) ;	/* 自前のコピーループは memcpy（CRT）に置き換えられるおそれがあるため */
	return TRUE ;
}

int CardEditIndexTitle( TitleEditMode mode, int tabsel )
{
	static int	activemode = FALSE ;
	static int	activetab ;
	static IndexStruct *index ;
	RECT		editrect ;
	POINT		pt ;
	WCHAR		title[ INDEX_TITLE_MAX ] ;
	TC_ITEM		tci ;

	if( mode != START && activemode == FALSE ) return FALSE ;

	switch( mode )
	{
	case START :
		TabCtrl_GetItemRect( hwnd_TabCtrl, tabsel, &editrect ) ;
		pt.x = editrect.left ;
		pt.y = editrect.top ;
		index = DataGetNumIndex( tabsel ) ;
		SetWindowText( hwnd_IndexEdit, DataGetIndexTitle( index ) ) ;
		SendMessage( hwnd_IndexEdit, EM_SETSEL, 0, -1L ) ;
		SetWindowPos( hwnd_IndexEdit, NULL, pt.x, pt.y, editrect.right-pt.x, editrect.bottom-pt.y, SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW ) ;
		SetFocus( hwnd_IndexEdit ) ;
		activemode = TRUE ;
		activetab  = tabsel ;
		break ;
	case CORRECT :
		GetWindowText( hwnd_IndexEdit, title, INDEX_TITLE_MAX ) ;		/* 入力欄の上限（INDEX_TITLE_MAX - 1 文字）まで取る */
		DataSetIndexTitle( index, title ) ;
		tci.mask = TCIF_TEXT ;
		tci.pszText = title ;
		TabCtrl_SetItem( hwnd_TabCtrl, activetab, &tci ) ;
		CardSetModifyFlug( TRUE ) ;
		LogoRemove() ;
		// ↓breakしないで、そのままCANCELルーチンへ流す
	case CANCEL :
		ShowWindow( hwnd_IndexEdit, FALSE ) ;
		SetFocus( hwnd_TabCtrl ) ;
		activemode = FALSE ;
		break ;
	}
	return TRUE ;
}

