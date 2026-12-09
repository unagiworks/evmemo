#pragma once

typedef enum { UNKNOWN, INDEX, TITLE, EDIT, RENAME } STATUSENUM ;

int UpdateStatusBar( STATUSENUM ) ;
int ResizeStatusBar( void ) ;
