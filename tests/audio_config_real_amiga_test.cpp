// Decode a real Future Composer tune with all six mixer settings.
#include "../src/amiga_oversampling.h"
#include "../fc/tfmxaudiodecoder.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>
int main(int argc,char** argv) {
    if(argc!=2) return 2;
    std::ifstream file(argv[1],std::ios::binary);
    std::vector<char> bytes(std::istreambuf_iterator<char>{file},{});
    assert(bytes.size()>16);
    for(unsigned hz : {44100u,48000u}) {
        for(unsigned factor : {2u,4u,8u}) {
            AudioSettings config{hz,factor};
            std::unique_ptr<void,void(*)(void*)> dec(tfmxdec_new(),tfmxdec_delete);
            assert(dec && tfmxdec_init(dec.get(),bytes.data(),static_cast<uint32_t>(bytes.size()),0));
            tfmxdec_mixer_init(dec.get(),config.MixerRate(),16,2,0,75);
            tfmxdec_set_loop_mode(dec.get(),0);
            Amiga4xDownsampler downsampler(config);
            std::vector<int16_t> hi(1024*factor*2), lo(1024*2);
            size_t nonzero=0, total=0;
            for(unsigned block=0;block<30 && !tfmxdec_song_end(dec.get());++block) {
                tfmxdec_buffer_fill(dec.get(),hi.data(),static_cast<unsigned>(hi.size()*sizeof(int16_t)));
                assert(downsampler.Process(hi.data(),hi.size()/2,lo.data())==1024);
                for(int16_t s:lo) if(s) ++nonzero;
                total+=1024;
            }
            assert(total>=10240 && nonzero>200);
            std::printf("Amiga real song %u Hz / %ux: %zu frames, %zu nonzero OK\n",hz,factor,total,nonzero);
        }
    }
}
