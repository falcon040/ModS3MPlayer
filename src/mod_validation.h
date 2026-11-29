#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Validates classic ProTracker MOD files before handing them to the legacy
// mixer. A tiny number of missing bytes at the very end of sample data is
// repaired with silence, without changing pattern or instrument headers.
namespace mod {
bool ValidateAndNormalize(std::vector<uint8_t>& bytes, bool old15,
                          int channels, std::wstring& error);
} // namespace mod
