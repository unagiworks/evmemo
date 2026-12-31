/* main program */
#define	STRICT
#include	<windows.h>
#include	<windowsx.h>
#include	<commctrl.h>
#include	"evmemo.h"
#include	"initialize.h"
#include	"taskbar.h"
#include	"hotkey.h"
#include	"edit.h"
#include	"mdinput.h"
#include	"url.h"
#include	"data.h"
#include	"card.h"
#include	"file.h"
#include	"status.h"
#include	"misc.h"
#include	"resource.h"

#define		DRAGLATECOUNT	8
#define		SLIDELATECOUNT	1
#define		SLIDEAREASIZE	2



static int TabMenu( HWND, int hitindex ) ;
static int SendMenu( HWND hwnd ) ;
static int WindowEasyMove( HWND, int ) ;

/* 検索の条件（前回の検索語）。ダイアログと照合は EVMEMO.DLL、ページの受け渡しは card.c */
static SEARCHPARAM	SearchParam = { L"", CardSearchPageCount, CardSearchGetCurrent, CardSearchGetPageText, CardSearchShowMatch } ;

typedef BOOL (WINAPI *fnDialogAbout)( HWND ) ;
typedef BOOL (WINAPI *fnDialogSetting)( HWND, DIALOGSETTINGS * ) ;
typedef BOOL (WINAPI *fnDialogSearch)( HWND, SEARCHPARAM * ) ;
typedef BOOL (WINAPI *fnSearchNext)( HWND, SEARCHPARAM *, BOOL ) ;

/* cmd : IDA_FIND（Ctrl+F、ダイアログ） / IDA_FINDNEXT（F3） / IDA_FINDPREV（Shift+F3） */
static BOOL DoSearch( HWND hwnd, int cmd )
{
	HINSTANCE	hLib ;
	BOOL		found = FALSE ;

	CardStoreContents() ;		/* 表示中のページの本文も検索の対象にする */
	if( SearchParam.szQuery[ 0 ] == L'\0' ) cmd = IDA_FIND ;		/* まだ何も探していなければダイアログを出す */
	if( cmd == IDA_FIND ) CardGetSelectedText( SearchParam.szQuery, SEARCH_QUERY_MAX ) ;	/* 選択中の文字列を初期値に */
	hLib = LoadEvDll() ;
	if( hLib == NULL ) return FALSE ;
	if( cmd == IDA_FIND )
	{
		fnDialogSearch fp = (fnDialogSearch)GetProcAddress( hLib, (LPCSTR)4 ) ;		/* DialogSearch */
		if( fp ) found = (*fp)( hwnd, &SearchParam ) ;
	} else
	{
		fnSearchNext fp = (fnSearchNext)GetProcAddress( hLib, (LPCSTR)5 ) ;			/* SearchNext */
		if( fp ) found = (*fp)( hwnd, &SearchParam, cmd == IDA_FINDPREV ) ;
	}
	FreeLibrary( hLib ) ;
	if( found ) SetFocus( hwnd_Edit ) ;		/* 見つかった場所でそのまま書けるように */
	return found ;
}

