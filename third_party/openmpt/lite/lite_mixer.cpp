// Minimal adapter around the OpenMPT tracker core (BSD-3-Clause).
// The shared sequencer/mixer remains necessary for both MOD and S3M.
#include "common/stdafx.h"
#include "lite_private.hpp"
#include "lite_scope.hpp"
#include "common/FileReader.h"
#include "soundlib/Sndfile.h"
#include "soundlib/Resampler.h"
#include "mpt/audio/span.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>
#include <new>
#include <type_traits>
#include <cstdio>
#include <cstring>
#include <cstdlib>

OPENMPT_NAMESPACE_BEGIN
void AssertHandler(const mpt::source_location&, const char *expression, const char *message) {
    std::fprintf(stderr, "OpenMPT assertion: %s (%s)\n", expression ? expression : "?", message ? message : "");
    std::abort();
}
OPENMPT_NAMESPACE_END

namespace {
template<typename Sample>
class StereoTarget final : public OpenMPT::IAudioTarget {
    Sample* target_;
    size_t used_ = 0;
    static int16_t Saturate(int64_t x) noexcept {
        return static_cast<int16_t>(std::max<int64_t>(-32768, std::min<int64_t>(32767, x)));
    }
public:
    explicit StereoTarget(Sample *out) : target_(out) {}
    size_t Used() const { return used_; }
    void Process(mpt::audio_span_interleaved<OpenMPT::MixSampleInt> data) override {
        for (size_t frame = 0; frame < data.size_frames(); ++frame) {
            for (size_t chan = 0; chan < 2; ++chan) {
                // Internal signed fixed-point 5.27 -> signed 16-bit PCM.
                // Saturating shift prevents wrap-around on loud modules.
                const int64_t v = static_cast<int64_t>(data(chan, frame));
                if constexpr (std::is_same_v<Sample, float>)
                    target_[(used_ + frame) * 2 + chan] = static_cast<float>(v / 134217728.0);
                else target_[(used_ + frame) * 2 + chan] = Saturate(v / 4096);
            }
        }
        used_ += data.size_frames();
    }
    void Process(mpt::audio_span_interleaved<OpenMPT::MixSampleFloat> data) override {
        for (size_t frame = 0; frame < data.size_frames(); ++frame) {
            for (size_t chan = 0; chan < 2; ++chan) {
                const double v = static_cast<double>(data(chan, frame)) * 32768.0;
                if constexpr (std::is_same_v<Sample, float>)
                    target_[(used_ + frame) * 2 + chan] = std::isfinite(v) ? static_cast<float>(v / 32768.0) : 0.0f;
                else target_[(used_ + frame) * 2 + chan] = Saturate(
                    static_cast<int64_t>(std::isfinite(v) ? std::max(-32768.0, std::min(32767.0, v)) : 0));
            }
        }
        used_ += data.size_frames();
    }
};
} // namespace

struct OpenMPTLiteModule {
    OpenMPT::CSoundFile snd;
    double duration = 0;
    std::vector<int> scopeOrdinals;
    unsigned scopeVoiceCount = 0;
};

