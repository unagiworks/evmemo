#define	STRICT
#include	<windows.h>
#include	<commctrl.h>
#define		EVDLL
#include	"evdll.h"
#include	"..\lang\evlang.h"

HINSTANCE	hInstance ;
HWND		hMainWindow ;

/*-------- 言語 DLL ---------
  ダイアログと文字列は言語 DLL（EVMEMO.<言語>.DLL）にある。EXE が起動時に選んで読み込み、
  EVMEMO.DLL を読み込むたびに SetLangModule で渡す（misc.c の LoadEvDll）*/
static HMODULE	hLang ;

void WINAPI SetLangModule( HMODULE h )
{
	hLang = h ;
}

/* 言語 DLL の文字列（言語 DLL は文字列を NUL で終わらせてあるので、リソースを直接指す）。無ければ空 */
static LPCWSTR LangStr( UINT id )
{
	LPCWSTR	p = NULL ;
	if( hLang && LoadString( hLang, id, (LPWSTR)&p, 0 ) > 0 && p ) return p ;
	return L"" ;
}

/* 言語 DLL のダイアログを出す。ダイアログの中のアイコンは EVMEMO.DLL のものを使うので、
   テンプレートだけを言語 DLL から取り、作るのは EVMEMO.DLL のインスタンスで行う */
static INT_PTR LangDialogBox( UINT id, HWND hwnd, DLGPROC proc )
{
	HRSRC	hr = hLang ? FindResource( hLang, MAKEINTRESOURCE( id ), RT_DIALOG ) : NULL ;
	HGLOBAL	hg = hr ? LoadResource( hLang, hr ) : NULL ;
	LPCDLGTEMPLATE	tmpl = hg ? (LPCDLGTEMPLATE)LockResource( hg ) : NULL ;
	if( tmpl == NULL ) return -1 ;
	return DialogBoxIndirectParam( hInstance, tmpl, hwnd, proc, 0 ) ;
}

/*-------- DLLスタートアップ ---------*/

int APIENTRY _DllMainCRTStartup( HINSTANCE hInst, DWORD dwNotification, PVOID pvReserved )
{
	switch( dwNotification )
	{
	case DLL_PROCESS_ATTACH :
		hInstance = hInst ;
		break ;
	}
    return TRUE ;
}

/*
BOOL APIENTRY DllMain(HMODULE hModule,
	DWORD  ul_reason_for_call,
	LPVOID lpReserved
)
{
	switch (ul_reason_for_call)
	{
	case DLL_PROCESS_ATTACH:
	case DLL_THREAD_ATTACH:
	case DLL_THREAD_DETACH:
	case DLL_PROCESS_DETACH:
		break;
	}
	return TRUE;
}
*/

int TransparentLevel(HWND hDlg, int lv)
{
	SendDlgItemMessage(hDlg, IDC_SLIDER1, TBM_SETPOS, TRUE, (LPARAM)lv);
	SetLayeredWindowAttributes(hMainWindow, 0, lv, LWA_ALPHA);
	return 0;
}

/*-------- DLLヴァージョン情報問い合わせ ---------*/
int WINAPI DLLversion( void )
{
	return EVDLL_VERSION_INT ;
}

/*-------- 情報ダイアログのリンク ---------
  STATIC コントロールに表示する文字と、クリックで開く先。どれも同じ STATIC クラスなので、元のウィンドウプロシージャは 1 つ */
static const struct { int id ; LPCWSTR text ; LPCWSTR url ; } aboutLink[] = {
	{ IDC_STATIC1, L"https://www.unagiworks.net",			L"https://www.unagiworks.net/?evmemo="VERSION_NUMBER VERSION_SUFFIX },
	{ IDC_STATIC2, L"unagi@unagiworks.net",					L"mailto:unagi@unagiworks.net?subject=EvMEMO"VERSION_NUMBER VERSION_SUFFIX },
	{ IDC_STATIC3, L"https://github.com/unagiworks/evmemo",	L"https://github.com/unagiworks/evmemo" },
} ;
#define	ABOUT_LINKS		( (int)( sizeof( aboutLink ) / sizeof( aboutLink[ 0 ] ) ) )
static WNDPROC	DefStaticProc ;

static BOOL IsAboutLink( int id )
{
	int		i ;
	for( i = 0 ; i < ABOUT_LINKS ; i ++ ) if( aboutLink[ i ].id == id ) return TRUE ;
	return FALSE ;
}

