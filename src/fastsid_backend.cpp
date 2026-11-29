#include "fastsid_backend.h"
#include "../third_party/fastsid/fastsid_core.h"
#include "../sid/samples.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
void SidScopePush(std::int16_t, std::int16_t, std::int16_t) noexcept;
namespace {
struct Frame { std::array<int,3> voice{}; };
class FastChip final : public ResidHooks {
public:
    explicit FastChip(bool model) : model_(model), pending_(32768), chip_(FastSidCreate(), FastSidDestroy) { reset(); }
    void configure(unsigned clock, unsigned rate) noexcept override {
        clock_=clock; rate_=rate; reset();
    }
    void reset() noexcept override {
        FastSidReset(chip_.get(),clock_,rate_,model_);
        phase_=0; read_=count_=0; capturing_=signal_=dcReady_=false;
        last_.fill(0); dc_.fill(0);
        // VICE FastSID is sample based; remove the DAC's DC component before
        // routing individual voices. This keeps silent voices centered.
        pole_=std::exp(-2.0*3.141592653589793*20.0/rate_);
    }
    void beginReplay() noexcept override { read_=count_=0; capturing_=true; }
    void endReplay() noexcept override { capturing_=false; }
    void cpuStep(unsigned cycles) noexcept override {
        // Advance between CPU accesses at sample boundaries, not per cycle.
        FastSidAdvance(chip_.get(),cycles);
        phase_ += uint64_t(cycles)*rate_;
        while(phase_>=clock_) {
            phase_-=clock_;
            Frame f=sample();
            if(capturing_ && count_<pending_.size()) pending_[count_++]=f;
        }
    }
    void write(unsigned reg,unsigned value) noexcept override { FastSidWrite(chip_.get(),reg,value); }
    unsigned read(unsigned reg) noexcept override { return FastSidRead(chip_.get(),reg); }
    bool hasSignal() const noexcept override { return signal_; }
    void* render(void* buffer,unsigned frames) noexcept override {
        auto* out=static_cast<int16_t*>(buffer);
        for(unsigned i=0;i<frames;++i) {
            Frame f;
            if(read_<count_) f=pending_[read_++];
            else {
                const unsigned cycles=static_cast<unsigned>((clock_-phase_+rate_-1)/rate_);
                FastSidAdvance(chip_.get(),cycles);
                phase_+=uint64_t(cycles)*rate_-clock_;
                f=sample();
            }
            const int digi=int((*sampleEmuRout)())*32;
            if(digi) signal_=true;
            const int l=f.voice[0]+f.voice[2], r=f.voice[1]+digi;
            const int mid=std::clamp(l+r,-32768,32767);
            const int headroom=std::min(32767-mid,mid+32768);
            const int side=std::clamp(l-r,-headroom,headroom);
            *out++=static_cast<int16_t>(mid+side); *out++=static_cast<int16_t>(mid-side);
            SidScopePush(scope(f.voice[0]),scope(f.voice[1]),scope(f.voice[2]));
        }
        return out;
    }
private:
    static int16_t scope(int x) noexcept { return static_cast<int16_t>(std::clamp(x*3,-32768,32767)); }
    Frame sample() noexcept {
        const FastSidFrame raw=FastSidSample(chip_.get());
        Frame f;
        for(unsigned c=0;c<3;++c) {
            if(!dcReady_) last_[c]=raw.voices[c];
            dc_[c]=raw.voices[c]-last_[c]+pole_*dc_[c];
            last_[c]=raw.voices[c];
            f.voice[c]=static_cast<int>(std::clamp(dc_[c],-32768.0,32767.0));
        }
        dcReady_=true;
        if(raw.active && capturing_) signal_=true;
        // Some replay routines emit their first audible samples after PLAY.
        if(raw.active && (f.voice[0] || f.voice[1] || f.voice[2])) signal_=true;
        return f;
    }
    bool model_, capturing_=false,signal_=false,dcReady_=false;
    unsigned clock_=985248,rate_=176400;
    uint64_t phase_=0;
    size_t read_=0,count_=0;
    double pole_=0;
    std::array<int,3> last_{};
    std::array<double,3> dc_{};
    std::vector<Frame> pending_;
    std::unique_ptr<FastSidCore,decltype(&FastSidDestroy)> chip_;
};
}
FastSidPlayback::FastSidPlayback(bool model) : chip_(std::make_unique<FastChip>(model)), previous_(gResidHooks) { gResidHooks=chip_.get(); }
FastSidPlayback::~FastSidPlayback() { gResidHooks=previous_; }
