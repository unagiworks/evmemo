/* DATA PROCESSING FUNCTION */
#pragma once

#define	INDEX_TITLE_MAX	50
#define	PAGE_TITLE_MAX	128
#define	EvMEMO_HEAP_MIN			(1*1024)

typedef struct PageStruct
{
	struct PageStruct	*next ;
	struct PageStruct	*prev ;
	WCHAR	title[ PAGE_TITLE_MAX ] ;
	WCHAR	*data ;
	int		wrapmode ;
} PageStruct ;

typedef struct IndexStruct
{
	struct IndexStruct	*next ;
	struct IndexStruct	*prev ;
	WCHAR		title[ INDEX_TITLE_MAX ] ;
	struct PageStruct	*page ;
	int		current_page ;
} IndexStruct ;



int DataInit( void ) ;
int DataFree( void ) ;
int DataCompact( void ) ;

IndexStruct *DataNewIndex( IndexStruct *ins, WCHAR *title ) ;
PageStruct *DataNewPage( IndexStruct *index, PageStruct *inspage, WCHAR *title ) ;
WCHAR *DataPageContents( PageStruct *page, WCHAR *contents ) ;
IndexStruct *DataDeleteIndex( IndexStruct *delindex ) ;
PageStruct *DataDeletePage( IndexStruct *index, PageStruct *delpage ) ;
IndexStruct *DataMoveIndex( IndexStruct *, IndexStruct * ) ;
PageStruct *DataMovePage( IndexStruct *distindex, PageStruct *distpage, IndexStruct *srcindex, PageStruct *srcpage ) ;

IndexStruct *DataGetTopIndex( void ) ;
IndexStruct *DataGetNextIndex( IndexStruct *p ) ;
WCHAR *DataGetIndexTitle( IndexStruct *p ) ;
IndexStruct *DataGetNumIndex( int selindex ) ;
PageStruct *DataGetNumPage( IndexStruct *index, int selpage ) ;
WCHAR *DataGetPageTitle( PageStruct *page ) ;
WCHAR *DataSetIndexTitle( IndexStruct *index, WCHAR *title ) ;
WCHAR *DataSetPageTitle( PageStruct *page, WCHAR *title ) ;
PageStruct *DataGetNextPage( IndexStruct *index, PageStruct *page ) ;
WCHAR *DataGetPageContents( PageStruct *page ) ;
PageStruct *DataFindPageTitle( IndexStruct *index, WCHAR *findword ) ;
IndexStruct *DataFindIndexTitle( WCHAR *findword );

int DataGetPageWrapmode( PageStruct *page ) ;
int DataSetPageWrapmode( PageStruct *page, int wrapmode ) ;