static int MenuSwitch( HWND hwnd, WPARAM wParam )
{
	CardEditIndexTitle( CANCEL, 0 ) ;
	switch( LOWORD( wParam ) )
	{
		case IDA_INDEXNEXT :
			CardSelectNextIndex() ;
			break ;
		case IDA_INDEXPREV :
			CardSelectPrevIndex() ;
			break ;
		case IDA_PAGENEXT :
			CardSelectNextPage() ;
			break ;
		case IDA_PAGEPREV :
			CardSelectPrevPage() ;
			break ;
		case IDA_EASYMOVEUP :
		case IDA_EASYMOVEDOWN :
		case IDA_EASYMOVELEFT :
		case IDA_EASYMOVERIGHT :
			WindowEasyMove( hwnd, LOWORD( wParam ) ) ;
			break ;
		case IDA_HELP :
			DoHelp( hwnd ) ;
			break ;
		case IDA_SENDTO :
			SendMenu( hwnd ) ;
			break ;
		case IDA_CHECKTOGGLE :		/* Ctrl+Enter */
			/* キャレットがチェックボックス行にあればチェックを切り替え、それ以外の行は "- [ ] " を付けてチェックボックスにする */
			/* （1.x ではこのキーで折り返しモードを切り替えていたが、2.00 で廃止。折り返しはアイコンのクリックで切り替える） */
			if( pSettings->bMarkdownInput && GetFocus() == hwnd_Edit ) MdInputToggleCheckbox( hwnd_Edit ) ;
			break ;
		case IDA_OPENURL :		/* Alt+Enter */
			/* キャレット位置の URL を開く。URL の上でなければ何もしない */
			if( GetFocus() == hwnd_Edit ) UrlOpenAtCaret( hwnd_Edit ) ;
			break ;
		case IDA_PROP :
			{
				HINSTANCE	hLib ;
				hLib = LoadEvDll() ;
				if( hLib )
				{
					DIALOGSETTINGS	dialogsave = *pSettings ;
					fnDialogSetting	fpDialogSetting = (fnDialogSetting)GetProcAddress( hLib, (LPCSTR)3 ) ;		/* DialogSetting */
					HotKeyUnregist( hwnd ) ;
					SetWindowPos( hwnd, HWND_NOTOPMOST, -1, -1, -1, -1, SWP_NOMOVE|SWP_NOSIZE ) ;	
					if( fpDialogSetting ) if( (*fpDialogSetting)( hwnd, (DIALOGSETTINGS *)pSettings ) == TRUE )		/* Execute Dialog */
					{
						SetFontSize( pSettings->FontSize ) ;
						EditSetTabWidth() ;
						if( pSettings->bIconNotExist != dialogsave.bIconNotExist )
						{
							if( pSettings->bIconNotExist == FALSE )
							{
								TaskBarAdd( hwnd ) ;
							} else
							{
								TaskBarDelete( hwnd ) ;
							}
						}
					}
					SetWindowPos( hwnd, pSettings->nAlwayTop ? HWND_TOPMOST : HWND_NOTOPMOST, -1, -1, -1, -1, SWP_NOMOVE|SWP_NOSIZE ) ;
					ApplyTransparency( hwnd, GetActiveWindow() == hwnd ) ;
					HotKeyRegist( hwnd ) ;
					FreeLibrary( hLib ) ;
				}
			}
			break ;

		case IDA_FIND :			/* Ctrl+F */
		case IDA_FINDNEXT :		/* F3 */
		case IDA_FINDPREV :		/* Shift+F3 */
			DoSearch( hwnd, LOWORD( wParam ) ) ;
			break ;

		case IDA_FONTSIZE :		/* Ctrl++（JIS 配列では Ctrl+; でも可）。1.x の F3 / Shift+F3 は検索に移した */
			SetFontSize( FONT_INC ) ;
			break ;

		case IDA_FONTSIZEREV :
			SetFontSize( FONT_DEC ) ;
			break ;

		case IDC_UNAGIWORKS :
			if( HIWORD( wParam ) != STN_DBLCLK ) break ;
		case IDM_ABOUT :
			{
				HINSTANCE	hLib ;
				EvComInit() ;		/* ダイアログ内のリンク（ShellExecute）のため */
				hLib = LoadEvDll() ;
				if( hLib )
				{
					fnDialogAbout	fpDialogAbout = (fnDialogAbout)GetProcAddress( hLib, (LPCSTR)2 ) ;		/* DialogAbout */
					if( fpDialogAbout ) (*fpDialogAbout)( hwnd ) ;					/* Execute */
					FreeLibrary( hLib ) ;
				}
			}
			//			DialogAbout( hwnd ) ;
			break ;
		case IDM_ALWAYTOP :
			pSettings->nAlwayTop = !(pSettings->nAlwayTop) ;
			break ;
		case IDM_EXIT :
			if( pSettings->bNoStayMode == FALSE )
			{
				if( MessageBox( hwnd, LangStr( IDS_MSG_QUIT ), L"EvMEMO", MB_YESNO|MB_DEFBUTTON2|MB_APPLMODAL|MB_ICONINFORMATION ) != IDYES ) break ;
			}
			QuitEvmemo( hwnd ) ;		/* 保存に失敗して「キャンセル」を選んだら終了しない */
			break ;
		case IDM_HELP :
			DoHelp( hwnd ) ;
			break ;
		default :
			return FALSE ;
	}
	return TRUE ;
}

/*---------------------
ウィンドウ内のコントロールを配置し直す
WM_SIZE と WM_DPICHANGED の両方から呼ぶ。WM_DPICHANGED の lParam は矩形へのポインタで
幅・高さではないため、大きさは lParam ではなく実際のクライアント領域から取る
  ---------------------*/
