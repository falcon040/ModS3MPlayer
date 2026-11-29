// argv: badcat_i.dat afterbur.dat Echoes.sid Echofied_6581.sid synthetic2.sid synthetic3.sid
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include "FilterModelConfig6581.h"
#include "FilterModelConfig8580.h"
#include <cassert>
#include <algorithm>
#include <iostream>
#include <vector>
#include <cstdint>
struct Capture {std::vector<short> pcm,scope;};
static Capture render(const char* file,unsigned rate,bool digi){
    SidTune t(file);assert(t.getStatus());auto info=t.getInfo();unsigned chips=info->sidChips();t.selectSong(info->startSong());
    ReSIDfpBuilder b("digi regression");assert(b.create(chips)==chips);b.setVoiceStereo(chips==1);
    sidplayfp p;SidConfig c=p.config();c.frequency=rate;c.playback=SidConfig::STEREO;c.sidEmulation=&b;c.powerOnDelay=0;c.playSidDigi=digi;
    assert(p.config(c)&&p.load(&t));Capture out;out.pcm.resize(rate*2);if(chips==1)out.scope.resize(rate*3);
    for(unsigned i=0;i<rate;){unsigned n=std::min(1009u,rate-i);auto got=chips==1?p.playWithVoiceScope(out.pcm.data()+2*i,2*n,out.scope.data()+3*i):p.play(out.pcm.data()+2*i,2*n);assert(got==2*n);i+=n;}
    return out;
}
int main(int argc,char**argv){assert(argc>=3);auto* a=reSIDfp::FilterModelConfig6581::getInstance();auto* b=reSIDfp::FilterModelConfig8580::getInstance();unsigned cases=0;
    for(int f=1;f<argc;++f)for(unsigned r:{88200u,96000u,176400u,192000u,352800u,384000u}){
        int na=a->noisePosition(),nb=b->noisePosition();auto x=render(argv[f],r,false);a->restoreNoisePosition(na);b->restoreNoisePosition(nb);auto y=render(argv[f],r,true);
        uint64_t dl=0,dr=0;for(size_t i=0;i<x.pcm.size();i+=2){dl+=std::abs(int(x.pcm[i])-y.pcm[i]);dr+=std::abs(int(x.pcm[i+1])-y.pcm[i+1]);}
        if(f<=2){assert(dr>10000&&dr>dl*2);}else{assert(x.pcm==y.pcm&&x.scope==y.scope);}
        std::cout<<argv[f]<<" "<<r<<" deltaL="<<dl<<" deltaR="<<dr<<" scopesEqual="<<(x.scope==y.scope)<<" PASS\n";++cases;
    }std::cout<<cases<<" cases\n";
}
