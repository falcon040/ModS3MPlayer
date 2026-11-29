// Only the S3M loader is allowed via this entry point.
#include "lite_private.hpp"
extern "C" OpenMPTLiteModule *OpenMPTLiteCreateS3M(const void *data, size_t size,
                                                       uint32_t mixerRate) {
    return OpenMPTLiteCreateTyped(data, size, mixerRate, OpenMPTLiteFormat::S3M);
}