int ResizeWindow(HWND hwnd)
{
	RECT	clientrect, statusrect, comborect, tabrect;
	HDWP	hdwp;
	int		cx, cy;
	int		rowtop, rowheight, combotop, buttontop, edittop, logotop;

	GetClientRect(hwnd, &clientrect);
	cx = clientrect.right;
	cy = clientrect.bottom;

	/* ステータスバーを先に今のフォントと親の大きさへ合わせてから、その高さを使う */
	SendMessage(hwnd_StatusBar, WM_SIZE, 0, 0L);
	GetClientRect(hwnd_StatusBar, &statusrect);

	/* タイトル欄の行：タイトル欄（コンボボックス）の高さはフォントから決まるので、実際の高さを読み、
	   ボタンはその上下の中央に、本文はその下に置く。行の上端はタブより下にする */
	TabCtrl_SetPadding(hwnd_TabCtrl, DPI(6), DPI(3));
	GetWindowRect(hwnd_ComboBox, &comborect);		/* CBS_DROPDOWN では、一覧を閉じたときの高さ */
	rowheight = max(comborect.bottom - comborect.top, DPI(20));
	rowtop = DPI(24);
	logotop = DPI(-15);
	if (TabCtrl_GetItemRect(hwnd_TabCtrl, 0, &tabrect))
	{
		if (tabrect.bottom > rowtop) rowtop = tabrect.bottom;
		/* 右上のロゴは、絵をタブの見出しの上下の中央に置く。ロゴのアイコンは絵が下半分にしかないので、
		   絵の中心（アイコンの上から 3/4）を見出しの中心にそろえる。
		   下端からの固定の距離でそろえると、高い DPI ほど絵が上に寄って見える */
		logotop = (tabrect.top + tabrect.bottom) / 2 - DPI(32) * 3 / 4;
	}
	combotop  = rowtop + (rowheight - (comborect.bottom - comborect.top)) / 2;
	buttontop = rowtop + (rowheight - DPI(20)) / 2;
	edittop   = rowtop + rowheight + DPI(4);

	hdwp = BeginDeferWindowPos(10);

	hdwp = DeferWindowPos(hdwp, hwnd_StatusBar, NULL, 0, clientrect.bottom - statusrect.bottom, cx, cy,
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_Button_Wrap, NULL, cx - DPI(20 + 17), clientrect.bottom - statusrect.bottom + DPI(2),
		DPI(20), statusrect.bottom - DPI(2),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_TabCtrl, NULL, 0, 0,
		cx, cy - statusrect.bottom,
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_ComboBox, NULL, DPI(EvMEMO_LEFTBLANK), combotop,
		cx - DPI(50 + 25 + 25 + 25 + 8), DPI(300),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_Button_New, NULL, cx - DPI(50 + 25 + 25 + 25), buttontop,
		DPI(20), DPI(20),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_Button_Delete, NULL, cx - DPI(50 + 25 + 25), buttontop,
		DPI(20), DPI(20),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_Button_Search, NULL, cx - DPI(50 + 25), buttontop,
		DPI(20), DPI(20),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_Button_Sendto, NULL, cx - DPI(50), buttontop,
		DPI(20), DPI(20),
		SWP_NOACTIVATE | SWP_NOZORDER);

	hdwp = DeferWindowPos(hdwp, hwnd_SpinButton, NULL, cx - DPI(50 - 25), buttontop,
		DPI(20), DPI(20),
		SWP_NOACTIVATE | SWP_NOZORDER /*| SWP_NOSIZE */);

	/* 大きさも指定する（CV6 の STATIC は STM_SETICON で大きさを変えないので、DPI が変わると 32×32 のまま残る） */
	hdwp = DeferWindowPos(hdwp, hwnd_UnagiWorks, NULL, cx - DPI(33), logotop,
		DPI(32), DPI(32),
		SWP_NOACTIVATE | SWP_NOZORDER);

	/**
	hdwp = DeferWindowPos(hdwp, hwnd_Edit, NULL, DPI(EvMEMO_LEFTBLANK), DPI(EvMEMO_TOPBLANK),
		cx - 7, cy - DPI(EvMEMO_TOPBLANK) - 4 - statusrect.bottom,
		SWP_NOACTIVATE | SWP_NOZORDER);
	/**/

	EndDeferWindowPos(hdwp);
	CardClearTitleSel();	/* 大きさが変わるとコンボボックスがタイトルの文字を全選択するため */

	/**/
	SetWindowPos(hwnd_Edit, NULL, DPI(EvMEMO_LEFTBLANK), edittop,
		cx - 7, cy - edittop - statusrect.bottom,
		SWP_NOACTIVATE | SWP_NOZORDER);
	/**/

	ResizeStatusBar();

	LogoRemove();
	return 0;
}