LRESULT CALLBACK LinkProc( HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	int		i ;
	switch( uMsg )
	{
		case WM_SETCURSOR :
			SetCursor( LoadCursor( NULL, IDC_HAND ) ) ;
			return 0 ;
		case WM_LBUTTONDOWN :
			for( i = 0 ; i < ABOUT_LINKS ; i ++ )
			{
				if( aboutLink[ i ].id == GetDlgCtrlID( hWnd ) )
					ShellExecute( hWnd, L"open", aboutLink[ i ].url, NULL, NULL, SW_SHOWDEFAULT ) ;
			}
			return 0 ;
	}
	return CallWindowProc( DefStaticProc, hWnd, uMsg, wParam, lParam ) ;
}
/*-------- 情報ダイアログのアイコン ---------
  ダイアログの ICON コントロールは、システム DPI の大きさ（SM_CXICON）でアイコンを読むので、
  ディスプレイごとの拡大率が反映されない。ダイアログの DPI に合わせた大きさで読み込み直す。
  DPI の違うディスプレイへ移したときも、ダイアログの拡大が終わってから読み直す（WM_APP_ABOUTICON） */
#define	WM_APP_ABOUTICON	( WM_APP + 1 )
#define	ABOUT_ICON_SIZE		32			/* 96 DPI でのアイコンの大きさ */

static HICON	hAboutIcon[ 2 ] ;			/* 自分で読み込んだアイコン（ダイアログを閉じるときに破棄する） */

static int AboutGetDpi( HWND hDlg )
{
	typedef UINT (WINAPI *fnGetDpiForWindow)( HWND ) ;
	HMODULE	hUser = GetModuleHandle( L"user32.dll" ) ;
	fnGetDpiForWindow	fp = hUser ? (fnGetDpiForWindow)GetProcAddress( hUser, "GetDpiForWindow" ) : NULL ;
	int		dpi = fp ? (int)fp( hDlg ) : 0 ;
	if( dpi <= 0 )		/* Windows 10 1607 より前：システム DPI */
	{
		HDC	hdc = GetDC( hDlg ) ;
		dpi = hdc ? GetDeviceCaps( hdc, LOGPIXELSX ) : 96 ;
		if( hdc ) ReleaseDC( hDlg, hdc ) ;
	}
	return dpi > 0 ? dpi : 96 ;
}

static void AboutSetIcons( HWND hDlg, int dpi )
{
	static const int	ctrl[ 2 ] = { IDD_ABOUT_LOGO, IDD_ABOUT_UNAGIWORKS } ;
	static const int	icon[ 2 ] = { IDI_EVMEMO_DLL, IDI_UNAGIWORKS_DLL } ;
	int		size = MulDiv( ABOUT_ICON_SIZE, dpi, 96 ) ;
	int		i ;

	for( i = 0 ; i < 2 ; i ++ )
	{
		HICON	h = NULL ;
		if( FAILED( LoadIconWithScaleDown( hInstance, MAKEINTRESOURCE( icon[ i ] ), size, size, &h ) ) )
		{
			h = (HICON)LoadImage( hInstance, MAKEINTRESOURCE( icon[ i ] ), IMAGE_ICON, size, size, LR_DEFAULTCOLOR ) ;
		}
		if( h == NULL ) continue ;		/* 読めなければテンプレートのアイコンのまま */
		SendDlgItemMessage( hDlg, ctrl[ i ], STM_SETICON, (WPARAM)h, 0L ) ;
		/* SS_NOTIFY を付けたコントロールなどは大きさが変わらず絵が切れるので、アイコンに合わせる（左上は動かさない） */
		SetWindowPos( GetDlgItem( hDlg, ctrl[ i ] ), NULL, 0, 0, size, size, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE ) ;
		if( hAboutIcon[ i ] ) DestroyIcon( hAboutIcon[ i ] ) ;
		hAboutIcon[ i ] = h ;
	}
}

static void AboutDestroyIcons( void )
{
	int		i ;
	for( i = 0 ; i < 2 ; i ++ )
	{
		if( hAboutIcon[ i ] ) DestroyIcon( hAboutIcon[ i ] ) ;
		hAboutIcon[ i ] = NULL ;
	}
}

