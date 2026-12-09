/*
言語 DLL（EVMEMO.<言語>.DLL）の文字列の ID
EXE（misc.c の LangStr）と EVMEMO.DLL（evdll.c の LangStr）が読み、lang/<言語>/lang.rc が定義する。
ID を増やしたり意味を変えたりしたら、すべての言語の lang.rc に同じ ID を書き、
古い言語 DLL と組み合わせられない変更なら EVLANG_VERSION を上げる
*/
#pragma once

#define	EVLANG_VERSION			1			/* 言語 DLL の形式。IDS_LANG_VERSION と一致しない言語 DLL は使わない */
#define	EVLANG_DEFAULT			L"en"		/* 表示言語の言語 DLL が無いときに使う言語 */

/* 言語 DLL のバージョン情報（VERSIONINFO）。EXE（EvMemo.rc）と EVMEMO.DLL（evdll.rc）の版と揃える。
   EVLANG_VERSION とは別のもの（こちらはエクスプローラーのプロパティに出るだけ） */
#define	EVLANG_FILEVERSION		2,0,0,0
#define	EVLANG_FILEVERSION_STR	"2.0.0.0"
#ifdef _DEBUG
#define	EVLANG_FILEFLAGS		VS_FF_DEBUG
#else
#define	EVLANG_FILEFLAGS		0		/* 正式版。beta のあいだは VS_FF_PRERELEASE にする */
#endif

#define	IDS_LANG_VERSION		1			/* EVLANG_VERSION と同じ数字 */
#define	IDS_FONT_UI				2			/* タブやボタンなど、画面の部品のフォント */
#define	IDS_FONT_EDIT			3			/* 本文のフォント（大中小、カスタマイズの初期値） */
#define	IDS_HELP_URL			4			/* オンラインヘルプのページの URL。本体が末尾に ?v=<版> を付ける。空なら F1 で何もしない */

/* EXE のメッセージ */
#define	IDS_ERR_DOUBLESTART		100
#define	IDS_ERR_DLL				101
#define	IDS_ERR_FILEOPEN		102
#define	IDS_ERR_FILEREAD		103
#define	IDS_MSG_FILECREATE		104
#define	IDS_ERR_FILEWRITE		105
#define	IDS_ERR_FILEBROKEN		106
#define	IDS_MSG_FILEVERSION		107
#define	IDS_MSG_INDEXDELETE		108
#define	IDS_MSG_PAGEDELETE		109
#define	IDS_MSG_QUIT			110
#define	IDS_ERR_TRAYICON		111

/* EXE のツールチップ */
#define	IDS_TIP_NEW				120
#define	IDS_TIP_DELETE			121
#define	IDS_TIP_SEARCH			122
#define	IDS_TIP_SENDTO			123
#define	IDS_TIP_SPIN			124
#define	IDS_TIP_WRAP			125

/* EXE のメニュー */
#define	IDS_MENU_SETTING		130
#define	IDS_MENU_HELP			131
#define	IDS_MENU_ABOUT			132
#define	IDS_MENU_EXIT			133
#define	IDS_MENU_INDEXNEW		134
#define	IDS_MENU_INDEXDELETE	135
#define	IDS_MENU_INDEXRENAME	136
#define	IDS_MENU_NEWPAGE		137
#define	IDS_MENU_DELETEPAGE		138

/* EXE の既定の名前（新しく作ったインデックスとページ） */
#define	IDS_NEW_INDEX			140			/* %c に A～Z が入る */
#define	IDS_NEW_PAGE			141			/* %02d に 01～99 の番号が入る */

/* EVMEMO.DLL */
#define	IDS_ABOUT_CREDIT		200			/* %s に版とアーキテクチャ（2.00 (ARM64)、ベータ版では 2.00beta5 (x64) など）が入る */
#define	IDS_ERR_NEEDHOTKEY		201
#define	IDS_MSG_NOTFOUND		202			/* %s に検索語が入る */
