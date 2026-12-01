// Standalone adapter regression (no Windows or UADE runtime required):
// g++ -std=c++17 -pthread -Itests/mock_winmm tests/uade_duration_regression.cpp -o uade_duration_test
#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <atomic>
#include <cstdint>
#include <vector>
#include <algorithm>
// Minimal UTF-8 stub: decoder errors are not needed for these successful paths.
constexpr unsigned CP_UTF8 = 65001;
int MultiByteToWideChar(unsigned, unsigned, const char* s, int, wchar_t* out, int n) {
    int len = static_cast<int>(std::strlen(s)) + 1;
    if (out) for (int i = 0; i < std::min(len, n); ++i) out[i] = static_cast<unsigned char>(s[i]);
    return len;
}
#include "../src/uade_codec.cpp"

struct UADE_Engine { uint64_t remaining; };
namespace {
uint64_t expectedFrames, deliveredFrames, estimate;
unsigned expectedRate, expectedFactor;
uint64_t scopeFrames;
unsigned pendingScopeFrames;
std::vector<float> captured;
std::vector<float> highInput;
bool shortReads;
std::atomic<uint64_t>* published;
std::atomic_bool* cancelOnWrite;
bool drained;
bool metadataPublished;
double openmptSeconds;
uint32_t nativeMs;
unsigned openmptCalls, nativeCalls, nativeSubsong, created;
std::wstring nativePath;
bool cancelDuringProbe;
std::atomic_bool* probeStop;
std::vector<uint8_t> nativeBytes;
}
UADE_Engine* UADE_Create(uint32_t rate) { assert(rate == expectedRate); ++created; return new UADE_Engine{expectedFrames}; }
void UADE_Destroy(UADE_Engine* e) { delete e; }
int UADE_LoadMemory(UADE_Engine*, const void*, size_t, const char*) { return 0; }
int UADE_AddMemoryFile(UADE_Engine*, const char*, const void*, size_t) { return 0; }
int UADE_GetInfo(UADE_Engine*, UADE_Info* info) {
    *info = UADE_Info{};
    std::strcpy(info->format,"type: Noisetracker 2.x");
    std::strcpy(info->player,"Protracker and family");
    std::strcpy(info->module,"Example");
    info->min_subsong=1; info->max_subsong=3; info->current_subsong=1;
    return 0;
}
int UADE_SetSubsong(UADE_Engine*, int) { return 0; }
const char* UADE_GetLastError(UADE_Engine*) { return "mock"; }
int UADE_RenderFloatWithScopes(UADE_Engine* e, float* pcm, int16_t* scopes, uint32_t frames) {
    assert(published->load() == estimate);
    assert(frames == 2048 * expectedFactor);
    auto n = std::min<uint64_t>(shortReads ? 777 : frames, e->remaining);
    for (size_t i = 0; i < n; ++i) {
        const auto at = expectedFrames - e->remaining + i;
        pcm[2*i] = (static_cast<float>(at % 200) * 100.0f - 10000.25f) / 32768.0f;
        pcm[2*i+1] = -pcm[2*i];
        for (unsigned ch = 0; ch < 4; ++ch) scopes[4*i+ch] = static_cast<int16_t>(1000 * (ch + 1));
    }
    highInput.insert(highInput.end(), pcm, pcm + 2*n);
    e->remaining -= n;
    return static_cast<int>(n);
}
// The legacy PCM probe is only used for ambiguous Hippel aliases, not these cases.
int UADE_RenderWithScopes(UADE_Engine*, int16_t*, int16_t*, uint32_t) {
    assert(false); return -1;
}
WaveOutSink::~WaveOutSink() = default;
bool WaveOutSink::Open(std::wstring&) { assert(metadataPublished); return true; }
bool WaveOutSink::Reconfigure(AudioSettings s, std::wstring&) { settings_ = s; return true; }
bool WaveOutSink::WriteFloat(const float* pcm, unsigned frames) {
    assert(published->load() == estimate);
    assert(frames > 0 && frames <= 2048);
    assert(pendingScopeFrames == frames);
    pendingScopeFrames = 0;
    captured.insert(captured.end(), pcm, pcm + frames * 2);
    deliveredFrames += frames;
    if (cancelOnWrite) cancelOnWrite->store(true);
    return true;
}
void WaveOutSink::WriteChannelSamples(const int16_t* pcm, unsigned frames, unsigned channels) {
    assert(channels == 4 && pendingScopeFrames == 0);
    for (unsigned i = 0; i < frames; ++i)
        for (unsigned ch = 0; ch < channels; ++ch)
            assert(pcm[4*i+ch] == 1000 * (ch+1));
    pendingScopeFrames = frames;
    scopeFrames += frames;
}
bool WaveOutSink::Drain() { assert(published->load() == estimate); drained = true; return true; }
std::wstring WaveOutSink::LastError() const { return {}; }
double ProbeOpenMPTModDuration(const std::vector<uint8_t>&, const std::atomic_bool&) {
    assert(created == 0); ++openmptCalls;
    if (cancelDuringProbe) probeStop->store(true);
    return openmptSeconds;
}
uint32_t ProbeAmigaDurationMs(const std::vector<uint8_t>& bytes, unsigned sub,
                             const std::atomic_bool&, const std::wstring& path) {
    assert(created == 0); ++nativeCalls; nativeSubsong = sub;
    nativePath = path; nativeBytes = bytes;
    if (cancelDuringProbe) probeStop->store(true);
    return nativeMs;
}
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>& mdat,
                                 const std::vector<uint8_t>& smpl) {
    auto packed = mdat; packed.insert(packed.end(), smpl.begin(), smpl.end()); return packed;
}
bool TfmxSplitPath(const std::wstring&, std::wstring&, size_t&) { return false; }
bool ListTfmxTunes(const std::wstring&, std::vector<TfmxTune>& tunes, std::wstring&, bool) {
    TfmxTune tune; tune.mdat = {1}; tune.smpl = {2}; tune.name = L"mock";
    tunes.push_back(tune); return true;
}

