#pragma once
#include "compat.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct UadeVFile UadeVFile;
UadeVFile *uv_open(const char *path, const char *mode);
size_t uv_read(void *p, size_t size, size_t n, UadeVFile *f);
int uv_seek(UadeVFile *f, long off, int origin);
long uv_tell(UadeVFile *f);
int uv_close(UadeVFile *f);
char *uv_gets(char *p, int n, UadeVFile *f);
int uv_eof(UadeVFile *f);
int uv_error(UadeVFile *f);
size_t uv_size(UadeVFile *f);
void uv_clear_open_files(void);
void *uv_read_file(const char *name, size_t *size);
#ifdef __cplusplus
}
#endif
