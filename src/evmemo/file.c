/* file i/o */

#include	<windows.h>
#include	<commctrl.h>
#include	<shlwapi.h>
#include	"evmemo.h"
#include	"card.h"
#include	"data.h"
#include	"misc.h"
#include	"initialize.h"
#include	"file.h"

/* データファイルの MAGICKEY の値。違う値のデータファイルは、壊れているとして読み込まない（書き込みもしない）。
   fork してデータファイルの形式を本流と互換でなくするときは、本流と違う値にする（作者からのお願い） */
#define		MAGICKEY_STRING		L"EvMEMOmini"

typedef enum {HOTKEY, MAGICKEY, X, Y, H, V, VERSION, FONTMODE, FLAGS, FONTNAME, FONTSIZE, TRANSPARENTLEVEL, TABWIDTH} EnumSystemKey ;

int DataRestore( WCHAR *data, RECT* ) ;
static EnumSystemKey KeyFind( WCHAR **keys, WCHAR *base ) ;

static WCHAR FileName[ MAX_PATH ] ;

/*
 * データファイルのロック
 * 起動時に開いたハンドルを終了まで持ち続け、他のアプリケーションからの書き込み・削除・
 * 名前の変更を防ぐ（共有は読み取りのみ許可するので、閲覧やコピーはできる）。
 * 保存はこのハンドルで先頭から書き直す。
 */
static HANDLE	hDatFile = INVALID_HANDLE_VALUE ;
static int		LoadedActiveIndex = 0 ;		/* 読み込んだ DAT で #index* だったインデックスの番号（なければ 0） */

int FileGetActiveIndex( void )
{
	return LoadedActiveIndex ;
}

void FileClose( void )
{
	if( hDatFile != INVALID_HANDLE_VALUE )
	{
		CloseHandle( hDatFile ) ;
		hDatFile = INVALID_HANDLE_VALUE ;
	}
}

static int isOnOff( WCHAR *buf )
{
	return lstrcmpi( buf, L"on" ) == 0 ? TRUE : FALSE ;
}

/*
   データファイルのバイト列を UTF-16 へ変換する
   ----------
   BOM FF FE    : UTF-16LE
   BOM EF BB BF : UTF-8
   それ以外     : 旧バージョンの ANSI (システムコードページ)
   戻り値 : hheap から確保した終端付きバッファ  NULL＝メモリ確保失敗/変換失敗
*/
static WCHAR *FileDecode( HANDLE hheap, const BYTE *src, DWORD bytes )
{
	WCHAR	*dst ;
	UINT	codepage = CP_ACP ;
	int		chars ;

	if( bytes >= 2 && src[ 0 ] == 0xFF && src[ 1 ] == 0xFE )
	{
		DWORD	n = ( bytes - 2 ) / sizeof( WCHAR ) ;
		dst = HeapAlloc( hheap, HEAP_ZERO_MEMORY, ( n + 1 ) * sizeof( WCHAR ) ) ;
		if( dst ) EvCopyMemory( dst, src + 2, n * sizeof( WCHAR ) ) ;
		return dst ;
	}
	if( bytes >= 3 && src[ 0 ] == 0xEF && src[ 1 ] == 0xBB && src[ 2 ] == 0xBF )
	{
		codepage = CP_UTF8 ;
		src   += 3 ;
		bytes -= 3 ;
	}
	if( bytes == 0 )
	{
		return HeapAlloc( hheap, HEAP_ZERO_MEMORY, sizeof( WCHAR ) ) ;
	}
	chars = MultiByteToWideChar( codepage, 0, (LPCSTR)src, bytes, NULL, 0 ) ;
	if( chars <= 0 ) return NULL ;
	dst = HeapAlloc( hheap, HEAP_ZERO_MEMORY, ( chars + 1 ) * sizeof( WCHAR ) ) ;
	if( dst == NULL ) return NULL ;
	if( MultiByteToWideChar( codepage, 0, (LPCSTR)src, bytes, dst, chars ) <= 0 )
	{
		HeapFree( hheap, 0, dst ) ;
		return NULL ;
	}
	return dst ;
}

