#pragma once

typedef enum {START, CORRECT, CANCEL} TitleEditMode ;

int CardNewIndex( int, WCHAR * ) ;
int CardNewPage( WCHAR * ) ;
int CardInit( void ) ;
int CardSelectIndex( int selindex ) ;
int CardSelectPage( int selpage ) ;
int CardStoreContents( void ) ;
int CardMoveIndex( int distindex, int srcindex ) ;
int CardMovePage( int distpagenum, int srcpagenum ) ;
int CardMovePageToIndex( int distindexnum ) ;
int CardDeleteIndex( HWND hwnd, int delindex ) ;
int CardDeletePage( HWND ) ;
int CardSetModifyFlug( int flug ) ;
int CardGetModifyFlug( void ) ;
int	CardGetActiveIndexNum( void ) ;
int	CardGetActivePageNum( void ) ;
int	CardGetPageMaxNum( void ) ;
int CardEditIndexTitle( TitleEditMode, int tabsel ) ;
void CardClearTitleSel( void ) ;
int WINAPI CardSearchPageCount( void ) ;
void WINAPI CardSearchGetCurrent( int *pPage, int *pSelStart, int *pSelEnd ) ;
const WCHAR * WINAPI CardSearchGetPageText( int n ) ;
void WINAPI CardSearchShowMatch( int n, int start, int len ) ;
BOOL CardGetSelectedText( WCHAR *buf, int max ) ;
int	CardSelectNextIndex( void ) ;
int	CardSelectPrevIndex( void ) ;
int	CardSelectNextPage( void ) ;
int	CardSelectPrevPage( void ) ;
