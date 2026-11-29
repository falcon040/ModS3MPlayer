#pragma once
#include <cstddef>
#include <cstdint>
using DWORD = unsigned long;
using DWORD_PTR = std::uintptr_t;
using UINT = unsigned;
using BOOL = int;
using HANDLE = void*;
constexpr BOOL FALSE = 0;
constexpr unsigned WAIT_TIMEOUT = 258;
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*);
BOOL CloseHandle(HANDLE);
BOOL SetEvent(HANDLE);
DWORD WaitForSingleObject(HANDLE, DWORD);
