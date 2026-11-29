// Portable waveOut mock: simulate sustained device consumption while the
// decoder pauses briefly (such as during a large parallel compilation).
// Build with g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc
// tests/audio_cpu_pressure_regression.cpp src/audio_waveout.cpp
// then run the resulting executable.
#include "audio_waveout.h"
#include <algorithm>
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

static void VerifyPressure(unsigned queueBlocks, unsigned stallMs) {
    capturedBlockHeads.clear();
    WaveOutSink sink;
    sink.SetSoftwareQueueBlocks(queueBlocks);
    std::wstring error;
    assert(sink.Open(error));
    // Disable channel crossfeed; samples are identical left and right.
    sink.SetStereoMonoPercent(0);
    sink.PrepareForPlayback();
    std::vector<unsigned char> pcm(8192);
    for (std::size_t i = 0; i < pcm.size(); i += 2) {
        pcm[i] = 0x39;
        pcm[i + 1] = 0x30; // 12345
    }
    // Fill the configured software queue and device buffers before simulating load.
    for (int i = 0; i < 24; ++i)
        assert(sink.Write(pcm.data(), static_cast<unsigned>(pcm.size())));
    // Each mock device block takes 5ms. The selected FIFO plus the six
    // device buffers must cushion the requested simulated decoder stall.
    std::this_thread::sleep_for(std::chrono::milliseconds(stallMs));
    for (int i = 0; i < 8; ++i)
        assert(sink.Write(pcm.data(), static_cast<unsigned>(pcm.size())));
    assert(sink.Drain());
    sink.Close();
    // The mock records one sample per submitted device block. Distinguish
    // actual song PCM (12345) from the idle waveform (+/-4). Once real song
    // audio begins, a temporary decoder stall must not interleave idle audio.
    const auto firstSong = std::find(capturedBlockHeads.begin(),
                                     capturedBlockHeads.end(), int16_t{12345});
    const auto lastSong = std::find(capturedBlockHeads.rbegin(),
                                    capturedBlockHeads.rend(), int16_t{12345});
    assert(firstSong != capturedBlockHeads.end());
    assert(lastSong != capturedBlockHeads.rend());
    const std::size_t lastIndex = static_cast<std::size_t>(
        capturedBlockHeads.size() - 1 - (lastSong - capturedBlockHeads.rbegin()));
    const std::size_t firstIndex = static_cast<std::size_t>(
        firstSong - capturedBlockHeads.begin());
    assert(lastIndex - firstIndex + 1 == 32);
    assert(std::all_of(firstSong, capturedBlockHeads.begin() + lastIndex + 1,
                       [](int16_t sample) { return sample == 12345; }));
    std::cout << "WaveOut pressure simulation: " << queueBlocks << " FIFO blocks, "
              << stallMs << " ms stall, 32 continuous blocks OK\n";
}

int main() {
    VerifyPressure(WaveOutSink::kDefaultSoftwareQueueBlocks, 40);
    VerifyPressure(WaveOutSink::kMaxSoftwareQueueBlocks, 70);
}
