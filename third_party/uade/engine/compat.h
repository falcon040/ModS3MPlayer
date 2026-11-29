#pragma once
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <assert.h>
#include <limits.h>
#include <setjmp.h>
#include <time.h>
#include <sys/types.h>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#ifdef _MSC_VER
#pragma comment(lib,"ws2_32.lib")
#endif
#include <windows.h>
#include <io.h>
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
typedef intptr_t ssize_t;
typedef int pid_t;
#define strcasecmp _stricmp
#define strncasecmp _strnicmp
#define strdup _strdup
#define __attribute__(x)
#define gettimeofday uade_gettimeofday
static inline int uade_gettimeofday(struct timeval *tv, void *unused) {
    FILETIME ft; ULARGE_INTEGER v; uint64_t us; (void)unused;
    GetSystemTimeAsFileTime(&ft); v.LowPart=ft.dwLowDateTime; v.HighPart=ft.dwHighDateTime;
    us=(v.QuadPart-116444736000000000ULL)/10; tv->tv_sec=(long)(us/1000000); tv->tv_usec=(long)(us%1000000); return 0;
}
#else
#include <strings.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#endif
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifdef __cplusplus
extern "C" {
#endif
char *uade_strsep(char **s, const char *delim);
void uade_fatal(int code, const char *where);
void uade_checkpoint(void);
#ifdef __cplusplus
}
#endif
#ifdef UADE_EMBEDDED_SOURCE
#define strsep uade_strsep
#define exit(x) uade_fatal((x), __FILE__)
#define abort() uade_fatal(-1, __FILE__)
#undef assert
#define assert(x) ((x)?(void)0:uade_fatal(-1, __FILE__ ": " #x))
#endif
#ifdef UADE_EMBEDDED_SOURCE
#define UADE_ASSERT(x) ((x)?(void)0:uade_fatal(-1, __FILE__ ": " #x))
#else
#define UADE_ASSERT(x) assert(x)
#endif
