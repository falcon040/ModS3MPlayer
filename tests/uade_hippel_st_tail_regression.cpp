// Run from project root with the user's original astaroth.sog as argument.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm tests/uade_hippel_st_tail_regression.cpp <build>/libuadeengine.a -lm -o hippel_st_test
#define main uade_oversampling_reference_main
#include "uade_oversampling_real_test.cpp"
#undef main
int main(int argc, char** argv) {
    assert(argc == 2);
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    assert(NeedsHippelStTailRepair(bytes.data(), bytes.size()));
    auto altered = bytes; altered[100] ^= 1;
    assert(!NeedsHippelStTailRepair(altered.data(), altered.size()));
    altered = bytes; altered.push_back(0);
    assert(!NeedsHippelStTailRepair(altered.data(), altered.size()));
    // Direct engine call bypasses the adapter repair: failure must not be
    // reported as success merely because Paula emits a weak signal.
    for (const auto* bad : {&bytes, static_cast<const std::vector<uint8_t>*>(&altered)}) {
        Engine raw(UADE_Create(88200), &UADE_Destroy);
        assert(raw);
        assert(UADE_LoadMemory(raw.get(), bad->data(), bad->size(), "test.hst") < 0);
        assert(std::string(UADE_GetLastError(raw.get())).find("initialization failed") != std::string::npos);
    }
    for (unsigned rate : {44100u, 48000u}) for (unsigned factor : {2u,4u,8u}) for (unsigned bits : {16u,32u}) {
        captured.clear(); active.fill(false); scopeCount = pendingScope = 0;
        targetFrames = rate*3;
        std::atomic_bool cancel{false}; stop = &cancel;
        std::atomic<uint64_t> duration{0}; WaveOutSink sink; std::wstring error;
        assert(sink.Reconfigure({rate,factor,bits},error));
        bool gotInfo=false;
        const UadeMetadataCallback meta = [&](const UadeTrackMetadata& info) {
            assert(info.replayer==L"Jochen Hippel ST");
            assert(info.minSubsong==1 && info.maxSubsong==7 && info.currentSubsong==1);
            gotInfo=true;
        };
        // Exercise disk path and renamed virtual archive member.
        const bool ok=bits==16 ? PlayUADEFile(std::filesystem::path(argv[1]).wstring(),0,cancel,sink,error,duration,meta)
            : PlayUADEMemory(bytes,L"SOG.renamed",0,cancel,sink,error,duration,meta);
        if (!error.empty()) std::wcerr << error << L'\n';
        assert(!ok && cancel.load() && error.empty() && gotInfo);
        assert(captured.size()/2 >= targetFrames && scopeCount==captured.size()/2 && !pendingScope);
        float peak=0; double sq=0;
        for(float v:captured){assert(std::isfinite(v));peak=std::max(peak,std::abs(v));sq+=double(v)*v;}
        const double rms=std::sqrt(sq/captured.size());
        assert(peak>0.1f && rms>0.03 && peak<=1);
        assert(std::any_of(active.begin(),active.end(),[](bool x){return x;}));
        std::cout<<rate<<" x"<<factor<<" "<<bits<<" bit peak="<<peak<<" rms="<<rms<<" OK\n";
    }
    assert(NeedsHippelStTailRepair(bytes.data(),bytes.size()));
    return 0;
}
