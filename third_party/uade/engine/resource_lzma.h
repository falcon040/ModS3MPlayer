#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Raw LZMA1, fixed properties lc=3, lp=0, pb=2, dict=512 KiB.
 * Each independent stream includes the standard end marker. */
#define UADE_LZMA_DICT (512u * 1024u)
int uade_lzma_decode(const unsigned char *src, size_t src_size,
                     unsigned char *dst, size_t dst_size);
uint32_t uade_resource_crc32(const unsigned char *src, size_t size);
#ifdef __cplusplus
}
#endif
