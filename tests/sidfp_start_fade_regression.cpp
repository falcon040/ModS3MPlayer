// Build against the previous and updated libraries, then compare the captures.
// argv: output-directory music-file [music-file ...]
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include "FilterModelConfig6581.h"
#include "FilterModelConfig8580.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
struct Capture {std::vector<short> pcm,scope;};
int main(int argc,char** argv) {
    assert(argc>=3);
    auto* a=reSIDfp::FilterModelConfig6581::getInstance();
    auto* b=reSIDfp::FilterModelConfig8580::getInstance();
    for(int f=2;f<argc;++f) for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}) {
        SidTune tune(argv[f]); assert(tune.getStatus()); unsigned chips=tune.getInfo()->sidChips(); tune.selectSong(tune.getInfo()->startSong());
        ReSIDfpBuilder builder("start fade regression"); assert(builder.create(chips)==chips); builder.setVoiceStereo(chips==1);
        sidplayfp p; SidConfig c=p.config(); c.frequency=rate; c.playback=SidConfig::STEREO;c.sidEmulation=&builder;c.powerOnDelay=0;
        // Fixed noise generator positions before each independent run.
        a->restoreNoisePosition(0); b->restoreNoisePosition(0); assert(p.config(c)&&p.load(&tune));
        auto render=[&](unsigned chunk){Capture out;unsigned n=rate/4;out.pcm.resize(2*n);if(chips==1)out.scope.resize(3*n);
            for(unsigned i=0;i<n;){unsigned k=std::min(chunk,n-i);auto got=chips==1?p.playWithVoiceScope(out.pcm.data()+2*i,2*k,out.scope.data()+3*i):p.play(out.pcm.data()+2*i,2*k);assert(got==2*k);i+=k;}return out;};
        auto x=render(1009);
        const std::string stem=std::string(argv[1])+"/"+std::to_string(f-2)+"_"+std::to_string(rate);
        auto save=[&](const char* ext,const std::vector<short>& v){std::ofstream o(stem+ext,std::ios::binary);assert(o);o.write(reinterpret_cast<const char*>(v.data()),v.size()*sizeof(short));assert(o);};
        save(".pcm",x.pcm);save(".scope",x.scope);
        // Reset the same player (not just a new builder). Filter history after
        // reset can differ, so test the restarted first sample in Python.
        assert(p.reset());auto y=render(211);save(".restart",y.pcm);
        std::cout<<argv[f]<<" "<<rate<<" chips="<<chips<<" capture OK\n";
    }
}
