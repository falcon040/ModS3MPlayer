#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tfmx_lha {
struct Entry { std::string name; std::vector<uint8_t> bytes; };
bool extract(const std::vector<uint8_t>& archive, std::vector<Entry>& out, std::string& error);
// Charge every attempted supported payload to the caller's cumulative budget,
// even when a later member fails CRC or decoding. Existing per-LHA limits apply.
bool extractBounded(const std::vector<uint8_t>& archive, std::vector<Entry>& out,
                    std::string& error, size_t& remainingBytes);
}
