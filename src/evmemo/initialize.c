/* 初期化（ウィンドウクラスの登録、メインウィンドウと子ウィンドウの作成、アイコンとフォント） */

#include	<windows.h>
#include	<commctrl.h>
#include	<shlwapi.h>
#include	"resource.h"
#include	"main.h"
#include	"evmemo.h"
#include	"edit.h"
#include	"data.h"
#include	"file.h"
#include	"status.h"
#include	"misc.h"
#include	"url.h"

WCHAR szWinName[] = PROGRAM_NAME ;	/* Window class name */

static const struct {
	UINT	id ;
	HICON	*pIcon ;
} DllIconList[] = {
	{ IDI_UNAGIWORKS_DLL, &hIcon_UnagiWorks },
	{ IDI_WRAPON_DLL,     &hIcon_WrapOn     },
	{ IDI_WRAPOFF_DLL,    &hIcon_WrapOff    },
	{ IDI_NEW_DLL,        &hIcon_New        },
	{ IDI_DELETE_DLL,     &hIcon_Delete     },
	{ IDI_SENDTO_DLL,     &hIcon_SendTo     },
	{ IDI_SEARCH_DLL,     &hIcon_Search     },
} ;

int InitIcons(HWND hwnd)
{
	WCHAR	dll[ MAX_PATH ] ;
	HMODULE	hDll ;
	int		size = DPI(32) ;
	int		i ;

	GetEvDllPath( dll ) ;		/* EXE と同じフォルダの <EXE の名前>.DLL、無ければ EVMEMO.DLL（フルパス） */
	/* データファイルとして読み込み、アイコンだけ取り出したらすぐ解放する */
	hDll = LoadLibraryEx( dll, NULL, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE ) ;
	if( hDll == NULL ) return 0 ;
	for( i = 0 ; i < (int)( sizeof( DllIconList ) / sizeof( DllIconList[ 0 ] ) ) ; i ++ )
	{
		HICON	h = NULL ;
		if( FAILED( LoadIconWithScaleDown( hDll, MAKEINTRESOURCE( DllIconList[ i ].id ), size, size, &h ) ) )
		{
			h = (HICON)LoadImage( hDll, MAKEINTRESOURCE( DllIconList[ i ].id ), IMAGE_ICON, size, size, LR_DEFAULTCOLOR ) ;
		}
		*( DllIconList[ i ].pIcon ) = h ;
	}
	FreeLibrary( hDll ) ;
	return 0 ;
}

int DestroyIcons(void)
{
	int		i ;

	for( i = 0 ; i < (int)( sizeof( DllIconList ) / sizeof( DllIconList[ 0 ] ) ) ; i ++ )
	{
		if( *( DllIconList[ i ].pIcon ) )
		{
			DestroyIcon( *( DllIconList[ i ].pIcon ) ) ;
			*( DllIconList[ i ].pIcon ) = NULL ;
		}
	}
	return 0 ;
}

int SetIcons(void)
{
	SendMessage(hwnd_UnagiWorks, STM_SETICON, (WPARAM)hIcon_UnagiWorks, 0L);
	SendMessage(hwnd_Button_New, BM_SETIMAGE, IMAGE_ICON, (LPARAM)hIcon_New);
	SendMessage(hwnd_Button_Delete, BM_SETIMAGE, IMAGE_ICON, (LPARAM)hIcon_Delete);
	SendMessage(hwnd_Button_Sendto, BM_SETIMAGE, IMAGE_ICON, (LPARAM)hIcon_SendTo);
	SendMessage(hwnd_Button_Search, BM_SETIMAGE, IMAGE_ICON, (LPARAM)hIcon_Search);
	SendMessage(hwnd_Button_Wrap, BM_SETIMAGE, IMAGE_ICON, (LPARAM)(nWrapFlug == TRUE ? hIcon_WrapOn : hIcon_WrapOff));
	return 0;
}