void Test(unsigned rate, unsigned factor, uint64_t frames, bool cancel, bool tfmx,
          const std::wstring& filename = L"mock.mod", unsigned sub = 0,
          double mpt = 0, uint32_t native = 0, bool disk = false,
          bool cancelProbe = false) {
    expectedFactor = factor;
    expectedRate = rate * expectedFactor;
    expectedFrames = frames * expectedFactor + expectedFactor - 1; // fractional output tail
    shortReads = !cancel;
    captured.clear(); highInput.clear();
    scopeFrames = pendingScopeFrames = 0;
    openmptSeconds = mpt; nativeMs = native;
    openmptCalls = nativeCalls = created = 0;
    nativeSubsong = 999; nativePath.clear(); nativeBytes.clear();
    cancelDuringProbe = cancelProbe;
    const bool tryMpt = !tfmx && CodecExtension(filename) == L".mod" && sub <= 1;
    const bool useMpt = tryMpt && std::isfinite(mpt) && mpt > 0;
    const double seconds = useMpt ? mpt : native ? native / 1000.0 : 240.0;
    estimate = static_cast<uint64_t>(std::llround(seconds * rate));
    deliveredFrames = 0;
    drained = false;
    metadataPublished=false;
    std::atomic<uint64_t> total{0};
    std::atomic_bool stop{false};
    published = &total;
    probeStop = &stop;
    cancelOnWrite = cancel ? &stop : nullptr;
    WaveOutSink sink;
    std::wstring error;
    assert(sink.Reconfigure({rate, factor}, error));
    if (disk) { std::ofstream f{std::filesystem::path(filename), std::ios::binary}; f.put(1); }
    const UadeMetadataCallback metadata = [&](const UadeTrackMetadata& info) {
        assert(!metadataPublished); // no repeated notification for identical data
        assert(info.format==L"Noisetracker 2.x" && info.formatReported);
        assert(info.replayer==L"Protracker and family" && info.module==L"Example");
        assert(info.channels==4 && info.minSubsong==1 && info.maxSubsong==3);
        metadataPublished=true;
    };
    bool ok = tfmx ? PlayUADETfmx(L"mock", sub, stop, sink, error, total, metadata)
                   : disk ? PlayUADEFile(filename, sub, stop, sink, error, total, metadata)
                          : PlayUADEMemory({1}, filename, sub, stop, sink, error, total, metadata);
    assert(metadataPublished != cancelProbe);
    if (disk) std::filesystem::remove(filename);
    assert(openmptCalls == unsigned(tryMpt));
    assert(nativeCalls == unsigned(!useMpt && !(cancelProbe && tryMpt)));
    if (nativeCalls) {
        assert(nativeSubsong == (sub ? sub - 1 : 0));
        assert(nativePath == (disk ? filename : L""));
        assert(nativeBytes == (tfmx ? std::vector<uint8_t>{1, 2} : std::vector<uint8_t>{1}));
    }
    assert(sink.Settings().oversampling == factor && sink.Settings().sampleRate == rate);
    assert(scopeFrames == deliveredFrames && pendingScopeFrames == 0);
    // Compare with the identical FIR run in one block to detect phase resets.
    ConfigurableDownsampler reference({rate, expectedFactor, 16, factor});
    std::vector<float> ref(highInput.size());
    auto count = reference.Process(highInput.data(), highInput.size()/2, ref.data());
    ref.resize(count*2);
    assert(ref == captured);
    if (cancelProbe) {
        assert(!ok && !created && !drained && deliveredFrames == 0 && total.load() == 0);
    } else if (cancel) {
        assert(!ok && !drained && deliveredFrames == 2048 && total.load() == estimate);
    } else {
        assert(ok && drained && deliveredFrames == frames && total.load() == frames);
    }
}
int main() {
    {
        UADE_Info raw{}; std::strcpy(raw.player,"ArtOfNoise (8ch)");
        uint8_t dummy=0;
        auto info=DescribeModule(raw,&dummy,1);
        assert(!info.formatReported && info.format==L"ArtOfNoise (8ch)" && info.channels==8);
        std::strcpy(raw.player,"custom");
        assert(DescribeModule(raw,&dummy,1).channels==0);
        assert(NamedChannelCount(L"TFMX 7V")==7 && NamedChannelCount(L"Version 2.13")==0);
        std::vector<uint8_t> custom(128);
        custom[2]=3; custom[3]=0xf3;
        const uint8_t sig[]={0x70,0xff,0x4e,0x75};
        std::memcpy(custom.data()+4,sig,4); std::memcpy(custom.data()+8,"EPPLAYER",8);
        custom[19]=40; std::memcpy(custom.data()+20,"$VER: Test version",18);
        custom[44]=0x80; custom[46]=0x44; custom[47]=0x5a; custom[51]=64;
        std::memcpy(custom.data()+68,"Test credits",12);
        info=DescribeModule(raw,custom.data(),custom.size());
        assert(info.extra.size()==2 && info.extra[1]==L"Credits: Test credits");
        for(size_t n=0;n<custom.size();++n) (void)DescribeModule(raw,custom.data(),n);
    }
    const std::string header = "TFMXPAK 3 2 >>>";
    std::vector<uint8_t> packed(header.begin(), header.end());
    packed.insert(packed.end(), {1,2,3,4,5});
    size_t start=0, music=0, samples=0;
    assert(SplitTfmxPak(packed,start,music,samples));
    assert(start==header.size() && music==3 && samples==2);
    packed.pop_back();
    assert(!SplitTfmxPak(packed,start,music,samples));
    for (unsigned rate : {44100u, 48000u}) for (unsigned factor : {2u, 4u, 8u}) {
        Test(rate, factor, 4097, false, false);
        Test(rate, factor, 8193, false, false);
        Test(rate, factor, 16384, true, false);
        Test(rate, factor, 4099, false, true);
        Test(rate, factor, 8193, false, false, L"mock.MOD", 1, 0.01, 75000);
        Test(rate, factor, 2049, false, false, L"mock.mod", 0, 0, 12345);
        Test(rate, factor, 2049, false, false, L"mock.mod", 0, std::numeric_limits<double>::quiet_NaN(), 12345);
        Test(rate, factor, 2049, false, false, L"mock.fc", 3, 99, 12345);
        Test(rate, factor, 2049, false, true, L"mock", 2, 99, 12000);
        Test(rate, factor, 2049, false, false, L"uade_test_temp.fc", 2, 0, 23456, true);
        Test(rate, factor, 2049, false, false, L"mock.mod", 0, 0, 0, false, true);
        Test(rate, factor, 2049, false, false, L"mock.fc", 0, 0, 0, false, true);
    }
    std::cout << "UADE duration, FIR and 4 scopes passed at 44.1/48 kHz x 2/4/8\n";
}
