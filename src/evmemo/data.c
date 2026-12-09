/* Data Processing */

#include	<windows.h>
#include	<shlwapi.h>
#include	"evmemo.h"
#include	"data.h"
#include	"misc.h"

static IndexStruct	*MemoData ;
static HANDLE		hHeap ;


int DataInit( void )
{
	hHeap = HeapCreate( 0, EvMEMO_HEAP_MIN, 0 ) ;
	MemoData = NULL ;
	return 0 ;
}

int DataFree( void )
{
	HeapDestroy( hHeap ) ;
	/* while( DataDeleteIndex( MemoData ) ) ;*/		/* すべてのインデックス削除 */
	return 0 ;
}

int DataCompact( void )
{
	HeapCompact( hHeap, 0 ) ;
	return 0 ;
}

IndexStruct *DataNewIndex( IndexStruct *ins, WCHAR *title )
{
	IndexStruct	*p ;
	WCHAR	newtitle[ INDEX_TITLE_MAX ] ;

	p = HeapAlloc( hHeap, HEAP_ZERO_MEMORY, sizeof( IndexStruct ) ) ;
	if( MemoData == NULL )
	{
		MemoData = p ;
		p->next  = p ;
		p->prev  = p ;
	}else
	{
		if( ins == NULL )
		{
			ins = MemoData ;
		}
		else
		{
			if( ins == MemoData ) MemoData = p ;
		}
		p->next = ins ;
		p->prev = ins->prev ;
		ins->prev->next = p ;
		ins->prev = p ;
	}
	if( title == NULL )
	{
		int	newpage = 0 ;
		do {
			wnsprintf( newtitle, ARRAYSIZE( newtitle ), LangStr( IDS_NEW_INDEX ), 'A' + newpage ) ;
			newpage ++ ;
		} while( DataFindIndexTitle( newtitle ) && newpage <= 25 ) ;
		title = newtitle ;
	}
	DataSetIndexTitle( p, title ) ;
	p->page = NULL ;
	p->current_page = 0 ;
	return  p ;
}

PageStruct *DataNewPage( IndexStruct *index, PageStruct *inspage, WCHAR *title )
{
	PageStruct	*p ;
	WCHAR	newtitle[ PAGE_TITLE_MAX ] ;

	p = HeapAlloc( hHeap, HEAP_ZERO_MEMORY, sizeof( PageStruct ) ) ;
	if( index->page == NULL )
	{
		index->page = p ;
		p->next = p ;
		p->prev = p ;
	}else
	{
		if( inspage == NULL ) inspage = index->page->prev ;
		p->next = inspage->next ;
		p->prev = inspage ;
		inspage->next->prev = p ;
		inspage->next = p ;
	}
	if( title == NULL )
	{
		int		newpage = 1 ;
		do {
			wnsprintf( newtitle, ARRAYSIZE( newtitle ), LangStr( IDS_NEW_PAGE ), newpage ) ;
			newpage ++ ;
		} while( DataFindPageTitle( index, newtitle ) && newpage <= 99 ) ;
		title = newtitle ;
	}
	DataSetPageTitle( p, title ) ;
	p->data = NULL ;
	p->wrapmode = TRUE ;
	return p ;
}

WCHAR *DataPageContents( PageStruct *page, WCHAR *contents )
{
	WCHAR *p ;

	if( page->data == NULL )
		p = HeapAlloc( hHeap, 0, ( lstrlen( contents ) + 1 ) * sizeof( WCHAR ) ) ;
	else
		p = HeapReAlloc( hHeap, 0, page->data, ( lstrlen( contents ) + 1 ) * sizeof( WCHAR ) ) ;
	lstrcpy( p, contents ) ;
	page->data = p ;
	return p ;
}

int DataGetPageWrapmode( PageStruct *page )
{
	if( page == NULL ) return TRUE ;
	return page->wrapmode ;
}

int DataSetPageWrapmode( PageStruct *page, int wrapmode )
{
	if( page == NULL ) return TRUE ;
	return page->wrapmode = wrapmode ;
}

WCHAR *DataGetPageContents( PageStruct *page )
{
	if( page == NULL ) return NULL ;
	return page->data ;
}

/*
   インデックス削除
   ----------
*/
IndexStruct *DataDeleteIndex( IndexStruct *delindex )
{
	IndexStruct *ret = delindex->next ;
	if( delindex->page != NULL )
	{
		while( DataDeletePage( delindex, delindex->page ) ) ;			/* まずはページを全て削除 */
	}
	if( delindex == delindex->next )
	{
		MemoData = NULL ;
		ret = NULL ;
	}else
	{
		delindex->prev->next = delindex->next ;
		delindex->next->prev = delindex->prev ;
		if( delindex == MemoData )
		{
			MemoData = delindex->next ;
		}
	}
	HeapFree( hHeap, 0, delindex ) ;
	return ret ;
}