/*-------- 情報ダイアログイベント処理部 ---------*/
LRESULT CALLBACK AboutProc( HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	switch( uMsg )
	{
		case WM_DPICHANGED :
			/* ダイアログとコントロールの拡大は既定の処理が行うので、そのあとでアイコンを読み直す */
			PostMessage( hDlg, WM_APP_ABOUTICON, (WPARAM)HIWORD( wParam ), 0L ) ;
			return 0 ;

		case WM_APP_ABOUTICON :
			AboutSetIcons( hDlg, (int)wParam ) ;
			break ;

		case WM_DESTROY :
			AboutDestroyIcons() ;
			return 0 ;

		case WM_INITDIALOG :
			//SetDialogDpiChangeBehavior(hDlg,0,0);
			AboutSetIcons( hDlg, AboutGetDpi( hDlg ) ) ;
			{
				WCHAR	credit[ 512 ] ;
				wsprintf( credit, LangStr( IDS_ABOUT_CREDIT ), VERSION_NUMBER VERSION_SUFFIX L" (" VERSION_ARCH L")" ) ;	/* 例：2.00 (ARM64) */
				SetDlgItemText( hDlg, IDD_ABOUT_CREDIT, credit ) ;
			}
			{	/* リンクの文字は後載せ、サクサクじゃあ */
				int		i ;
				for( i = 0 ; i < ABOUT_LINKS ; i ++ )
				{
					HWND	h = GetDlgItem( hDlg, aboutLink[ i ].id ) ;
					if( h == NULL ) continue ;		/* 古い言語 DLL のダイアログには無いリンクもある */
					SetWindowText( h, aboutLink[ i ].text ) ;
					DefStaticProc = (WNDPROC)GetWindowLongPtr( h, GWLP_WNDPROC ) ;
					SetWindowLongPtr( h, GWLP_WNDPROC, (LONG_PTR)LinkProc ) ;
				}
			}
			break ;

		case WM_CTLCOLORSTATIC:
		{
			if ( IsAboutLink( GetDlgCtrlID( (HWND)lParam ) ) ) {
				SetTextColor((HDC)wParam, GetSysColor(COLOR_HOTLIGHT));
				SetBkColor((HDC)wParam, GetSysColor(COLOR_3DFACE));
				return (INT_PTR)GetStockObject(NULL_BRUSH);
			}
		}
		return FALSE;	/* ほかの STATIC は標準の色（下の return 1 だとブラシ 1 = COLOR_SCROLLBAR+1 のグレーで塗られる） */

		case WM_COMMAND :
			switch( LOWORD( wParam ) )
			{
				case IDCANCEL :
				case IDOK :
					EndDialog( hDlg, 0 ) ;
//					DestroyWindow( hDlg ) ;	// こんなんいらん
					break ;
			}
			break ;
		default :
			return 0; //  DefWindowProc(hDlg, uMsg, wParam, lParam) /* FALSE */;
	}
	return 1 /*TRUE*/ ;
}

/*-------- 情報ダイアログ入り口 ---------*/

BOOL WINAPI DialogAbout( HWND hwnd )
{
	LangDialogBox( IDD_ABOUT, hwnd, (DLGPROC)AboutProc ) ;
	return TRUE ;
}

DIALOGSETTINGS	DialogSettings ;


/*-------- 互換性が無いのはいつものことよ ---------*/

/*
static UINT HKtoMOD( UINT hk )
{
}
*/

/*
static UINT MODtoHK( UINT mod )
{
	int ret = 0 ;
	if( mod & MOD_ALT )     ret |= HOTKEYF_ALT ;
	if( mod & MOD_SHIFT )   ret |= HOTKEYF_SHIFT ;
	if( mod & MOD_CONTROL ) ret |= HOTKEYF_CONTROL ;
	if( mod & 0x8 )     ret |= HOTKEYF_EXT ;
	return ret ;
}
*/

/*-------- 設定ダイアログイベント処理部 ---------*/

/* ホットキー欄のキーがほかのアプリケーションなどと競合していないかを調べ、競合していれば赤字の警告を出す。
   ダイアログを開く前に EvMEMO 自身のホットキーは解除してあるので（main.c の IDA_PROP）、
   ここで登録できなければ、ほかが使っているということ。試しに登録できたらすぐに解除する */
