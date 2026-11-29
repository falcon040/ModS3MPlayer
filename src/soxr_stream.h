#pragma once
#include "audio_settings.h"
#ifdef MODS3M_ENABLE_SOXR
#include "../third_party/libsoxr/soxr.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <vector>

// Existing render adapters expect floor(input frames / factor) per call.
// Maintain this contract with a fixed, *non-audible* transport prefix. The
// WaveOut producer removes that prefix and flushes the delayed samples at EOF.
// One stream per playback worker; never used on the UI or WaveOut pump thread.
class SoxrStream final {
public:
    static constexpr unsigned kPrefix = 4096;
    explicit SoxrStream(AudioSettings cfg) : factor_(cfg.oversampling) {
        auto quality = soxr_quality_spec(cfg.soxrQuality, SOXR_DOUBLE_PRECISION | SOXR_HI_PREC_CLOCK);
        quality.phase_response = cfg.soxrPhase;
        quality.passband_end = (cfg.sampleRate == 48000 ? 21000.0 : 19400.0) / (cfg.sampleRate * .5);
        quality.stopband_begin = 1;
        auto io = soxr_io_spec(SOXR_FLOAT32_I, SOXR_FLOAT32_I);
        auto runtime = soxr_runtime_spec(1);
        runtime.log2_min_dft_size = 8;
        runtime.log2_large_dft_size = 12;
        soxr_error_t error = nullptr;
        handle_ = soxr_create(cfg.MixerRate(), cfg.sampleRate, 2, &error, &io, &quality, &runtime);
        if (error || !handle_) failed_ = true;
    }
    ~SoxrStream() { if (active_ == this) active_ = nullptr; if (handle_) soxr_delete(handle_); }
    SoxrStream(const SoxrStream&) = delete;
    SoxrStream& operator=(const SoxrStream&) = delete;
    static SoxrStream* Active() noexcept { return active_; }
    bool Failed() const noexcept { return failed_; }
    void SetFade(unsigned frames, uint64_t length, bool smooth) noexcept {
        fade_ = frames; fadeLength_ = length; smoothFade_ = smooth;
    }
    void SetMixedScopes() noexcept { mixedScopes_ = true; }
    bool MixedScopes() const noexcept { return mixedScopes_; }
    unsigned SkipPrefix(unsigned frames) noexcept {
        const unsigned n = std::min(frames, kPrefix - skipped_); skipped_ += n; return n;
    }
    template<class In, class Out>
    size_t Process(const In* data, size_t frames, Out* out) noexcept {
        active_ = this;
        if (failed_ || finished_ || !data || !out) return 0;
        try {
            input_.resize(frames*2);
            for (size_t i=0;i<frames*2;++i) input_[i] = Normalize(data[i]);
            size_t done=0;
            while(done<frames) {
                size_t consumed=0, produced=0;
                auto err=soxr_process(handle_,input_.data()+done*2,frames-done,&consumed,block_.data(),block_.size()/2,&produced);
                if(err || (!consumed&&!produced)) { failed_=true; return 0; }
                done+=consumed; Append(produced);
            }
            const uint64_t old=nominal_;
            inputFrames_+=frames; nominal_=inputFrames_/factor_;
            const size_t expected=static_cast<size_t>(nominal_-old);
            for(size_t i=0;i<expected;++i) {
                std::array<float,2> lr{};
                if(old+i>=kPrefix && !Pop(lr)) { failed_=true; return 0; }
                Store(out[i*2],lr[0]); Store(out[i*2+1],lr[1]);
            }
            return expected;
        } catch (...) { failed_=true; return 0; }
    }
    // Drain exactly the original integer-decimated frame count. SoXR rounds
    // partial final groups; the original transport drops incomplete groups.
    template<class Writer> bool Finish(Writer&& writer) {
        if(failed_) return false;
        if(finished_) return true;
        finished_=true;
        try {
            for(;;) {
                size_t produced=0;
                if(soxr_process(handle_,nullptr,0,nullptr,block_.data(),block_.size()/2,&produced)) return false;
                Append(produced);
                if(!produced) break;
            }
            std::array<float,4096> tail{};
            while(realFrames_<nominal_) {
                const unsigned n=static_cast<unsigned>(std::min<uint64_t>(2048,nominal_-realFrames_));
                for(unsigned i=0;i<n;++i) {
                    std::array<float,2> lr{};
                    if(!Pop(lr)) return false;
                    tail[2*i]=lr[0];tail[2*i+1]=lr[1];
                }
                if(!writer(tail.data(),n)) return false;
            }
            queue_.clear(); return true;
        } catch(...) { failed_=true; return false; }
    }
private:
    static float Normalize(float v) noexcept { return std::isfinite(v)?v:0.f; }
    static float Normalize(int16_t v) noexcept { return float(v)/32768.f; }
    static void Store(float& x,float v) noexcept { x=v; }
    static void Store(int16_t& x,float v) noexcept { x=static_cast<int16_t>(std::lround(std::clamp(double(v)*32768.,-32768.,32767.))); }
    void Append(size_t frames) { for(size_t i=0;i<frames;++i) queue_.push_back({block_[2*i],block_[2*i+1]}); }
    bool Pop(std::array<float,2>& lr) noexcept {
        if(queue_.empty()) return false;
        lr=queue_.front();queue_.pop_front();
        if(fade_) {
            uint64_t edge=realFrames_;
            if(fadeLength_ && edge<fadeLength_) edge=std::min(edge,fadeLength_-1-edge);
            if(edge<fade_) {
                double t=double(edge)/double(smoothFade_?std::max(1u,fade_-1):fade_);
                if(smoothFade_) t=t*t*(3-2*t);
                lr[0]*=float(t);lr[1]*=float(t);
            }
        }
        ++realFrames_;return true;
    }
    inline static thread_local SoxrStream* active_=nullptr;
    soxr_t handle_=nullptr;
    unsigned factor_,skipped_=0,fade_=0;
    uint64_t inputFrames_=0,nominal_=0,realFrames_=0,fadeLength_=0;
    bool failed_=false,finished_=false,smoothFade_=false,mixedScopes_=false;
    std::vector<float> input_;
    std::array<float,8192> block_{};
    std::deque<std::array<float,2>> queue_;
};
#endif
