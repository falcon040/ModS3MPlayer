// Portable test: compile this file together with src/zip_memory.cpp, then run from project root.
#include "zip_memory.h"
#include <cassert>
#include <algorithm>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
std::vector<uint8_t> Read(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}
bool MusicOnly(const std::string& name, void*) {
    return name.size() >= 4 && name.substr(name.size() - 4) != ".txt";
}
void SetU32(std::vector<uint8_t>& bytes, size_t position, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) bytes[position + i] = uint8_t(value >> (i * 8));
}
}
int main() {
    const auto bytes = Read("examples/ZIP_RAM_Demo.zip");
    assert(!bytes.empty());
    std::string message;
    std::vector<zipmemory::Entry> tracks;
    assert(zipmemory::Extract(bytes, tracks, message, MusicOnly, nullptr));
    assert(tracks.size() == 4);
    const char* names[] = {
        "test.mod", "demo.s3m", "Commando.sid",
        "Chambers of Shaolin - test of balance - repaired.fc"
    };
    for (size_t i = 0; i < tracks.size(); ++i) {
        assert(tracks[i].name == std::string("Songs/") + names[i]);
        assert(tracks[i].bytes == Read(std::string("examples/") + names[i]));
    }
    // ZIP method 0 (STORE) and a forced fixed-Huffman DEFLATE block.
    const auto formats = Read("tests/fixtures/zip_formats.zip");
    tracks.clear();
    assert(zipmemory::Extract(formats, tracks, message, MusicOnly, nullptr));
    assert(tracks.size() == 2);
    assert(tracks[0].name == "stored.mod" && tracks[0].bytes.size() == 103);
    for (size_t i = 0; i < tracks[0].bytes.size(); ++i)
        assert(tracks[0].bytes[i] == static_cast<uint8_t>((i * 23) % 256));
    assert(tracks[1].name == "folder/fixed.s3m");
    const std::string expected = "MOD MODULE MEMORY PLAYER WORKING ";
    assert(tracks[1].bytes.size() == expected.size() * 20);
    for (size_t i = 0; i < 20; ++i)
        assert(std::equal(expected.begin(), expected.end(),
                          tracks[1].bytes.begin() + i * expected.size()));
    // A malformed archive and a bad CRC must not yield playable tracks.
    auto invalid = bytes;
    invalid[0] ^= 0xff;
    tracks.clear();
    assert(zipmemory::Extract(invalid, tracks, message, MusicOnly, nullptr));
    assert(tracks.size() == 3); // first entry's local header is invalid
    invalid = bytes;
    // Find the first central-directory record. Change its CRC only.
    size_t central = 0;
    for (; central + 46 < invalid.size(); ++central)
        if (invalid[central] == 'P' && invalid[central + 1] == 'K' &&
            invalid[central + 2] == 1 && invalid[central + 3] == 2) break;
    assert(central + 46 < invalid.size());
    SetU32(invalid, central + 16, 0);
    tracks.clear();
    assert(zipmemory::Extract(invalid, tracks, message, MusicOnly, nullptr));
    assert(tracks.size() == 3); // checksum protection skips corrupted member
    invalid = bytes;
    invalid.resize(10);
    tracks.clear();
    assert(!zipmemory::Extract(invalid, tracks, message, MusicOnly, nullptr));
}
