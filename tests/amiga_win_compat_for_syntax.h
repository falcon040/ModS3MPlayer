// GCC-only portable syntax-test declarations of the Windows codepage APIs
// used by fc_engine.cpp. Not compiled or included by the VS2022 application.
#pragma once
#ifndef _WIN32
#define CP_UTF8 65001
#define CP_ACP 0
#define MB_ERR_INVALID_CHARS 8
using LPBOOL = int*;
extern "C" int MultiByteToWideChar(unsigned, unsigned, const char*, int, wchar_t*, int);
extern "C" int WideCharToMultiByte(unsigned, unsigned, const wchar_t*, int, char*, int, const char*, LPBOOL);
#endif
