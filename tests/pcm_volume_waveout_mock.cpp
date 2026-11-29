// Integration test: the continuous waveOut pump applies the chosen gain to
// each interleaved PCM packet before handing it to the driver.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc \
//     tests/pcm_volume_waveout_mock.cpp src/audio_waveout.cpp -o /tmp/vol_audio && /tmp/vol_audio
#include "audio_waveout.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

static std::vector<std::int16_t> captured;

struct FakeWaveOut {
    std::mutex mutex;
    std::vector<std::int16_t> samples;
};
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min<DWORD>(ms, 2)));
    return WAIT_TIMEOUT;
}
MMRESULT waveOutOpen(HWAVEOUT* o, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD) {
    *o = new FakeWaveOut;
    return 0;
}
MMRESULT waveOutClose(HWAVEOUT d) {
    { std::lock_guard<std::mutex> lk(d->mutex); captured = d->samples; }
    delete d;
    return 0;
}
MMRESULT waveOutPause(HWAVEOUT) { return 0; }
MMRESULT waveOutRestart(HWAVEOUT) { return 0; }
MMRESULT waveOutReset(HWAVEOUT) { return 0; }
MMRESULT waveOutWrite(HWAVEOUT d, WAVEHDR* h, UINT) {
    std::lock_guard<std::mutex> lk(d->mutex);
    for (std::size_t i = 0; i + 1 < h->dwBufferLength; i += 2) {
        const int v = static_cast<unsigned char>(h->lpData[i]) |
            (static_cast<int>(static_cast<unsigned char>(h->lpData[i + 1])) << 8);
        d->samples.push_back(static_cast<std::int16_t>(v));
    }
    h->dwFlags |= WHDR_DONE;
    return 0;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* h, UINT) { h->dwFlags &= ~WHDR_DONE; return 0; }
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t* dst, UINT) {
    std::wcscpy(dst, L"mock"); return 0;
}
MMRESULT waveOutGetPosition(HWAVEOUT d, MMTIME* pos, UINT) {
    std::lock_guard<std::mutex> lk(d->mutex);
    pos->wType = TIME_SAMPLES;
    pos->u.sample = static_cast<DWORD>(d->samples.size() / 2);
    return 0;
}

int main() {
    std::wstring error;
    WaveOutSink out;
    out.SetStereoMonoPercent(0);
    assert(out.Open(error));
    auto send = [&](int volume, int16_t value) {
        out.PrepareForPlayback();
        out.SetVolumePercent(volume);
        // 2048 stereo frames per normal block. Four values: mono (L=R)
        // avoids any crossfeed compensation affecting the expected samples.
        std::array<unsigned char, 8192> pcm{};
        for (std::size_t i = 0; i < pcm.size(); i += 2) {
            pcm[i] = static_cast<unsigned char>(value & 0xff);
            pcm[i + 1] = static_cast<unsigned char>(static_cast<std::uint16_t>(value) >> 8);
        }
        for (int i = 0; i < 8; ++i)
            assert(out.Write(pcm.data(), static_cast<unsigned>(pcm.size())));
        assert(out.Drain());
    };
    send(120, 20000); // 120% = 24000 in device PCM
    send(100, 20000); // bit exact 20000
    send(0, 20000);   // zero output
    send(120, 30000); // must saturate at 32767
    out.Close();
    // The mocked device captures exactly what the pump passed to waveOutWrite.
    // Verify samples originating in the four different playback generations.
    assert(std::count(captured.begin(), captured.end(), 24000) >= 2048);
    assert(std::count(captured.begin(), captured.end(), 20000) >= 2048);
    assert(std::count(captured.begin(), captured.end(), 32767) >= 2048);
    assert(std::count(captured.begin(), captured.end(), 0) >= 2048);
    std::cout << "WaveOut volume integration: 120%, 100%, mute, saturation OK\n";
}
