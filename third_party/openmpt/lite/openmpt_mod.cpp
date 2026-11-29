// Only the MOD loader is allowed via this entry point.
#include "lite_private.hpp"
extern "C" OpenMPTLiteModule *OpenMPTLiteCreateMOD(const void *data, size_t size,
                                                       uint32_t mixerRate) {
    return OpenMPTLiteCreateTyped(data, size, mixerRate, OpenMPTLiteFormat::MOD);
}
