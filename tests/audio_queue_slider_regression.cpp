// Regression test: live 4..20 software queue control and fast two-block
// song-start threshold. Build with:
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc \
//   tests/audio_queue_slider_regression.cpp src/audio_waveout.cpp -o audio_queue_test
#include "audio_waveout.h"
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <iostream>
#include <mutex>
#include <thread>
#include <vector>

struct FakeWaveOut {
    std::mutex mutex;
    std::vector<WAVEHDR*> queued;
};
static std::atomic<unsigned> submitted{0};
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return new int(0); }
BOOL CloseHandle(HANDLE handle) { delete static_cast<int*>(handle); return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD ms) {
    std::this_thread::sleep_for(std::chrono::milliseconds(ms > 2 ? 2 : ms));
    return WAIT_TIMEOUT;
}
MMRESULT waveOutOpen(HWAVEOUT* out, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD) {
    *out = new FakeWaveOut;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutClose(HWAVEOUT device) { delete device; return MMSYSERR_NOERROR; }
MMRESULT waveOutPause(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutRestart(HWAVEOUT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutReset(HWAVEOUT device) {
    std::lock_guard<std::mutex> lock(device->mutex);
    for (WAVEHDR* header : device->queued) header->dwFlags |= WHDR_DONE;
    device->queued.clear();
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutWrite(HWAVEOUT device, WAVEHDR* header, UINT) {
    std::lock_guard<std::mutex> lock(device->mutex);
    device->queued.push_back(header);
    ++submitted;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR* header, UINT) {
    header->dwFlags &= ~WHDR_DONE;
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return MMSYSERR_NOERROR; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t* dest, UINT) {
    std::wcscpy(dest, L"mock");
    return MMSYSERR_NOERROR;
}
MMRESULT waveOutGetPosition(HWAVEOUT, MMTIME* m, UINT) {
    m->wType = TIME_SAMPLES;
    m->u.sample = 0;
    return MMSYSERR_NOERROR;
}

static void WaitFor(std::atomic<unsigned>& current, unsigned expected) {
    for (unsigned i = 0; i < 500 && current.load() != expected; ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    assert(current.load() == expected);
}

int main() {
    WaveOutSink sink;
    std::wstring error;
    assert(sink.SoftwareQueueBlocks() == 12);
    sink.SetSoftwareQueueBlocks(0);
    assert(sink.SoftwareQueueBlocks() == 4);
    sink.SetSoftwareQueueBlocks(100);
    assert(sink.SoftwareQueueBlocks() == 20);
    sink.SetSoftwareQueueBlocks(12);
    assert(sink.Open(error));
    // All six device buffers are occupied with idle audio. This deliberately
    // prevents the FIFO from draining and permits exact capacity testing.
    WaitFor(submitted, 6);
    std::array<unsigned char, 8192> pcm{};
    const auto verifyCapacity = [&](unsigned limit) {
        sink.SetSoftwareQueueBlocks(limit);
        assert(sink.SoftwareQueueBlocks() == limit);
        sink.PrepareForPlayback();
        std::atomic<unsigned> successful{0};
        std::atomic<bool> lastWriteResult{true};
        std::thread producer([&] {
            for (unsigned i = 0; i <= limit; ++i) {
                const bool ok = sink.Write(pcm.data(), static_cast<unsigned>(pcm.size()));
                if (!ok) { lastWriteResult = false; break; }
                ++successful;
            }
        });
        WaitFor(successful, limit);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        assert(successful.load() == limit); // next block is back-pressured
        sink.Stop(); // unblock a waiting decoder on fast song switch
        producer.join();
        assert(!lastWriteResult.load());
    };
    for (unsigned limit = 4; limit <= 20; ++limit) verifyCapacity(limit);
    // A smaller limit applied mid-song must not discard pending packets.
    // The waiting decoder must be released on cancellation, not deadlock.
    sink.SetSoftwareQueueBlocks(20);
    sink.PrepareForPlayback();
    std::atomic<unsigned> successful{0};
    std::thread producer([&] {
        for (unsigned i = 0; i < 21; ++i) {
            if (!sink.Write(pcm.data(), static_cast<unsigned>(pcm.size()))) break;
            ++successful;
        }
    });
    WaitFor(successful, 20);
    sink.SetSoftwareQueueBlocks(4);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    assert(successful.load() == 20);
    sink.Stop();
    producer.join();
    sink.Close();
    std::cout << "Audio queue slider: default 12; limits 4/20; live changes, cancel OK\n";
}
