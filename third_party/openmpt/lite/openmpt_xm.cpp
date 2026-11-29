// Strict FastTracker II XM entry point, sharing the same minimal mixer.
#include "lite_private.hpp"
extern "C" OpenMPTLiteModule *OpenMPTLiteCreateXM(const void *data, size_t size,
                                                  uint32_t mixerRate) {
    return OpenMPTLiteCreateTyped(data, size, mixerRate, OpenMPTLiteFormat::XM);
}