/*----------------------------
  システムの DPI（横方向）を返す。モニターごとの DPI は GetWindowDpi で得る
  ----------------------------*/
int GetDPI(void)
{
	int		dpi = 96 ;
	HDC		hdc = GetDC(NULL);
	if (hdc)
	{
		dpi = GetDeviceCaps(hdc, LOGPIXELSX);
		ReleaseDC(NULL, hdc);
	}
	return dpi;
}

/*----------------------------
  ウィンドウの今の DPI を返す
  GetDpiForWindow（Windows 10 1607 以降）がなければ GetDPI の値を使う
  ----------------------------*/
int GetWindowDpi(HWND hwnd)
{
	typedef UINT(WINAPI *fnTypeGetDpiForWindow)(HWND);
	const HMODULE hModule = GetModuleHandle(TEXT("user32.dll"));

	if (hModule)
	{
		const fnTypeGetDpiForWindow fnGetDpiForWindow = (fnTypeGetDpiForWindow)GetProcAddress(hModule, "GetDpiForWindow");
		if (fnGetDpiForWindow)
		{
			UINT dpi = fnGetDpiForWindow(hwnd);
			if (dpi) return (int)dpi;
		}
	}
	return GetDPI();
}

/* 透明度を反映する。常に手前に表示で「アクティブ時は不透明」なら、アクティブな間は不透明にする */
void ApplyTransparency(HWND hwnd, BOOL bActive)
{
	BYTE	lv = (BYTE)pSettings->TransparentLevel;
	if (pSettings->nAlwayTop && pSettings->bOpaqueActive && bActive) lv = 255;
	SetLayeredWindowAttributes(hwnd, 0, lv, LWA_ALPHA);
}

/*----------------------------
  保存した位置のタイトルバーがどのディスプレイの作業領域にも出ないときは、
  メインディスプレイの作業領域の中へ戻す
  winpos : left, top は画面座標、right, bottom は幅と高さ（直接書き換わる）
  ----------------------------*/
static void FitWindowToMonitor(RECT *winpos)
{
	RECT		title, vis;
	HMONITOR	hMon;
	MONITORINFO	mi;
	POINT		pt = { 0, 0 };
	int			workw, workh;

	title.left   = winpos->left;
	title.top    = winpos->top;
	title.right  = winpos->left + winpos->right;
	title.bottom = winpos->top + GetSystemMetrics(SM_CYCAPTION);

	mi.cbSize = sizeof(mi);
	hMon = MonitorFromRect(&title, MONITOR_DEFAULTTONULL);
	if (hMon && GetMonitorInfo(hMon, &mi) && IntersectRect(&vis, &title, &mi.rcWork)) return;

	/* メインディスプレイの作業領域（初回起動と同じ 100, 100 の位置） */
	hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTOPRIMARY);
	if (!GetMonitorInfo(hMon, &mi)) SystemParametersInfo(SPI_GETWORKAREA, 0, &mi.rcWork, 0);
	workw = mi.rcWork.right - mi.rcWork.left;
	workh = mi.rcWork.bottom - mi.rcWork.top;
	if (winpos->right  > workw) winpos->right  = workw;
	if (winpos->bottom > workh) winpos->bottom = workh;
	winpos->left = mi.rcWork.left + DPI(100);
	winpos->top  = mi.rcWork.top  + DPI(100);
	if (winpos->left + winpos->right  > mi.rcWork.right)  winpos->left = mi.rcWork.right  - winpos->right;
	if (winpos->top  + winpos->bottom > mi.rcWork.bottom) winpos->top  = mi.rcWork.bottom - winpos->bottom;
}

