#pragma once

#define WM_TASKTRAY		(WM_APP+100)

BOOL	TaskBarAdd( HWND hwnd ) ;
BOOL	TaskBarDelete( HWND hwnd ) ;
int	TaskBarClick( HWND hwnd, WPARAM wParam, LPARAM lParam ) ;
