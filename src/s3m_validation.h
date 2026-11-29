#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace s3m {
// Validate an untrusted S3M file before passing it to the legacy decoder.
// Both known conventions for the packed pattern length word are supported.
// If a pattern length excludes the two-byte field itself, normalize the word
// in this private, in-memory copy so the original decoder sees a canonical S3M.
bool ValidateAndNormalize(std::vector<uint8_t>& bytes, std::wstring& error);
}