int WINAPI wWinMain( HINSTANCE hThisInst, HINSTANCE hPrevInst, LPWSTR lpszArgs, int nWinMode )
{
	HWND		hwnd ;
	MSG			msg ;
	WNDCLASSEX	wcl ;
	RECT		winpos ;
	HACCEL		haccel ;
	HINSTANCE	hLib ;
	WCHAR		path[ _MAX_PATH + 1 ] ;
	WCHAR		mutexname[ _MAX_PATH + 1 ] ;
	int			i ;
	int			newfile ;		/* FileLoad の戻り値（FILELOAD_NEW なら新しく作った） */
	HWND		hwndPrev ;		/* 起動したときに前面にあったウィンドウ（常駐で起動したら、そこへ戻す） */
	BYTE		*p ;

	SetDllDirectory(L"");	//fix the DLL preload attack.

	/* 言語 DLL（メッセージより先に読み込む。読み込めなければ英語で知らせる） */
	if( !LangInit() )
	{
		MessageBox( NULL, L"The language file (EVMEMO.en.DLL) is missing or does not match this version of EvMEMO.", L"EvMEMO Error", MB_TASKMODAL|MB_OK|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
		return 0 ;
	}

	iDpi = 96;

	/* 読み込みファイル名確定 */
	{
		int		n ;
		lstrcpyn( path, lpszArgs, _MAX_PATH ) ;
		/* 末尾の空白を取り除く（残っていると "～" を外せず、.BAK の名前にも空白が入る） */
		for( n = lstrlen( path ) ; n > 0 && ( path[ n - 1 ] == ' ' || path[ n - 1 ] == '\t' ) ; n -- ) path[ n - 1 ] = '\0' ;
		PathUnquoteSpaces( path );
	}
	if( lstrlen( path ) == 0 )
	{
		GetModuleFileName( NULL, path, _MAX_PATH ) ;
		FilenameRemoveExt( path ) ;
		lstrcat( path , L".DAT" ) ;
	}

	/* mutex ２重起動抑制 */
	{
		int		p ;
		for( p = 0 ; path[ p ] != '\0' ; p ++ )
		{
			if( path[ p ] == '\\' ) mutexname[ p ] = '_' ;
			else mutexname[ p ] = path[ p ] ;
		}
		mutexname[ p ] = '\0' ;
		CharLower( mutexname ) ;
		CreateMutex( NULL, FALSE, mutexname ) ;
		if ( GetLastError() == ERROR_ALREADY_EXISTS )
		{
			MessageBox( NULL, LangStr( IDS_ERR_DOUBLESTART ), L"EvMEMO Error", MB_TASKMODAL|MB_OK|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
			return 0 ;
		}
		hInstance = hThisInst ;
	}
	/* DPI の扱い（Per-Monitor V2）はマニフェスト（EvMemo.manifest）で指定している */
	INITCOMMONCONTROLSEX ic;
	ic.dwSize = sizeof(INITCOMMONCONTROLSEX);
	ic.dwICC = ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_UPDOWN_CLASS | ICC_HOTKEY_CLASS;
	InitCommonControlsEx(&ic);

	/* ファイルマップ */
//	strcpy( szMapObjectName, mutexname ) ;
//	strcat( szMapObjectName, "M" ) ;		/* mutexとのオブジェクト名競合回避 */
//	hMapFile = CreateFileMapping( (HANDLE)0xffffffff, (LPSECURITY_ATTRIBUTES)NULL, PAGE_READWRITE, 0, sizeof( DIALOGSETTINGS ), szMapObjectName ) ;
//	pSettings = (volatile DIALOGSETTINGS *)MapViewOfFile( hMapFile, FILE_MAP_ALL_ACCESS, 0, 0, 0 ) ;
	pSettings = &ParameterSettings ;

	/* 設定変数初期化 */
	pSettings->nAlwayTop     = FALSE ;
	pSettings->bEscClose     = FALSE ;
	pSettings->bIMEcontrol   = FALSE ;
	pSettings->bNoStayMode   = FALSE ;
	pSettings->bIconNotExist = FALSE ;
	pSettings->nGetTitleMethod = SERIALNUMBER ;
	pSettings->FontSize = 1 ;
	pSettings->FontSizePoint[ 0 ] = FONTSIZE_CUSTOM_DEFAULT ;
	pSettings->FontSizePoint[ 1 ] = -12 ;
	pSettings->FontSizePoint[ 2 ] = -16 ;
	pSettings->FontSizePoint[ 3 ] = -20 ;
	pSettings->TransparentLevel = 255;
	pSettings->bMarkdownInput = TRUE ;
	pSettings->nTabWidth = 8 ;
	pSettings->bOpaqueActive = FALSE ;
//	ZeroMemory( &(pSettings->LogFont), sizeof( LOGFONT ) ) ;
	p = (BYTE*)&(pSettings->LogFont) ;
	for( i = 0 ; i < sizeof( LOGFONT ) ; i ++ )
	{
		*( p + i ) = '\0' ;
	}
	lstrcpyn( (LPWSTR)pSettings->LogFont.lfFaceName, LangStr( IDS_FONT_EDIT ), LF_FACESIZE ) ;	/* 本文のフォントの既定値は言語 DLL が持つ */

	/* Loading DLL */
	{
		int	ver = 0 ;
		hLib = LoadEvDll() ;
		if( hLib )
		{
			typedef int (WINAPI *fnDLLversion)( void ) ;
			fnDLLversion	fpDLLversion = (fnDLLversion)GetProcAddress( hLib, (LPCSTR)1 ) ;		/* DLLversion */
			if( fpDLLversion ) ver = (*fpDLLversion)() ;					/* Execute */
			FreeLibrary( hLib ) ;
		}
		if( ver != VERSION_INT )	/* Version Check */
		{
			MessageBox( NULL, LangStr( IDS_ERR_DLL ), L"EvMEMO Error", MB_TASKMODAL|MB_OK|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
			return 0 ;
		}
	}

	/* Define Window class */
	wcl.hInstance = hThisInst ;
	wcl.lpszClassName = szWinName ;
	wcl.lpfnWndProc = WindowFunc ;	/* Procedure Function */
	wcl.style = 0 ;					/* Default Style */
	
	wcl.cbSize = sizeof( WNDCLASSEX ) ;		/* WNDCLASSEX structure size */
	
	wcl.hIcon	= LoadIcon( hThisInst, MAKEINTRESOURCE( IDI_EVMEMO ) ) ;	/* Large Icon */
	/* Small Icon：evmemo.ico から小アイコンの大きさ（システムの DPI）で読む。125% 以上では 32×32 を縮めて使う */
	{
		int		cx = GetSystemMetrics( SM_CXSMICON ) ;
		int		cy = GetSystemMetrics( SM_CYSMICON ) ;
		HICON	h = NULL ;
		if( FAILED( LoadIconWithScaleDown( hThisInst, MAKEINTRESOURCE( IDI_EVMEMO ), cx, cy, &h ) ) )
		{
			h = (HICON)LoadImage( hThisInst, MAKEINTRESOURCE( IDI_EVMEMO ), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR ) ;
		}
		wcl.hIconSm = h ;
	}
	hIcon_EvMEMO_sml = wcl.hIconSm ;
	wcl.hCursor	= LoadCursor( NULL, IDC_ARROW ) ;		/* Cursor Style */
	wcl.lpszMenuName = NULL ;							/* None Menu */
	wcl.cbClsExtra = 0 ;								/* None Extra */
	wcl.cbWndExtra = 0 ;								/* Need More Information */
	
	wcl.hbrBackground = (HBRUSH) GetStockObject( LTGRAY_BRUSH ) ;

	haccel = LoadAccelerators( hThisInst, MAKEINTRESOURCE( IDR_ACCELERATOR ) ) ;
	hCursor_MovePointer	= LoadCursor( hThisInst, MAKEINTRESOURCE( IDC_MOVEPOINTER ) ) ;

/*
	hIcon_WrapOn  = LoadIcon( hLib, MAKEINTRESOURCE(IDI_WRAPON_DLL) ) ;
	hIcon_WrapOff = LoadIcon( hLib, MAKEINTRESOURCE(IDI_WRAPOFF_DLL) ) ;
*/



	if( !RegisterClassEx( &wcl ) ) return 0 ;			/* Regist Window class */
	
	DataInit() ;

	newfile = FileLoad( &winpos, path ) ;
	if( newfile == FALSE )
	{
		FileClose() ;
		DataFree() ;
		return 0 ;
	}
	FitWindowToMonitor( &winpos ) ;
	hwndPrev = GetForegroundWindow() ;		/* ウィンドウを作ると（子ウィンドウへの SetFocus で）こちらがアクティブになるので、先に覚えておく */

	hwnd = CreateWindow(
				szWinName,					/* Window class name */
				PROGRAM_NAME L" "VERSION_LABEL,				/* Titlebar name */
				WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX|WS_CLIPCHILDREN/*WS_CLIPSIBLINGS*/,		/* Window style */
				winpos.left,				/* X */
				winpos.top,				/* Y */
				winpos.right,				/* 幅 */
				winpos.bottom,				/* 高さ */
				HWND_DESKTOP,				/* 親ウィンドウ */
				NULL,						/* メニューなし */
				hThisInst,					/* This program instance handle */
				NULL						/* Extra information */
			) ;

	/* Show window */
//	ShowWindow( hwnd, nWinMode ) ;
//	UpdateWindow( hwnd ) ;
	SetWindowPos( hwnd, pSettings->nAlwayTop ? HWND_TOPMOST : HWND_NOTOPMOST, -1, -1, -1, -1, SWP_NOMOVE|SWP_NOSIZE ) ;
	SetWindowLongPtr(hwnd, GWL_EXSTYLE, GetWindowLongPtr(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
	ApplyTransparency( hwnd, GetActiveWindow() == hwnd ) ;	/* 上の SetWindowPos でアクティブになっていることがある */
	if( newfile == FILELOAD_NEW )		/* データファイルを新しく作ったとき（初めての起動）は、常駐の設定でもウィンドウを表示する */
	{
		ShowWindow( hwnd, nWinMode ) ;
		SetForegroundWindow( hwnd ) ;
	} else if( pSettings->bNoStayMode == FALSE )
	{
		if (pSettings->bIconNotExist == FALSE)
		{
			ShowWindow(hwnd, SW_HIDE);
		}
		else {
			ShowWindow(hwnd, SW_SHOWMINIMIZED);
		}
		if( hwndPrev ) SetForegroundWindow( hwndPrev ) ;	/* 隠したウィンドウがアクティブのまま残らないよう、起動したときに前面にあったウィンドウへ戻す */
	} else
	{
		ShowWindow( hwnd,  nWinMode ) ;
	}
	
	/* Message loop */
	while( GetMessage( &msg, NULL, 0, 0 ) )
	{
		if( !TranslateAccelerator( hwnd, haccel, &msg ) )
		{
			TranslateMessage( &msg ) ;		/* Process of Keyborad */
			DispatchMessage( &msg ) ;		/* Dispatch windows */
		}
	}
	return (int)msg.wParam ;
}

/*---------------------
CRTを使わないエントリポイント（Release構成でリンカの /ENTRY に指定）
CRTのスタートアップ(wWinMainCRTStartup)の代わりに、必要最小限の初期化だけを行う
  ---------------------*/
void __cdecl __security_init_cookie( void ) ;

static __declspec(noinline) int EvWinMainStart( void )
{
	WCHAR		arg1[ _MAX_PATH + 1 ] ;
	WCHAR		*cmdline = GetCommandLine() ;
	STARTUPINFO	startupInfo ;
	int			p ;
	int			quotemode = FALSE ;
	int			nShow ;

	GetStartupInfo( &startupInfo ) ;
	nShow = ( startupInfo.dwFlags & STARTF_USESHOWWINDOW ) ? startupInfo.wShowWindow : SW_SHOWDEFAULT ;

	/* 先頭のプログラム名（"～"で囲まれている場合あり）を飛ばして、残りを引数とする */
	lstrcpy( arg1, L"" ) ;
	for( p = 0 ; cmdline[ p ] != '\0' ; p ++ )
	{
		if( !quotemode && ( cmdline[ p ] == ' ' || cmdline[ p ] == '\t' ) )
		{
			while( cmdline[ p ] == ' ' || cmdline[ p ] == '\t' ) p ++ ;
			lstrcpyn( arg1, cmdline + p, _MAX_PATH ) ;
			break ;
		}
		else if( cmdline[ p ] == '"' )
		{
			quotemode = !quotemode ;
		}
	}

	return wWinMain( GetModuleHandle( NULL ), NULL, arg1, nShow ) ;
}

/* セキュリティクッキー初期化前に動くため、この関数自体は/GSの対象外にする */
__declspec(safebuffers) void __cdecl EvWinMainCRTStartup( void )
{
	__security_init_cookie() ;		/* /GS（スタック保護）用のクッキーを初期化 */
	ExitProcess( (UINT)EvWinMainStart() ) ;
}

/* ボタン類のツールチップ（TTF_SUBCLASS でマウスの動きはツールチップ側が拾う） */
static void AddToolTip( HWND hwndTip, HWND hwndOwner, HWND hwndTool, LPCWSTR text )
{
	TOOLINFO	ti ;
	SecureZeroMemory( &ti, sizeof( ti ) ) ;		// CRT(memset)を使わずにゼロクリア
	ti.cbSize   = sizeof( ti ) ;
	ti.uFlags   = TTF_IDISHWND | TTF_SUBCLASS ;
	ti.hwnd     = hwndOwner ;
	ti.uId      = (UINT_PTR)hwndTool ;
	ti.lpszText = (LPWSTR)text ;
	SendMessage( hwndTip, TTM_ADDTOOL, 0, (LPARAM)&ti ) ;
}

static void InitToolTips( HWND hwnd )
{
	HWND	hwndTip = CreateWindowEx( WS_EX_TOPMOST, TOOLTIPS_CLASS, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
								CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, NULL, hInstance, NULL ) ;
	if( hwndTip == NULL ) return ;
	AddToolTip( hwndTip, hwnd, hwnd_Button_New,    LangStr( IDS_TIP_NEW ) ) ;
	AddToolTip( hwndTip, hwnd, hwnd_Button_Delete, LangStr( IDS_TIP_DELETE ) ) ;
	AddToolTip( hwndTip, hwnd, hwnd_Button_Search, LangStr( IDS_TIP_SEARCH ) ) ;
	AddToolTip( hwndTip, hwnd, hwnd_Button_Sendto, LangStr( IDS_TIP_SENDTO ) ) ;
	AddToolTip( hwndTip, hwnd, hwnd_SpinButton,    LangStr( IDS_TIP_SPIN ) ) ;
	AddToolTip( hwndTip, hwnd, hwnd_Button_Wrap,   LangStr( IDS_TIP_WRAP ) ) ;
}

static HWND CreateIconButton( HWND hwnd, int x, int y, int id )
{
	return CreateWindow(
		L"BUTTON",
		L"",
		BS_PUSHBUTTON|BS_ICON|WS_CHILD|WS_VISIBLE,
		x, y, 20, 20,
		hwnd,
		(HMENU)(INT_PTR)id,
		hInstance,
		NULL
	) ;
}

int InitWindowObject( HWND hwnd )
{
	HMENU	hmenu = GetSystemMenu( hwnd, FALSE ) ;
	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, MFT_STRING, IDA_PROP, LangStr( IDS_MENU_SETTING ) ) ;
	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_HELP, LangStr( IDS_MENU_HELP ) ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_ABOUT, LangStr( IDS_MENU_ABOUT ) ) ;
//	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_EXIT, LangStr( IDS_MENU_EXIT ) ) ;

	hfont = CreateFont( -DPI(12),0, 0,0, FW_NORMAL,
						0,0,0, DEFAULT_CHARSET,
						OUT_DEFAULT_PRECIS,
						CLIP_DEFAULT_PRECIS,
						DEFAULT_QUALITY,
						DEFAULT_PITCH,
						LangStr( IDS_FONT_UI ) ) ;

	hwnd_ComboBox = CreateWindow(
		L"COMBOBOX",						/* Window class name */
		L"",								/* Titlebar name */
		CBS_DROPDOWN | CBS_HASSTRINGS | CBS_AUTOHSCROLL | CBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_CHILD | WS_VISIBLE | WS_TABSTOP,		/* Window style */
		3,				/* X */
		24,				/* Y */
		300 - 50 - 25 - 25 - 8, 	/* 幅 */
		300,				/* 高さ */
		hwnd,				/* 親ウィンドウ */
		(HMENU)IDC_TITLECB,						/* 子ウィンドウの ID */
		hInstance,					/* This program instance handle */
		NULL						/* Extra information */
	);
	SendMessage(hwnd_ComboBox, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE);
	SendMessage(hwnd_ComboBox, CB_LIMITTEXT, PAGE_TITLE_MAX - 1, 0L);
	SendMessage(hwnd_ComboBox, CB_SETEXTENDEDUI, TRUE, 0L);
	//	itemheight = SendMessage( hwnd_ComboBox, CB_GETITEMHEIGHT, 0, 0L ) ;
	//	SendMessage( hwnd_ComboBox, CB_SETITEMHEIGHT, -1, itemheight*16 ) ;		/* ドロップダウンアイテム最大数 */


	hwnd_Button_New    = CreateIconButton( hwnd, 300-50-25-25-25, 24, IDC_NEWBUTTON ) ;
	hwnd_Button_Delete = CreateIconButton( hwnd, 300-50-25-25,    24, IDC_DELETEBUTTON ) ;
	/* 検索ボタン（削除ボタンの右隣。押すと検索ダイアログ＝Ctrl+F と同じ） */
	hwnd_Button_Search = CreateIconButton( hwnd, 300-50-25,       24, IDC_SEARCHBUTTON ) ;
	hwnd_Button_Sendto = CreateIconButton( hwnd, 300-50,          24, IDC_SENDTOBUTTON ) ;


	hwnd_SpinButton = CreateUpDownControl( WS_CHILD|WS_VISIBLE|UDS_WRAP, 300-50+25, 24, 20, 20, hwnd, IDC_SPINMOVEPAGE, hInstance, NULL, 100, 1, 1 ) ;

	hwnd_TabCtrl = CreateWindowEx( 0,
		WC_TABCONTROL,						/* Window class name */
		L"",					/* Titlebar name */
		TCS_TABS|WS_GROUP|WS_TABSTOP|WS_CHILD|WS_VISIBLE| WS_CLIPCHILDREN,		/* Window style */
		0,				/* X */
		0,				/* Y */
		300,				/* 幅 */
		400-EvMEMO_STATUSBLANK-20,				/* 高さ */
		hwnd,				/* 親ウィンドウ */
		(HMENU)IDC_INDEXTAB,						/* 子ウィンドウの ID */
		hInstance,					/* This program instance handle */
		NULL						/* Extra information */
	) ;
	SendMessage( hwnd_TabCtrl, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE ) ;
	TabCtrl_SetPadding( hwnd_TabCtrl, 6, 3 ) ;


	hwnd_Edit = CreateWindowEx( 0,	/* 枠なし（CV6 の WS_EX_CLIENTEDGE は下辺だけ濃い線になり、ステータスバーの上に線が出る。枠はタブの枠で足りる） */
				L"EDIT",						/* Window class name */
				L"",							/* Titlebar name */
				EDITSTYLE_WRAPON,		/* Window style */
				EvMEMO_LEFTBLANK,				/* X */
				EvMEMO_TOPBLANK,				/* Y */
				300 - 4  /* CW_USEDEFAULT */,				/* 幅 */
				400-EvMEMO_TOPBLANK - EvMEMO_STATUSBLANK/* CW_USEDEFAULT */,				/* 高さ */
		hwnd_TabCtrl,				/* 親ウィンドウ */
				(HMENU)IDC_CONTENTSEDIT,						/* 子ウィンドウの ID */
				hInstance,					/* This program instance handle */
				NULL						/* Extra information */
			) ;
	SetFontSize( FONT_INITIALIZE ) ;
	SendMessage( hwnd_Edit, EM_SETLIMITTEXT, 0, 0L ) ;		/* 0 で複数行 EDIT の上限いっぱい（1 ページ 64K 文字の制限をなくす） */

	hwnd_StatusBar = CreateStatusWindow( WS_CHILD|WS_VISIBLE|WS_DISABLED|CCS_BOTTOM|SBARS_SIZEGRIP, PROGRAM_NAME L" version "VERSION_NUMBER VERSION_SUFFIX, hwnd, IDC_STATUS ) ;		/* 最初の区画の文字列 */
	ResizeStatusBar() ;
	SendMessage( hwnd_StatusBar, WM_SIZE, 0, 0L ) ;
	SendMessage( hwnd_StatusBar, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE ) ;

	hwnd_Button_Wrap = CreateIconButton( hwnd, 0, 0, IDC_WRAPBUTTON ) ;


	hwnd_IndexEdit = CreateWindowEx( WS_EX_CLIENTEDGE/*WS_EX_STATICEDGE*/,
				L"EDIT",						/* Window class name */
				L"",					/* Titlebar name */
				ES_LEFT|ES_AUTOHSCROLL|WS_CHILD,		/* Window style */
				0,				/* X */
				0,				/* Y */
				50  /* CW_USEDEFAULT */,				/* 幅 */
				24 /* CW_USEDEFAULT */,				/* 高さ */
				hwnd_TabCtrl,				/* 親ウィンドウ */
				(HMENU)IDC_INDEXEDIT,						/* 子ウィンドウの ID */
				hInstance,					/* This program instance handle */
				NULL						/* Extra information */
			) ;
	SendMessage( hwnd_IndexEdit, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE ) ;
	SendMessage( hwnd_IndexEdit, EM_LIMITTEXT, INDEX_TITLE_MAX - 1, 0L ) ;

	hwnd_UnagiWorks = CreateWindow(
				L"STATIC",						/* Window class name */
				L"",								/* Titlebar name */
				SS_ICON|SS_NOTIFY|WS_VISIBLE|WS_CHILD/*|WS_CLIPCHILDREN/*WS_CLIPSIBLINGS*/,		/* Window style */
				300-41,				/* X */
				-15,				/* Y */
				CW_USEDEFAULT,				/* 幅 */
				CW_USEDEFAULT,				/* 高さ */
				hwnd,				/* 親ウィンドウ */
				(HMENU)IDC_UNAGIWORKS,						/* 子ウィンドウの ID */
				hInstance,					/* This program instance handle */
				NULL						/* Extra information */
			) ;

	SetIcons();
	InitToolTips( hwnd ) ;

	EditWndInit() ;
	SetFocus( hwnd_TabCtrl ) ;

	return 0 ;
}

int CleanWindowObject( void ) 
{
	//EditWndClean() ;
	DeleteObject( hfont ) ;
	DeleteObject( hFontEdit ) ;
	DestroyIcons();
	return 0 ;
}
