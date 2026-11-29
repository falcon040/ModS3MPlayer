// An S3M file can store its notes on channel 7 while channels 0-6 are unused.
// The first visualization lane should then show that voice, without changing PCM.
#include "../third_party/openmpt/lite/lite_codec.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

int main(int argc, char **argv) {
    if (argc != 2) return 1;
    std::ifstream stream(argv[1],std::ios::binary);
    std::vector<char> bytes{std::istreambuf_iterator<char>(stream),std::istreambuf_iterator<char>()};
    if (bytes.size()<0x60 || (unsigned char)bytes[0x40]!=0xff ||
        (unsigned char)bytes[0x47]!=0) return 2;
    auto *a=OpenMPTLiteCreateS3M(bytes.data(),bytes.size(),176400);
    auto *b=OpenMPTLiteCreateS3M(bytes.data(),bytes.size(),176400);
    if (!a || !b) return 3;
    std::array<size_t,4> nonzero{};
    size_t frames=0;
    std::vector<std::int16_t> pcmA(4096*2),pcmB(4096*2),scopes(4096*4);
    for (int block=0;block<90;block++) {
        const auto got=OpenMPTLiteRenderWithScopes(a,pcmA.data(),scopes.data(),4096);
        const auto other=OpenMPTLiteRender(b,pcmB.data(),4096);
        if (got != other || !std::equal(pcmA.begin(),pcmA.begin()+got*2,pcmB.begin())) return 4;
        frames+=got;
        for(size_t i=0;i<got;i++)
            for(size_t c=0;c<4;c++) nonzero[c]+=(scopes[i*4+c]!=0);
        if (!got) break;
    }
    OpenMPTLiteDestroy(a); OpenMPTLiteDestroy(b);
    std::cout<<"S3M sparse voice counts: "<<nonzero[0]<<","<<nonzero[1]<<","<<nonzero[2]<<","<<nonzero[3]<<"\n";
    return frames > 0 && nonzero[0] > 100 && nonzero[1]==0 && nonzero[2]==0 && nonzero[3]==0 ? 0 : 5;
}
