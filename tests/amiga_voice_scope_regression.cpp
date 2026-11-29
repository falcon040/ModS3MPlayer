#include "../fc/tfmxaudiodecoder.h"
#include "../src/audio_settings.h"
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <vector>

struct Render {
 std::vector<int16_t> pcm;
 std::array<size_t,4> active{};
 int voices=0;bool ok=false;
};
Render decode(const char* fileName,AudioSettings cfg,bool scopeEnabled){
 Render r;
 std::ifstream f(fileName,std::ios::binary);
 std::vector<char> file{std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
 std::unique_ptr<void,void(*)(void*)> dec(tfmxdec_new(),tfmxdec_delete);
 if(!dec||file.empty()||!tfmxdec_init(dec.get(),file.data(),static_cast<uint32_t>(file.size()),0))return r;
 r.voices=tfmxdec_voices(dec.get());
 tfmxdec_mixer_init(dec.get(),cfg.MixerRate(),16,2,0,75);
 tfmxdec_set_loop_mode(dec.get(),0);
 const unsigned frames=1024*cfg.oversampling;
 std::vector<int16_t> pcm(frames*2), wave(frames*4);
 for(int block=0;block<10 && !tfmxdec_song_end(dec.get());++block){
  std::fill(wave.begin(),wave.end(),0);
  if(scopeEnabled)tfmxdec_set_scope(dec.get(),wave.data(),frames);
  tfmxdec_buffer_fill(dec.get(),pcm.data(),static_cast<uint32_t>(pcm.size()*2));
  if(scopeEnabled) {
   tfmxdec_set_scope(dec.get(),nullptr,0);
   for(size_t i=0;i<wave.size();++i)if(wave[i])++r.active[i%4];
  }
  r.pcm.insert(r.pcm.end(),pcm.begin(),pcm.end());
 }
 r.ok=!r.pcm.empty();return r;
}
int main(int argc,char**argv){
 if(argc<2) return 2;
 for(auto rate:{44100u,48000u})for(auto factor:{2u,4u,8u}){
  auto a=decode(argv[1],{rate,factor},false);
  auto b=decode(argv[1],{rate,factor},true);
  if(!a.ok||!b.ok||a.pcm!=b.pcm){std::cerr<<"Amiga PCM changed "<<rate<<"/"<<factor<<"\n";return 3;}
  size_t signal=0;for(auto n:b.active)signal+=n;
  if(signal<10){std::cerr<<"no Amiga scope data"<<"\n";return 4;}
  if(b.voices<=4)for(int i=b.voices;i<4;++i)if(b.active[i]){
   std::cerr<<"Amiga unused voice active"<<"\n";return 5;
  }
 }
 std::cout<<"Amiga: actual voice capture, bit-identical PCM, six settings OK\n";
}
