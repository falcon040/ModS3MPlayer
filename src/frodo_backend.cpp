#include "frodo_backend.h"
#include "../third_party/frodo/frodo_sid.h"
#include "../sid/samples.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>
void SidScopePush(std::int16_t,std::int16_t,std::int16_t) noexcept;
namespace {
class FrodoChip final : public ResidHooks {
public:
    explicit FrodoChip(bool model,ResidExecutionGuard& guard):chip_(model),guard_(guard),pending_(32768) { reset(); }
    void configure(unsigned clock,unsigned rate) noexcept override {
        clock_=std::clamp(clock,900000u,1100000u);rate_=std::clamp(rate,44100u,384000u);
        chip_.configure(clock_,rate_);reset();
    }
    void reset() noexcept override {chip_.reset();phase_=0;read_=count_=0;volume_=0;capturing_=signal_=false;}
    void beginReplay() noexcept override {read_=count_=0;capturing_=true;}
    void endReplay() noexcept override {capturing_=false;}
    void cpuStep(unsigned cycles) noexcept override {
        // Sample-based synthesis, but ordered CPU writes and volume digis are
        // handled at their scheduler timestamps, not on SDL block boundaries.
        while(cycles && !stopped()){
            unsigned step=std::min(cycles,untilSample());
            chip_.advanceBus(step);phase_+=uint64_t(step)*rate_;cycles-=step;
            if(phase_>=clock_){phase_-=clock_;auto f=snapshot();if(capturing_){if(count_<pending_.size())pending_[count_++]=f;else guard_.failed=true;}}
        }
    }
    void write(unsigned reg,unsigned value) noexcept override {
        if(reg==24){if(capturing_&&volume_!=(value&15))signal_=true;volume_=value&15;}
        chip_.write(reg,value);
    }
    unsigned read(unsigned reg) noexcept override {return chip_.read(reg);}
    bool hasSignal() const noexcept override {return signal_;}
    void* render(void* buffer,unsigned frames) noexcept override {
        auto* out=static_cast<int16_t*>(buffer);
        if (stopped()) return buffer;
        if (!frames) return buffer;
        if (!out || !sampleEmuRout) {guard_.failed=true;return buffer;}

        // The legacy interface does not pass a PCM capacity. When Float32
        // capture is attached, its count is the shared interleaved sample
        // capacity; validate both destinations before consuming any frames.
        const auto capture=gResidFloatCapture;
        const std::size_t capacity=capture.count;
        const auto address=reinterpret_cast<std::uintptr_t>(out);
        constexpr auto addressMax=(std::numeric_limits<std::uintptr_t>::max)();
        constexpr auto diffMax=(std::numeric_limits<std::ptrdiff_t>::max)();
        if (address%alignof(int16_t) ||
            static_cast<std::size_t>(frames)>static_cast<std::size_t>(diffMax)/sizeof(int16_t)/2u ||
            frames>(addressMax-address)/sizeof(int16_t)/2u ||
            bool(capture.samples)!=bool(capture.base)) {
            guard_.failed=true;return buffer;
        }
        std::size_t captureOffset=0;
        if (capture.samples) {
            const auto start=reinterpret_cast<std::uintptr_t>(capture.base);
            const auto floatStart=reinterpret_cast<std::uintptr_t>(capture.samples);
            if (start%alignof(int16_t) || floatStart%alignof(float) ||
                address<start || (address-start)%(2u*sizeof(int16_t)) ||
                capacity>static_cast<std::size_t>(diffMax)/sizeof(float) ||
                capacity>(addressMax-floatStart)/sizeof(float) ||
                capacity>(addressMax-start)/sizeof(int16_t)) {
                guard_.failed=true;return buffer;
            }
            const auto offset=(address-start)/sizeof(int16_t);
            if (offset>capacity || frames>(capacity-offset)/2u) {
                guard_.failed=true;return buffer;
            }
            captureOffset=static_cast<std::size_t>(offset);
        } else if (capture.count!=0) {
            // Reject stale/partially initialized capture descriptors.
            guard_.failed=true;return buffer;
        }
        for(unsigned i=0;i<frames;++i){
            if (stopped()) return out;
            frodo::Frame f;
            if(read_<count_)f=pending_[read_++];
            else {const unsigned cycles=untilSample();chip_.advanceBus(cycles);phase_+=uint64_t(cycles)*rate_-clock_;f=snapshot();}
            if (stopped()) return out;
            // Legacy virtual PlaySID samples are separate from physical SID
            // volume-register digis. Match existing reSID gain and routing.
            if (!sampleEmuRout) {guard_.failed=true;return out;}
            const double digi=double((*sampleEmuRout)())/1024.0;
            if (stopped()) return out;
            if(digi!=0)signal_=true;
            const double mid=std::clamp(f.mid+digi,-1.0,32767.0/32768);
            const double room=std::min(32767.0/32768-mid,mid+1.0);
            const double side=std::clamp(f.side-digi,-room,room);
            const double l=mid+side,r=mid-side;
            // PCM16 pointer is only the legacy scheduler's frame counter.
            // Float capture is taken directly from the double mixer.
            if(capture.samples){
                const auto pos=captureOffset+std::size_t(i)*2u;
                capture.samples[pos]=static_cast<float>(l);
                capture.samples[pos+1]=static_cast<float>(r);
            }
            *out++=pcm(l);*out++=pcm(r);
            SidScopePush(pcm(f.voices[0]),pcm(f.voices[1]),pcm(f.voices[2]));
        }return out;
    }
private:
    bool stopped() noexcept {
        if (guard_.cancel && guard_.cancel->load(std::memory_order_relaxed)) guard_.failed=true;
        return guard_.failed;
    }
    unsigned untilSample() const noexcept {return unsigned((clock_-phase_+rate_-1)/rate_);}
    static int16_t pcm(double v) noexcept {return static_cast<int16_t>(std::lround(std::isfinite(v) ? std::clamp(v*32768.0,-32768.0,32767.0) : 0.0));}
    frodo::Frame snapshot() noexcept {auto f=chip_.sample();if (!std::isfinite(f.mid)||!std::isfinite(f.side)) {guard_.failed=true;return {};}signal_|=chip_.active();return f;}
    frodo::Chip chip_;
    ResidExecutionGuard& guard_;
    std::vector<frodo::Frame> pending_;
    unsigned clock_=985248,rate_=176400,volume_=0;
    uint64_t phase_=0;
    size_t read_=0,count_=0;
    bool capturing_=false,signal_=false;
};
}
FrodoPlayback::FrodoPlayback(bool model,const std::atomic_bool* cancel):previousGuard_(gResidExecutionGuard),chip_(std::make_unique<FrodoChip>(model,guard_)),previous_(gResidHooks){guard_.cancel=cancel;gResidHooks=chip_.get();gResidExecutionGuard=&guard_;}
FrodoPlayback::~FrodoPlayback(){gResidExecutionGuard=previousGuard_;gResidHooks=previous_;}
