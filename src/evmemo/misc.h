#pragma once

WCHAR *GetFirstLine( WCHAR *buff, WCHAR *data, int len ) ;
WCHAR *StringSimplification( WCHAR *text ) ;
WCHAR *StringSeparate( WCHAR *text, WCHAR code ) ;
int LogoRemove( void ) ;
int EndOfEvmemo( HWND hwnd ) ;
BOOL QuitEvmemo( HWND hwnd ) ;
int CleanUpMisc( HWND hwnd ) ;
int DoHelp( HWND hwnd ) ;
WCHAR *FilenameRemoveExt( WCHAR *file ) ;
void GetEvDllPath( WCHAR *path ) ;
HMODULE LoadEvDll( void ) ;
void EvComInit( void ) ;
void EvShellOpen( HWND hwnd, const WCHAR *target, int show ) ;
void EvCopyMemory( void *dst, const void *src, SIZE_T len ) ;

/* EDIT の本文を扱う共通処理 */
WCHAR *GetEditText( HWND hwnd, int *plen ) ;
int GetEditLine( const WCHAR *text, int len, int ci, int *ls, int *le ) ;
int SkipBlank( const WCHAR *text, int p, int le ) ;
void ReplaceEditRange( HWND hwnd, int start, int end, const WCHAR *str ) ;

/* Language DLL (EVMEMO.<lang>.DLL) */
#include	"..\lang\evlang.h"
BOOL LangInit( void ) ;
LPCWSTR LangStr( UINT id ) ;
