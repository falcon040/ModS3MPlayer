// Portable waveOut mock: verify both normal song start after just two
// decoded PCM packets and switching to a second track.
// Build with g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc
// tests/audio_cpu_pressure_regression.cpp src/audio_waveout.cpp
// then run the resulting executable.
#include "audio_waveout.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <deque>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

std::vector<int16_t> capturedBlockHeads;

struct FakeWaveOut {
    std::mutex mutex;
    std::deque<WAVEHDR*> queue;
    std::vector<int16_t> samples;
    std::atomic<bool> running{true};
    std::thread driver;
};

HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE h) { delete static_cast<int*>(h); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(std::min<DWORD>(ms, 2)));
    return WAIT_TIMEOUT;
}
MMRESULT waveOutOpen(HWAVEOUT* out, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD) {
    auto* device = new FakeWaveOut;
    device->driver = std::thread([device] {
        while (device->running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            std::lock_guard<std::mutex> lock(device->mutex);
            if (device->queue.empty()) continue;
            WAVEHDR* h = device->queue.front();
            device->queue.pop_front();
            int16_t first = 0;
            std::memcpy(&first, h->lpData, sizeof(first));
            device->samples.push_back(first);
            capturedBlockHeads.push_back(first);
            h->dwFlags |= WHDR_DONE;
        }
    });
    *out = device;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutClose(HWAVEOUT device) {
    device->running.store(false);
    device->driver.join();
    delete device;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutPause(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutRestart(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutReset(HWAVEOUT device) {
    std::lock_guard<std::mutex> lock(device->mutex);
    for (auto* h : device->queue) h->dwFlags |= WHDR_DONE;
    device->queue.clear();
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutWrite(HWAVEOUT device, WAVEHDR* h, UINT) {
    std::lock_guard<std::mutex> lock(device->mutex);
    device->queue.push_back(h);
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* h, UINT) {
    h->dwFlags &= ~WHDR_DONE;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t* dest, UINT) {
    std::wcscpy(dest, L"mock");
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutGetPosition(HWAVEOUT device, MMTIME* m, UINT) {
    std::lock_guard<std::mutex> lock(device->mutex);
    m->wType = TIME_SAMPLES;
    m->u.sample = static_cast<DWORD>(device->samples.size() * 2048);
    return MMSYSERR_NOERROR;
}

int main() {
    WaveOutSink sink;
    std::wstring error;
    assert(sink.Open(error));
    sink.SetStereoMonoPercent(0);

    const auto sendTwoBlocks = [&](std::int16_t sample) {
        std::array<unsigned char, 8192> pcm{};
        for (std::size_t i = 0; i < pcm.size(); i += 2) {
            pcm[i] = static_cast<unsigned char>(sample & 0xff);
            pcm[i + 1] = static_cast<unsigned char>(
                static_cast<std::uint16_t>(sample) >> 8);
        }
        sink.PrepareForPlayback();
        assert(sink.Write(pcm.data(), static_cast<unsigned>(pcm.size())));
        assert(sink.Write(pcm.data(), static_cast<unsigned>(pcm.size())));
        // Do not call Drain(): it deliberately overrides the startup threshold.
        // The two normal decoder packets must start the song on their own.
        bool audible = false;
        for (int i = 0; i < 300; ++i) {
            if (sink.PlaybackSeconds() > 0.0) { audible = true; break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(audible && "two PCM packets must suffice for fast song start");
    };
    sendTwoBlocks(12345);
    sink.Stop();
    sendTwoBlocks(23456);
    assert(sink.Drain());
    sink.Close();
    assert(std::find(capturedBlockHeads.begin(), capturedBlockHeads.end(),
                     std::int16_t{12345}) != capturedBlockHeads.end());
    assert(std::find(capturedBlockHeads.begin(), capturedBlockHeads.end(),
                     std::int16_t{23456}) != capturedBlockHeads.end());
    std::cout << "Fast song switching: two-block start, second track audible OK\n";
}
