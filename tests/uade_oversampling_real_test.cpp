// Linux/GCC adapter test with the real UADE engine and a mock WaveOut sink.
// Build UADE with CMake, then link its libuadeengine.a with -pthread -lm:
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm tests/uade_oversampling_real_test.cpp <build>/libuadeengine.a -lm -o uade_real_test
#include <cassert>
#include <cstring>
#include <iostream>
constexpr unsigned CP_UTF8 = 65001;
int MultiByteToWideChar(unsigned, unsigned, const char* s, int, wchar_t* out, int n) {
    int len = static_cast<int>(std::strlen(s)) + 1;
    if (out) for (int i = 0; i < len && i < n; ++i) out[i] = static_cast<unsigned char>(s[i]);
    return len;
}
#include "../src/uade_codec.cpp"

namespace {
std::vector<float> captured;
std::atomic_bool* stop;
unsigned targetFrames, scopeCount, pendingScope;
std::array<bool, 4> active{};
}
WaveOutSink::~WaveOutSink() = default;
bool WaveOutSink::Open(std::wstring&) { return true; }
bool WaveOutSink::Reconfigure(AudioSettings s, std::wstring&) { settings_ = s; return true; }
bool WaveOutSink::WriteFloat(const float* pcm, unsigned count) {
    assert(count > 0 && count <= 2048 && count == pendingScope);
    pendingScope = 0;
#ifdef MODS3M_ENABLE_SOXR
    if(settings_.resampler) {
        auto* stream=SoxrStream::Active(); assert(stream && !stream->Failed());
        const unsigned skip=stream->SkipPrefix(count);
        pcm+=2*skip; count-=skip;
    }
#endif
    captured.insert(captured.end(), pcm, pcm+count*2);
    if (captured.size()/2 >= targetFrames) stop->store(true);
    return true;
}
void WaveOutSink::WriteChannelSamples(const int16_t* pcm, unsigned frames, unsigned channels) {
    assert(channels == 4 && !pendingScope);
    pendingScope = frames; scopeCount += frames;
    for (unsigned i = 0; i < frames; ++i)
        for (unsigned c = 0; c < channels; ++c) active[c] |= pcm[i*4+c] != 0;
}
bool WaveOutSink::Drain() { return true; }
std::wstring WaveOutSink::LastError() const { return {}; }
// The duration lookup is independently covered by uade_duration_regression.
double ProbeOpenMPTModDuration(const std::vector<uint8_t>&, const std::atomic_bool&) { return 0; }
uint32_t ProbeAmigaDurationMs(const std::vector<uint8_t>&, unsigned, const std::atomic_bool&, const std::wstring&) { return 0; }
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>&, const std::vector<uint8_t>&) { return {}; }
bool TfmxSplitPath(const std::wstring&, std::wstring&, size_t&) { return false; }
bool ListTfmxTunes(const std::wstring&, std::vector<TfmxTune>&, std::wstring&, bool) { return false; }
int main(int argc, char** argv) {
    if (argc == 3) {
        const unsigned rate = static_cast<unsigned>(std::stoul(argv[2]));
        std::ifstream in(argv[1],std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
        const auto name = std::filesystem::path(argv[1]).filename().wstring();
        std::atomic_bool cancel{false}; std::wstring error;
        auto engine = LoadModule(bytes.data(),bytes.size(),name,rate,cancel,error);
        if (!engine) { std::wcerr << error << L'\n'; return 2; }
        UADE_Info info{}; UADE_GetInfo(engine.get(),&info);
        std::array<int16_t,4096> pcm{}; std::array<int16_t,8192> scope{};
        unsigned frames=0, changes=0; int16_t left=0,right=0;
        while (frames < rate*6) {
            const int n = UADE_RenderWithScopes(engine.get(),pcm.data(),scope.data(),2048);
            if (n < 0) { std::cerr << UADE_GetLastError(engine.get()) << '\n'; return 3; }
            if (!n) break;
            for(int i=0;i<n;++i) {
                if (pcm[i*2]!=left || pcm[i*2+1]!=right) ++changes;
                left=pcm[i*2];right=pcm[i*2+1];
            }
            frames+=n;
        }
        std::cout << "RESULT " << info.player << " | frames=" << frames << " | changes=" << changes << '\n';
        return frames >= rate*5 && changes > 32 ? 0 : 4;
    }
    for (const auto* name : {L"tests/fixtures/7rsi_rise_up_15sample.mod", L"tests/fixtures/uade_four_voices.mod",
                             L"third_party/uade/Songs/4mat - Madness.mod", L"third_party/uade/Songs/J.Hippel-Astaroth.FC4"}) {
        if(!std::filesystem::exists(std::filesystem::path(name))) continue;
#ifdef MODS3M_ENABLE_SOXR
        for(unsigned resampler : {0u,1u}) {
#else
        for(unsigned resampler : {0u}) {
#endif
        for (unsigned rate : {44100u, 48000u}) {
            std::vector<float> four;
            for (unsigned factor : {2u,4u,8u}) {
                captured.clear(); active.fill(false); scopeCount = pendingScope = 0;
                targetFrames = rate;
                std::atomic_bool cancel{false}; stop = &cancel;
                std::atomic<uint64_t> duration{0};
                WaveOutSink sink; std::wstring error;
                AudioSettings cfg{rate,factor}; cfg.resampler=resampler;
                assert(sink.Reconfigure(cfg,error));
                const std::wstring path = std::wstring(name);
                bool gotInfo=false;
                const UadeMetadataCallback metadata=[&](const UadeTrackMetadata& info) {
                    if (!gotInfo) assert(captured.empty());
                    assert(!info.format.empty() && !info.replayer.empty() && info.channels==4);
                    if (path.find(L".mod")!=std::wstring::npos) assert(info.formatReported);
                    gotInfo=true;
                };
                bool ok;
                if (factor==2) {
                    // ZIP members use exactly this in-memory entry point.
                    std::ifstream in(std::filesystem::path(path),std::ios::binary);
                    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
                    ok=PlayUADEMemory(bytes,path,0,cancel,sink,error,duration,metadata);
                } else ok=PlayUADEFile(path,0,cancel,sink,error,duration,metadata);
                assert(gotInfo);
                if (!error.empty()) std::wcerr << error << L'\n';
                assert(!ok && cancel.load() && error.empty());
                assert(duration == uint64_t{240}*rate && scopeCount == captured.size()/2 + (resampler ? 4096 : 0) && !pendingScope);
                assert(captured.size()/2 >= rate && captured.size()/2 < rate+2048);
                assert(std::any_of(captured.begin(),captured.end(),[](float x){return std::isfinite(x) && x != 0;}));
                assert(std::any_of(active.begin(),active.end(),[](bool x){return x;}));
                if(path.find(L"uade_four_voices")!=std::wstring::npos) assert(std::all_of(active.begin(),active.end(),[](bool x){return x;}));
                if (factor == 4) four = captured;
                if (factor == 8) { assert(captured.size() == four.size()); assert(captured != four); }
                std::wcout << name << L" " << rate << L" x " << factor << (resampler?L" SoXR":L" Blackman") << L" OK\n";
            }
        }
        }
    }
}
