// Compare actual C64 playback with the same reference chip, enabled/disabled
// stereo extension. No WaveOut or GUI required.
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include "FilterModelConfig6581.h"
#include "FilterModelConfig8580.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <cstdint>
using namespace reSIDfp;
struct Capture{std::vector<short> pcm,scope;};
Capture render(const char* file,unsigned rate,bool stereo){
    SidTune tune(file);if(!tune.getStatus())throw std::runtime_error(tune.statusString());
    unsigned chips=tune.getInfo()->sidChips();tune.selectSong(tune.getInfo()->startSong());
    ReSIDfpBuilder builder("regression");if(builder.create(chips)!=chips)throw std::runtime_error(builder.error());
    builder.setVoiceStereo(stereo);
    sidplayfp p;SidConfig cfg=p.config();cfg.frequency=rate;cfg.playback=SidConfig::STEREO;cfg.sidEmulation=&builder;cfg.samplingMethod=SidConfig::RESAMPLE_INTERPOLATE;cfg.powerOnDelay=0;
    if(!p.config(cfg)||!p.load(&tune))throw std::runtime_error(p.error());
    Capture c;unsigned frames=rate; c.pcm.resize(2*frames);if(stereo&&chips==1)c.scope.resize(3*frames);
    // Uneven calls force leftovers to be moved in the internal mixer.
    for(unsigned done=0;done<frames;){unsigned n=std::min(1009u,frames-done);auto got=c.scope.empty()?p.play(c.pcm.data()+2*done,n*2):p.playWithVoiceScope(c.pcm.data()+2*done,n*2,c.scope.data()+3*done);if(got!=n*2)throw std::runtime_error(p.error());done+=n;}
    return c;
}
int main(int argc,char** argv){if(argc<2)return 2;unsigned count=0;bool ok=true;
    auto* a=FilterModelConfig6581::getInstance();auto* b=FilterModelConfig8580::getInstance();
    for(int i=1;i<argc;++i){SidTune t(argv[i]);if(!t.getStatus())return 2;unsigned chips=t.getInfo()->sidChips();
        for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
            int na=a->noisePosition(),nb=b->noisePosition();auto old=render(argv[i],rate,false);a->restoreNoisePosition(na);b->restoreNoisePosition(nb);auto st=render(argv[i],rate,true);
            bool exact=true;uint64_t diff=0,energy=0;unsigned lanes=0;bool pass=false;
            if(chips==1){for(size_t j=0;j<st.pcm.size();j+=2){exact&=old.pcm[j]==old.pcm[j+1] && int(st.pcm[j])+st.pcm[j+1]==2*int(old.pcm[j]);diff+=std::abs(int(st.pcm[j])-st.pcm[j+1]);}for(int k=0;k<3;++k){uint64_t sum=0;for(size_t j=k;j<st.scope.size();j+=3)sum+=std::abs(int(st.scope[j]));energy+=sum;lanes+=sum>1000;}pass=exact&&diff>1000&&energy>1000;}
            else{exact=old.pcm==st.pcm;pass=exact&&st.scope.empty();}
            std::cout<<argv[i]<<" chips="<<chips<<" rate="<<rate<<" exact="<<exact<<" stereoDiff="<<diff<<" activeScopes="<<lanes<<" "<<(pass?"PASS":"FAIL")<<'\n';ok&=pass;++count;
        }
    }std::cout<<count<<" full C64 player cases\n";return ok?0:1;
}
