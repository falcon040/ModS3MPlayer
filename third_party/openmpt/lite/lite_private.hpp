#pragma once
#include "lite_codec.h"
// Internal factory; format selection is enforced after decoding the header.
enum class OpenMPTLiteFormat { MOD, S3M, XM, IT, STM, MTM, F669, Extended };
OpenMPTLiteModule *OpenMPTLiteCreateTyped(const void *data, size_t size,
                                         uint32_t mixerRate, OpenMPTLiteFormat format);