/*
   インデックス移動
   ----------
   distindex == NULL ; 最後尾へ移動
*/
IndexStruct *DataMoveIndex( IndexStruct *distindex, IndexStruct *srcindex )
{
	srcindex->prev->next = srcindex->next ;
	srcindex->next->prev = srcindex->prev ;
	if( srcindex == MemoData )
	{
		MemoData = srcindex->next ;
	}
	if( distindex == NULL )
	{
		distindex = MemoData ;
	} else if( distindex == MemoData )
		{
			MemoData = srcindex ;
		}
	srcindex->next = distindex ;
	srcindex->prev = distindex->prev ;
	distindex->prev->next = srcindex ;
	distindex->prev = srcindex ;
	return distindex ;
}

/*
   ページ移動
   ----------
   srcindex の srcpage を、distindex の distpage の前へ移動
   distpage == NULL ; distindex の最後尾へ移動（distindex は NULL 不可）
*/
PageStruct *DataMovePage( IndexStruct *distindex, PageStruct *distpage, IndexStruct *srcindex, PageStruct *srcpage )
{
	/* 切断 */
	if( srcpage == srcpage->next )
	{
		srcindex->page = NULL ;
	}else
	{
		srcpage->prev->next = srcpage->next ;		/* リスト切断 */
		srcpage->next->prev = srcpage->prev ;
		if( srcpage == srcindex->page )				/* リスト先端処理 */
		{
			srcindex->page = srcpage->next ;
		}
	}
	/* 再接続 */
	if( distindex->page == NULL )
	{
		distindex->page = srcpage ;
		srcpage->next = srcpage ;
		srcpage->prev = srcpage ;
	}else
	{
		if( distpage == NULL )						/* NULL ならリスト末端へ追加 */
		{
			distpage = distindex->page ;
		} else if( distpage == distindex->page )	/* リスト先端処理 */
			{
				distindex->page = srcpage ;
			}
		srcpage->next = distpage ;					/* リスト再接続 */
		srcpage->prev = distpage->prev ;
		distpage->prev->next = srcpage ;
		distpage->prev = srcpage ;
	}
	return distpage ;
}

/*
   ページ削除
   ----------
*/
PageStruct *DataDeletePage( IndexStruct *index, PageStruct *delpage )
{
	PageStruct	*ret = delpage->next ;
	if( delpage == delpage->next )
	{
		index->page = NULL ;
		ret = NULL ;
	}else
	{
		delpage->prev->next = delpage->next ;
		delpage->next->prev = delpage->prev ;
		if( delpage == index->page )
		{
			index->page = delpage->next ;
		}
	}
	if( delpage->data ) HeapFree( hHeap, 0, delpage->data ) ;
	HeapFree( hHeap, 0, delpage ) ;
	return ret ;
}

/*
   データ取得関数群
   ---------
*/

IndexStruct *DataGetTopIndex( void )
{
	return MemoData ;
}

IndexStruct *DataGetNextIndex( IndexStruct *p )
{
	if( p->next == MemoData ) return NULL ;
	return p->next ;
}

WCHAR *DataGetIndexTitle( IndexStruct *p )
{
	return p->title ;
}

IndexStruct *DataGetNumIndex( int selindex )
{
	int	i ;
	IndexStruct *p = MemoData ;
	for( i = 0 ; i < selindex ; i ++ )
	{
		p = p->next ;
		if( p == MemoData ) return NULL ;
	}
	return p ;
}

PageStruct *DataGetNumPage( IndexStruct *index, int selpage )
{
	int	i ;
	PageStruct *p = index->page ;
	if( p == NULL ) return NULL ;
	for( i = 0 ; i < selpage ; i ++ )
	{
		p = p->next ;
		if( p == index->page ) return NULL ;
	}
	return p ;
}

WCHAR *DataGetPageTitle( PageStruct *page )
{
	return page->title ;
}

WCHAR *DataSetIndexTitle( IndexStruct *index, WCHAR *title )
{
	lstrcpyn( index->title, title, INDEX_TITLE_MAX ) ;
	return index->title ;
}

WCHAR *DataSetPageTitle( PageStruct *page, WCHAR *title )
{
	lstrcpyn( page->title, title, PAGE_TITLE_MAX ) ;
	return page->title ;
}

PageStruct *DataGetNextPage( IndexStruct *index, PageStruct *page )
{
	if( page->next == index->page ) return NULL ;
	return page->next ;
}

PageStruct *DataFindPageTitle( IndexStruct *index, WCHAR *findword )
{
	PageStruct *page = DataGetNumPage( index, 0 ) ;
	while( page )
	{
		if( lstrcmp( DataGetPageTitle( page ), findword ) == 0 )
		{
			return page ;
		}
		page = DataGetNextPage( index, page ) ;
	}
	return NULL ;
}

IndexStruct *DataFindIndexTitle( WCHAR *findword )
{
	IndexStruct *index = DataGetTopIndex() ;
	while( index )
	{
		if( lstrcmp( DataGetIndexTitle( index ), findword ) == 0 )
		{
			return index ;
		}
		index = DataGetNextIndex( index ) ;
	}
	return NULL ;
}
