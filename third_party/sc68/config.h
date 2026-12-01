#ifndef SC68_MIN_CONFIG_H
#define SC68_MIN_CONFIG_H
#define PACKAGE_NAME "sc68"
#define PACKAGE_VERSION "3.0.0a"
#define PACKAGE_STRING "sc68 3.0.0a"
#define PACKAGE_VERNUM 300
#define PACKAGE_URL "http://sc68.atari.org"
#define HAVE_STDINT_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STDIO_H 1
#define HAVE_ASSERT_H 1
#define HAVE_LIMITS_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_FCNTL_H 1
#define HAVE_GETENV 1
#define HAVE_STRTOUL 1
#define HAVE_MALLOC 1
#define HAVE_FREE 1
#define HAVE_ZLIB_H 1
#define FILE68_UNICE68 1
#ifndef MODS3M_SC68_EMBEDDED
#define FILE68_Z 1
#endif
#define USE_REPLAY68 1
#define USE_FILE68 1
#define EMU68_MONOLITIC 1
#define CPP_SUPPORTS_VA_MACROS 1
#if defined(_WIN32)
#ifndef WIN32
#define WIN32 1
#endif
#define HAVE_IO_H 1
#define HAVE__SETMODE 1
#else
#define HAVE_UNISTD_H 1
#define HAVE_LIBGEN_H 1
#define HAVE_BASENAME 1
#define HAVE_FILENO 1
#define HAVE_FSYNC 1
#endif
#endif
