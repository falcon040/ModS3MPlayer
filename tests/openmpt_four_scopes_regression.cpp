#include "lite/lite_codec.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
static std::vector<char> file(const char* p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}
int main(int argc, char **argv) {
    if (argc != 4) return 1;
    const std::array<unsigned, 6> rates{{88200,176400,352800,96000,192000,384000}};
    for (int which = 1; which <= 3; ++which) {
        auto bytes = file(argv[which]);
        if (bytes.empty()) return 2;
        for (auto rate : rates) {
            auto create = (which == 3 ? OpenMPTLiteCreateS3M : OpenMPTLiteCreateMOD);
            auto* with = create(bytes.data(),bytes.size(),rate);
            auto* without = create(bytes.data(),bytes.size(),rate);
            if (!with || !without) return 3;
            std::vector<int16_t> stereoA(4096*2), stereoB(4096*2), scope(4096*4);
            std::array<size_t,4> counts{};
            size_t frames = 0;
            for (int block=0;block<static_cast<int>(rate*6u/4096u + 1u);++block) {
                size_t a = OpenMPTLiteRenderWithScopes(with,stereoA.data(),scope.data(),4096);
                size_t b = OpenMPTLiteRender(without,stereoB.data(),4096);
                if(a!=b || !std::equal(stereoA.begin(),stereoA.begin()+a*2,stereoB.begin())) {
                    std::cerr<<"PCM changed for " << which << " rate " <<rate<<" at block " <<block<<"\n";return 4;
                }
                if(a==0)break;
                frames+=a;
                for(size_t f=0;f<a;f++) for(int c=0;c<4;c++)
                    if(scope[f*4+c])counts[c]++;
            }
            OpenMPTLiteDestroy(with);
            OpenMPTLiteDestroy(without);
            if (!frames) return 5;
            if (which == 1 && std::any_of(counts.begin(),counts.end(),[](size_t n){return n == 0;})) {
                std::cerr<<"four-channel MOD missing voice at "<<rate<<"\n";return 6;
            }
            std::cout<<(which==3?"S3M":which==2?"MOD":"M15")<<" "<<rate
                     <<"Hz, output PCM identical, 4 voice counts "
                     <<counts[0]<<","<<counts[1]<<","<<counts[2]<<","<<counts[3]<<"\n";
        }
    }
    return 0;
}
