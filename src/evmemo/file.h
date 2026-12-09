#pragma once

#define	FILELOAD_NEW	2		/* FileLoad の戻り値：データファイルを新しく作った（FALSE は起動をやめる、TRUE は読み込んだ） */

int FileLoad( RECT*, WCHAR* ) ;
int FileSave( HWND ) ;
void FileClose( void ) ;
int FileGetActiveIndex( void ) ;
