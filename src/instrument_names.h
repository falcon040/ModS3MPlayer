#pragma once

#include <string>
#include <vector>

// Read nonempty instrument/sample names from MOD, S3M or XM in slot order.
// XM also includes basic module metadata.
// This metadata reader has no dependency on the playback decoder.
std::vector<std::wstring> ReadInstrumentNames(const std::wstring& filePath);
#include <cstdint>
std::vector<std::wstring> ReadInstrumentNamesMemory(const std::wstring& fileName,
    const std::vector<uint8_t>& bytes);
