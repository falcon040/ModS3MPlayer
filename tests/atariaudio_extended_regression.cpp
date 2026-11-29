// Native AtariAudio tests, independent of WinMM. Run with ASan/UBSan for loader mutation tests.
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
#include "../third_party/atariaudio/src/SteDac.h"
#include "../third_party/atariaudio/src/ym2149c.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <random>
#include <vector>
using Bytes=std::vector<uint8_t>;
using Render=std::unique_ptr<AtariAudioRenderer,decltype(&AtariAudioRenderer::Destroy)>;
static Render make(const Bytes& b,unsigned rate=44100){return Render(AtariAudioRenderer::Create(b.data(),uint32_t(b.size()),rate),AtariAudioRenderer::Destroy);}
static void u16(Bytes& b,unsigned n){b.push_back(uint8_t(n>>8));b.push_back(uint8_t(n));}
static void u32(Bytes& b,uint32_t n){u16(b,n>>16);u16(b,n);}
static Bytes ym4(bool wide,bool inter){
    Bytes b={'Y','M','4','!','L','e','O','n','A','r','D','!'};u32(b,12);u32(b,inter?1:0);if(wide)u32(b,1);else u16(b,1);u32(b,0);u32(b,64);
    for(int i=0;i<64;++i)b.push_back(uint8_t(i&1?220:20));b.insert(b.end(),{'T',0,'A',0,'C',0});
    Bytes rows;for(int i=0;i<12;++i){uint8_t r[16]={100,0x10,211,0,61,0xf0,0x20,0x38,12,10,8,0,0,255,100,0};if(i==0)r[1]|=0x40;if(i==3){r[3]=0x30;r[8]|=0x20;r[10]=0;r[15]=200;}rows.insert(rows.end(),r,r+16);}
    if(inter)for(int c=0;c<16;++c)for(int i=0;i<12;++i)b.push_back(rows[i*16+c]);else b.insert(b.end(),rows.begin(),rows.end());b.insert(b.end(),{'E','n','d','!'});return b;
}
static Bytes ym6(bool sinus){
    Bytes b={'Y','M','6','!','L','e','O','n','A','r','D','!'};u32(b,12);u32(b,0);u16(b,0);u32(b,2000000);u16(b,50);u32(b,0);u16(b,0);b.insert(b.end(),{'T',0,'A',0,'C',0});
    for(int i=0;i<12;++i){uint8_t r[16]={100,uint8_t(sinus?0x90:0),211,0,61,0,0x20,0x3f,15,0,0,0,0,255,100,0};b.insert(b.end(),r,r+16);}b.insert(b.end(),{'E','n','d','!'});return b;
}
static Bytes sndh(bool withTime,bool withFrames){
    Bytes b(16,0);b[0]=0x60;b[4]=0x60;b[8]=0x60;memcpy(b.data()+12,"SNDH",4);
    b.insert(b.end(),{'T','I','T','L','T',0,'#','#','0','1'});
    if(withTime){b.insert(b.end(),{'T','I','M','E'});if(b.size()&1)b.push_back(0);u16(b,3);}
    if(withFrames){b.insert(b.end(),{'F','R','M','S'});u32(b,600);}
    b.insert(b.end(),{'T','A','6','0',0,'H','D','N','S'});if(b.size()&1)b.push_back(0);unsigned end=unsigned(b.size());for(int p:{0,4,8}){b[p+2]=uint8_t((end-p-2)>>8);b[p+3]=uint8_t(end-p-2);}b.insert(b.end(),{0x4e,0x75});return b;
}
int main(int argc,char** argv){
    // Native pre-FIR fractional samples, not merely normalized PCM16.
    for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
        SteDac d;d.Reset(rate);int16_t lr[2],mono;float f[2];d.Mix(1,0,0,0,lr,mono,f);
        assert(std::abs(f[0]*32768.-0.8)<1e-5 && lr[0]==1);
        auto a=make(ym4(true,true),rate);assert(a&&a->InitSubSong(1,true));std::vector<float> pcm(rate/5*2);a->AudioRenderStereoFloat(pcm.data(),rate/5,nullptr);
        unsigned fractional=0;for(float v:pcm){assert(std::isfinite(v)&&v>=-1&&v<=1);fractional+=std::abs(v*32768.-std::round(v*32768.))>0.001;}assert(fractional>0);
    }std::cout<<"6 native Float32 YM / STE mixer precision cases PASS\n";
    // All three voices: stereo side is independent of the measured mono output.
    for(unsigned rate:{44100u,48000u,88200u,96000u,176400u,192000u,352800u,384000u})for(int voice=0;voice<3;++voice){
        Ym2149c y;y.Reset(rate,2000000,true);auto wr=[&](int r,int v){y.WritePort(0,r);y.WritePort(2,v);};wr(voice*2,125);wr(7,0x3f^(1<<voice));wr(8+voice,15);long long cross=0,energy=0;
        for(unsigned i=0;i<rate/5;++i){int mid=y.ComputeNextSample();cross+=int64_t(mid)*y.Side();energy+=int64_t(mid)*mid;}assert(energy>0);if(voice==0)assert(cross>0);if(voice==1)assert(cross==0);if(voice==2)assert(cross<0);
    }std::cout<<"24 YM ABC direction tests PASS\n";
    // Neutral, master attenuation, balance, tone, stock mixing.
    for(unsigned rate:{44100u,48000u,176400u,384000u}){
        SteDac d;d.Reset(rate);int16_t lr[2],mono;auto cmd=[&](int k,int v){d.Write16(0x24,0x7ff);d.Write16(0x22,uint16_t(0x400|(k<<6)|v));d.AdvanceMicrowire(128);};
        d.Mix(5000,1000,1000,500,lr,mono);assert(lr[0]==6000&&lr[1]==3600&&mono==4800);cmd(3,30);d.Mix(5000,0,0,0,lr,mono);assert(lr[0]==400&&lr[1]==400);cmd(3,40);cmd(5,10);d.Mix(5000,0,0,0,lr,mono);assert(lr[0]==400&&lr[1]==4000);cmd(5,20);cmd(4,10);d.Mix(5000,0,0,0,lr,mono);assert(lr[0]==4000&&lr[1]==400);cmd(4,20);cmd(0,0);d.Mix(5000,0,1000,0,lr,mono);assert(mono==800);cmd(0,1);
        auto power=[&](unsigned hz){double sum=0;for(unsigned i=0;i<rate/4;++i){int x=int(1000*std::sin(6.283185307179586*hz*i/rate));d.Mix(x,0,0,0,lr,mono);if(i>rate/8)sum+=double(mono)*mono;}return sum;};
        auto lo=power(50),hi=power(10000);cmd(1,12);assert(power(50)>lo*5);cmd(1,6);cmd(2,12);assert(power(10000)>hi*2);cmd(2,6);
    }std::cout<<"4 LMC control and tone-response matrices PASS\n";
    for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
        for(bool wide:{false,true})for(bool inter:{false,true}){auto b=ym4(wide,inter);auto a=make(b,rate),c=make(b,rate);assert(a&&c&&a->GetSongInfo().subsongCount==1&&a->GetSubsongDurationSample(1)==rate*12/50);assert(a->InitSubSong(1,true)&&c->InitSubSong(1,true));std::vector<int16_t> lr(rate/5*2),m(rate/5);a->AudioRenderStereo(lr.data(),rate/5,nullptr);c->AudioRender(m.data(),rate/5);bool side=false;for(size_t i=0;i<m.size();++i){assert(int(lr[i*2])+lr[i*2+1]==2*int(m[i]));side|=lr[i*2]!=lr[i*2+1];}assert(side);}
        auto a=make(ym6(true),rate),c=make(ym6(false),rate);assert(a&&c&&a->InitSubSong(1,true)&&c->InitSubSong(1,true));std::vector<int16_t> m(rate/5),n(rate/5);a->AudioRender(m.data(),uint32_t(m.size()));c->AudioRender(n.data(),uint32_t(n.size()));assert(m!=n&&*std::min_element(m.begin(),m.end())<0);
    }std::cout<<"24 YM4 stereo/mono and 6 sinus SID rendering tests PASS\n";
    for(unsigned rate:{44100u,384000u}){auto a=make(sndh(true,false),rate),b=make(sndh(false,true),rate),c=make(sndh(false,false),rate);assert(a&&b&&c);assert(a->GetSubsongDurationSample(1)==3ull*rate&&b->GetSubsongDurationSample(1)==10ull*rate&&c->GetSubsongDurationSample(1)==0);assert(a->InitSubSong(1,true));int16_t lr[128]{};a->AudioRenderStereo(lr,64,nullptr);assert(a->IsRunning());}std::cout<<"6 SNDH duration/unknown tests PASS\n";
    std::vector<Bytes> seeds{ym4(true,true),ym4(false,false),ym6(true),sndh(true,false),sndh(false,true)};
    for(int i=1;i<argc;++i){std::ifstream in(argv[i],std::ios::binary);if(in)seeds.emplace_back(std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>());}
    std::mt19937 rng(0x1979);unsigned accepts=0, renders=0;
    for(unsigned i=0;i<10000;++i){Bytes b=seeds[rng()%seeds.size()];if(b.empty())continue;switch(rng()%4){case 0:b.resize(rng()%b.size());break;case 1:for(int n=0;n<1+int(rng()%8);++n)b[rng()%b.size()]=uint8_t(rng());break;case 2:if(b.size()>3)b.resize(std::min<size_t>(b.size(),16+rng()%256));break;default:if(b.size()>=4)b[rng()%std::min<size_t>(b.size(),32)]^=uint8_t(1u<<(rng()%8));break;}
        auto a=make(b);if(!a)continue;++accepts;if(a->GetSongInfo().fileType==AtariAudioRenderer::eFileType::eYm&&a->InitSubSong(1,true)){int16_t lr[256]{};a->AudioRenderStereo(lr,128,nullptr);++renders;}
    }std::cout<<"10000 deterministic malformed-input mutations PASS; accepted="<<accepts<<", YM renders="<<renders<<"\n";
}