OpenMPTLiteModule *OpenMPTLiteCreateTyped(const void *data, size_t size,
                                         uint32_t mixerRate, OpenMPTLiteFormat format) {
    if (!data || size == 0 || size > 32u * 1024u * 1024u ||
        mixerRate < 8000 || mixerRate > 384000) return nullptr;
    try {
        auto module = std::make_unique<OpenMPTLiteModule>();
        const auto *bytes = static_cast<const std::byte*>(data);
        OpenMPT::FileReader reader(mpt::span<const std::byte>(bytes, size));
        if (!module->snd.Create(reader, OpenMPT::CSoundFile::loadCompleteModule)) return nullptr;
        const OpenMPT::MODTYPE type = module->snd.GetType();
        const auto actual = OpenMPT::mpt::ToWide(module->snd.m_modFormat.type);
        const bool umx = module->snd.GetContainerType() == OpenMPT::ModContainerType::UMX;
        const bool extra = actual==L"amf" || actual==L"dmf" || actual==L"dsm" || actual==L"far" || actual==L"gdm" || actual==L"imf" || actual==L"stx" || actual==L"ult" || actual==L"med" || actual==L"okt";
        if (format == OpenMPTLiteFormat::Extended ? !(extra || (umx && actual!=L"mptm")) : (extra || umx)) return nullptr;
        if ((format == OpenMPTLiteFormat::S3M && !(type & OpenMPT::MOD_TYPE_S3M)) ||
            (format == OpenMPTLiteFormat::MOD && !(type & OpenMPT::MOD_TYPE_MOD)) ||
            (format == OpenMPTLiteFormat::XM  && !(type & OpenMPT::MOD_TYPE_XM)) ||
            (format == OpenMPTLiteFormat::IT && type != OpenMPT::MOD_TYPE_IT) ||
            (format == OpenMPTLiteFormat::STM && type != OpenMPT::MOD_TYPE_STM) ||
            (format == OpenMPTLiteFormat::MTM && type != OpenMPT::MOD_TYPE_MTM) ||
            (format == OpenMPTLiteFormat::F669 && type != OpenMPT::MOD_TYPE_669))
            return nullptr;
        const unsigned physicalChannels = module->snd.GetNumChannels();
        module->scopeOrdinals.assign(physicalChannels, -1);
        // S3M physical slots 0..31 can be empty. Use the actual enabled
        // ordinal, so later slots are not silently lost from the scope.
        const auto* s3m = static_cast<const std::uint8_t*>(data);
        for (unsigned ch = 0; ch < physicalChannels; ++ch) {
            const bool enabled = format != OpenMPTLiteFormat::S3M ||
                (size >= 0x60 && ch < 32 && s3m[0x40 + ch] < 16);
            if (enabled) module->scopeOrdinals[ch] =
                static_cast<int>(module->scopeVoiceCount++);
        }
        // Newly added tracker formats distribute physical channels over up to
        // four balanced lanes; leave the established MOD/S3M/XM mapping alone.
        if (format == OpenMPTLiteFormat::IT || format == OpenMPTLiteFormat::STM ||
            format == OpenMPTLiteFormat::MTM || format == OpenMPTLiteFormat::F669 || format == OpenMPTLiteFormat::Extended) {
            module->scopeVoiceCount = std::min(4u, physicalChannels);
            for (unsigned ch=0; ch<physicalChannels; ++ch)
                module->scopeOrdinals[ch] = static_cast<int>(ch % std::max(1u,module->scopeVoiceCount));
        }
        module->snd.SetRepeatCount(0);
        auto mixer = module->snd.m_MixerSettings;
        mixer.gdwMixingFreq = mixerRate;
        mixer.gnChannels = 2;
        mixer.DSPMask = 0;  // no DSP / reverb / EQ
        module->snd.SetMixerSettings(mixer);
        auto resampler = module->snd.m_Resampler.m_Settings;
        // Amiga Paula resampling without the A500/A1200 analog lowpass filter.
        // Do not enable any other image, DSP or audio effects.
        resampler.emulateAmiga = OpenMPT::Resampling::AmigaFilter::Unfiltered;
        module->snd.SetResamplerSettings(resampler);
        const auto lengths = module->snd.GetLength(OpenMPT::eNoAdjust);
        if (!lengths.empty() && std::isfinite(lengths.front().duration))
            module->duration = std::max(0.0, lengths.front().duration);
        module->snd.m_bIsRendering = true;
        return module.release();
    } catch (...) {
        return nullptr;
    }
}
template<typename Sample>
static size_t RenderWithScopes(OpenMPTLiteModule *module,
        Sample *out, int16_t *fourVoices, size_t frames) {
    if (!module || !out || frames == 0 || frames > 8192) return 0;
    // Restored before leaving this function, even on an exception. The mixer
    // does not keep any pointer into the caller's temporary scope buffer.
    OpenMPTLiteScope::Capture capture{fourVoices, frames, 0,
        &module->scopeOrdinals, module->scopeVoiceCount};
    if (fourVoices) std::fill_n(fourVoices, frames * 4, int16_t{0});
    auto *previous = OpenMPTLiteScope::active;
    OpenMPTLiteScope::active = fourVoices ? &capture : nullptr;
    size_t produced = 0;
    try {
        StereoTarget<Sample> target(out);
        const auto got = module->snd.Read(static_cast<OpenMPT::samplecount_t>(frames), target);
        produced = std::min(static_cast<size_t>(got), target.Used());
    } catch (...) { produced = 0; }
    OpenMPTLiteScope::active = previous;
    return produced;
}
extern "C" size_t OpenMPTLiteRenderWithScopes(OpenMPTLiteModule *module,
        int16_t *out, int16_t *fourVoices, size_t frames) {
    return RenderWithScopes(module, out, fourVoices, frames);
}
extern "C" size_t OpenMPTLiteRenderFloatWithScopes(OpenMPTLiteModule *module,
        float *out, int16_t *fourVoices, size_t frames) {
    return RenderWithScopes(module, out, fourVoices, frames);
}
extern "C" size_t OpenMPTLiteRender(OpenMPTLiteModule *module,
                                        int16_t *out, size_t frames) {
    return OpenMPTLiteRenderWithScopes(module, out, nullptr, frames);
}
extern "C" double OpenMPTLiteDuration(const OpenMPTLiteModule *module) {
    return module ? module->duration : 0.0;
}
extern "C" void OpenMPTLiteDestroy(OpenMPTLiteModule *module) {
    delete module;
}

