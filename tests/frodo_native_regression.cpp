#include "../src/frodo_backend.h"
#include "../src/audio_settings.h"
#include "../sid/emucfg.h"
#include "../sid/6510_.h"
#include "../sid/samples.h"
#include <cassert>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
extern sbyte sampleEmuSilence();
void SidScopeAttach(int16_t*,unsigned) noexcept;
void SidScopeDetach() noexcept;
struct Result{std::vector<float> audio;std::vector<int16_t> scopes;};
static Result render(AudioSettings s,bool model,bool digi,bool filtered,bool split,unsigned voice){
 emuEngine e;FrodoPlayback p(model);emuConfig c{};e.getConfig(c);c.frequency=s.MixerRate();c.bitsPerSample=SIDEMU_16BIT;c.sampleFormat=SIDEMU_SIGNED_PCM;c.channels=SIDEMU_STEREO;c.volumeControl=SIDEMU_FULLPANNING;c.digiPlayerScans=0;assert(e.setConfig(c)&&e.reset());
 auto w=[](unsigned r,unsigned v){gResidHooks->write(r,v);};unsigned b=voice*7;
 if(!digi){w(b,0);w(b+1,0x20);w(b+5,0);w(b+6,0xf0);w(b+4,0x21);w(21,7);w(22,0xd0);w(23,filtered?1u<<voice:0);w(24,filtered?0x1f:15);}
 else {for(unsigned a=0x2000;a<0x2100;++a)c64mem1[a]=0xf1;c64mem2[0xd41e]=0;c64mem2[0xd41f]=0x20;c64mem2[0xd43d]=0;c64mem2[0xd43e]=0x21;c64mem2[0xd43f]=0;c64mem2[0xd45d]=100;c64mem2[0xd45e]=0;c64mem2[0xd45f]=0;c64mem2[0xd47d]=0;c64mem2[0xd41d]=0xff;sampleEmuCheckForInit();assert(sampleEmuRout!=&sampleEmuSilence);}
 unsigned n=s.MixerRate()/10;Result r;r.audio.resize(n*2);r.scopes.resize(n*4);std::vector<int16_t> pcm(n*2);gResidFloatCapture={pcm.data(),r.audio.data(),n*2};SidScopeAttach(r.scopes.data(),n);
 if(split){unsigned offset=0;while(offset<n){unsigned k=std::min(n-offset,137u+offset%131u);gResidHooks->render(pcm.data()+offset*2,k);offset+=k;}}
 else gResidHooks->render(pcm.data(),n);
 SidScopeDetach();gResidFloatCapture={};assert(!p.Failed());bool fractional=false;
 for(unsigned i=0;i<n*2;++i){double v=r.audio[i]*32768.;assert(std::isfinite(v)&&v>=-32768&&v<=32767&&std::abs(v-pcm[i])<=.501);fractional|=std::abs(v-std::round(v))>.001;}if(!digi)assert(fractional);
 for(unsigned i=0;i<n;++i){assert(r.scopes[4*i+3]==0);if(digi)for(unsigned j=0;j<3;++j)assert(r.scopes[4*i+j]==0);}
 return r;
}
int main(){unsigned cases=0;for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(bool model:{false,true}){AudioSettings s{rate,os};for(bool f:{false,true})for(unsigned ch=0;ch<3;++ch){auto a=render(s,model,false,f,false,ch),b=render(s,model,false,f,true,ch);assert(a.audio==b.audio&&a.scopes==b.scopes);double l=0,r=0;for(unsigned i=a.audio.size()/4;i<a.audio.size()/2;++i){l+=a.audio[2*i]*a.audio[2*i];r+=a.audio[2*i+1]*a.audio[2*i+1];}assert(ch==1?r>l*1.3:l>r*1.3);++cases;}
 auto d=render(s,model,true,false,false,0);double l=0,r=0;for(unsigned i=0;i<d.audio.size()/2;++i){l+=d.audio[2*i]*d.audio[2*i];r+=d.audio[2*i+1]*d.audio[2*i+1];}assert(r>l*1.3&&r>0);++cases;}
 assert(!gResidHooks&&!gResidExecutionGuard);std::cout<<cases<<" native stereo/capture/PlaySID digi cases passed\n";}