/*---------------------
データファイルのバックアップ
起動時、読み込む前のデータファイルを拡張子 .BAK のファイルへコピーする（既存の .BAK は上書き）。
回復は手動（.BAK を .DAT に戻す）。失敗しても起動は続ける。
データファイルがない・空（0 バイト）の場合は、前回の .BAK を残すためコピーしない。
  ---------------------*/
static void FileBackup( const WCHAR *path )
{
	WCHAR						bak[ MAX_PATH ] ;
	WIN32_FILE_ATTRIBUTE_DATA	fad ;

	if( !GetFileAttributesEx( path, GetFileExInfoStandard, &fad ) ) return ;
	if( fad.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY ) return ;
	if( fad.nFileSizeHigh == 0 && fad.nFileSizeLow == 0 ) return ;
	lstrcpyn( bak, path, ARRAYSIZE( bak ) ) ;
	if( !PathRenameExtension( bak, L".BAK" ) ) return ;		/* 長すぎるパス */
	if( lstrcmpi( bak, path ) == 0 ) return ;					/* データファイル自体が .BAK */
	CopyFile( path, bak, FALSE ) ;
}

int FileLoad( RECT *winpos, WCHAR *path )
{
	HANDLE	hFile ;
	HANDLE	hheap ;
	int		ret = TRUE, err ;
	BOOL	created = FALSE ;		/* データファイルが無く、ここで作った */

	/* DAT に位置がないときの既定値（96 DPI での値をメインディスプレイの DPI に合わせる） */
	iDpi = GetDPI() ;
	winpos->top    = DPI( 100 ) ;
	winpos->left   = DPI( 100 ) ;
	winpos->right  = DPI( 300 ) ;
	winpos->bottom = DPI( 400 ) ;

	pSettings->nHotKey = HOTKEYF_ALT << 8 | 'Z' ;

	FileBackup( path ) ;

	/* 読み書き両用で開き、終了まで閉じない（ロック）。書き込めないファイルは読み取り専用で開く */
	for( ;; )
	{
		hFile = CreateFile( path, GENERIC_READ|GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL ) ;
		if( hFile != INVALID_HANDLE_VALUE ) created = ( GetLastError() != ERROR_ALREADY_EXISTS ) ;	/* OPEN_ALWAYS は、もとからあれば ERROR_ALREADY_EXISTS */
		if( hFile == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED )
		{
			hFile = CreateFile( path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL ) ;
		}
		if( hFile != INVALID_HANDLE_VALUE ) break ;
		if( MessageBox( NULL, LangStr( IDS_ERR_FILEOPEN ), L"EvMEMO Error", MB_TASKMODAL|MB_RETRYCANCEL|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) == IDCANCEL ) return FALSE ;
	}
	hDatFile = hFile ;
	{
		BYTE	*mem ;
		WCHAR	*wmem ;
		DWORD	activebyte = 0 ;
		int size = GetFileSize( hFile, NULL ) ;
		hheap = HeapCreate( 0, 1024, 0 ) ;
		mem = HeapAlloc( hheap, HEAP_ZERO_MEMORY, size + 1 ) ;
		while( ( err = ReadFile( hFile, mem, size, &activebyte, NULL ) ) != TRUE )
		{
			if( err == FALSE )
			{
				/* 「無視」は置かない。読めなかったデータのまま続けると、終了時の保存で元のデータファイルを上書きしてしまうため */
				int dlgret = MessageBox( NULL, LangStr( IDS_ERR_FILEREAD ), L"EvMEMO Error", MB_TASKMODAL|MB_RETRYCANCEL|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
				if( dlgret == IDRETRY )
				{
					SetFilePointer( hFile, 0, NULL, FILE_BEGIN ) ;
					continue ;
				}
				HeapFree( hheap, 0, mem ) ;
				HeapDestroy( hheap ) ;
				return FALSE ;		/* 起動をやめる（データファイルには書き込まない） */
			}
		}
		*(mem+activebyte) = '\0' ;
		wmem = FileDecode( hheap, mem, activebyte ) ;
		if( wmem == NULL )
		{
			HeapFree( hheap, 0, mem ) ;
			HeapDestroy( hheap ) ;
			return FALSE ;
		}
		ret = DataRestore( wmem, winpos ) ;
		HeapFree( hheap, 0, wmem ) ;
		HeapFree( hheap, 0, mem ) ;
		HeapDestroy( hheap ) ;
		CardSetModifyFlug( FALSE ) ;
	}
	lstrcpyn( FileName, path, ARRAYSIZE( FileName ) ) ;
	if( DataGetTopIndex() == NULL && ret == TRUE )
	{
		if( MessageBox( NULL, LangStr( IDS_MSG_FILECREATE ), L"EvMEMO", MB_TASKMODAL|MB_OKCANCEL|MB_SETFOREGROUND|MB_ICONINFORMATION ) == IDCANCEL )
		{
			if( created )			/* 開くときに作った空のファイルを残さない */
			{
				FileClose() ;
				DeleteFile( path ) ;
			}
			return FALSE ;
		}
		DataNewIndex( NULL, L"Welcome!" ) ;
		ret = FILELOAD_NEW ;
	}

	return ret ;
}

static int WriteErrorFlug ;

static int EvWriteFile( HANDLE hFile, LPCWSTR buff )
{
	if( WriteErrorFlug == FALSE )
	{
		DWORD	activebyte ;
		if( WriteFile( hFile, buff, lstrlen( buff ) * sizeof( WCHAR ), &activebyte, NULL ) == FALSE )
		{
			WriteErrorFlug = TRUE ;
		}
	}
	return 0 ;
}

int FileSave( HWND hwnd )
{
	HANDLE	hFile ;
	WINDOWPLACEMENT	wp ;
	RECT	workrect ;
	int		pagecounter ;
	int		indexcounter ;
	IndexStruct	*index ;
	PageStruct	*page ;
	HANDLE	hheap ;
	int		i ;
	int		flagvalue ;
	WCHAR	*mem, *data ;
	int		size ;
	WCHAR	*top_rem  = L"; EvMEMO DATA FILE\r\n" ;
	WCHAR	*system   = L"[SYSTEM]\r\n" ;
	WCHAR	*data_sec = L"[DATA]\r\n" ;
	WCHAR	*line     = L"; ---\r\n" ;
	WCHAR	*cr       = L"\r\n" ;
	WCHAR	*magickey = L"MAGICKEY="MAGICKEY_STRING L"\r\n";
	WCHAR	buffer[256] ;

	wp.length = sizeof( wp ) ;
	GetWindowPlacement( hwnd, &wp ) ;
	SystemParametersInfo( SPI_GETWORKAREA, 0, &workrect, 0 ) ;
	wp.rcNormalPosition.right  = wp.rcNormalPosition.right - wp.rcNormalPosition.left ;
	wp.rcNormalPosition.bottom = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top ;

	do
	{
		WriteErrorFlug = FALSE ;
		/* ロック中のハンドルで先頭から書き直す */
		hFile = hDatFile ;
		if( hFile != INVALID_HANDLE_VALUE && SetFilePointer( hFile, 0, NULL, FILE_BEGIN ) != INVALID_SET_FILE_POINTER )
		{
			hheap = HeapCreate( 0, 1024, 0 ) ;
			EvWriteFile( hFile, L"\xFEFF" ) ;		/* UTF-16LE BOM */
			EvWriteFile( hFile, line ) ;
			EvWriteFile( hFile, top_rem ) ;
			EvWriteFile( hFile, line ) ;
			EvWriteFile( hFile, system ) ;
			EvWriteFile( hFile, magickey ) ;
			wsprintf( buffer, L"VERSION=%03d\r\n", VERSION_INT ) ;
			EvWriteFile( hFile, buffer ) ;
			wsprintf( buffer, L"HOTKEY=@%u\r\n", pSettings->nHotKey ) ;
			EvWriteFile( hFile, buffer ) ;

			wsprintf( buffer, L"FONTMODE=%d\r\n", pSettings->FontSize ) ;
			EvWriteFile( hFile, buffer ) ;

			wsprintf( buffer, L"FONTNAME=%s\r\n", pSettings->LogFont.lfFaceName ) ;
			EvWriteFile( hFile, buffer ) ;
			
//			pSettings->FontSizePoint[ 0 ] = pSettings->LogFont.lfHeight ;
			for( i = 0 ; i < 4 ; i ++ )
			{
				wsprintf( buffer, L"FONTSIZE=%d,%d\r\n", i, pSettings->FontSizePoint[ i ] ) ;
				EvWriteFile( hFile, buffer ) ;
			}

			flagvalue = ( pSettings->nAlwayTop ? 1 : 0 )
				| ( ( pSettings->bEscClose ? 1 : 0 ) << 1 )
				| ( ( pSettings->bIMEcontrol ? 1 : 0 ) << 2 )
				| ( ( pSettings->bNoStayMode ? 1 : 0 ) << 3 )
				| ( ( pSettings->bIconNotExist ? 1 : 0 ) << 4 )
				| ( ( pSettings->nGetTitleMethod & 3 ) << 5 )
				| ( ( pSettings->bMarkdownInput ? 0 : 1 ) << 7 )	/* bit7 = Markdown入力補助を無効（既定は有効） */
				| ( ( pSettings->bOpaqueActive ? 1 : 0 ) << 8 ) ;	/* bit8 = アクティブな間は不透明 */
			wsprintf( buffer, L"FLAGS=%d\r\n", flagvalue ) ;
			EvWriteFile( hFile, buffer ) ;

			wsprintf( buffer, L"X=%d\r\n", workrect.left + wp.rcNormalPosition.left ) ;
			EvWriteFile( hFile, buffer ) ;
			wsprintf( buffer, L"Y=%d\r\n", workrect.top  + wp.rcNormalPosition.top ) ;
			EvWriteFile( hFile, buffer ) ;
			wsprintf( buffer, L"H=%d\r\n", wp.rcNormalPosition.right ) ;
			EvWriteFile( hFile, buffer ) ;
			wsprintf( buffer, L"V=%d\r\n", wp.rcNormalPosition.bottom ) ;
			EvWriteFile( hFile, buffer ) ;
			wsprintf(buffer, L"TRANSPARENTLEVEL=%d\r\n", pSettings->TransparentLevel);
			EvWriteFile(hFile, buffer);
			wsprintf( buffer, L"TABWIDTH=%d\r\n", pSettings->nTabWidth ) ;
			EvWriteFile( hFile, buffer ) ;

			EvWriteFile( hFile, line ) ;
			EvWriteFile( hFile, data_sec ) ;
			index = DataGetTopIndex() ;
			indexcounter = 0 ;
			while( index )
			{
				lstrcpy( buffer, ( indexcounter++ == CardGetActiveIndexNum() ) ? L"#index*=" : L"#index=" ) ;	/* アクティブなインデックスに * を付ける */
				lstrcat( buffer, DataGetIndexTitle( index ) ) ;
				lstrcat( buffer, L"\r\n" ) ;
				EvWriteFile( hFile, buffer ) ;
				pagecounter = -1 ;

				page  = DataGetNumPage( index, 0 ) ;
				while( page )
				{
					pagecounter ++ ;
					lstrcpy( buffer, ( DataGetPageWrapmode( page ) == TRUE ) ? L"#wrap=on\r\n" : L"#wrap=off\r\n" ) ;
					EvWriteFile( hFile, buffer ) ;
					lstrcpy( buffer, ( pagecounter == index->current_page ) ? L"#title*=" : L"#title=" ) ;
					lstrcat( buffer, DataGetPageTitle( page ) ) ;
					lstrcat( buffer, L"\r\n" ) ;
					EvWriteFile( hFile, buffer ) ;
					data = DataGetPageContents( page ) ;
					if( data == NULL )
					{
						data = L"" ;
					}
					size = lstrlen( data ) ;
					mem = HeapAlloc( hheap, HEAP_ZERO_MEMORY, ( size + 10 ) * sizeof( WCHAR ) ) ;	// 本当は+3でいい
					lstrcpy( mem, data ) ;
					{
						WCHAR *p = mem ;
						WCHAR *base = mem ;
						
						do
						{
							if( *p == '#' )
							{
								EvWriteFile( hFile, L"#" ) ;
							}
							while( *p && *p != '\r' ) p ++ ;
							if( *p == '\r' )
							{
								*p = '\0' ;
								p ++ ;
								if( *p == '\n' ) p++ ;
							} else
							{
								p = NULL ;
							}
							EvWriteFile( hFile, base ) ;
							EvWriteFile( hFile, L"\r\n" ) ;
							base = p ;
						}while( p ) ;
					}
					HeapFree( hheap, 0, mem ) ;
					page = DataGetNextPage( index, page ) ;
				}
				index = DataGetNextIndex( index ) ;
			}
			HeapDestroy( hheap ) ;
			/* 書いた位置でファイルを切り詰め、ディスクへ書き出す */
			if( WriteErrorFlug == FALSE && ( !SetEndOfFile( hFile ) || !FlushFileBuffers( hFile ) ) ) WriteErrorFlug = TRUE ;
		} else WriteErrorFlug = TRUE ;
		if( WriteErrorFlug == TRUE )
		{
			int dlgret = MessageBox( NULL, LangStr( IDS_ERR_FILEWRITE ), L"EvMEMO Error", MB_TASKMODAL|MB_RETRYCANCEL|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
			if( dlgret == IDCANCEL ) return FALSE ;
		}
	} while( WriteErrorFlug == TRUE ) ;
	CardSetModifyFlug( FALSE ) ;
	DataCompact() ;
	return TRUE ;
}


int DataRestore( WCHAR *data, RECT *winpos )
{
	enum	{START, SYSTEM, DATA, CONTENTS} mode ;
	WCHAR	*base, *p, *work, *rawwork ;
	WCHAR	*pagetitle = NULL ;
	int		magic_flug = FALSE ;
	int		pagecounter ;
	int		wrapmode = TRUE ;
	IndexStruct	*index ;
	WCHAR	*systemkeys[] = { L"HOTKEY", L"MAGICKEY", L"X", L"Y", L"H", L"V", L"VERSION", L"FONTMODE", L"FLAGS", L"FONTNAME", L"FONTSIZE", L"TRANSPARENTLEVEL", L"TABWIDTH", NULL } ;
	WCHAR	buffer[ 128 ] ;
	int		flagvalue ;
	int		indexcounter = -1 ;
	mode = START ;
	LoadedActiveIndex = 0 ;
	index = DataGetTopIndex() ;
	for( base = p = data ; *p ; p ++ )
	{
		if( *p == '\r' && *( p + 1 ) == '\n' )
		{
			switch( mode )
			{
				case START :
				case SYSTEM :
					*p = '\0' ;
					lstrcpyn( buffer, base, ARRAYSIZE( buffer ) ) ;
					StringSimplification( base ) ;
					switch( *base )
					{
						case '[' :
							/* section */
							if( lstrcmpi( base+1, L"SYSTEM]" ) == 0 ) mode = SYSTEM ;
							if( lstrcmpi( base+1, L"DATA]" ) == 0 )
							{
								if( magic_flug == FALSE )
								{
									MessageBox( NULL, LangStr( IDS_ERR_FILEBROKEN ),
														  L"EvMEMO Error", MB_TASKMODAL|MB_OK|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
									return FALSE ;
								}
								mode = DATA ;
							}
							break ;
						case ';' :
							/* comment (line) */
							break ;
						case '\0' :
							break ;
						default :
							if( mode == SYSTEM )
							{
								if( ( work = StringSeparate( base, '=' ) ) != NULL )
								if( ( rawwork = StringSeparate( buffer, '=' ) ) != NULL )
								{
									switch( KeyFind( systemkeys, base ) )
									{
									case HOTKEY :
										{
											WCHAR	*key ;
											pSettings->nHotKey    = 0 ;
											if( *work == '@' )
											{
												pSettings->nHotKey = StrToIntW( work+1 ) ;
											} else
											{
												if( ( key = StringSeparate( work, '+' ) ) != NULL )
												{
													if( lstrcmpi( work, L"ALT" ) == 0 )   pSettings->nHotKey |= HOTKEYF_ALT << 8 ;
													if( lstrcmpi( work, L"CTRL" ) == 0 )  pSettings->nHotKey |= HOTKEYF_CONTROL << 8 ;
													if( lstrcmpi( work, L"SHIFT" ) == 0 ) pSettings->nHotKey |= HOTKEYF_SHIFT << 8 ;
													pSettings->nHotKey |= *key ;
												}
											}
											break ;
										}
									case MAGICKEY :
										if( lstrcmp( work, MAGICKEY_STRING ) == 0 ) magic_flug = TRUE ;
										break ;
									case X :
										winpos->left = StrToIntW( work ) ;
										break ;
									case Y :
										winpos->top = StrToIntW( work ) ;
										break ;
									case H :
										winpos->right = StrToIntW( work ) ;
										break ;
									case V :
										winpos->bottom = StrToIntW( work ) ;
										break ;
									case FONTMODE :
										pSettings->FontSize = StrToIntW( work ) ;
										if( pSettings->FontSize < 0 || pSettings->FontSize > FONTMODE_MAX ) pSettings->FontSize = 1 ;	/* 範囲外は小 */
										break ;
									case FONTNAME :
										/* 保存するときは < > で囲まずに書く（古い版でも読めるように）ので、そのときは元の行の値を使う。
										   値が < で始まれば、ほかの設定と同じく < > の中の文字列を使う */
										while( *rawwork == ' ' || *rawwork == '\t' ) rawwork ++ ;
										lstrcpyn( (LPWSTR)pSettings->LogFont.lfFaceName, ( *rawwork == '<' ) ? work : rawwork, LF_FACESIZE ) ;
										break ;
									case FONTSIZE :
										{
											int mode = *work - '0' ;
											if( mode >= 0 && mode <= 3 && *( work + 1 ) == ',' )
											{
												pSettings->FontSizePoint[ mode ] = StrToIntW( work + 2 ) ;
												/* カスタマイズのサイズが未設定（0）の古いデータファイルは、既定のサイズにする */
												if( mode == 0 && pSettings->FontSizePoint[ 0 ] == 0 ) pSettings->FontSizePoint[ 0 ] = FONTSIZE_CUSTOM_DEFAULT ;
											}
										}
										break ;
									case TRANSPARENTLEVEL :
										pSettings->TransparentLevel = StrToIntW(work);
										break ;
									case TABWIDTH :
										pSettings->nTabWidth = StrToIntW( work ) ;
										if( pSettings->nTabWidth != 2 && pSettings->nTabWidth != 4 ) pSettings->nTabWidth = 8 ;
										break ;
									case VERSION :
										if( StrToIntW( work ) > VERSION_INT )
										{
											if( MessageBox( NULL, LangStr( IDS_MSG_FILEVERSION ), L"EvMEMO", MB_TASKMODAL|MB_YESNO|MB_DEFBUTTON2|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) == IDNO ) return FALSE ;
										}
										break ;
									case FLAGS :
										flagvalue = StrToIntW( work ) ;
										pSettings->nAlwayTop = ( ( flagvalue & 1 ) != 0 ) ;
										pSettings->bEscClose = ( ( flagvalue & 2 ) != 0 ) ;
										pSettings->bIMEcontrol = ( ( flagvalue & 4 ) != 0 ) ;
										pSettings->bNoStayMode = ( ( flagvalue & 8 ) != 0 ) ;
										pSettings->bIconNotExist = ( ( flagvalue & 16 ) != 0 ) ;
										pSettings->nGetTitleMethod = ( ( flagvalue & 96 ) >> 5 ) ;
										pSettings->bMarkdownInput = ( ( flagvalue & 128 ) == 0 ) ;
										pSettings->bOpaqueActive = ( ( flagvalue & 256 ) != 0 ) ;
										break ;
									}
								}
							}
							break ;
					}
					break ;

				case DATA :
					*p = '\0' ;
//					StringSimplification( base ) ;
					switch( *base )
					{
						case '#' :
							work = StringSeparate( base, '=' ) ;
							if( work != NULL )
							{
								if( lstrcmpi( base, L"#index" ) == 0 || lstrcmpi( base, L"#index*" ) == 0 )	/* #index* は前回アクティブだったインデックス */
								{
									index = DataNewIndex( NULL, work ) ;
									pagecounter = -1 ;
									indexcounter ++ ;
									if( base[ 6 ] == '*' ) LoadedActiveIndex = indexcounter ;
								}else
								if( lstrcmpi( base, L"#title" ) == 0 )
								{
									pagetitle = work ;
									mode = CONTENTS ;
									base = p + 2 ;
									if( *( p + 2 ) == '#' && *( p + 3 ) == '#' ) lstrcpy( p + 2, p + 3 ) ;	/* 本文 1 行目の ## を # に戻す */
									pagecounter ++ ;
								}else
								if( lstrcmpi( base, L"#title*" ) == 0 )
								{
									pagetitle = work ;
									mode = CONTENTS ;
									base = p + 2 ;
									if( *( p + 2 ) == '#' && *( p + 3 ) == '#' ) lstrcpy( p + 2, p + 3 ) ;	/* 本文 1 行目の ## を # に戻す */
									pagecounter ++ ;
									index->current_page = pagecounter ;
								}else
								if( lstrcmpi( base, L"#wrap" ) == 0 )
								{
									wrapmode = isOnOff( work ) ;
								}
							}
							break ;
						case ';' :
							/* comment */
							break ;
						case '\0' :
							break ;
					}
					break ;

				case CONTENTS :
					if( *( p + 2 ) != '\0' )
					{
						if( *( p + 2 ) != '#' ) break ;
						if( *( p + 3 ) == '#' )
						{
							lstrcpy( p + 2, p + 3 ) ;	// ちょっとクリティカル
							break ;
						}
					}
//					if( ( *( p + 2 ) == '#' && *( p + 3 ) != '#' ) || *( p + 2 ) == '\0' )
					{
						PageStruct *page = DataNewPage( index, NULL, pagetitle ) ;
						*p = '\0' ;
						mode = DATA ;
						/* base をcontents として登録 */
						DataPageContents( page, base ) ;
						DataSetPageWrapmode( page, wrapmode ) ;
						pagetitle = NULL ;
//						base = p + 2 ;
					}
					wrapmode = TRUE ;
					break ;
			}
			p ++ ;
			if( mode != CONTENTS )
			{
				base = p + 1 ;
			}
		}
	}
	// pSettings->LogFont.lfHeight = pSettings->FontSizePoint[ pSettings->FontSize ] ;
	return TRUE ;
}

EnumSystemKey KeyFind( WCHAR **keys, WCHAR *base )
{
	int	i = 0 ;
	while( keys[i] != NULL )
	{
		if( lstrcmpi( keys[i], base ) == 0 )
		{
			return i ;
		}
		i ++ ;
	}
	return -1 ;
}