extern "C" OpenMPTLiteModule *OpenMPTLiteCreateTracker(const void *data, size_t size, uint32_t rate) {
    if (!data || size < 4) return nullptr;
    const auto *b = static_cast<const unsigned char*>(data);
    if (std::memcmp(b,"IMPM",4)==0) return OpenMPTLiteCreateTyped(data,size,rate,OpenMPTLiteFormat::IT);
    if (std::memcmp(b,"MTM",3)==0) return OpenMPTLiteCreateTyped(data,size,rate,OpenMPTLiteFormat::MTM);
    if ((b[0]=='i' && b[1]=='f') || (b[0]=='J' && b[1]=='N')) return OpenMPTLiteCreateTyped(data,size,rate,OpenMPTLiteFormat::F669);
    if (size>=30 && (b[28]==0x1a || b[28]==2) && b[29]==2) return OpenMPTLiteCreateTyped(data,size,rate,OpenMPTLiteFormat::STM);
    return nullptr;
}

extern "C" OpenMPTLiteModule *OpenMPTLiteCreateExtended(const void *data, size_t size, uint32_t rate) {
    return OpenMPTLiteCreateTyped(data,size,rate,OpenMPTLiteFormat::Extended);
}
extern "C" unsigned OpenMPTLiteChannels(const OpenMPTLiteModule *module) { return module ? module->snd.GetNumChannels() : 0; }
extern "C" int OpenMPTLiteHasOPL(const OpenMPTLiteModule *module) { return module && module->snd.m_opl ? 1 : 0; }
extern "C" void OpenMPTLiteDescribe(const OpenMPTLiteModule *module, void *context, void (*emit)(void*,unsigned,const wchar_t*)) {
    if (!module || !emit) return;
    const auto &snd=module->snd;
    const auto send=[&](unsigned kind,const std::wstring &value){emit(context,kind,value.c_str());};
    send(0,OpenMPT::mpt::ToWide(snd.GetCharsetInternal(),snd.GetTitle()));
    send(1,OpenMPT::mpt::ToWide(snd.m_modFormat.formatName));
    send(3, snd.GetContainerType()==OpenMPT::ModContainerType::UMX ? L"umx" : OpenMPT::mpt::ToWide(snd.m_modFormat.type));
    for (unsigned i=1;i<=snd.GetNumInstruments();++i) {
        auto name=OpenMPT::mpt::ToWide(snd.GetCharsetInternal(),std::string(snd.GetInstrumentName(i)));
        if(!name.empty()) send(2,L"Instrument "+std::to_wstring(i)+L": "+name);
    }
    for (unsigned i=1;i<=snd.GetNumSamples();++i) {
        auto name=OpenMPT::mpt::ToWide(snd.GetCharsetInternal(),std::string(snd.GetSampleName(i)));
        if(!name.empty()) send(2,L"Sample "+std::to_wstring(i)+L": "+name);
    }
}
