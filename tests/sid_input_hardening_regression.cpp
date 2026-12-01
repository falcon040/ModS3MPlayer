#include "../sid/info_.h"
#include "../sid/smart.h"
#include "../sid/6510_.h"
#include "../sid/samples.h"
#include "../sid/emucfg.h"
#include "../sid/player.h"
#include "../src/frodo_backend.h"
#include <cassert>
#include <cstring>
#include <iostream>
#include <random>
#include <vector>
#include <limits>
struct Tune: sidTune {
    Tune():sidTune(static_cast<const char*>(nullptr)){}
    using sidTune::INFO_fileSupport;
    using sidTune::PSID_fileSupport;
    using sidTune::MUS_fileSupport;
    using sidTune::SID_fileSupport;
    using sidTune::infoString;
};
static void be(std::vector<ubyte>& b,unsigned n){for(int i=24;i>=0;i-=8)b.push_back(ubyte(n>>i));}
static std::vector<ubyte> icon(bool bitmap){
    DiskObject d{}; d.Magic[0]=0xe3;d.Magic[1]=0x10;d.Version[1]=1;d.Type=WB_PROJECT;
    if(bitmap){d.Gadget.Flags[1]=GFLG_GADGIMAGE;d.Gadget.pGadgetRender[3]=1;d.Gadget.pSelectRender[3]=1;}
    std::vector<ubyte>b(sizeof(d));std::memcpy(b.data(),&d,sizeof(d));
    if(bitmap) for(int j=0;j<2;++j){Image i{};i.Width[1]=16;i.Height[1]=2;i.Depth[1]=1;i.PlanePick=1;auto p=reinterpret_cast<const ubyte*>(&i);b.insert(b.end(),p,p+sizeof(i));b.insert(b.end(),4,0);}
    be(b,0);be(b,28);
    for(auto s:{"ADDRESS=0,1000,1001","SONGS=1,1","SPEED=0","NAME=Test","AUTHOR=Test","COPYRIGHT=Test"}){auto n=std::strlen(s)+1;be(b,unsigned(n));b.insert(b.end(),s,s+n);}
    return b;
}
// Deterministic failure injection at CPU and scheduler boundaries.
struct StopHook final : ResidHooks {
    enum Point { None, Step, Write, Render, End } point=None;
    std::atomic_bool cancel{false};
    ResidExecutionGuard guard{false,&cancel};
    unsigned steps=0,writes=0,renders=0,begins=0,ends=0;
    StopHook(){assert(!gResidHooks&&!gResidExecutionGuard);gResidHooks=this;gResidExecutionGuard=&guard;}
    ~StopHook(){gResidHooks=nullptr;gResidExecutionGuard=nullptr;}
    void configure(unsigned,unsigned) noexcept override {}
    void reset() noexcept override {}
    void beginReplay() noexcept override {++begins;}
    void endReplay() noexcept override {++ends;if(point==End)cancel=true;}
    void cpuStep(unsigned) noexcept override {++steps;if(point==Step)cancel=true;}
    void write(unsigned,unsigned) noexcept override {++writes;if(point==Write)guard.failed=true;}
    unsigned read(unsigned) noexcept override {return 0;}
    void* render(void* b,unsigned) noexcept override {++renders;if(point==Render)guard.failed=true;return b;}
    bool hasSignal() const noexcept override {return false;}
};
static std::vector<ubyte> program(){
    std::vector<ubyte> p(124,0);p[0]='P';p[1]='S';p[2]='I';p[3]='D';p[5]=2;p[7]=124;
    p[8]=p[10]=p[12]=0x10;p[13]=1;p[15]=p[17]=1;
    p.insert(p.end(),{0x60,0xa9,0x0f,0x8d,0x18,0xd4,0x60});return p;
}
static void cpuSchedulerTests(){
    for(auto point:{StopHook::Step,StopHook::Write,StopHook::Render,StopHook::End}){
        emuEngine e;emuConfig cfg{};e.getConfig(cfg);cfg.digiPlayerScans=0;cfg.channels=SIDEMU_STEREO;
        assert(e.setConfig(cfg)&&e.reset());StopHook hook;
        auto p=program();sidTune tune(p.data(),p.size());assert(tune.getStatus());
        assert(sidEmuInitializeSong(e,tune,1));hook.steps=hook.writes=0;hook.point=point;
        int16_t pcm[4096];std::fill_n(pcm,4096,12345);
        sidEmuFillBuffer(e,tune,pcm,sizeof(pcm));
        assert(hook.guard.failed && hook.begins==hook.ends);
        if(point==StopHook::Step){assert(hook.steps==1&&hook.writes==0&&hook.renders==0);}
        if(point==StopHook::Write){assert(hook.steps==2&&hook.writes==1&&hook.renders==0);}
        if(point==StopHook::End){assert(hook.begins==1&&hook.renders==0);}
        if(point==StopHook::Render){assert(hook.renders==1);}
        for(auto sample:pcm)assert(sample==12345);
        const auto steps=hook.steps;sidEmuFillBuffer(e,tune,pcm,sizeof(pcm));assert(hook.steps==steps);
    }
    {emuEngine e;StopHook hook;hook.point=StopHook::Step;auto p=program();sidTune tune(p.data(),p.size());
     assert(!sidEmuInitializeSong(e,tune,1)&&hook.guard.failed&&hook.steps==1);}
}
int main(){const ubyte raw[]={0,0x10,0x60,0x60};Tune t;unsigned cases=0;
    for(bool bm:{false,true}){auto b=icon(bm);assert(t.INFO_fileSupport(raw,sizeof(raw),b.data(),b.size()));
      for(size_t n=0;n<b.size()-1;++n){std::vector<ubyte> truncated(b.begin(),b.begin()+n);t.INFO_fileSupport(raw,sizeof(raw),truncated.data(),truncated.size());++cases;}
      if(bm){auto bad=b;bad[sizeof(DiskObject)+offsetof(Image,Depth)]=255;assert(!t.INFO_fileSupport(raw,sizeof(raw),bad.data(),bad.size()));}
      std::mt19937 rng(123);for(unsigned i=0;i<10000;++i){auto bad=b;for(int j=0;j<4;++j)bad[rng()%bad.size()]=ubyte(rng());t.INFO_fileSupport(raw,sizeof(raw),bad.data(),bad.size());++cases;}}
    std::vector<ubyte> p(127,0);p[0]='P';p[1]='S';p[2]='I';p[3]='D';p[5]=2;p[7]=124;p[15]=1;p[17]=1;p[125]=0x10;p[126]=0x60;
    assert(t.PSID_fileSupport(p.data(),p.size()));
    for(unsigned off=0;off<65536;++off){p[6]=off>>8;p[7]=off&255;assert(t.PSID_fileSupport(p.data(),p.size())==(off==124));++cases;}
    std::vector<ubyte> m={0,9,2,0,2,0,2,0,1,0x4f,1,0x4f,1,0x4f,0x9d,0x9d,'A',0x9d,'B',0};assert(t.MUS_fileSupport(m.data(),m.size()));assert(std::strcmp(t.infoString[0],"B")==0);
    for(size_t n=0;n<m.size();++n){t.MUS_fileSupport(m.data(),n);++cases;}
    const char* text="SIDPLAY INFOFILE\nADDRESS=0,1000,1001\nSONGS=1,1\nSPEED=0\nNAME=Test\nAUTHOR=Test\nCOPYRIGHT=Test";
    std::vector<ubyte> ascii(text,text+std::strlen(text));assert(t.SID_fileSupport(raw,sizeof(raw),ascii.data(),ascii.size()));
    for(size_t n=0;n<ascii.size();++n){std::vector<ubyte> trunc(ascii.begin(),ascii.begin()+n);t.SID_fileSupport(raw,sizeof(raw),trunc.data(),trunc.size());++cases;}
    {smartPtr<const ubyte> b(raw,sizeof(raw));assert(!b.checkIndex(std::numeric_limits<ulint>::max()));--b;assert(!b);assert(b.reset());b+=sizeof(raw);assert(b.fail());}
    {emuEngine e;emuConfig cfg{};e.getConfig(cfg);cfg.frequency=176400;assert(e.setConfig(cfg)&&e.reset());
      for(unsigned scale=0;scale<256;++scale){sampleEmuReset();c64mem2[0xd41e]=0;c64mem2[0xd41f]=0x20;c64mem2[0xd43d]=0;c64mem2[0xd43e]=0x21;c64mem2[0xd43f]=0;c64mem2[0xd45d]=100;c64mem2[0xd45e]=0;c64mem2[0xd45f]=scale;c64mem2[0xd47d]=0;c64mem2[0xd41d]=0xff;sampleEmuCheckForInit();(*sampleEmuRout)();++cases;}}
    {FrodoPlayback chip(false);int16_t pcm[2]={};float fp[2]={};gResidFloatCapture={pcm,fp,2};gResidHooks->render(pcm,2);assert(chip.Failed());gResidFloatCapture={};}
    {emuEngine e;emuConfig cfg{};e.getConfig(cfg);cfg.frequency=176400;assert(e.setConfig(cfg)&&e.reset());
      std::atomic_bool cancel{true};FrodoPlayback chip(false,&cancel);
      c64mem1[0x1000]=0x60;assert(!interpreter(0x1000,0x37,0,0,0));assert(chip.Failed());}
    {std::atomic_bool cancel{true};FrodoPlayback chip(false,&cancel);int16_t pcm[2]={123,456};
      gResidHooks->render(pcm,1);assert(chip.Failed()&&pcm[0]==123&&pcm[1]==456);}
    // Check both bitmap records at every invalid depth; maximum dimensions,
    // missing raw load address bytes and a null nonempty raw input.
    {auto b=icon(true);for(unsigned j=0;j<2;++j){const auto off=sizeof(DiskObject)+j*(sizeof(Image)+4);
        for(unsigned depth:{9u,16u,31u,32u,255u,65535u}){auto bad=b;bad[off+offsetof(Image,Depth)]=depth>>8;bad[off+offsetof(Image,Depth)+1]=depth&255;assert(!t.INFO_fileSupport(raw,sizeof(raw),bad.data(),bad.size()));++cases;}
        auto bad=b;for(unsigned i=0;i<4;++i)bad[off+offsetof(Image,Width)+i]=255;bad[off+offsetof(Image,Depth)+1]=8;bad[off+offsetof(Image,PlanePick)]=255;assert(!t.INFO_fileSupport(raw,sizeof(raw),bad.data(),bad.size()));++cases;}
      assert(!t.INFO_fileSupport(raw,1,b.data(),b.size()));assert(!t.INFO_fileSupport(nullptr,2,b.data(),b.size()));cases+=2;}
    cpuSchedulerTests();
    std::cout<<cases<<" malformed/truncated inputs and digi scales checked, valid fixtures, capture guard and 5 injected CPU/scheduler stop cases passed\n";
}
