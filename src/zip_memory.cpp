#include "zip_memory.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace zipmemory {
namespace {
constexpr size_t kMaxArchiveBytes = 256ULL * 1024 * 1024;
constexpr size_t kMaxSongBytes = 32ULL * 1024 * 1024;
constexpr size_t kMaxTotalBytes = 256ULL * 1024 * 1024;
constexpr size_t kMaxZipEntries = 20000;

uint16_t U16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (uint16_t(p[1]) << 8)); }
uint32_t U32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
           (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

bool Fits(size_t pos, size_t len, size_t size) {
    return pos <= size && len <= size - pos;
}

struct Bits {
    const uint8_t* data;
    size_t size;
    size_t cursor = 0;
    uint64_t bits = 0;
    unsigned available = 0;
    bool Read(unsigned n, unsigned& result) {
        if (n > 24) return false;
        while (available < n) {
            if (cursor == size) return false;
            bits |= uint64_t(data[cursor++]) << available;
            available += 8;
        }
        result = static_cast<unsigned>(bits & ((uint64_t(1) << n) - 1));
        bits >>= n;
        available -= n;
        return true;
    }
    void Align() {
        const unsigned discard = available % 8;
        bits >>= discard;
        available -= discard;
    }
};

// Compact canonical Huffman decoding trie. Deflate codes are sent most-
// significant bit first (although non-Huffman numeric fields are LSB first).
struct Huffman {
    struct Node { int child[2] = {-1, -1}; int symbol = -1; };
    std::vector<Node> nodes;
    bool Build(const std::vector<uint8_t>& lengths) {
        std::array<unsigned, 16> counts{};
        nodes.clear(); nodes.emplace_back();
        for (uint8_t len : lengths) {
            if (len > 15) return false;
            if (len) ++counts[len];
        }
        std::array<unsigned, 16> next{};
        unsigned code = 0;
        for (unsigned len = 1; len <= 15; ++len) {
            code = (code + counts[len - 1]) << 1;
            if (code + counts[len] > (1U << len)) return false; // oversubscribed
            next[len] = code;
        }
        for (size_t symbol = 0; symbol < lengths.size(); ++symbol) {
            const unsigned len = lengths[symbol];
            if (!len) continue;
            const unsigned assigned = next[len]++;
            int node = 0;
            for (unsigned bit = len; bit; --bit) {
                if (nodes[static_cast<size_t>(node)].symbol != -1) return false;
                const unsigned digit = (assigned >> (bit - 1)) & 1U;
                int branch = nodes[static_cast<size_t>(node)].child[digit];
                if (branch == -1) {
                    branch = static_cast<int>(nodes.size());
                    nodes[static_cast<size_t>(node)].child[digit] = branch;
                    nodes.emplace_back();
                }
                node = branch;
            }
            if (nodes[static_cast<size_t>(node)].symbol != -1 || nodes[static_cast<size_t>(node)].child[0] != -1 ||
                nodes[static_cast<size_t>(node)].child[1] != -1) return false;
            nodes[static_cast<size_t>(node)].symbol = static_cast<int>(symbol);
        }
        return true;
    }
    bool Decode(Bits& input, unsigned& result) const {
        int node = 0;
        for (unsigned depth = 0; depth <= 15; ++depth) {
            unsigned bit;
            if (!input.Read(1, bit)) return false;
            node = nodes[static_cast<size_t>(node)].child[bit];
            if (node < 0) return false;
            if (nodes[static_cast<size_t>(node)].symbol >= 0) {
                result = static_cast<unsigned>(nodes[static_cast<size_t>(node)].symbol);
                return true;
            }
        }
        return false;
    }
};

bool Inflate(const uint8_t* compressed, size_t length, std::vector<uint8_t>& dest) {
    static constexpr unsigned kLengthBase[] = {
        3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258
    };
    static constexpr unsigned kLengthExtra[] = {
        0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0
    };
    static constexpr unsigned kDistanceBase[] = {
        1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,
        2049,3073,4097,6145,8193,12289,16385,24577
    };
    static constexpr unsigned kDistanceExtra[] = {
        0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13
    };
    static constexpr unsigned kCodeOrder[] = {
        16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15
    };
    Bits input{compressed, length};
    size_t written = 0;
    bool last = false;
    unsigned blockCount = 0;
    while (!last) {
        if (++blockCount > 65536) return false;
        unsigned final, kind;
        if (!input.Read(1, final) || !input.Read(2, kind)) return false;
        last = final != 0;
        if (kind == 0) {
            input.Align();
            unsigned size, complement;
            if (!input.Read(16, size) || !input.Read(16, complement) ||
                (size ^ complement) != 0xffffU || size > dest.size() - written) return false;
            for (unsigned i = 0; i < size; ++i) {
                unsigned byte;
                if (!input.Read(8, byte)) return false;
                dest[written++] = static_cast<uint8_t>(byte);
            }
            continue;
        }
        if (kind == 3) return false;
        std::vector<uint8_t> literalLengths, distanceLengths;
        if (kind == 1) {
            literalLengths.resize(288);
            for (unsigned i = 0; i < 288; ++i)
                literalLengths[i] = (i < 144) ? 8 : (i < 256) ? 9 : (i < 280) ? 7 : 8;
            distanceLengths.assign(32, 5);
        } else {
            unsigned l, d, c;
            if (!input.Read(5, l) || !input.Read(5, d) || !input.Read(4, c)) return false;
            const unsigned numLiterals = l + 257, numDistances = d + 1, numCodes = c + 4;
            if (numLiterals > 286 || numDistances > 32) return false;
            std::vector<uint8_t> codeLengths(19, 0);
            for (unsigned i = 0; i < numCodes; ++i) {
                unsigned value;
                if (!input.Read(3, value)) return false;
                codeLengths[kCodeOrder[i]] = static_cast<uint8_t>(value);
            }
            Huffman codeTree;
            if (!codeTree.Build(codeLengths)) return false;
            std::vector<uint8_t> combined;
            const unsigned needed = numLiterals + numDistances;
            while (combined.size() < needed) {
                unsigned symbol;
                if (!codeTree.Decode(input, symbol)) return false;
                if (symbol <= 15) { combined.push_back(static_cast<uint8_t>(symbol)); continue; }
                unsigned extra, repeats;
                if (symbol == 16) {
                    if (combined.empty() || !input.Read(2, extra)) return false;
                    repeats = extra + 3;
                } else if (symbol == 17) {
                    if (!input.Read(3, extra)) return false;
                    repeats = extra + 3;
                } else if (symbol == 18) {
                    if (!input.Read(7, extra)) return false;
                    repeats = extra + 11;
                } else return false;
                if (repeats > needed - combined.size()) return false;
                combined.insert(combined.end(), repeats,
                                symbol == 16 ? combined.back() : uint8_t(0));
            }
            literalLengths.assign(combined.begin(), combined.begin() + numLiterals);
            distanceLengths.assign(combined.begin() + numLiterals, combined.end());
        }
        if (literalLengths.size() <= 256 || literalLengths[256] == 0) return false;
        Huffman literals, distances;
        if (!literals.Build(literalLengths) || !distances.Build(distanceLengths)) return false;
        for (;;) {
            unsigned symbol;
            if (!literals.Decode(input, symbol)) return false;
            if (symbol < 256) {
                if (written >= dest.size()) return false;
                dest[written++] = static_cast<uint8_t>(symbol);
            } else if (symbol == 256) break;
            else {
                if (symbol > 285) return false;
                const unsigned index = symbol - 257;
                unsigned extra, lengthValue = kLengthBase[index];
                if (!input.Read(kLengthExtra[index], extra)) return false;
                lengthValue += extra;
                unsigned distanceCode;
                if (!distances.Decode(input, distanceCode) || distanceCode >= 30) return false;
                unsigned distanceValue = kDistanceBase[distanceCode];
                if (!input.Read(kDistanceExtra[distanceCode], extra)) return false;
                distanceValue += extra;
                if (distanceValue > written || distanceValue > 32768 ||
                    lengthValue > dest.size() - written) return false;
                for (unsigned i = 0; i < lengthValue; ++i) {
                    dest[written] = dest[written - distanceValue];
                    ++written;
                }
            }
        }
    }
    return written == dest.size();
}

uint32_t Crc32(const std::vector<uint8_t>& bytes) {
    uint32_t crc = 0xffffffffu;
    for (uint8_t b : bytes) {
        crc ^= b;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}
} // namespace

bool UnpackZlib(const std::vector<uint8_t>& in,size_t expected,std::vector<uint8_t>& out) {
    if(!expected||expected>kMaxSongBytes||in.size()<6)return false;
    if(in[0]==31&&in[1]==139){std::vector<uint8_t> d;if(!Gunzip(in,d)||d.size()!=expected)return false;out.swap(d);return true;}
    if((in[0]&15)!=8||(in[0]>>4)>7||((unsigned(in[0])*256+in[1])%31)||(in[1]&32))return false;
    std::vector<uint8_t> d(expected);if(!Inflate(in.data()+2,in.size()-6,d))return false;
    uint32_t a=1,b=0;for(auto c:d){a=(a+c)%65521;b=(b+a)%65521;}size_t end=in.size()-4;
    if((b<<16|a)!=(uint32_t(in[end])<<24|uint32_t(in[end+1])<<16|uint32_t(in[end+2])<<8|in[end+3]))return false;
    out.swap(d);return true;
}
bool Gunzip(const std::vector<uint8_t>& in, std::vector<uint8_t>& out) {
    out.clear();
    if(in.size()<18 || in[0]!=31 || in[1]!=139 || in[2]!=8 || (in[3]&0xe0)) return false;
    const size_t end=in.size()-8; size_t pos=10; const unsigned flags=in[3];
    if(flags&4){if(!Fits(pos,2,end))return false;const size_t n=U16(in.data()+pos);pos+=2;if(!Fits(pos,n,end))return false;pos+=n;}
    for(unsigned flag:{8u,16u})if(flags&flag){while(pos<end && in[pos])++pos;if(pos==end)return false;++pos;}
    if(flags&2){if(!Fits(pos,2,end))return false;pos+=2;}
    const auto size=U32(in.data()+end+4);if(!size||size>kMaxSongBytes||pos>=end)return false;
    std::vector<uint8_t> decoded(size);
    if(!Inflate(in.data()+pos,end-pos,decoded)||Crc32(decoded)!=U32(in.data()+end))return false;
    out.swap(decoded);return true;
}

bool Extract(const std::vector<uint8_t>& archive,
             std::vector<Entry>& extracted, std::string& message,
             AcceptName accepted, void* userdata, size_t maxEntries) {
    extracted.clear(); message.clear();
    const size_t size = archive.size();
    if (size < 22 || size > kMaxArchiveBytes) {
        message = "ZIP ist leer oder zu gross (Limit: 256 MiB)."; return false;
    }
    // End-of-central-directory lies at the end, optionally followed by a
    // 65535-byte comment. Never search for member-local file headers as truth.
    size_t eocd = size;
    const size_t minimum = size > (22 + 65535) ? size - (22 + 65535) : 0;
    for (size_t pos = size - 22;; --pos) {
        if (U32(archive.data() + pos) == 0x06054b50 &&
            pos + 22 + U16(archive.data() + pos + 20) == size) { eocd = pos; break; }
        if (pos == minimum) break;
    }
    if (eocd == size) { message = "Kein gueltiges ZIP-Verzeichnis."; return false; }
    const uint8_t* end = archive.data() + eocd;
    const uint16_t count = U16(end + 10);
    const uint32_t centralSize = U32(end + 12), centralOffset = U32(end + 16);
    if (U16(end + 4) || U16(end + 6) || U16(end + 8) != count ||
        count == 0xffff || centralOffset == 0xffffffffu || centralSize == 0xffffffffu ||
        count > kMaxZipEntries || !Fits(centralOffset, centralSize, eocd)) {
        message = "Mehrteiliges ZIP oder ZIP64 wird nicht unterstuetzt."; return false;
    }
    size_t offset = centralOffset, totalBytes = 0;
    size_t ignored = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (!Fits(offset, 46, centralOffset + centralSize) ||
            U32(archive.data() + offset) != 0x02014b50) {
            message = "Beschaedigtes ZIP-Verzeichnis."; return false;
        }
        const uint8_t* header = archive.data() + offset;
        const uint16_t flags = U16(header + 8), method = U16(header + 10);
        const uint32_t crc = U32(header + 16), packed = U32(header + 20), unpacked = U32(header + 24);
        const uint16_t nameLength = U16(header + 28), extraLength = U16(header + 30);
        const uint16_t commentLength = U16(header + 32);
        const uint32_t localOffset = U32(header + 42);
        const size_t headerSize = size_t(46) + nameLength + extraLength + commentLength;
        if (!Fits(offset, headerSize, centralOffset + centralSize)) {
            message = "ZIP-Eintrag ausserhalb des Verzeichnisses."; return false;
        }
        std::string name(reinterpret_cast<const char*>(header + 46), nameLength);
        offset += headerSize;
        if (name.empty() || name.back() == '/' || name.back() == '\\' ||
            name.find('\0') != std::string::npos ||
            !accepted || !accepted(name, userdata)) continue;
        if (extracted.size() >= maxEntries) break;
        if ((flags & 1U) || (flags & 0x40U) || (method != 0 && method != 8) ||
            packed == 0xffffffffu || unpacked == 0xffffffffu ||
            localOffset == 0xffffffffu || unpacked > kMaxSongBytes ||
            unpacked == 0 || unpacked > kMaxTotalBytes - totalBytes ||
            !Fits(localOffset, 30, centralOffset)) { ++ignored; continue; }
        const uint8_t* local = archive.data() + localOffset;
        if (U32(local) != 0x04034b50 || U16(local + 8) != method) { ++ignored; continue; }
        const size_t dataStart = size_t(localOffset) + 30 + U16(local + 26) + U16(local + 28);
        if (!Fits(dataStart, packed, centralOffset) || (method == 0 && packed != unpacked)) {
            ++ignored; continue;
        }
        Entry entry;
        entry.name = std::move(name);
        entry.utf8 = (flags & (1U << 11)) != 0;
        entry.bytes.resize(unpacked);
        const uint8_t* content = archive.data() + dataStart;
        bool ok = false;
        if (method == 0) {
            std::copy(content, content + packed, entry.bytes.begin()); ok = true;
        } else {
            ok = Inflate(content, packed, entry.bytes);
        }
        if (!ok || Crc32(entry.bytes) != crc) { ++ignored; continue; }
        totalBytes += unpacked;
        extracted.push_back(std::move(entry));
    }
    if (extracted.empty()) {
        message = "Keine unterstuetzten und gueltigen Songs im ZIP.";
        return false;
    }
    if (ignored) message = std::to_string(ignored) + " Eintraege uebersprungen.";
    return true;
}
} // namespace zipmemory
