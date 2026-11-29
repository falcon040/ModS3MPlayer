// Verify actual XM tracker voices map in blocks of four to four display lanes.
// 8, 12 and 16 channel fixtures are derived in memory from the same real
// 4-channel FastTracker module. The renderer's audible stereo PCM must remain
// bit-for-bit identical with or without capture.
#include "../third_party/openmpt/lite/lite_codec.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

static std::uint16_t Get16(const std::vector<char>& data, size_t pos) {
    return static_cast<std::uint8_t>(data[pos]) |
        (static_cast<unsigned>(static_cast<std::uint8_t>(data[pos+1])) << 8);
}
static void Put16(std::vector<char>& data, size_t pos, unsigned value) {
    data[pos] = static_cast<char>(value & 255);
    data[pos+1] = static_cast<char>((value >> 8) & 255);
}
static std::vector<char> ExpandXM(const std::vector<char>& source, unsigned channels) {
    if (source.size() < 350 || channels < 4 || channels > 32 || channels%4 ||
        Get16(source, 68) != 4 || Get16(source, 336+7) != 1280 ||
        Get16(source, 336+5) != 64) return {};
    constexpr size_t pattern = 345;
    const unsigned copies = channels/4;
    std::vector<char> result;
    result.reserve(source.size() + (copies-1)*1280);
    result.insert(result.end(), source.begin(), source.begin()+pattern);
    for (size_t row=0; row<64; ++row) {
        const auto begin = source.begin()+pattern+row*20;
        for (unsigned c=0; c<copies; ++c) result.insert(result.end(), begin, begin+20);
    }
    result.insert(result.end(), source.begin()+pattern+1280, source.end());
    Put16(result,68,channels);
    Put16(result,336+7,1280*copies);
    return result;
}
int main(int argc,char** argv) {
    if(argc!=2) return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<char> source(std::istreambuf_iterator<char>{in},{});
    if(source.empty()) return 3;
    for(unsigned channels : {4u,8u,12u,16u,20u}) {
        auto bytes=ExpandXM(source,channels);
        if(bytes.empty()) return 4;
        auto* with=OpenMPTLiteCreateXM(bytes.data(),bytes.size(),88200);
        auto* plain=OpenMPTLiteCreateXM(bytes.data(),bytes.size(),88200);
        if(!with||!plain) {std::cerr<<"load failed channels="<<channels<<"\n";return 5;}
        std::array<std::uint64_t,4> counts{};
        std::vector<int16_t> pcmA(4096*2), pcmB(4096*2), scope(4096*4);
        for(int block=0;block<44;++block) { // about 2 seconds of tracker audio
            const auto a=OpenMPTLiteRenderWithScopes(with,pcmA.data(),scope.data(),4096);
            const auto b=OpenMPTLiteRender(plain,pcmB.data(),4096);
            if(a!=b||!std::equal(pcmA.begin(),pcmA.begin()+a*2,pcmB.begin())) {
                std::cerr<<"stereo changed at channels="<<channels<<"\n";return 6;
            }
            for(size_t frame=0;frame<a;++frame)
                for(int lane=0;lane<4;++lane) counts[lane]+=(scope[frame*4+lane]!=0);
            if(a==0) break;
        }
        OpenMPTLiteDestroy(with); OpenMPTLiteDestroy(plain);
        const unsigned wanted = channels<=4 ? channels : std::min(4u,channels/4);
        for(unsigned i=0;i<4;++i) {
            if((i<wanted)!=(counts[i]>0)) {
                std::cerr<<"bad lane "<<i<<" channels="<<channels<<" got="<<counts[i]<<"\n";
                return 7;
            }
        }
        std::cout << channels << " XM voices scope frames: " << counts[0] << ", "
                  << counts[1] << ", " << counts[2] << ", " << counts[3] << "\n";
    }
}
