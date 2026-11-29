// XM regression for the compact OpenMPT bridge: reject cross-format input,
// verify non-silent PCM, six mixer sample rates and unchanged stereo when
// scope capture is enabled. No public libopenmpt API is used.
#include "../third_party/openmpt/lite/lite_codec.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

static std::vector<char> ReadFile(const char* path) {
    std::ifstream f(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

int main(int argc, char** argv) {
    if (argc != 4) { std::cerr << "Usage: test mod s3m xm\n"; return 1; }
    const auto mod = ReadFile(argv[1]);
    const auto s3m = ReadFile(argv[2]);
    const auto xm = ReadFile(argv[3]);
    if (mod.empty() || s3m.empty() || xm.empty()) return 2;
    auto wrongFormat = [](OpenMPTLiteModule* p) {
        if (!p) return false;
        OpenMPTLiteDestroy(p);
        return true;
    };
    if (wrongFormat(OpenMPTLiteCreateMOD(xm.data(),xm.size(),44100)) ||
        wrongFormat(OpenMPTLiteCreateS3M(xm.data(),xm.size(),44100)) ||
        wrongFormat(OpenMPTLiteCreateXM(mod.data(),mod.size(),44100)) ||
        wrongFormat(OpenMPTLiteCreateXM(s3m.data(),s3m.size(),44100))) {
        std::cerr << "Cross-format loader accepted wrong input\n";
        return 3;
    }
    const std::array<uint32_t, 6> rates{{88200,176400,352800,96000,192000,384000}};
    for (uint32_t rate : rates) {
        for (int format=0; format<3; ++format) {
            const auto& data = format==0 ? mod : format==1 ? s3m : xm;
            auto create = format==0 ? OpenMPTLiteCreateMOD :
                          format==1 ? OpenMPTLiteCreateS3M : OpenMPTLiteCreateXM;
            OpenMPTLiteModule* withScopes=create(data.data(),data.size(),rate);
            OpenMPTLiteModule* without=create(data.data(),data.size(),rate);
            if (!withScopes || !without) {
                std::cerr << "Load failed format=" << format << " rate=" << rate << "\n";
                OpenMPTLiteDestroy(withScopes); OpenMPTLiteDestroy(without);
                return 4;
            }
            if (OpenMPTLiteDuration(withScopes) <= 0.0) return 5;
            std::vector<int16_t> stereoA(4096*2),stereoB(4096*2),voices(4096*4);
            size_t frames=0, nonzero=0;
            std::array<size_t,4> activeVoices{};
            for (uint32_t block=0; block<rate * 2u / 4096u + 1u; ++block) {
                const size_t a=OpenMPTLiteRenderWithScopes(withScopes,stereoA.data(),voices.data(),4096);
                const size_t b=OpenMPTLiteRender(without,stereoB.data(),4096);
                if (a!=b || !std::equal(stereoA.data(), stereoA.data()+a*2, stereoB.data())) {
                    std::cerr << "Scope altered PCM\n";
                    return 6;
                }
                if (!a) break;
                frames += a;
                for(size_t j=0;j<a*2;++j) nonzero += stereoA[j]!=0;
                if(format==2) {
                    for(size_t f=0; f<a; ++f)
                        for(size_t ch=0; ch<4; ++ch)
                            activeVoices[ch] += (voices[f*4+ch] != 0);
                }
            }
            OpenMPTLiteDestroy(withScopes); OpenMPTLiteDestroy(without);
            if (!frames || !nonzero) {
                std::cerr << "No PCM format=" << format << " rate=" << rate << " frames="<<frames<<"\n";
                return 7;
            }
            if(format==2 && std::any_of(activeVoices.begin(),activeVoices.end(),
                            [](size_t n){return n==0;})) {
                std::cerr << "XM four-voice capture missing channel at " << rate << " Hz\n";
                return 8;
            }
            std::cout << (format==0?"MOD":format==1?"S3M":"XM") << ' ' << rate
                      << " Hz " << frames << " frames, " << nonzero << " nonzero\n";
        }
    }
    return 0;
}
