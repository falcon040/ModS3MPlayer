#include "../src/frodo_backend.h"
#include "../sid/samples.h"
#include <array>
#include <cassert>
#include <cmath>
#include <iostream>
#include <limits>

static unsigned scopes=0, digiCalls=0;
static std::atomic_bool* cancelDuringDigi=nullptr;
static std::int8_t digi() {
    if (++digiCalls==2 && cancelDuringDigi) cancelDuringDigi->store(true);
    return 32;
}
std::int8_t (*sampleEmuRout)()=digi;
void SidScopePush(std::int16_t,std::int16_t,std::int16_t) noexcept { ++scopes; }
int main() {
    std::array<std::int16_t,10> pcm;
    std::array<float,10> floats;
    auto init=[&]{pcm.fill(12345);floats.fill(12345);scopes=digiCalls=0;
        gResidFloatCapture={pcm.data(),floats.data(),8};sampleEmuRout=digi;};
    unsigned cases=0;
    auto reject=[&](void* out,unsigned n){
        FrodoPlayback p(false);
        assert(gResidHooks->render(out,n)==out && p.Failed());
        assert(scopes==0 && digiCalls==0);
        for(auto v:pcm)assert(v==12345);
        for(auto v:floats)assert(v==12345);
        ++cases;
    };
    init();reject(nullptr,1);
    init();reject(pcm.data(),5);
    init();reject(pcm.data()+1,1);
    init();reject(pcm.data()+8,1);
    init();reject(pcm.data()+6,2);
    init();reject(reinterpret_cast<char*>(pcm.data())+1,1);
    init();gResidFloatCapture.samples=nullptr;reject(pcm.data(),1);
    init();gResidFloatCapture.base=nullptr;reject(pcm.data(),1);
    init();gResidFloatCapture={nullptr,nullptr,8};reject(pcm.data(),1);
    init();gResidFloatCapture.samples=reinterpret_cast<float*>((std::numeric_limits<std::uintptr_t>::max)() & ~std::uintptr_t(3));reject(pcm.data(),1);
    init();gResidFloatCapture.base=pcm.data()+2;reject(pcm.data(),1);
    init();gResidFloatCapture.samples=reinterpret_cast<float*>(reinterpret_cast<char*>(floats.data())+1);reject(pcm.data(),1);
    init();sampleEmuRout=nullptr;reject(pcm.data(),1);
    init();{
        FrodoPlayback p(false);
        assert(gResidHooks->render(pcm.data(),0)==pcm.data());
        assert(gResidHooks->render(pcm.data(),2)==pcm.data()+4);
        assert(gResidHooks->render(pcm.data()+4,2)==pcm.data()+8);
        assert(!p.Failed() && scopes==4);
        for(unsigned i=0;i<8;++i)assert(std::abs(floats[i]*32768.0-pcm[i])<=.501);
        for(unsigned i=8;i<10;++i)assert(pcm[i]==12345 && floats[i]==12345);
        ++cases;
    }
    init();{
        gResidFloatCapture={};FrodoPlayback p(false);
        assert(gResidHooks->render(pcm.data(),4)==pcm.data()+8 && !p.Failed());
        for(unsigned i=8;i<10;++i)assert(pcm[i]==12345);
        ++cases;
    }
    init();{
        std::atomic_bool cancel{true};FrodoPlayback p(false,&cancel);
        gResidHooks->cpuStep(1000000);assert(p.Failed());
        assert(gResidHooks->render(pcm.data(),4)==pcm.data() && scopes==0);
        ++cases;
    }
    init();{
        std::atomic_bool cancel{false};FrodoPlayback p(false,&cancel);
        cancelDuringDigi=&cancel;
        assert(gResidHooks->render(pcm.data(),4)==pcm.data()+2);
        assert(p.Failed() && scopes==1);
        for(unsigned i=2;i<10;++i)assert(pcm[i]==12345 && floats[i]==12345);
        cancelDuringDigi=nullptr;++cases;
    }
    init();{
        FrodoPlayback p(false);gResidHooks->beginReplay();
        gResidHooks->cpuStep(1000000);assert(p.Failed());
        assert(gResidHooks->render(pcm.data(),4)==pcm.data() && scopes==0);++cases;
    }
    assert(!gResidHooks && !gResidExecutionGuard);
    std::cout<<cases<<" isolated Frodo buffer/guard cases passed\n";
}