LRESULT CALLBACK	WindowFunc( HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam )
{
	NMHDR			*nmptr ;
	static int		tabclickdown = -1 ;
	static int		dragcounter  = 0 ;
	static int		slidecounter = 0 ;
	static int		tabselold    = -1 ;
	static UINT		s_uTaskbarRestart;

	switch( message )
	{
		case WM_CREATE :
			iDpi = GetWindowDpi( hwnd );	/* 作られたディスプレイの DPI（別の DPI のディスプレイに作られても WM_DPICHANGED は来ない） */
//			SetProp(hwnd, "PROP_ISOLATION", (HANDLE)TRUE);
			hwnd_BaseWindow = hwnd ;
			InitIcons(hwnd);
			InitWindowObject( hwnd ) ;
			CardInit() ;
			HotKeyRegist( hwnd ) ;
			/* 設定で後からアイコンを有効にした場合にも受け取れるよう、起動時の設定に関わらず登録する */
			s_uTaskbarRestart = RegisterWindowMessage(TEXT("TaskbarCreated"));
			if (pSettings->bIconNotExist == FALSE) {
				if (! TaskBarAdd(hwnd) ) {
					MessageBox(NULL, LangStr( IDS_ERR_TRAYICON ), L"EvMEMO Error", MB_TASKMODAL | MB_OK | MB_SETFOREGROUND | MB_ICONEXCLAMATION);
					PostQuitMessage(0);
				}
			}
			break ;

		case WM_QUERYENDSESSION :
			return TRUE ;

		case WM_ENDSESSION :
			if( wParam == FALSE ) break ;
			ShutdownBlockReasonCreate(hwnd, L"Saving EvMEMO data...");
			CardStoreContents() ;
			FileSave(hwnd);
			ShutdownBlockReasonDestroy(hwnd);
			break ;
		case WM_CLOSE :
			/* taskkill（/F なし）やほかのアプリから閉じられたとき。DefWindowProc に渡すと保存せずに破棄されるので、
			   常駐する設定でも保存して終了する（× ボタンや Alt+F4 は WM_SYSCOMMAND の SC_CLOSE で受けている） */
			QuitEvmemo( hwnd ) ;
			break ;

		case WM_DESTROY :	/* End of Process */
			CleanUpMisc( hwnd ) ;
			PostQuitMessage( 0 ) ;
			break ;

		case WM_ACTIVATE :
			ApplyTransparency( hwnd, LOWORD( wParam ) != WA_INACTIVE ) ;
			if( pSettings->bIMEcontrol == TRUE )
			{
				HIMC	hIMC = ImmGetContext( hwnd ) ;
				if( hIMC )
				{
					BOOL	bOpen = ImmGetOpenStatus( hIMC ) ;
					if( LOWORD( wParam ) == WA_INACTIVE )
					{
						if( bOpen )
						{
							ImmSetOpenStatus( hIMC, FALSE ) ;
						}
					} else
					{
						if( !bOpen )
						{
							ImmSetOpenStatus( hIMC, TRUE ) ;
						}
					}
					ImmReleaseContext( hwnd, hIMC ) ;
				}
			}
			if( hCurrentWnd ) SetFocus( hCurrentWnd ) ;		// for QTClip
			break ;

		case WM_DPICHANGED:
			iDpi = LOWORD(wParam);

			DestroyIcons();
			InitIcons(hwnd);

			{
				/* 新しいフォントを作って各部品に設定してから、古いフォントを解放する */
				HFONT	hOldFont = hfont ;
				hfont = CreateFont( -DPI(12), 0, 0, 0, FW_NORMAL,
					0, 0, 0, DEFAULT_CHARSET,
					OUT_DEFAULT_PRECIS,
					CLIP_DEFAULT_PRECIS,
					DEFAULT_QUALITY,
					DEFAULT_PITCH,
					LangStr( IDS_FONT_UI ));

				SendMessage(hwnd_TabCtrl, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE);
				SendMessage(hwnd_ComboBox, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE);
				SendMessage(hwnd_StatusBar, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE);
				SendMessage(hwnd_IndexEdit, WM_SETFONT, (WPARAM)hfont, (LPARAM)TRUE);
				if (hOldFont) DeleteObject(hOldFont);
			}

			SetEditFont();
			SetIcons();

#if 1
			{
				RECT* const prcNewWindow = (RECT*)lParam;
				SetWindowPos(hwnd,
					NULL,
					prcNewWindow->left,
					prcNewWindow->top,
					prcNewWindow->right - prcNewWindow->left,
					prcNewWindow->bottom - prcNewWindow->top,
					SWP_NOZORDER | SWP_NOACTIVATE);
//				RECT rc;
//				GetWindowRect(hwnd, &rc);
//				SetWindowPos(hwnd, NULL, DPI(rc.left), DPI(rc.top), DPI(rc.right), DPI(rc.bottom), SWP_NOZORDER);
			}
#endif
			/* 大きさが変わらず WM_SIZE が来ない場合もあるので、新しい DPI で必ず配置し直す */
			ResizeWindow(hwnd);
			RedrawWindow(hwnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
			break;
		case WM_SIZE :
			ResizeWindow(hwnd);
			break ;
		case WM_KEYDOWN :
			switch( wParam )
			{
				case VK_ESCAPE :
					if( pSettings->bEscClose == TRUE )
					{
						EndOfEvmemo( hwnd ) ;
					} else
					{
						SetFocus( hwnd_TabCtrl ) ;
					}
					break ;
				case VK_RETURN :
					SetFocus( hwnd_Edit ) ;
					break ;
				case VK_INSERT :
					CardNewPage( NULL ) ;
					break ;
				default :
					return DefWindowProc( hwnd, message, wParam, lParam ) ;
			}
			break ;

		case WM_HOTKEY :
			if( wParam == HotKeyAtom )
			{
				HotKeyFunc(hwnd_BaseWindow) ;
			}
			break ;

		case WM_TASKTRAY :
			switch( lParam )
			{
			case WM_LBUTTONDOWN :
			// case WM_LBUTTONDBLCLK :
				SetForegroundWindow(hwnd);
				CardEditIndexTitle( CANCEL, 0 ) ;
				HotKeyFunc(hwnd_BaseWindow) ;
				break ;
			case WM_RBUTTONDOWN :
				SetForegroundWindow(hwnd);
				// case WM_RBUTTONDBLCLK :
				CardEditIndexTitle( CANCEL, 0 ) ;
				TaskBarClick( hwnd, wParam, lParam ) ;
				break ;
			}
			break ;

		case WM_SYSCOMMAND:
			if( ( wParam & 0xFFF0 ) == SC_CLOSE )		/* 下位 4 ビットはシステムが使う */
			{
				EndOfEvmemo( hwnd ) ;
				return FALSE ;
			}else
			{
				/* ホットキーのあとに Alt キーだけ離したときにメニューに入らないよう止める（ホット時のALTキー残留回避）。
				   Alt+Space（lParam が ' '）はシステムメニューを開けるよう DefWindowProc に渡す */
				if( ( wParam & 0xFFF0 ) == SC_KEYMENU && lParam != ' ' )
				{
					return TRUE ;
				}
			}
			if( MenuSwitch( hwnd, LOWORD( wParam ) ) == FALSE )
			{
				return DefWindowProc( hwnd, message, wParam, lParam ) ;
			}
			break ;

		case WM_COMMAND :				// IDのチェックをサボっているので複数のコンボボックスは使う場合は注意されたし。
			if( MenuSwitch( hwnd, wParam ) == FALSE )
			{
				switch( GET_WM_COMMAND_CMD( wParam, lParam ) )
				{
					case CBN_DROPDOWN :
						CardStoreContents() ;
						break ;
					case CBN_SELCHANGE :
					{
						int cbcur = (int)SendMessage( hwnd_ComboBox, CB_GETCURSEL, 0, 0L ) ;
						if( cbcur != CB_ERR )
						{
							if( HIBYTE( GetAsyncKeyState( VK_CONTROL ) ) != 0 )
							{
								CardMovePage( cbcur, -1 ) ;
							} else 
							{
								CardSelectPage( cbcur ) ;
							}
						}
						break ;
					}
					case CBN_SELENDOK :
					{
						int cbcur = (int)SendMessage( hwnd_ComboBox, CB_GETCURSEL, 0, 0L ) ;
						if( cbcur != CB_ERR )
						{
							CardSelectPage( cbcur ) ;
						}
						SetFocus( hwnd_Edit ) ;
						break ;
					}
					case BN_CLICKED :
						switch( LOWORD( wParam ) )
						{
						case IDC_NEWBUTTON :
							CardNewPage( NULL ) ;
							break ;
						case IDC_DELETEBUTTON :
							CardDeletePage( hwnd ) ;
							break ;
						case IDC_SEARCHBUTTON :
							DoSearch( hwnd, IDA_FIND ) ;		/* Ctrl+F と同じ */
							break ;
						case IDC_SENDTOBUTTON :
							SendMenu( hwnd ) ;
							break ;
						case IDC_WRAPBUTTON :
							CardStoreContents() ;
							EditReCreate( !nWrapFlug ) ;
							break ;
						}
						break ;
				}
			}
			break ;

		case WM_NOTIFY :
			nmptr = (LPNMHDR) lParam ;
			switch( nmptr->code )
			{
				case TCN_SELCHANGING :
					CardEditIndexTitle( CANCEL, 0 ) ;
					SendMessage( hwnd_ComboBox, CB_SHOWDROPDOWN, FALSE, 0L ) ;
					tabselold = TabCtrl_GetCurSel( (HWND)nmptr->hwndFrom ) ;
					return FALSE ;
				case TCN_SELCHANGE :
					CardStoreContents() ;
					if( HIBYTE( GetAsyncKeyState( VK_CONTROL ) ) != 0 && tabselold >= 0 )
					{
						CardMoveIndex( TabCtrl_GetCurSel((HWND)nmptr->hwndFrom ), tabselold ) ;
						tabselold = -1 ;
					} else
					{
						CardSelectIndex( TabCtrl_GetCurSel( (HWND)nmptr->hwndFrom ) ) ;
					}
					break ;
				case TCN_KEYDOWN :
				{
					int tabselect = TabCtrl_GetCurSel( hwnd_TabCtrl ) ;
					switch( ((TC_KEYDOWN*)lParam)->wVKey )
					{
						case VK_ESCAPE :
							if( pSettings->bEscClose == TRUE )
							{
								EndOfEvmemo( hwnd ) ;
							}
							break ;
						case VK_RETURN :
							SendMessage( hwnd_ComboBox, CB_SHOWDROPDOWN, FALSE, 0L ) ;
							SetFocus( hwnd_Edit ) ;
							break ;
						case VK_TAB :
							if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
							{
								SetFocus( hwnd_ComboBox ) ;
							}
							break ;
						case VK_INSERT :
							SendMessage( hwnd_ComboBox, CB_SHOWDROPDOWN, FALSE, 0L ) ;
							if( HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
							{
								CardNewPage( NULL ) ;
							}else
							{
								int newselect = CardNewIndex( tabselect, NULL ) ;
								CardEditIndexTitle( START, newselect ) ;
							}
							break ;
						case VK_DELETE :
							if( SendMessage( hwnd_ComboBox, CB_GETDROPPEDSTATE, 0, 0L ) == TRUE || HIBYTE( GetAsyncKeyState( VK_SHIFT ) ) == 0 )
							{
								CardDeletePage( hwnd ) ;
							}else
							{
								CardDeleteIndex( hwnd, tabselect ) ;
							}
							break ;
						case VK_F2 :
							CardEditIndexTitle( START, tabselect ) ;
							break ;
						default :
							SendMessage( hwnd_ComboBox, WM_KEYDOWN, ((TC_KEYDOWN*)lParam)->wVKey, ((TC_KEYDOWN*)lParam)->flags ) ;
							SendMessage( hwnd_ComboBox, WM_KEYUP, ((TC_KEYDOWN*)lParam)->wVKey, ((TC_KEYDOWN*)lParam)->flags ) ;
							break ;
					}
					break ;
				}
				case UDN_DELTAPOS :
					CardEditIndexTitle( CANCEL, 0 ) ;			// TabControlのスピンボタンでもキャンセルするように
					if( nmptr->idFrom == IDC_SPINMOVEPAGE )
					{
						int cbcur = (int)SendMessage( hwnd_ComboBox, CB_GETCURSEL, 0, 0L ) - ((NM_UPDOWN*)lParam)->iDelta ;
						if( cbcur != CB_ERR )
						{
							CardMovePage( cbcur, -1 ) ;
						}
					}
					break ;
			}
			break ;
			
		case WM_PARENTNOTIFY :
		{
			int				hitindex ;
			TC_HITTESTINFO	tchit ;
			tchit.pt.x = LOWORD( lParam ) ;
			tchit.pt.y = HIWORD( lParam ) ;
			hitindex = TabCtrl_HitTest( hwnd_TabCtrl, &tchit ) ;

			if( LOWORD( wParam ) == WM_LBUTTONDOWN )
			{
				if( hitindex != -1 && tchit.flags != TCHT_NOWHERE )
				{
					tabclickdown = hitindex ;
					dragcounter = DRAGLATECOUNT ;
					slidecounter = SLIDELATECOUNT ;
					SetCapture( hwnd ) ;
					break ;
				}
			}
			break ;
		}

		case WM_CONTEXTMENU :
		{
			int				hitindex ;
			TC_HITTESTINFO	tchit ;
			RECT	tabrect ;
			POINT	pt ;

			if( lParam == -1 ) break ;		/* キーボード（Shift+F10 など）からのときは、これまでどおり何もしない */
			CardEditIndexTitle( CANCEL, 0 ) ;
			CardStoreContents() ;
			/* 左や上のディスプレイでは座標が負になるので、符号付きで取り出す */
			pt.x = GET_X_LPARAM( lParam ) ;
			pt.y = GET_Y_LPARAM( lParam ) ;
			ScreenToClient( hwnd, &pt ) ;
			{
				RECT	rcClient ;
				GetClientRect( hwnd, &rcClient ) ;
				if( ! PtInRect( &rcClient, pt ) )		/* タイトルバーなどクライアント領域の外では、システムメニューを出す */
				{
					return DefWindowProc( hwnd, message, wParam, lParam ) ;
				}
			}
			tchit.pt.x = pt.x ;
			tchit.pt.y = pt.y ;
			hitindex = TabCtrl_HitTest( hwnd_TabCtrl, &tchit ) ;
			if( hitindex >= 0 )
			{
				TabCtrl_SetCurSel( hwnd_TabCtrl, hitindex ) ;
				CardSelectIndex( hitindex ) ;
			}
			TabCtrl_GetItemRect( hwnd_TabCtrl, 0, &tabrect ) ;
			if( pt.y < tabrect.bottom )
			{
				TabMenu( hwnd, hitindex ) ;
			}
			break ;
		}

		case WM_LBUTTONUP :
			if( tabclickdown >= 0 )
			{
				int				hitindex ;
				TC_HITTESTINFO	tchit ;
				tchit.pt.x = LOWORD( lParam ) ;
				tchit.pt.y = HIWORD( lParam ) ;
				hitindex = TabCtrl_HitTest( hwnd_TabCtrl, &tchit ) ;
				SetCursor( NULL ) ;
				ReleaseCapture() ;
				if( hitindex != -1 && tchit.flags != TCHT_NOWHERE )			// 本当はこういう判断はいけない(not TCHT_NOWHERE)
				{
					CardMoveIndex( hitindex, tabclickdown ) ;
				}
				tabclickdown = -1 ;
				break ;
			}
			break ;
		
		case WM_MOUSEMOVE :
			if( tabclickdown >= 0 )
			{
				if( dragcounter > 0 )
				{
					dragcounter -- ;
					if( dragcounter == 0 ) SetCursor( hCursor_MovePointer ) ;
					break ;
				}
				if( -- slidecounter <= 0 )
				{
					RECT	rect ;
					GetClientRect( hwnd, &rect ) ;
					/* (WORD)->(short)へのキャスト。shortって16bit保証だっけか？ */
					if( (short)(LOWORD( lParam )) < SLIDEAREASIZE ) SendMessage( hwnd_TabCtrl, WM_KEYDOWN, VK_LEFT, 0L ) ;
					else if( (short)(LOWORD( lParam )) > rect.right-SLIDEAREASIZE ) SendMessage( hwnd_TabCtrl, WM_KEYDOWN, VK_RIGHT, 0L ) ;
					slidecounter = SLIDELATECOUNT ;
				}
			}
//			DefWindowProc( hwnd, message, wParam, lParam ) ;
			break ;

		default :
			if (s_uTaskbarRestart != 0 && message == s_uTaskbarRestart) {		// Taskbar Creation Notification
				if (pSettings->bIconNotExist == FALSE) {
					TaskBarAdd(hwnd);
				}
				break;
			}
			return DefWindowProc( hwnd, message, wParam, lParam ) ;
	}
	return 0 ;		// 戻り値はメッセージに応じて正しく設定すること
}

static int TabMenu( HWND hwnd, int hitindex )
{
	HMENU	hmenu = CreatePopupMenu() ;
	POINT	pt ;
	int		delmenu_flg = TRUE ;
	int		newselect ;
	if( TabCtrl_GetItemCount( hwnd_TabCtrl ) <= 1 ||  hitindex == -1 ) delmenu_flg = FALSE ;
	GetCursorPos( &pt ) ;
	AppendMenu( hmenu, MFT_STRING, IDM_INDEXNEW, LangStr( IDS_MENU_INDEXNEW ) ) ;
	AppendMenu( hmenu, delmenu_flg == FALSE ? MFT_STRING|MFS_GRAYED : MFT_STRING, IDM_INDEXDELETE, LangStr( IDS_MENU_INDEXDELETE ) ) ;
	AppendMenu( hmenu, hitindex == -1 ? MFT_STRING|MFS_GRAYED : MFT_STRING, IDM_INDEXRENAME, LangStr( IDS_MENU_INDEXRENAME ) ) ;
	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	AppendMenu( hmenu, hitindex == -1 ? MFT_STRING|MFS_GRAYED : MFT_STRING, IDM_NEWPAGE, LangStr( IDS_MENU_NEWPAGE ) ) ;
	AppendMenu( hmenu, ( hitindex == -1 || CardGetPageMaxNum() == 0 ) ? MFT_STRING|MFS_GRAYED : MFT_STRING, IDM_DELETEPAGE, LangStr( IDS_MENU_DELETEPAGE ) ) ;

	switch( TrackPopupMenuEx( hmenu, TPM_RIGHTBUTTON|TPM_TOPALIGN|TPM_LEFTALIGN|TPM_RETURNCMD, pt.x, pt.y, hwnd_TabCtrl, NULL ) )
	{
	case IDM_INDEXNEW :
		if( hitindex == -1 ) hitindex = TabCtrl_GetItemCount( hwnd_TabCtrl ) ;
		newselect = CardNewIndex( hitindex, NULL ) ;
		CardEditIndexTitle( START, newselect ) ;
		break ;
	case IDM_NEWPAGE :
		CardNewPage( NULL ) ;
		break ;
	case IDM_DELETEPAGE :
		CardDeletePage( hwnd ) ;
		break ;
	case IDM_INDEXDELETE :
		CardDeleteIndex( hwnd, hitindex ) ;
		break ;
	case IDM_INDEXRENAME :
		CardEditIndexTitle( START, hitindex ) ;
		break ;
	}
	DestroyMenu( hmenu ) ;
	return 0 ;
}

static int SendMenu( HWND hwnd )
{
	HMENU	hmenu = CreatePopupMenu() ;
	POINT	pt ;
	int		ci, selindex ;
	IndexStruct	*index ;

	CardStoreContents() ;
	GetCursorPos( &pt ) ;
//	AppendMenu( hmenu, MFT_STRING, 0, "送る" ) ;
//	AppendMenu( hmenu, MFT_SEPARATOR, 0, NULL ) ;
	ci = 0 ;
	index = DataGetTopIndex() ;
	while( index )
	{
		AppendMenu( hmenu, TabCtrl_GetCurSel( hwnd_TabCtrl ) == ci ? MFT_STRING|MFS_GRAYED : MFT_STRING, ci + 1, DataGetIndexTitle( index ) ) ;
		index = DataGetNextIndex( index ) ;
		ci ++ ;
	}
	selindex = TrackPopupMenuEx( hmenu, TPM_RIGHTBUTTON|TPM_TOPALIGN|TPM_LEFTALIGN|TPM_RETURNCMD, pt.x, pt.y, hwnd, NULL ) ;
	if( selindex > 0 ) CardMovePageToIndex( selindex - 1 ) ;
	DestroyMenu( hmenu ) ;
	return 0 ;
}


static int WindowEasyMove( HWND hwnd, int idway )
{
	RECT	workrect, winrect ;
	WINDOWPLACEMENT	wp ;
	MONITORINFO	mi ;
	wp.length = sizeof( wp ) ;
	GetWindowPlacement( hwnd, &wp ) ;
	if( wp.showCmd == SW_SHOWNORMAL )
	{
		/* ウィンドウがあるディスプレイの作業領域を基準にする（スクリーン座標どうしで計算する） */
		mi.cbSize = sizeof( mi ) ;
		if( GetMonitorInfo( MonitorFromWindow( hwnd, MONITOR_DEFAULTTONEAREST ), &mi ) ) workrect = mi.rcWork ;
		else SystemParametersInfo( SPI_GETWORKAREA, 0, &workrect, 0 ) ;
		GetWindowRect( hwnd, &winrect ) ;
		switch( idway )
		{
		case IDA_EASYMOVEUP :
			SetWindowPos( hwnd, NULL, winrect.left, workrect.top, 0, 0, SWP_NOZORDER|SWP_NOSIZE ) ;
			break ;
		case IDA_EASYMOVEDOWN :
			SetWindowPos( hwnd, NULL, winrect.left, workrect.bottom - ( winrect.bottom - winrect.top ), 0, 0, SWP_NOZORDER|SWP_NOSIZE ) ;
			break ;
		case IDA_EASYMOVELEFT :
			SetWindowPos( hwnd, NULL, workrect.left, winrect.top, 0, 0, SWP_NOZORDER|SWP_NOSIZE ) ;
			break ;
		case IDA_EASYMOVERIGHT :
			SetWindowPos( hwnd, NULL, workrect.right - ( winrect.right - winrect.left ), winrect.top, 0, 0, SWP_NOZORDER|SWP_NOSIZE ) ;
			break ;
		}
	}
	return 0 ;
}
