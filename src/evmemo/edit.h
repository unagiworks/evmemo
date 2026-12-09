#pragma once

#define	FONT_INC			-1
#define	FONT_DEC			-2
#define	FONT_INITIALIZE		-3

int EditWndInit( void ) ;
int EditWndClean( void ) ;
int EditReCreate( int ) ;
int SetEditFont(void);
int EditSetTabWidth( void ) ;
int SetFontSize( int ) ;
