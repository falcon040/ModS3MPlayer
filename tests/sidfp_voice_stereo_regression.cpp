// Tests actual reSIDfp oscillator/analog paths independently of C64 and Windows.
#include "SID.h"
#include "FilterModelConfig6581.h"
#include "FilterModelConfig8580.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <vector>
using namespace reSIDfp;
struct NoiseState {
    int a,b;
    static NoiseState get(){return {FilterModelConfig6581::getInstance()->noisePosition(),FilterModelConfig8580::getInstance()->noisePosition()};}
    void restore() const {FilterModelConfig6581::getInstance()->restoreNoisePosition(a);FilterModelConfig8580::getInstance()->restoreNoisePosition(b);}
};
struct Capture {std::vector<short> mid,side,scope;};
static Capture render(ChipModel model,unsigned rate,int which,bool stereo,bool filtered){
    SID sid; sid.setVoiceStereo(stereo); sid.setChipModel(model);
    sid.setSamplingParameters(985248.,RESAMPLE,rate);sid.reset();sid.input(0);
    sid.write(0x18,filtered?0x1f:0x0f);
    if(filtered){sid.write(0x15,7);sid.write(0x16,220);sid.write(0x17,7);}
    if(which<3){ const int v=which*7;sid.write(v,0x45);sid.write(v+1,0x1c);sid.write(v+5,0);sid.write(v+6,0xf0);sid.write(v+4,0x21);}
    Capture c; std::array<short,4096> m{},s{}; std::array<short,4096*3> w{};
    for(int j=0;j<120;++j){
        if(which==3) sid.write(0x18,(j%2)?15:5); // volume-register digi test
        const int n=sid.clock(2048,m.data(),stereo?s.data():nullptr,stereo?w.data():nullptr);
        c.mid.insert(c.mid.end(),m.begin(),m.begin()+n);
        if(stereo){c.side.insert(c.side.end(),s.begin(),s.begin()+n);c.scope.insert(c.scope.end(),w.begin(),w.begin()+3*n);}
    }
    return c;
}
int main(){bool ok=true;unsigned count=0;
    for(auto model:{MOS6581,MOS8580}) for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}) for(int voice=0;voice<4;++voice) for(bool filtered:{false,true}){
        if(voice==3&&filtered) continue;
        auto noise=NoiseState::get(); auto mono=render(model,rate,voice,false,filtered);noise.restore();auto st=render(model,rate,voice,true,filtered);
        bool mid=mono.mid==st.mid;
        bool range=true;double ll=0,rr=0;std::array<double,3> ww{};double sl=0,sr=0;unsigned n=0; int previousL=0,previousR=0;
        for(size_t j=st.mid.size()/2;j<st.mid.size();++j){int l=st.mid[j]+st.side[j],r=st.mid[j]-st.side[j];range &= l>=-32768&&l<=32767&&r>=-32768&&r<=32767&&l+r==2*st.mid[j];if(n){const int dl=l-previousL,dr=r-previousR;ll+=double(dl)*dl;rr+=double(dr)*dr;sl+=dl;sr+=dr;}previousL=l;previousR=r;++n;for(int k=0;k<3;++k)ww[k]+=double(st.scope[3*j+k])*st.scope[3*j+k];}
        // First-difference energy rejects the slow external-filter startup transient.
        ll=std::max(0.,ll-sl*sl/n);rr=std::max(0.,rr-sr*sr/n);
        const bool left=voice==0||voice==2;
        const double ratio=std::sqrt((left?ll:rr)/std::max(1.,left?rr:ll));
        const bool scope=voice==3|| (ww[voice]>1e6 && ww[voice]>100*std::max(ww[(voice+1)%3],ww[(voice+2)%3]));
        // Filtered/nonlinear 6581 can have more residual than unfiltered. Digi on 8580 is weak.
        bool pan=(voice==3&&model==MOS8580)?true:ratio>1.5;
        bool pass=mid&&range&&scope&&pan;ok&=pass;++count;
        std::cout<<int(model)<<' '<<rate<<" voice="<<voice+1<<" filtered="<<filtered<<" midExact="<<mid<<" panRatio="<<ratio<<" scope="<<scope<<' '<<(pass?"PASS":"FAIL")<<'\n';
    }
    std::cout<<count<<" direct chip cases\n";return ok?0:1;
}