#define HOTKEY_CHECK_ID		1
static void HotKeyCheckConflict( HWND hDlg )
{
	UINT	hk = (UINT)SendDlgItemMessage( hDlg, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0L ) ;
	BOOL	conflict = FALSE ;
	if( LOBYTE( hk ) != 0 )
	{
		UINT	mod = 0, hm = HIBYTE( hk ) ;
		if( hm & HOTKEYF_ALT )     mod |= MOD_ALT ;		/* hotkey.c の HotKeyRegist と同じ変換 */
		if( hm & HOTKEYF_SHIFT )   mod |= MOD_SHIFT ;
		if( hm & HOTKEYF_CONTROL ) mod |= MOD_CONTROL ;
		if( RegisterHotKey( hDlg, HOTKEY_CHECK_ID, mod, LOBYTE( hk ) ) )
		{
			UnregisterHotKey( hDlg, HOTKEY_CHECK_ID ) ;
		} else
		{
			conflict = TRUE ;
		}
	}
	ShowWindow( GetDlgItem( hDlg, IDC_HOTKEY_WARN ), conflict ? SW_SHOW : SW_HIDE ) ;
}

LRESULT CALLBACK SettingProc( HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	const UINT	fontid[]={ IDC_SEL_CUSTOMFONT, IDC_SEL_SMLFONT, IDC_SEL_MIDFONT, IDC_SEL_BIGFONT } ;
	HWND	hwpb = GetDlgItem( hDlg, IDC_BUT_SELFONT ) ;
	HWND	hwne = GetDlgItem( hDlg, IDC_CHK_ICONNOTEXIST ) ;
	switch( uMsg )
	{
		case WM_INITDIALOG :
			//SetDialogDpiChangeBehavior(hDlg, 0, 0);
			SendDlgItemMessage( hDlg, IDC_SLIDER1, TBM_SETRANGE, FALSE, MAKELPARAM(35, 255));
			SendDlgItemMessage( hDlg, IDC_SLIDER1, TBM_SETLINESIZE, 0, 10);
//			SendDlgItemMessage( hDlg, IDC_HOTKEY, HKM_SETRULES, (WPARAM)HKCOMB_NONE|HKCOMB_CA|HKCOMB_SA|HKCOMB_SC|HKCOMB_SCA, MAKELPARAM( HOTKEYF_ALT, 0 ) ) ;
			SendDlgItemMessage( hDlg, IDC_HOTKEY, HKM_SETHOTKEY, DialogSettings.nHotKey, 0L ) ;
			SendDlgItemMessage( hDlg, fontid[ DialogSettings.FontSize ], BM_SETCHECK, (WPARAM)1, 0L ) ;
			EnableWindow( hwpb, DialogSettings.FontSize ? FALSE : TRUE ) ;

			SendDlgItemMessage( hDlg, DialogSettings.nGetTitleMethod == SERIALNUMBER ? IDC_SEL_SERIAL : IDC_SEL_TOPLINE, BM_SETCHECK, (WPARAM)1, 0L ) ;

			SendDlgItemMessage( hDlg, IDC_CHK_ALWAYTOP,     BM_SETCHECK, (WPARAM)DialogSettings.nAlwayTop,   0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_ESCEND,       BM_SETCHECK, (WPARAM)DialogSettings.bEscClose,   0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_IMECONTROL,   BM_SETCHECK, (WPARAM)DialogSettings.bIMEcontrol, 0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_NOSTAYMODE,   BM_SETCHECK, (WPARAM)DialogSettings.bNoStayMode, 0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_ICONNOTEXIST, BM_SETCHECK, (WPARAM)DialogSettings.bIconNotExist, 0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_MARKDOWN,     BM_SETCHECK, (WPARAM)DialogSettings.bMarkdownInput, 0L ) ;
			SendDlgItemMessage( hDlg, DialogSettings.nTabWidth == 2 ? IDC_SEL_TAB2 : DialogSettings.nTabWidth == 4 ? IDC_SEL_TAB4 : IDC_SEL_TAB8, BM_SETCHECK, (WPARAM)1, 0L ) ;
			SendDlgItemMessage( hDlg, IDC_CHK_OPAQUEACTIVE, BM_SETCHECK, (WPARAM)DialogSettings.bOpaqueActive, 0L ) ;
			EnableWindow( GetDlgItem( hDlg, IDC_CHK_OPAQUEACTIVE ), DialogSettings.nAlwayTop ) ;	/* 常に手前に表示のときだけ選べる */
			TransparentLevel(hDlg, DialogSettings.TransparentLevel);
			EnableWindow( hwne, !DialogSettings.bNoStayMode ) ;
			HotKeyCheckConflict( hDlg ) ;
			break ;
		case WM_CTLCOLORSTATIC :
			if( GetDlgCtrlID( (HWND)lParam ) == IDC_HOTKEY_WARN )		/* 競合の警告は赤字 */
			{
				SetTextColor( (HDC)wParam, RGB( 0xC0, 0, 0 ) ) ;
				SetBkColor( (HDC)wParam, GetSysColor( COLOR_3DFACE ) ) ;
				return (INT_PTR)GetSysColorBrush( COLOR_3DFACE ) ;
			}
			return 0 ;
		case WM_HELP :
			break ;
		case WM_HSCROLL :
		{
			DialogSettings.TransparentLevel = (int)SendMessage((HWND)lParam, TBM_GETPOS, 0, 0) ;
			TransparentLevel(hDlg, DialogSettings.TransparentLevel);
		}
			break ;
		case WM_COMMAND :
			switch( LOWORD( wParam ) )
			{
				case IDOK :
				{
					BOOL	b_nostay, b_iconnotexist ;
					UINT	result ;
					b_nostay       = IsDlgButtonChecked( hDlg, IDC_CHK_NOSTAYMODE ) ;
					b_iconnotexist = IsDlgButtonChecked( hDlg, IDC_CHK_ICONNOTEXIST ) ;
					result         = (UINT)SendDlgItemMessage( hDlg, IDC_HOTKEY, HKM_GETHOTKEY, 0, 0L ) ;

					if( b_nostay == FALSE && b_iconnotexist == TRUE && LOBYTE( result ) == 0 )
					{
						MessageBox( NULL, LangStr( IDS_ERR_NEEDHOTKEY ), L"EvMEMO Error", MB_TASKMODAL|MB_OK|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
						break ;
					}

					DialogSettings.bNoStayMode   = b_nostay ;
					DialogSettings.bIconNotExist = b_iconnotexist ;
					DialogSettings.nAlwayTop     = IsDlgButtonChecked( hDlg, IDC_CHK_ALWAYTOP ) ;
					DialogSettings.bEscClose     = IsDlgButtonChecked( hDlg, IDC_CHK_ESCEND ) ;
					DialogSettings.bIMEcontrol   = IsDlgButtonChecked( hDlg, IDC_CHK_IMECONTROL ) ;
					DialogSettings.bMarkdownInput = IsDlgButtonChecked( hDlg, IDC_CHK_MARKDOWN ) ;
					DialogSettings.bOpaqueActive = IsDlgButtonChecked( hDlg, IDC_CHK_OPAQUEACTIVE ) ;
					DialogSettings.nTabWidth = IsDlgButtonChecked( hDlg, IDC_SEL_TAB2 ) ? 2 : IsDlgButtonChecked( hDlg, IDC_SEL_TAB4 ) ? 4 : 8 ;
					DialogSettings.nGetTitleMethod = ( IsDlgButtonChecked( hDlg, IDC_SEL_SERIAL ) ? SERIALNUMBER : TOPLINE ) ;
					if( IsDlgButtonChecked( hDlg, IDC_SEL_CUSTOMFONT ) == TRUE ) DialogSettings.FontSize = 0 ;
					else if( IsDlgButtonChecked( hDlg, IDC_SEL_SMLFONT ) == TRUE ) DialogSettings.FontSize = 1 ;
					else if( IsDlgButtonChecked( hDlg, IDC_SEL_MIDFONT ) == TRUE ) DialogSettings.FontSize = 2 ;
					else if( IsDlgButtonChecked( hDlg, IDC_SEL_BIGFONT ) == TRUE ) DialogSettings.FontSize = 3 ;

					DialogSettings.nHotKey = result ;

/*
					{
						WCHAR	buffer[256] ;
						wsprintf( buffer, L"Hotkey %x,[%c]", result, LOBYTE(result) ) ;
						MessageBox( NULL, buffer, L"EvMEMO debug", MB_TASKMODAL|MB_RETRYCANCEL|MB_SETFOREGROUND|MB_ICONEXCLAMATION ) ;
					}
/**/

					EndDialog( hDlg, TRUE ) ;
					break ;
				}
				case IDCANCEL :
					EndDialog( hDlg, FALSE ) ;
					break ;
				case IDC_HOTKEY :
					if( HIWORD( wParam ) == EN_CHANGE ) HotKeyCheckConflict( hDlg ) ;		/* キーを変えるたびに調べる */
					break ;
				case IDC_SEL_CUSTOMFONT :
					if( HIWORD( wParam ) == BN_CLICKED ) EnableWindow( hwpb, TRUE ) ;
					break ;
				case IDC_SEL_SMLFONT :
				case IDC_SEL_MIDFONT :
				case IDC_SEL_BIGFONT :
					if( HIWORD( wParam ) == BN_CLICKED ) EnableWindow( hwpb, FALSE ) ;
					break ;
				case IDC_BUT_SELFONT :
					if( HIWORD( wParam ) == BN_CLICKED )
					{
						CHOOSEFONT	cf ;
						SecureZeroMemory( &cf, sizeof( cf ) ) ;		// CRT(memset)を使わずにゼロクリア
						cf.lStructSize = sizeof( CHOOSEFONT ) ;
						cf.hwndOwner    = hDlg ;
						cf.lpLogFont    = &(DialogSettings.LogFont) ;
						cf.Flags        = CF_SCREENFONTS | CF_NOVERTFONTS ;		/* 縦書き用（@ 付き）のフォントは出さない */
						cf.rgbColors    = 0 ;
						if( DialogSettings.LogFont.lfFaceName[0] ) cf.Flags |= CF_INITTOLOGFONTSTRUCT ;
						/* FontSizePoint は 96 DPI でのピクセル数、ChooseFont の lfHeight は画面の DPI でのピクセル数。
						   ここで換算しないと、表示するときの DPI() と合わせて拡大率が二重に掛かる */
						{
							HDC	hdc = GetDC( NULL ) ;
							int	dpi = hdc ? GetDeviceCaps( hdc, LOGPIXELSY ) : 96 ;
							int	size = DialogSettings.FontSizePoint[ 0 ] ? DialogSettings.FontSizePoint[ 0 ] : FONTSIZE_CUSTOM_DEFAULT ;
							if( hdc ) ReleaseDC( NULL, hdc ) ;
							DialogSettings.LogFont.lfHeight = MulDiv( size, dpi, 96 ) ;
						}
						{
							WCHAR	prevface[ LF_FACESIZE ] ;
							lstrcpyn( prevface, DialogSettings.LogFont.lfFaceName, LF_FACESIZE ) ;
							if( ChooseFont( &cf ) )
							{
								/* 書体の欄が空のまま OK を押すと、空の書体名が返る。そのときは元の書体のままにする */
								if( DialogSettings.LogFont.lfFaceName[0] == L'\0' ) lstrcpyn( DialogSettings.LogFont.lfFaceName, prevface, LF_FACESIZE ) ;
								if( cf.iPointSize > 0 ) DialogSettings.FontSizePoint[ 0 ] = -MulDiv( cf.iPointSize, 96, 720 ) ;	/* iPointSize は 1/10 ポイント */
							}
						}
					}
					break ;
				case IDC_CHK_NOSTAYMODE :
					if( HIWORD( wParam ) == BN_CLICKED )
					{
						BOOL flg = IsDlgButtonChecked( hDlg, IDC_CHK_NOSTAYMODE ) ;
						SendDlgItemMessage( hDlg, IDC_CHK_ICONNOTEXIST, BM_SETCHECK, flg, 0L ) ;
						EnableWindow( hwne, !flg ) ;
					}
					break ;
				case IDC_CHK_ALWAYTOP :
					if( HIWORD( wParam ) == BN_CLICKED )
					{
						EnableWindow( GetDlgItem( hDlg, IDC_CHK_OPAQUEACTIVE ), IsDlgButtonChecked( hDlg, IDC_CHK_ALWAYTOP ) ) ;
					}
					break ;
				case IDC_BUT_DEFAULT :
					SendDlgItemMessage( hDlg, IDC_HOTKEY, HKM_SETHOTKEY, MAKEWORD( 'Z', HOTKEYF_ALT ), 0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_CUSTOMFONT, BM_SETCHECK, (WPARAM)0, 0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_MIDFONT,    BM_SETCHECK, (WPARAM)0, 0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_BIGFONT,    BM_SETCHECK, (WPARAM)0, 0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_SMLFONT,    BM_SETCHECK, (WPARAM)1, 0L ) ;
					EnableWindow( hwpb, FALSE ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_TOPLINE, BM_SETCHECK, (WPARAM)0, 0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_SERIAL,  BM_SETCHECK, (WPARAM)1, 0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_ALWAYTOP,     BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_OPAQUEACTIVE, BM_SETCHECK, (WPARAM)0,   0L ) ;
					EnableWindow( GetDlgItem( hDlg, IDC_CHK_OPAQUEACTIVE ), FALSE ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_ESCEND,       BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_IMECONTROL,   BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_NOSTAYMODE,   BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_ICONNOTEXIST, BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_CHK_MARKDOWN,     BM_SETCHECK, (WPARAM)1,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_TAB2,         BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_TAB4,         BM_SETCHECK, (WPARAM)0,   0L ) ;
					SendDlgItemMessage( hDlg, IDC_SEL_TAB8,         BM_SETCHECK, (WPARAM)1,   0L ) ;
					DialogSettings.TransparentLevel = 255;
					TransparentLevel( hDlg, DialogSettings.TransparentLevel);
					EnableWindow( hwne, TRUE ) ;
					HotKeyCheckConflict( hDlg ) ;		/* HKM_SETHOTKEY では EN_CHANGE が来ない */
					break ;
			}
			break ;

		default :
			return 0 /* FALSE */ ;
	}
	return 1 /*TRUE*/ ;
}

BOOL WINAPI DialogSetting( HWND hwnd, DIALOGSETTINGS *pSettings )
{
	hMainWindow = hwnd;

	DialogSettings = *pSettings ;
	if( LangDialogBox( IDD_SETTING, hwnd, (DLGPROC)SettingProc ) == TRUE )
	{
		*pSettings = DialogSettings ;
		return TRUE ;
	}
	return FALSE ;
}

/*-------- 検索 ---------*/

/* page の本文の [from, to) の範囲で検索語を探す。to が -1 なら末尾まで。
   bUp なら範囲の中でいちばん後ろのもの、そうでなければいちばん前のもの。
   見つかれば開始位置を返し、*pLen に一致した長さを入れる。なければ -1 */
static int SearchInPage( SEARCHPARAM *p, int page, int from, int to, BOOL bUp, int *pLen )
{
	const WCHAR	*text = p->GetPageText( page ) ;
	DWORD		flags = ( bUp ? FIND_FROMEND : FIND_FROMSTART ) | NORM_IGNORECASE | NORM_IGNOREWIDTH ;	/* 大文字と小文字、全角と半角を区別しない */
	int			len, pos, found = 0 ;

	if( text == NULL ) return -1 ;
	len = lstrlen( text ) ;
	if( to < 0 || to > len ) to = len ;
	if( from < 0 ) from = 0 ;
	if( from >= to ) return -1 ;
	pos = FindNLSStringEx( LOCALE_NAME_USER_DEFAULT, flags, text + from, to - from, p->szQuery, -1, &found, NULL, NULL, 0 ) ;
	if( pos < 0 || found <= 0 ) return -1 ;
	*pLen = found ;
	return from + pos ;
}

/* 表示中のページの選択範囲の次（bUp なら前）から全ページを順に探し、見つかれば ShowMatch で表示する。
   最後のページまで探したら先頭のページへ戻って続け、表示中のページの残りまで探す。
   見つからなければメッセージを出して FALSE を返す。検索語が空のときは、何もせずに FALSE を返す */
static BOOL SearchRun( HWND hwnd, SEARCHPARAM *p, BOOL bUp )
{
	int		count, cur, selStart, selEnd, i, page, pos, len = 0 ;
	WCHAR	msg[ 1024 ] ;		/* wsprintf の上限 */

	if( p->szQuery[ 0 ] == L'\0' ) return FALSE ;
	count = p->GetPageCount() ;
	cur = -1 ;
	selStart = selEnd = 0 ;
	if( count > 0 ) p->GetCurrent( &cur, &selStart, &selEnd ) ;
	if( cur < 0 || cur >= count )
	{
		cur = 0 ;
		selStart = selEnd = 0 ;
	}
	for( i = 0 ; i <= count && count > 0 ; i ++ )
	{
		page = bUp ? ( cur - i % count + count ) % count : ( cur + i ) % count ;
		if( i == 0 )			/* 表示中のページの、選択範囲より後ろ（前） */
			pos = bUp ? SearchInPage( p, page, 0, selStart, TRUE, &len ) : SearchInPage( p, page, selEnd, -1, FALSE, &len ) ;
		else if( i == count )	/* 一周して戻ってきた、表示中のページの残り */
			pos = bUp ? SearchInPage( p, page, selStart, -1, TRUE, &len ) : SearchInPage( p, page, 0, selEnd, FALSE, &len ) ;
		else
			pos = SearchInPage( p, page, 0, -1, bUp, &len ) ;
		if( pos >= 0 )
		{
			p->ShowMatch( page, pos, len ) ;
			return TRUE ;
		}
	}
	wsprintf( msg, LangStr( IDS_MSG_NOTFOUND ), p->szQuery ) ;
	MessageBox( hwnd, msg, L"EvMEMO", MB_OK | MB_ICONINFORMATION ) ;
	return FALSE ;
}

static SEARCHPARAM	*pSearchParam ;
static BOOL			bSearchFound ;

/* ダイアログの検索語を SEARCHPARAM へ書き戻す（閉じたあとの F3 でも同じ語で探すため） */
static void SearchReadDialog( HWND hDlg )
{
	GetDlgItemText( hDlg, IDC_SEARCH_TEXT, pSearchParam->szQuery, SEARCH_QUERY_MAX ) ;
}

/* ダイアログを EvMEMO のウィンドウのすぐ下（入らなければすぐ上）に置き、本文を隠さないようにする */
static void SearchPlaceDialog( HWND hDlg )
{
	HWND		owner = GetWindow( hDlg, GW_OWNER ) ;
	RECT		ro, rd ;
	MONITORINFO	mi ;
	int			w, h, x, y ;

	if( owner == NULL ) return ;
	GetWindowRect( owner, &ro ) ;
	GetWindowRect( hDlg, &rd ) ;
	w = rd.right - rd.left ;
	h = rd.bottom - rd.top ;
	mi.cbSize = sizeof( mi ) ;
	if( !GetMonitorInfo( MonitorFromWindow( owner, MONITOR_DEFAULTTONEAREST ), &mi ) ) return ;
	x = ro.left ;
	if( x + w > mi.rcWork.right ) x = mi.rcWork.right - w ;
	if( x < mi.rcWork.left ) x = mi.rcWork.left ;
	if( ro.bottom + h <= mi.rcWork.bottom )	y = ro.bottom ;
	else if( ro.top - h >= mi.rcWork.top )	y = ro.top - h ;
	else return ;							/* どちらにも入らなければ既定の位置（EvMEMO の中央）のまま */
	SetWindowPos( hDlg, NULL, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE ) ;
}

static void SearchEnableButtons( HWND hDlg )
{
	BOOL	b = GetWindowTextLength( GetDlgItem( hDlg, IDC_SEARCH_TEXT ) ) > 0 ;
	EnableWindow( GetDlgItem( hDlg, IDOK ), b ) ;
	EnableWindow( GetDlgItem( hDlg, IDC_SEARCH_PREV ), b ) ;
}

INT_PTR CALLBACK SearchProc( HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam )
{
	switch( uMsg )
	{
		case WM_INITDIALOG :
			SendDlgItemMessage( hDlg, IDC_SEARCH_TEXT, EM_LIMITTEXT, SEARCH_QUERY_MAX - 1, 0L ) ;
			SetDlgItemText( hDlg, IDC_SEARCH_TEXT, pSearchParam->szQuery ) ;
			SendDlgItemMessage( hDlg, IDC_SEARCH_TEXT, EM_SETSEL, 0, -1 ) ;
			SearchEnableButtons( hDlg ) ;
			SearchPlaceDialog( hDlg ) ;
			return TRUE ;		/* 検索語の入力欄（最初のタブストップ）にフォーカス */

		case WM_COMMAND :
			switch( LOWORD( wParam ) )
			{
				case IDOK :				/* 次を検索（Enter） */
				case IDC_SEARCH_PREV :	/* 前を検索 */
					SearchReadDialog( hDlg ) ;
					if( SearchRun( hDlg, pSearchParam, LOWORD( wParam ) == IDC_SEARCH_PREV ) ) bSearchFound = TRUE ;
					return TRUE ;
				case IDCANCEL :			/* 閉じる・Esc */
					SearchReadDialog( hDlg ) ;
					EndDialog( hDlg, bSearchFound ) ;
					return TRUE ;
				case IDC_SEARCH_TEXT :
					if( HIWORD( wParam ) == EN_CHANGE ) SearchEnableButtons( hDlg ) ;
					return TRUE ;
			}
			break ;
	}
	return FALSE ;
}

/* 検索ダイアログ（モーダル）。1 回でも見つかれば TRUE */
BOOL WINAPI DialogSearch( HWND hwnd, SEARCHPARAM *pSearch )
{
	pSearchParam = pSearch ;
	bSearchFound = FALSE ;
	LangDialogBox( IDD_SEARCH, hwnd, SearchProc ) ;
	return bSearchFound ;
}

/* ダイアログを出さずに、前回の条件で次（bUp なら前）を探す（F3 / Shift+F3） */
BOOL WINAPI SearchNext( HWND hwnd, SEARCHPARAM *pSearch, BOOL bUp )
{
	return SearchRun( hwnd, pSearch, bUp ) ;
}
