#include "resid_backend.h"
#include "../sid/samples.h"
#include "../third_party/resid/sid.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

void SidScopePush(std::int16_t a, std::int16_t b, std::int16_t c) noexcept;

namespace {
// Upstream buffered renderer applies model-specific gain. Our scheduler
// clocks individual cycles, so apply the same gain here, with saturation.
class PlayerSID final : public reSID::SID {
public:
    int pcm() noexcept {
        return std::clamp((scaleFactor * output()) / 2, -32768, 32767);
    }
    float pcmFloat() noexcept { return std::clamp(float(scaleFactor)*float(output())*0.5f,-32768.f,32767.f); }
    int voice_scope(unsigned ch) noexcept {
        return ch < 3 ? voice[ch].output() : 0;
    }
};
struct Frame {
    std::int16_t pcm = 0;
    int side = 0;
    float precise=0, preciseSide=0;
    std::array<std::int16_t, 3> voices{};
};

class ResidChip final : public ResidHooks {
public:
    explicit ResidChip(bool model8580, bool stereo) : pending_(32768) {
        const auto model = model8580 ? reSID::MOS8580 : reSID::MOS6581;
        auto init = [model](PlayerSID& chip, unsigned mask) {
            chip.set_chip_model(model);
            chip.enable_filter(true);
            chip.enable_external_filter(true);
            chip.set_voice_mask(mask);
        };
        init(sid_, 7);
        if (stereo) {
            left_ = std::make_unique<PlayerSID>();
            right_ = std::make_unique<PlayerSID>();
            init(*left_, 5);   // SID voices 1 and 3
            init(*right_, 2);  // SID voice 2
        }
        reset();
    }
    void configure(unsigned clock, unsigned rate) noexcept override {
        clock_ = clock;
        rate_ = rate;
        phase_ = 0;
    }
    void reset() noexcept override {
        sid_.reset();
        if (left_) { left_->reset(); right_->reset(); }
        phase_ = 0;
        read_ = count_ = 0;
        capturing_ = false;
        signal_ = false;
        volume_ = 0;
        registers_.fill(0);
    }
    void beginReplay() noexcept override {
        // Normally all queued CPU-time samples fit into the replay interval.
        // A pathological PLAY routine exceeding its interval must not build an
        // unbounded audio backlog; the legacy scheduler still owns the timing.
        read_ = count_ = 0;
        capturing_ = true;
    }
    void endReplay() noexcept override { capturing_ = false; }
    void cpuStep(unsigned cycles) noexcept override {
        // INIT advances the chip but emits no samples. During PLAY, preserve
        // the audio generated between ordered SID register accesses.
        for (unsigned i = 0; i < cycles; ++i) {
            clockChips();
            if (capturing_ && sampleDue() && count_ < pending_.size())
                pending_[count_++] = snapshot();
        }
    }
    void write(unsigned reg, unsigned value) noexcept override {
        if (reg < registers_.size()) registers_[reg] = value & 0xffu;
        if (reg == 0x18) {
            if (capturing_ && (value & 15u) != volume_) signal_ = true;
            volume_ = value & 15u;
        }
        sid_.write(reg, value);
        if (left_) { left_->write(reg, value); right_->write(reg, value); }
    }
    unsigned read(unsigned reg) noexcept override {
        // Keep the bus latch/pipelined writes synchronized on all chips.
        const unsigned value = sid_.read(reg);
        if (left_) { left_->read(reg); right_->read(reg); }
        return value;
    }
    bool hasSignal() const noexcept override { return signal_; }
    void* render(void* buffer, unsigned frames) noexcept override {
        auto* out = static_cast<std::int16_t*>(buffer);
        for (unsigned i = 0; i < frames; ++i) {
            Frame f;
            if (read_ < count_) f = pending_[read_++];
            else {
                do { clockChips(); } while (!sampleDue());
                f = snapshot();
            }
            // PlaySID's virtual sample channels are not physical SID voices.
            // Advance the existing sample decoder once per output frame, at
            // the internal mixer rate. Use Sidplay's centered 16-bit gain
            // (128 / 4 logical voices), and saturate rather than wrap.
            const int digi = static_cast<int>((*sampleEmuRout)());
            if (digi != 0) signal_ = true;
            const auto mixed = static_cast<std::int16_t>(
                std::clamp(static_cast<int>(f.pcm) + digi * 32, -32768, 32767));
            // The full unmasked chip is the authoritative mono signal.
            // The two masked chips supply only stereo difference information;
            // their non-linear filter outputs need not add to the full mix.
            // Place virtual Digi samples on the right as in Sidplay. Limit
            // the side symmetrically so the stereo average is exactly mono.
            const int headroom = std::min(32767 - int(mixed), int(mixed) + 32768);
            const int side = left_ ? std::clamp(f.side - digi * 32, -headroom, headroom) : 0;
            if (gResidFloatCapture.samples) {
                const auto pos=out-gResidFloatCapture.base;
                if(pos>=0 && static_cast<unsigned>(pos)+1<gResidFloatCapture.count){
                    const float mid=std::clamp(f.precise+digi*32.f,-32768.f,32767.f);
                    const float room=std::min(32767.f-mid,mid+32768.f);
                    const float diff=left_?std::clamp(f.preciseSide-digi*32.f,-room,room):0.f;
                    gResidFloatCapture.samples[pos]=(mid+diff)/32768.f;
                    gResidFloatCapture.samples[pos+1]=(mid-diff)/32768.f;
                }
            }
            *out++ = static_cast<std::int16_t>(mixed + side);
            *out++ = static_cast<std::int16_t>(mixed - side);
            SidScopePush(f.voices[0], f.voices[1], f.voices[2]);
        }
        return out;
    }
private:
    void clockChips() noexcept {
        sid_.clock();
        if (left_) { left_->clock(); right_->clock(); }
    }
    bool sampleDue() noexcept {
        phase_ += rate_;
        if (phase_ < clock_) return false;
        phase_ -= clock_;
        return true;
    }
    Frame snapshot() noexcept {
        Frame f;
        f.pcm = static_cast<std::int16_t>(sid_.pcm());
        if (left_) f.side = left_->pcm() - right_->pcm();
        f.precise=sid_.pcmFloat();if(left_)f.preciseSide=left_->pcmFloat()-right_->pcmFloat();
        for (unsigned ch = 0; ch < 3; ++ch) {
            const int v = sid_.voice_scope(ch);
            f.voices[ch] = static_cast<std::int16_t>(std::clamp(v / 16, -32768, 32767));
            // reSID has nonzero startup DAC/envelope values even when no
            // voice has been programmed. Do not let that DC/transient
            // suppress the legacy RAM-under-ROM compatibility retry.
            const auto base = ch * 7;
            if (volume_ && (registers_[base] || registers_[base+1]) &&
                (registers_[base+4] & 0xf0u) && f.voices[ch] != 0)
                signal_ = true;
        }
        return f;
    }
    PlayerSID sid_;
    std::unique_ptr<PlayerSID> left_, right_;
    std::array<unsigned, 0x19> registers_{};
    std::vector<Frame> pending_;
    std::size_t read_ = 0, count_ = 0;
    unsigned clock_ = 985248, rate_ = 176400, phase_ = 0, volume_ = 0;
    bool capturing_ = false, signal_ = false;
};
} // namespace

ResidPlayback::ResidPlayback(bool model8580, bool stereo)
    : chip_(std::make_unique<ResidChip>(model8580, stereo)), previous_(gResidHooks) {
    gResidHooks = chip_.get();
}
ResidPlayback::~ResidPlayback() { gResidHooks = previous_; }
