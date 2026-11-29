// Companion sample discovery for older Hippel COSO modules.
// The v1.0.17 source archive refers to SampleSets.cpp but does not include it.
// Future Composer FC/SMOD modules normally carry their samples internally.
#include "HippelDecoder.h"
#include <string>
#include <vector>

namespace tfmxaudiodecoder {
bool HippelDecoder::loadSamplesFile() {
    if (path.empty()) return false;
    std::string folder;
    const std::string::size_type slash = path.find_last_of("/\\");
    if (slash != std::string::npos) folder = path.substr(0, slash + 1);
    const std::vector<std::string> candidates = {
        folder + "smp.set", folder + "SMP.set", folder + "hipc.samp", folder + "HIPC.SAMP",
        folder + "smpl.set", folder + "SMPL.set"
    };
    for (const auto& candidate : candidates) {
        if (appendSamplesFile(candidate)) return true;
    }
    return false;
}
}
