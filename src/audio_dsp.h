#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

// Standalone float audio effects. Adaptations of the Audacious 4.6.2 EQ
// (Anders Johansson, John Lindgren) and Crystalizer (William Pitcock, John
// Lindgren), and Bauer BS2B (Boris Mikhaylov). See third_party/audacious_dsp
// for original copyright and permission notices and source provenance.
namespace audio_dsp {
inline constexpr std::array<double,10> Frequencies{31.25,62.5,125,250,500,1000,2000,4000,8000,16000};
inline constexpr int kCrystalizerMax = 30; // tenths of intensity
struct Settings {
    bool equalizer = false;
    std::array<int,10> bands{}; // dB, -12 .. +12
    int preamp = 0; // independent DSP preamp, -24 .. +12 dB
    int crystal = 0; // intensity * 10 (0 .. 30; intensity 0.0 .. 3.0)
    bool bauer = false;
    int feed = 45; // 1.0 .. 15.0 dB attenuation (original BS2B convention)
    int cutoff = 700; // 300 .. 2000 Hz
    void Validate() noexcept {
        for(auto& b:bands) b=std::clamp(b,-12,12);
        preamp=std::clamp(preamp,-24,12);crystal=std::clamp(crystal,0,kCrystalizerMax);
        feed=std::clamp(feed,10,150);cutoff=std::clamp(cutoff,300,2000);
    }
};
class Processor final {
    static constexpr double pi=3.1415926535897932384626433832795;
    struct EqBand { double a=0,b=0,c=0; std::array<double,2> w1{},w2{}; };
    struct BauerCoeffs {
        double lp=0, lpg=0, hp=0, hpg=0, norm=1;
    };
    std::array<EqBand,10> eq_{};
    std::array<double,10> eqGain_{};
    std::array<double,2> prev_{},low_{},high_{},last_{};
    BauerCoeffs bc_{};
    double pre_=1,cr_=0,mix_=0;
    unsigned rate_=0;
    bool primed_=false;
    static double ZeroTiny(double x) noexcept { return std::abs(x)<1e-30 ? 0.0 : x; }
    static BauerCoeffs Bauer(unsigned rate,int feed,int cutoff) noexcept {
        // BS2B's original two first-order IIRs, with its feed/gain convention.
        const double db=feed/10.0;
        const double lowDb=-3.0-db*5.0/6.0;
        const double lowGain=std::pow(10.,lowDb/20.);
        const double highLoss=1.-std::pow(10.,(db/6.-3.)/20.);
        const double highCut=cutoff*std::pow(2.,(lowDb-20.*std::log10(highLoss))/12.);
        const double l=std::exp(-2.*pi*cutoff/rate),h=std::exp(-2.*pi*highCut/rate);
        return {l,lowGain*(1.-l),h,1.-highLoss*(1.-h),1./(1.-highLoss+lowGain)};
    }
    void Init(unsigned rate) noexcept {
        Reset();rate_=rate;
        constexpr double q=1.224744871391589;
        for(size_t k=0;k<eq_.size();++k) {
            const double theta=2*pi*Frequencies[k]/rate;
            const double t=std::tan(theta*q/2),c=(1-t)/(1+t);
            eq_[k].a=(1+c)*std::cos(theta);eq_[k].b=-c;eq_[k].c=(1-c)/2;
        }
    }
public:
    void Reset() noexcept { *this=Processor{}; }
    void Apply(float* pcm,unsigned frames,unsigned rate,Settings settings) noexcept {
        if(!pcm||!frames||(rate!=44100&&rate!=48000)) return;
        settings.Validate();
        if(rate_!=rate) Init(rate);
        const double targetPre=std::pow(10.,settings.preamp/20.);
        const double targetCr=settings.crystal/10.;
        const double targetMix=settings.bauer?1.:0.;
        const auto targetB=Bauer(rate,settings.feed,settings.cutoff);
        std::array<double,10> targetEq{};
        bool eqOn=false;
        for(size_t k=0;k<10;++k) {
            targetEq[k]=settings.equalizer ? std::pow(10.,settings.bands[k]/20.)-1. : 0.;
            eqOn|=targetEq[k]!=0.||eqGain_[k]!=0.;
        }
        if(!primed_) {pre_=targetPre;cr_=targetCr;mix_=targetMix;eqGain_=targetEq;bc_=targetB;primed_=true;}
        // Interpolate parameter changes over at most 20 ms per packet.
        const unsigned ramp=std::min(frames,std::max(1u,rate/50));
        const auto oldEq=eqGain_;const auto oldB=bc_;
        const double oldPre=pre_,oldCr=cr_,oldMix=mix_;
        const bool useEq=eqOn;
        const bool useCr=oldCr!=0.||targetCr!=0.;
        const bool useBs=oldMix!=0.||targetMix!=0.;
        if(!useEq&&!useCr&&!useBs&&oldPre==1.&&targetPre==1.) {
            // Exact bypass: no sample conversion or output writes. Keep only
            // previous samples for a clean Crystalizer enable transition.
            prev_[0]=std::isfinite(pcm[2*(frames-1)])?pcm[2*(frames-1)]:0.;prev_[1]=std::isfinite(pcm[2*(frames-1)+1])?pcm[2*(frames-1)+1]:0.;
            for(auto& e:eq_) {e.w1={};e.w2={};} low_={};high_={};last_=prev_;bc_=targetB;
            return;
        }
        for(unsigned i=0;i<frames;++i) {
            const double t=i+1>=ramp?1.:double(i+1)/ramp;
            const auto lerp=[t](double a,double b){return a+(b-a)*t;};
            const double preg=lerp(oldPre,targetPre),cr=lerp(oldCr,targetCr),mix=lerp(oldMix,targetMix);
            std::array<double,2> x{std::isfinite(pcm[2*i])?pcm[2*i]*preg:0.,std::isfinite(pcm[2*i+1])?pcm[2*i+1]*preg:0.};
            if(useEq) for(size_t k=0;k<10;++k) {
                auto& e=eq_[k];const double g=lerp(oldEq[k],targetEq[k]);
                for(size_t c=0;c<2;++c) {
                    const double w=ZeroTiny(x[c]*e.c+e.w1[c]*e.a+e.w2[c]*e.b);
                    x[c]+=(w-1.005*e.w2[c])*g;e.w2[c]=e.w1[c];e.w1[c]=w;
                }
            }
            for(size_t c=0;c<2;++c) {
                const double current=x[c];if(useCr) x[c]+=cr*(current-prev_[c]);prev_[c]=current;
            }
            if(useBs) {
                const double lp=lerp(oldB.lp,targetB.lp),lg=lerp(oldB.lpg,targetB.lpg),hp=lerp(oldB.hp,targetB.hp),hg=lerp(oldB.hpg,targetB.hpg),norm=lerp(oldB.norm,targetB.norm);
                for(size_t c=0;c<2;++c) {
                    low_[c]=ZeroTiny(lg*x[c]+lp*low_[c]);
                    high_[c]=ZeroTiny(hg*x[c]+hp*(high_[c]-last_[c]));last_[c]=x[c];
                }
                for(size_t c=0;c<2;++c) x[c]+=(norm*(high_[c]+low_[1-c])-x[c])*mix;
            }
            for(size_t c=0;c<2;++c) pcm[2*i+c]=std::isfinite(x[c])?static_cast<float>(x[c]):0.f;
        }
        pre_=targetPre;cr_=targetCr;mix_=targetMix;eqGain_=targetEq;bc_=targetB;
        if(std::all_of(targetEq.begin(),targetEq.end(),[](double g){return g==0.;})) for(auto& e:eq_) {e.w1={};e.w2={};}
        if(!settings.bauer) {low_={};high_={};last_=prev_;}
    }
};
} // namespace audio_dsp
