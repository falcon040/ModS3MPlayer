// Linux build: same SID/reSID source list as resid_playback_regression.cpp.
// Optional argument: path to the user's Afterburner PSID/DAT file (not bundled).
#include "../src/resid_backend.h"
#include "../src/configurable_downsampler.h"
#include "../sid/emucfg.h"
#include "../sid/sidtune.h"
#include "../sid/6510_.h"
#include "../sid/samples.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
extern sbyte sampleEmuSilence();
void SidScopeAttach(std::int16_t*, unsigned) noexcept;
void SidScopeDetach() noexcept;

static emuConfig config(emuEngine& e, AudioSettings s) {
    emuConfig c{}; e.getConfig(c);
    c.frequency=s.MixerRate(); c.bitsPerSample=SIDEMU_16BIT;
    c.sampleFormat=SIDEMU_SIGNED_PCM; c.channels=SIDEMU_STEREO;
    c.volumeControl=SIDEMU_FULLPANNING; c.memoryMode=MPU_BANK_SWITCHING;
    c.digiPlayerScans=0; return c;
}
static std::vector<int16_t> synthetic(AudioSettings s, bool sample, bool stereo) {
    emuEngine e; ResidPlayback r(false, stereo); auto cfg=config(e,s); assert(e.setConfig(cfg));
    assert(e.reset());
    // Synthetic unsigned 4-bit PCM sample, alternating nibbles.
    for(unsigned a=0x2000;a<0x2100;++a) c64mem1[a]=0xf1;
    if(sample) {
        c64mem2[0xd41e]=0; c64mem2[0xd41f]=0x20;
        c64mem2[0xd43d]=0; c64mem2[0xd43e]=0x21;
        c64mem2[0xd43f]=0; c64mem2[0xd45d]=100;
        c64mem2[0xd45e]=0; c64mem2[0xd45f]=0;
        c64mem2[0xd47d]=0; c64mem2[0xd41d]=0xff;
        sampleEmuCheckForInit(); assert(sampleEmuRout!=&sampleEmuSilence);
    }
    std::vector<int16_t> pcm(s.oversampling*2048*2),scope(s.oversampling*2048*4);
    SidScopeAttach(scope.data(),s.oversampling*2048);
    gResidHooks->render(pcm.data(),s.oversampling*2048);
    SidScopeDetach();
    if(!stereo) for(size_t i=0;i<pcm.size();i+=2) assert(pcm[i]==pcm[i+1]);
    for(size_t i=3;i<scope.size();i+=4) assert(scope[i]==0);
    if(sample) assert(gResidHooks->hasSignal());
    return pcm;
}
int main(int argc,char** argv) {
    for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u}) {
        AudioSettings s{rate,os};
        auto a=synthetic(s,false,false), b=synthetic(s,true,false);
        auto c=synthetic(s,false,true), d=synthetic(s,true,true);
        bool rightDigi=false;
        for(size_t i=0;i<a.size();i+=2) {
            assert(int(c[i])+c[i+1]==2*int(a[i]));
            assert(int(d[i])+d[i+1]==2*int(b[i]));
            if(std::abs(int(b[i])-a[i])>100) {
                assert(std::abs(int(d[i+1])-c[i+1]) >= std::abs(int(d[i])-c[i]));
                rightDigi=true;
            }
        }
        assert(rightDigi);
        assert(a!=b && !gResidHooks);
        std::cout<<rate<<"/"<<os<<" synthetic PlaySID sample audible\n";
    }
    if(argc<2) return 0;
    std::ifstream f(argv[1],std::ios::binary);
    std::vector<ubyte> bytes{std::istreambuf_iterator<char>(f),{}}; assert(!bytes.empty());
    for(unsigned rate:{44100u,48000u}) for(unsigned os:{2u,4u,8u}) {
        AudioSettings s{rate,os};
        for(unsigned sub=1;sub<=9;++sub) {
            sidTune tune(bytes.data(),static_cast<udword>(bytes.size()));
            emuEngine e; ResidPlayback r(false); auto cfg=config(e,s); assert(e.setConfig(cfg));
            assert(sidEmuInitializeSong(e,tune,sub));
            constexpr unsigned n=2048; std::vector<int16_t> high(n*os*2),out(n*2);
            ConfigurableDownsampler filter(s,true); bool digi=false, variation=false, stereo=false;
            for(unsigned block=0;block<rate*4/n;++block) {
                sidEmuFillBuffer(e,tune,high.data(),static_cast<udword>(high.size()*2));
                digi|=sampleEmuRout!=&sampleEmuSilence;
                assert(filter.Process(high.data(),n*os,out.data())==n);
                auto mm=std::minmax_element(out.begin(),out.end());
                variation|=*mm.second-*mm.first>100;
                for(unsigned i=0;i<n;++i) stereo |= std::abs(int(out[i*2])-int(out[i*2+1]))>100;
            }
            assert(variation && stereo); if(sub==1) assert(digi);
            std::cout<<rate<<"/"<<os<<" Afterburner sub "<<sub<<" digi="<<digi<<"\n";
        }
    }
}
