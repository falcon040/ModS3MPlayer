#pragma once
#include "compat.h"
#include "uadeengine.h"
#ifdef __cplusplus
extern "C" {
#endif
int ue_start_worker(void);
void ue_close_worker(void);
int ue_worker_failed(void);
void ue_fail_session(void);
int ue_add_file(const char *name, const void *data, size_t size, int copy);
void ue_clear_files(void);
const unsigned char *ue_find_file(const char *name, size_t *size);
int ue_claim(void);
void ue_release(void);
int ue_poisoned(void);
void ue_poison(void);
int ue_core_run(void);
int ue_front_run(int (*fn)(void *), void *arg);
void ue_core_cleanup(void);
int ue_read_disk(const wchar_t *name, unsigned char **data, size_t *size);
#ifdef __cplusplus
}
#endif
