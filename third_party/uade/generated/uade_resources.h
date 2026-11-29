#pragma once
#include <stddef.h>
#include <stdint.h>
/* One packed archive, one independently encoded stream per entry. */
typedef struct {
    const char *name;
    uint32_t offset, packed_size, size, crc32;
    uint32_t method; /* 0 = stored, 1 = raw LZMA1 */
} UadeResource;
#ifdef __cplusplus
extern "C" {
#endif
extern const unsigned char uade_resource_archive[];
extern const size_t uade_resource_archive_size;
extern const UadeResource uade_resources[];
#ifdef __cplusplus
}
#endif
