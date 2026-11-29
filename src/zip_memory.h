#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// ZIP files are read from disk once, then extracted entirely in RAM. No
// temporary files, shell ZIP folders, COM, or external decompressor DLLs.
namespace zipmemory {
bool UnpackZlib(const std::vector<uint8_t>& input,size_t expected,std::vector<uint8_t>& output);
bool Gunzip(const std::vector<uint8_t>& input, std::vector<uint8_t>& output);
struct Entry {
    std::string name; // ZIP filename (UTF-8 when utf8=true, otherwise CP437)
    bool utf8 = false;
    std::vector<uint8_t> bytes;
};

// The caller provides an extension filter. Unsupported ZIP members (including
// encrypted and ZIP64 entries) are ignored. Damaged selected members are
// ignored so a playable member later in the archive still works.
using AcceptName = bool (*)(const std::string&, void*);
bool Extract(const std::vector<uint8_t>& archive,
             std::vector<Entry>& extracted,
             std::string& message,
             AcceptName accepted, void* userdata,
             size_t maxEntries = 5000);
} // namespace zipmemory
