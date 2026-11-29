// Portable, bounded LHA -lh0-/-lh4-/-lh5-/-lh6-/-lh7- decompressor.
// Based on the decoding algorithm in the supplied lha-114i/src/huf.c,
// slide.c and maketbl.c. No temporary extraction or subprocesses.
#include "tfmx_lha.h"
#include <algorithm>
#include <limits>
#include <array>
#include <cstdint>
#include <cstring>
#include <cctype>
#include <string>
#include <vector>
#include <stdexcept>

namespace tfmx_lha {
namespace {
uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (unsigned(p[1]) << 8)); }
class BitReader {
public:
    BitReader(const uint8_t* b, size_t n) : b_(b), n_(n) {}
    unsigned get(int bits) {
        if (bits < 0 || bits > 20) throw std::runtime_error("invalid bit count");
        unsigned result = 0;
        for (int j=0;j<bits;j++) {
            if (pos_ >= n_*8u) throw std::runtime_error("truncated LHA data");
            result = (result << 1) | ((b_[pos_/8] >> (7 - pos_%8)) & 1);
            ++pos_;
        }
        return result;
    }
    unsigned peek(int bits) const { auto tmp=*this; return tmp.get(bits); }
private:
    const uint8_t* b_; size_t n_,pos_=0;
};
class Huffman {
    struct Node { int child[2]={-1,-1}; int val=-1; };
    std::vector<Node> nodes_;
    int direct_=-1;
public:
    void single(int sym, int maxSymbols) {
        if(sym<0||sym>=maxSymbols) throw std::runtime_error("invalid huffman symbol");
        nodes_.clear(); direct_=sym;
    }
    void build(const std::vector<unsigned>& lens, int maxSymbols) {
        if(lens.size()!=static_cast<size_t>(maxSymbols))
            throw std::runtime_error("bad huffman alphabet");
        direct_=-1; nodes_.clear(); nodes_.emplace_back();
        std::array<uint32_t,17> count{},next{};
        for (auto len:lens) { if(len>16)throw std::runtime_error("invalid huffman length"); if(len)++count[len]; }
        unsigned code=0;
        for (unsigned i=1;i<=16;++i) {
            code=(code+count[i-1])<<1;
            next[i]=code;
            if (code+count[i]>(1u<<i))throw std::runtime_error("oversubscribed huffman tree");
        }
        for(int sym=0;sym<(int)lens.size();++sym) {
            unsigned len=lens[static_cast<size_t>(sym)]; if (!len)continue;
            code=next[len]++; int index=0;
            for(int depth=int(len)-1;depth>=0;--depth) {
                int bit=(code>>depth)&1;
                int child=nodes_[static_cast<size_t>(index)].child[bit];
                if(child==-1) { child=(int)nodes_.size();nodes_[static_cast<size_t>(index)].child[bit]=child;nodes_.emplace_back(); }
                index=child;
            }
            if(nodes_[static_cast<size_t>(index)].val>=0)throw std::runtime_error("duplicate huffman code");
            nodes_[static_cast<size_t>(index)].val=sym;
        }
        if(nodes_.size()==1)throw std::runtime_error("empty huffman tree");
    }
    unsigned read(BitReader& br) const {
        if(direct_>=0)return (unsigned)direct_;
        int at=0;
        for(int i=0;i<=16;++i) {
            at=nodes_[static_cast<size_t>(at)].child[br.get(1)];
            if(at<0)throw std::runtime_error("bad huffman stream");
            if(nodes_[static_cast<size_t>(at)].val>=0)return (unsigned)nodes_[static_cast<size_t>(at)].val;
        }
        throw std::runtime_error("huffman code too long");
    }
};
void readPt(BitReader& br, Huffman& tree, int nn, int bits, int special) {
    int n=(int)br.get(bits);
    if(n==0) {tree.single((int)br.get(bits),nn);return;}
    if(n>nn)throw std::runtime_error("invalid pt table length");
    std::vector<unsigned> lengths(static_cast<size_t>(nn),0);
    for(int i=0;i<n;) {
        unsigned c=br.get(3);
        if(c==7){while(br.peek(1)) {br.get(1);++c;if(c>16)throw std::runtime_error("bad pt code");}br.get(1);}
        lengths[static_cast<size_t>(i++)]=c;
        if(i==special) {
            int z=(int)br.get(2);
            if(i+z>n)throw std::runtime_error("pt zero run outside table");
            i+=z;
        }
    }
    tree.build(lengths,nn);
}
void readC(BitReader& br, Huffman& tree, const Huffman& pt) {
    constexpr int nc=510;
    int n=(int)br.get(9);
    if(n==0) {tree.single((int)br.get(9),nc);return;}
    if(n>nc)throw std::runtime_error("invalid c table length");
    std::vector<unsigned> lengths(nc,0);
    for(int i=0;i<n;) {
        unsigned c=pt.read(br);
        if(c<=2) {
            int run=c==0?1:(c==1?int(br.get(4))+3:int(br.get(9))+20);
            if(i+run>n)throw std::runtime_error("invalid length run");
            i+=run;
        } else {
            if(c>18)throw std::runtime_error("invalid c code length");
            lengths[static_cast<size_t>(i++)]=c-2;
        }
    }
    tree.build(lengths,nc);
}
std::vector<uint8_t> decompress(const uint8_t* data, size_t packed, size_t original, int method) {
    if(method==0)return std::vector<uint8_t>(data,data+original);
    const unsigned bits = method==4?12:method==5?13:method==6?15:16;
    const unsigned dictSize=1u<<bits;
    std::vector<uint8_t> dictionary(dictSize,0x20), output;
    output.reserve(original);
    unsigned loc=0,remaining=0;
    BitReader br(data,packed);
    Huffman pt,c,pos;
    while(output.size()<original) {
        if(remaining==0) {
            remaining=br.get(16);
            if(!remaining)throw std::runtime_error("empty LHA block");
            readPt(br,pt,19,5,3);
            readC(br,c,pt);
            readPt(br,pos,bits<=13?14:bits==15?16:17,bits<=13?4:5,-1);
        }
        --remaining;
        const unsigned ch=c.read(br);
        if(ch<256) {
            output.push_back((uint8_t)ch);dictionary[loc]=(uint8_t)ch;loc=(loc+1)&(dictSize-1);
        } else {
            const unsigned length=ch-253; // c - (256 - THRESHOLD)
            const unsigned j=pos.read(br);
            const unsigned offset=j?((1u<<(j-1))+br.get(static_cast<int>(j-1))):0;
            if(length>original-output.size()||length>256||offset>=dictSize)throw std::runtime_error("invalid LHA backref");
            unsigned readPos=(loc-offset-1)&(dictSize-1);
            for(unsigned k=0;k<length;++k) {
                uint8_t value=dictionary[(readPos+k)&(dictSize-1)];
                output.push_back(value);dictionary[loc]=value;loc=(loc+1)&(dictSize-1);
            }
        }
    }
    return output;
}
uint16_t crc16(const uint8_t* p,size_t n) {
    uint16_t crc=0;
    for(size_t j=0;j<n;++j){crc^=p[j];for(int i=0;i<8;i++)crc=(crc&1)?((crc>>1)^0xa001):(crc>>1);}
    return crc;
}
} // anonymous
bool extractBounded(const std::vector<uint8_t>& archive, std::vector<Entry>& out, std::string& error, size_t& remainingBytes) {
    try {
        out.clear();
        const auto& b=archive;size_t off=0;size_t total=0;
        while(off<b.size()) {
            if(b[off]==0)break; // level 0/1 archive terminator
            if(b.size()-off<24)throw std::runtime_error("short LHA header");
            const uint8_t headerSize=b[off],level=b[off+20];
            if(level!=0)throw std::runtime_error("currently supported: LHA level-0 archives");
            if(headerSize<22||size_t(headerSize)+2>b.size()-off)throw std::runtime_error("invalid LHA header size");
            const size_t headerEnd=off+2+headerSize;
            const size_t nameLen=b[off+21];
            if(off+22+nameLen+2>headerEnd)throw std::runtime_error("invalid LHA filename length");
            std::string method((const char*)&b[off+2],5);
            int compression = method=="-lh0-"?0:method=="-lh4-"?4:method=="-lh5-"?5:method=="-lh6-"?6:method=="-lh7-"?7:-1;
            const uint32_t compressed=le32(&b[off+7]),original=le32(&b[off+11]);
            const size_t dataOffset=headerEnd;
            if(original>8u*1024u*1024u||compressed>8u*1024u*1024u||
               total+original>32u*1024u*1024u||compressed>b.size()-dataOffset)
                throw std::runtime_error("LHA entry limit or truncated data");
            const std::string name((const char*)&b[off+22],nameLen);
            // Archives may include -lhd- directory entries, README files or
            // other data unrelated to the TFMX tune. Skip their payloads; do
            // not require an external decompressor for them.
            if(compression<0) {
                std::string clean=name.substr(0,name.find('\0'));
                std::replace(clean.begin(),clean.end(),'\\','/');
                const auto slash=clean.find_last_of('/');
                const std::string base=clean.substr(slash==std::string::npos?0:slash+1);
                std::string folded=base;
                std::transform(folded.begin(),folded.end(),folded.begin(),
                    [](unsigned char c){return static_cast<char>(std::tolower(c));});
                if(method=="-lhd-" || (folded.rfind("mdat.",0)!=0 &&
                                      folded.rfind("smpl.",0)!=0)) {
                    off=dataOffset+compressed;
                    continue;
                }
                throw std::runtime_error("unsupported LHA method: "+method);
            }
            if(compression==0&&compressed!=original)throw std::runtime_error("invalid uncompressed entry");
            if (original > remainingBytes) throw std::runtime_error("nested LHA expansion budget exceeded");
            remainingBytes -= original;
            auto content=decompress(b.data()+dataOffset,compressed,original,compression);
            const uint16_t expected=le16(&b[off+22+nameLen]);
            if(crc16(content.data(),content.size())!=expected)throw std::runtime_error("LHA CRC mismatch: "+name);
            total+=content.size();out.push_back({name,std::move(content)});
            if(out.size()>256)throw std::runtime_error("too many LHA entries");
            off=dataOffset+compressed;
        }
        if(out.empty())throw std::runtime_error("LHA archive has no entries");
        return true;
    } catch(const std::exception& e) {error=e.what();out.clear();return false;}
}
bool extract(const std::vector<uint8_t>& archive, std::vector<Entry>& out, std::string& error) {
    size_t remaining = (std::numeric_limits<size_t>::max)();
    return extractBounded(archive, out, error, remaining);
}
} // namespace tfmx_lha
