#include "instrument_names.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#endif

namespace {
namespace fs = std::filesystem;

// Tracker strings are NUL/space padded CP437, rather than UTF-8.
std::wstring TrackerName(const char* data, size_t size) {
    size_t end = 0;
    while (end < size && data[end]) ++end;
    size_t start = 0;
    while (start < end && static_cast<unsigned char>(data[start]) <= 32) ++start;
    while (end > start && static_cast<unsigned char>(data[end - 1]) <= 32) --end;
    if (start == end) return {};
    for (size_t i = start; i < end; ++i)
        if (static_cast<unsigned char>(data[i]) < 32 || data[i] == 127)
            return {}; // Never render control characters in the popup.
#ifdef _WIN32
    const int count = static_cast<int>(end - start);
    const int length = MultiByteToWideChar(437, 0, data + start, count, nullptr, 0);
    if (length <= 0) return {};
    std::wstring text(static_cast<size_t>(length), L' ');
    if (MultiByteToWideChar(437, 0, data + start, count, &text[0], length) != length)
        return {};
    return text;
#else
    // Portable ASCII fallback for parser tests outside Windows.
    std::wstring text;
    for (size_t i = start; i < end; ++i)
        text.push_back(static_cast<unsigned char>(data[i]));
    return text;
#endif
}

uint16_t Le16(const unsigned char* p) {
    return static_cast<uint16_t>(static_cast<uint16_t>(p[0]) |
                                 (static_cast<uint16_t>(p[1]) << 8));
}

template<class Stream>
bool ReadExact(Stream& file, uint64_t position, char* target, size_t amount,
               uint64_t fileSize) {
    if (position > fileSize || amount > fileSize - position) return false;
    file.clear();
    file.seekg(static_cast<std::streamoff>(position), std::ios::beg);
    return file.good() && static_cast<bool>(file.read(target, static_cast<std::streamsize>(amount)));
}

bool Has31InstrumentHeader(const char* marker) {
    constexpr const char* known[] = { "M.K.", "M!K!", "M&K!", "N.T.", "FLT4", "FLT8",
                                      "4CHN", "6CHN", "8CHN", "CD81", "OCTA", "OKTA",
                                      "16CN", "32CN", "TDZ4", "TDZ6", "TDZ8" };
    for (const char* k : known)
        if (std::memcmp(marker, k, 4) == 0) return true;
    // FastTracker-style variants: 2-9CHN, 10-99CH, 1-9CH (e.g. 8CHN).
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    return (digit(marker[0]) && marker[1] == 'C' && marker[2] == 'H' && marker[3] == 'N') ||
           (digit(marker[0]) && digit(marker[1]) && marker[2] == 'C' && marker[3] == 'H');
}

template<class Stream>
std::vector<std::wstring> ReadMod(Stream& file, uint64_t fileSize) {
    std::vector<std::wstring> names;
    if (fileSize < 600) return names; // Header of 15-sample SoundTracker MOD.
    std::array<char, 4> magic{};
    const bool mod31 = fileSize >= 1084 &&
        ReadExact(file, 1080, magic.data(), magic.size(), fileSize) &&
        Has31InstrumentHeader(magic.data());
    const size_t slots = mod31 ? 31 : 15;
    std::array<char, 22> name{};
    for (size_t i = 0; i < slots; ++i) {
        // Both 15 and 31-sample MODs store 30-byte instrument records at +20.
        if (!ReadExact(file, 20 + i * 30, name.data(), name.size(), fileSize)) break;
        const std::wstring text = TrackerName(name.data(), name.size());
        if (!text.empty()) names.push_back(text);
    }
    return names;
}

uint32_t Le32(const unsigned char* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

bool IsXmExtension(const std::wstring& ext) {
    return ext.size() == 3 && ext[0] == L'.' &&
           (ext[1] == L'x' || ext[1] == L'X') &&
           (ext[2] == L'm' || ext[2] == L'M');
}

// Metadata-only reader; never instantiates a second playback engine or decodes
// sample data. XM 1.04 has patterns first and inline sample data; 1.02/1.03
// have instrument/sample headers first, then patterns and sample data.
template<class Stream>
std::vector<std::wstring> ReadXm(Stream& file, uint64_t fileSize) {
    std::vector<std::wstring> names;
    std::array<unsigned char, 80> header{};
    if (!ReadExact(file, 0, reinterpret_cast<char*>(header.data()), header.size(), fileSize) ||
        std::memcmp(header.data(), "Extended Module: ", 17) != 0)
        return names;
    const uint16_t version = Le16(header.data() + 58);
    const uint32_t headerSize = Le32(header.data() + 60);
    const uint16_t channels = Le16(header.data() + 68);
    const uint16_t patterns = Le16(header.data() + 70);
    const uint16_t instruments = Le16(header.data() + 72);
    if (version < 0x0102 || version > 0x0104 || headerSize < 20 ||
        headerSize > fileSize - 60 || !channels || channels > 192)
        return names;
    const auto title = TrackerName(reinterpret_cast<const char*>(header.data() + 17), 20);
    const auto tracker = TrackerName(reinterpret_cast<const char*>(header.data() + 38), 20);
    if (!title.empty()) names.push_back(L"Titel: " + title);
    if (!tracker.empty()) names.push_back(L"Tracker: " + tracker);
    names.push_back(L"Format: XM 1.0" + std::to_wstring(version & 0xff));
    names.push_back(L"Kanäle: " + std::to_wstring(channels));
    names.push_back(L"Patterns: " + std::to_wstring(patterns));
    names.push_back(L"Instrumente: " + std::to_wstring(instruments));

    uint64_t pos = 60ULL + headerSize;
    const auto advance = [&](uint64_t amount) {
        if (pos > fileSize || amount > fileSize - pos) return false;
        pos += amount;
        return true;
    };
    // Limit metadata scanning to reasonable module dimensions; header info is
    // still useful for unsupported or damaged extensions.
    if (patterns > 4096 || instruments > 256) return names;
    if (version >= 0x0104) {
        for (uint16_t i = 0; i < patterns; ++i) {
            std::array<unsigned char, 9> pattern{};
            if (!ReadExact(file, pos, reinterpret_cast<char*>(pattern.data()), pattern.size(), fileSize)) return names;
            const uint32_t size = Le32(pattern.data());
            if (size < pattern.size() || !advance(size) || !advance(Le16(pattern.data() + 7))) return names;
        }
    }
    size_t totalSamples = 0;
    for (uint16_t i = 0; i < instruments; ++i) {
        std::array<unsigned char, 29> instrument{};
        if (!ReadExact(file, pos, reinterpret_cast<char*>(instrument.data()), instrument.size(), fileSize)) return names;
        uint32_t size = Le32(instrument.data());
        // Match the bundled OpenMPT loader's zero-size compatibility case.
        if (!size) size = 263;
        const uint16_t samples = Le16(instrument.data() + 27);
        if (size < instrument.size() || (samples && size < 33) || !advance(size)) return names;
        if (samples > 4096 - totalSamples) return names;
        totalSamples += samples;
        const auto name = TrackerName(reinterpret_cast<const char*>(instrument.data() + 4), 22);
        const auto number = std::to_wstring(i + 1);
        if (!name.empty()) names.push_back(L"Inst. " + number + L": " + name);
        uint64_t sampleDataBytes = 0;
        for (uint16_t j = 0; j < samples; ++j) {
            // OpenMPT consumes the fixed 40-byte XM sample header, including
            // historical files with incorrect sampleHeaderSize fields.
            std::array<unsigned char, 40> sample{};
            if (!ReadExact(file, pos, reinterpret_cast<char*>(sample.data()), sample.size(), fileSize) ||
                !advance(sample.size())) return names;
            uint64_t length = Le32(sample.data()); // already a byte count, also for 16-bit/stereo
            if (sample[17] == 0xad && !(sample[14] & 0x30))
                length = 16 + (length + 1) / 2; // ModPlug ADPCM, same as OpenMPT
            sampleDataBytes += length;
            const auto sampleName = TrackerName(reinterpret_cast<const char*>(sample.data() + 18), 22);
            if (!sampleName.empty())
                names.push_back(L"Sample " + number + L"." + std::to_wstring(j + 1) + L": " + sampleName);
        }
        if (version >= 0x0104 && !advance(sampleDataBytes)) return names;
    }
    return names;
}

template<class Stream>
std::vector<std::wstring> ReadS3m(Stream& file, uint64_t fileSize) {
    std::vector<std::wstring> names;
    std::array<unsigned char, 96> header{};
    if (!ReadExact(file, 0, reinterpret_cast<char*>(header.data()), header.size(), fileSize) ||
        std::memcmp(header.data() + 0x2c, "SCRM", 4) != 0)
        return names;

    const uint16_t orderCount = Le16(header.data() + 0x20);
    const uint16_t instrumentCount = Le16(header.data() + 0x22);
    // A normal S3M has at most 99 instruments. Tolerate extensions safely.
    if (instrumentCount == 0 || instrumentCount > 255 || orderCount > 256) return names;

    const uint64_t tableOffset = static_cast<uint64_t>(96) + orderCount;
    if (tableOffset > fileSize || static_cast<uint64_t>(instrumentCount) * 2 > fileSize - tableOffset)
        return names;
    names.reserve(instrumentCount);
    std::array<unsigned char, 2> pointer{};
    std::array<char, 28> name{};
    for (uint16_t i = 0; i < instrumentCount; ++i) {
        if (!ReadExact(file, tableOffset + static_cast<uint64_t>(i) * 2,
                       reinterpret_cast<char*>(pointer.data()), pointer.size(), fileSize)) break;
        const uint32_t paragraph = Le16(pointer.data());
        if (!paragraph) continue;
        const uint64_t offset = static_cast<uint64_t>(paragraph) * 16;
        // S3M instrument name begins 48 bytes into the 80-byte header.
        if (!ReadExact(file, offset + 48, name.data(), name.size(), fileSize)) continue;
        const std::wstring text = TrackerName(name.data(), name.size());
        if (!text.empty()) names.push_back(text);
    }
    return names;
}
// Four extra formats: bounded header and name reads, no audio rendering.
template<class Stream>
std::vector<std::wstring> ReadExtraTracker(Stream& file, uint64_t size, std::wstring ext) {
    for(auto& c:ext) if(c>=L'A'&&c<=L'Z') c+=L'a'-L'A';
    std::vector<std::wstring> lines;
    std::array<unsigned char,497> h{};
    auto read=[&](uint64_t pos, void* dst,size_t n){return ReadExact(file,pos,static_cast<char*>(dst),n,size);};
    auto name=[&](uint64_t pos,size_t n,const std::wstring& label){
        std::array<char,108> b{};
        if(n>b.size()||!read(pos,b.data(),n))return;
        auto text=TrackerName(b.data(),n);if(!text.empty())lines.push_back(label+text);
    };
    auto count=[&](const wchar_t* label,unsigned n){lines.push_back(std::wstring(label)+std::to_wstring(n));};
    if(ext==L".it" && read(0,h.data(),192)&&!memcmp(h.data(),"IMPM",4)) {
        unsigned ord=Le16(h.data()+32),ins=Le16(h.data()+34),smp=Le16(h.data()+36),pat=Le16(h.data()+38);
        if(ins>256||smp>4000||uint64_t(192)+ord+4ull*(ins+smp+pat)>size)return {};
        lines.push_back(L"Format: IT (Impulse Tracker)");name(4,26,L"Titel: ");count(L"Patterns: ",pat);count(L"Instrumente: ",ins);count(L"Samples: ",smp);
        for(unsigned i=0;i<ins+smp;++i){unsigned char ptr[4];char magic[4];if(!read(192ull+ord+i*4ull,ptr,4))break;uint64_t pos=Le32(ptr);if(!pos||!read(pos,magic,4))continue;
            const bool inst=i<ins;if(memcmp(magic,inst?"IMPI":"IMPS",4))continue;
            name(pos+(inst?32:20),26,(inst?L"Inst. ":L"Sample ")+std::to_wstring(inst?i+1:i-ins+1)+L": ");
        }
    }else if(ext==L".stm"&&read(0,h.data(),48)&&(h[28]==0x1a||h[28]==2)&&h[29]==2&&h[30]==2){
        lines.push_back(L"Format: STM (Scream Tracker 2)");name(0,20,L"Titel: ");name(20,8,L"Tracker: ");count(L"Kanäle: ",4);count(L"Patterns: ",h[33]);
        for(unsigned i=0;i<31;++i)name(48ull+32*i,12,L"Sample "+std::to_wstring(i+1)+L": ");
    }else if(ext==L".mtm"&&read(0,h.data(),66)&&!memcmp(h.data(),"MTM",3)&&h[33]>=1&&h[33]<=32){
        lines.push_back(L"Format: MTM (MultiTracker)");name(4,20,L"Titel: ");count(L"Kanäle: ",h[33]);count(L"Patterns: ",h[26]+1);count(L"Samples: ",h[30]);
        for(unsigned i=0;i<h[30];++i)name(66ull+37*i,22,L"Sample "+std::to_wstring(i+1)+L": ");
    }else if(ext==L".669"&&read(0,h.data(),497)&&(!memcmp(h.data(),"if",2)||!memcmp(h.data(),"JN",2))&&h[110]<=64&&h[111]<=128){
        lines.push_back(h[0]=='i'?L"Format: Composer 669":L"Format: UNIS 669");name(2,36,L"Titel: ");name(38,36,L"Kommentar: ");name(74,36,L"Kommentar: ");count(L"Kanäle: ",8);count(L"Patterns: ",h[111]);count(L"Samples: ",h[110]);
        for(unsigned i=0;i<h[110];++i)name(497ull+25*i,13,L"Sample "+std::to_wstring(i+1)+L": ");
    }
    return lines;
}
} // namespace

std::vector<std::wstring> ReadInstrumentNames(const std::wstring& filePath) {
    if (filePath.empty()) return {};
    const fs::path path(filePath);
    const std::wstring ext = path.extension().wstring();
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file) return {};
    const auto end = file.tellg();
    if (end < 0) return {};
    const uint64_t fileSize = static_cast<uint64_t>(end);
    if (IsXmExtension(ext)) return ReadXm(file, fileSize);
#ifdef _WIN32
    if (_wcsicmp(ext.c_str(), L".mod") == 0) return ReadMod(file, fileSize);
    if (_wcsicmp(ext.c_str(), L".s3m") == 0) return ReadS3m(file, fileSize);
#else
    if (ext == L".mod" || ext == L".MOD") return ReadMod(file, fileSize);
    if (ext == L".s3m" || ext == L".S3M") return ReadS3m(file, fileSize);
#endif
    return ReadExtraTracker(file,fileSize,ext);
}

std::vector<std::wstring> ReadInstrumentNamesMemory(
    const std::wstring& fileName, const std::vector<uint8_t>& bytes) {
    if (bytes.empty()) return {};
    std::string raw(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::istringstream file(raw, std::ios::binary);
    const std::wstring ext = fs::path(fileName).extension().wstring();
    if (IsXmExtension(ext)) return ReadXm(file, bytes.size());
#ifdef _WIN32
    if (_wcsicmp(ext.c_str(), L".mod") == 0) return ReadMod(file, bytes.size());
    if (_wcsicmp(ext.c_str(), L".s3m") == 0) return ReadS3m(file, bytes.size());
#else
    if (ext == L".mod" || ext == L".MOD") return ReadMod(file, bytes.size());
    if (ext == L".s3m" || ext == L".S3M") return ReadS3m(file, bytes.size());
#endif
    return ReadExtraTracker(file,bytes.size(),ext);
}
