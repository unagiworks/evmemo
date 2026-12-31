#pragma once

/* 版の定義（EVMEMO.EXE と EVMEMO.DLL で共通。版を上げるときはここだけを直す）
   .github/workflows/build.yml が、このファイルから配布 zip の名前を決め、タグと照らし合わせる */

#define	PROGRAM_NAME		L"EvMEMO"
#define	VERSION_LABEL		L""
#define	VERSION_NUMBER		L"2.01"
#define	VERSION_INT			201
#define	VERSION_SUFFIX		L"beta1"

/* アーキテクチャ名（About ダイアログの版の表示と、EvMemo.rc・evdll.rc の VERSIONINFO の FileDescription に使う）
   C のコンパイラーでは _M_ARM64 などで、rc ではプロジェクトが定義する EV_PLATFORM_<Platform> で見分ける */
#if defined(_M_ARM64) || defined(EV_PLATFORM_ARM64)
#define	VERSION_ARCH		L"ARM64"
#define	FILEDESC_EXE		"EvMEMO (ARM64)"
#define	FILEDESC_DLL		"EvMEMO DLL (ARM64)"
#elif defined(_M_X64) || defined(EV_PLATFORM_x64)
#define	VERSION_ARCH		L"x64"
#define	FILEDESC_EXE		"EvMEMO (x64)"
#define	FILEDESC_DLL		"EvMEMO DLL (x64)"
#elif defined(_M_IX86) || defined(EV_PLATFORM_Win32)
#define	VERSION_ARCH		L"x86"
#define	FILEDESC_EXE		"EvMEMO (x86)"
#define	FILEDESC_DLL		"EvMEMO DLL (x86)"
#else
#error アーキテクチャを判別できません
#endif
