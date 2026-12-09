#pragma once

int InitWindowObject( HWND ) ;
int CleanWindowObject( void ) ;
int InitIcons(HWND);
int DestroyIcons(void);
int SetIcons(void);
int GetDPI(void);
int GetWindowDpi(HWND hwnd);
void ApplyTransparency(HWND hwnd, BOOL bActive);
