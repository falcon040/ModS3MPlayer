// Portable regression: build against the reduced SidplayFP sources.
// Usage: sidfp_psidlink_regression x-out.dat [--baseline]
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>
#include <string>
int main(int argc,char** argv) {
    if(argc<2) return 2;
    const bool baseline=argc>2 && std::string(argv[2])=="--baseline";
    SidTune header(argv[1]);
    if(!header.getStatus() || header.getInfo()->songs()!=43) return 2;
    unsigned passed=0, total=0;
    for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}) {
        const unsigned last=rate==88200 && !baseline?43:4;
        if(baseline && rate!=88200) break;
        for(unsigned n=1;n<=last;++n) {
            ++total;
            SidTune t(argv[1]);
            ReSIDfpBuilder b("PSIDLINK regression");
            if(!t.getStatus() || t.selectSong(n)!=n || b.create(1)!=1) return 2;
            b.setVoiceStereo(true);
            sidplayfp p; auto c=p.config(); c.frequency=rate; c.playback=SidConfig::STEREO;
            c.sidEmulation=&b; c.powerOnDelay=0;
            if(!p.config(c)||!p.load(&t)) {std::cerr<<p.error()<<'\n';continue;}
            std::vector<short> pcm(4096), scope(6144);
            double sum=0, sq=0; uint64_t count=0; int scopeMin=32767,scopeMax=-32768;
            bool complete=true;
            // Render two seconds; omit first 100 ms from the AC metric.
            for(unsigned f=0;f<rate*2;) {
                unsigned k=std::min(2048u,rate*2-f);
                if(p.playWithVoiceScope(pcm.data(),2*k,scope.data())!=2*k) {complete=false;break;}
                for(unsigned i=0;i<k;++i) if(f+i>=rate/10) {
                    double x=(double(pcm[2*i])+pcm[2*i+1])/2;
                    sum+=x; sq+=x*x; ++count;
                    for(unsigned v=0;v<3;++v) {
                        scopeMin=std::min(scopeMin,int(scope[3*i+v]));
                        scopeMax=std::max(scopeMax,int(scope[3*i+v]));
                    }
                }
                f+=k;
            }
            double ac=count?std::sqrt(std::max(0.,sq/count-(sum/count)*(sum/count))):0.;
            // A constant DC output is not music; require real AC and DAC activity.
            bool ok=complete && ac>100 && scopeMax-scopeMin>1000;
            passed+=ok;
            std::cout<<"song="<<n<<" rate="<<rate<<" AC RMS="<<ac<<" scope span="<<scopeMax-scopeMin<<" "<<(ok?"PASS":"FAIL")<<std::endl;
        }
    }
    std::cout<<passed<<"/"<<total<<" active renders\n";
    return baseline?0:passed==total?0:1;
}
