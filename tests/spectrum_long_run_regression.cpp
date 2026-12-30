// Simulate days/weeks of device time without rendering billions of frames.
// Uses the production WaveOutSink cursor + FFT history/analysis. The friend
// fixture injects the absolute queue state that the pump would have reached.
// Build: g++ -std=c++17 -O2 -pthread -Itests/mock_winmm -Isrc
//        tests/spectrum_long_run_regression.cpp src/audio_waveout.cpp -o spectrum_long_run
#include "audio_waveout.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>

struct FakeWaveOut {
    UINT type = TIME_SAMPLES;
    uint32_t raw = 0;
    bool failed = false;
};
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) { return nullptr; }
BOOL CloseHandle(HANDLE) { return 1; }
BOOL SetEvent(HANDLE) { return 1; }
DWORD WaitForSingleObject(HANDLE, DWORD) { return WAIT_TIMEOUT; }
MMRESULT waveOutOpen(HWAVEOUT*, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD) { return 1; }
MMRESULT waveOutClose(HWAVEOUT) { return 0; }
MMRESULT waveOutPause(HWAVEOUT) { return 0; }
MMRESULT waveOutRestart(HWAVEOUT) { return 0; }
MMRESULT waveOutReset(HWAVEOUT) { return 0; }
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutWrite(HWAVEOUT, WAVEHDR*, UINT) { return 0; }
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t*, UINT) { return 1; }
MMRESULT waveOutGetPosition(HWAVEOUT d, MMTIME* m, UINT) {
    if (d->failed) return 1;
    m->wType = d->type;
    switch (d->type) {
    case TIME_SAMPLES: m->u.sample = d->raw; break;
    case TIME_BYTES: m->u.cb = d->raw; break;
    case TIME_MS: m->u.ms = d->raw; break;
    default: break;
    }
    return 0;
}

struct WaveOutSinkLongRunTest {
    static constexpr uint64_t period = uint64_t{1} << 32;
    static constexpr uint64_t queue = uint64_t{WaveOutSink::kBufferCount} * WaveOutSink::kFramesPerBlock;
    FakeWaveOut device;
    WaveOutSink sink;
    spectrum::Analyzer fft;
    const unsigned rate;
    const unsigned stride;

    WaveOutSinkLongRunTest(unsigned sampleRate, unsigned bits)
        : rate(sampleRate), stride(bits / 4) {
        sink.settings_ = {sampleRate, 4, bits};
        sink.output_ = &device;
        sink.trackActive_ = true;
    }
    ~WaveOutSinkLongRunTest() { sink.output_ = nullptr; }

    void SetPosition(uint64_t played) {
        // One in-flight block is half played, five more blocks are queued.
        sink.deviceFramesCompleted_ = played - 1024;
        sink.deviceFramesSubmitted_ = sink.deviceFramesCompleted_ + queue;
        // Fill the current history with a tone. Future queued frames are
        // deliberately silent, so a cursor inferred from submissions is wrong.
        const uint64_t begin = sink.deviceFramesSubmitted_ - spectrum::kHistoryFrames;
        std::array<char, 2048 * 8> bytes{};
        for (uint64_t frame = begin; frame < sink.deviceFramesSubmitted_; frame += 2048) {
            for (unsigned i = 0; i < 2048; ++i) {
                const uint64_t absolute = frame + i;
                const float v = absolute < played
                    ? .5f * float(std::sin(2 * spectrum::kPi * (absolute % 128) / 128)) : 0.f;
                for (unsigned c = 0; c < 2; ++c) {
                    if (stride == 8) std::memcpy(bytes.data() + i * stride + c * 4, &v, 4);
                    else {
                        const uint16_t u = static_cast<uint16_t>(static_cast<int16_t>(std::lround(v * 32768)));
                        bytes[i * stride + c * 2] = static_cast<char>(u & 255);
                        bytes[i * stride + c * 2 + 1] = static_cast<char>(u >> 8);
                    }
                }
            }
            sink.spectrumHistory_.Capture(frame, bytes.data(), 2048, stride, true);
        }
    }

    void Check(uint64_t expected, uint64_t tolerance = 0) {
        const auto snapshot = sink.GetSpectrumSnapshot();
        assert(snapshot.valid && snapshot.rate == rate);
        const uint64_t pos = sink.deviceFramesPlayed_;
        assert(pos >= sink.deviceFramesCompleted_ && pos <= sink.deviceFramesSubmitted_);
        assert(pos >= expected ? pos - expected <= tolerance : expected - pos <= tolerance);
        assert(snapshot.stereo == sink.spectrumHistory_.Read(
            pos, sink.deviceFramesSubmitted_, rate, stride).stereo);
        const auto bins = fft.Measure(snapshot);
        assert(*std::max_element(bins.begin(), bins.end()) > .5f);
    }

    void Samples(uint64_t p, bool byteDerived = false) {
        SetPosition(p);
        device = {TIME_SAMPLES, uint32_t(byteDerived ? uint32_t(p * stride) / stride : p), false};
        Check(p);
    }
    void Bytes(uint64_t p) {
        SetPosition(p);
        device = {TIME_BYTES, uint32_t(p * stride), false};
        Check(p);
    }
    void Milliseconds(uint64_t p) {
        SetPosition(p);
        device = {TIME_MS, uint32_t(p * 1000 / rate), false};
        Check(p, rate / 1000 + 1);
    }

    void Run() {
        // Exact full-frame wrap and first-ever position read days after open.
        Samples(period - 1024);
        Samples(period + 1024);
        Samples(3 * period + 40000);
        // Keep the same open device and switch reporting units at runtime.
        const uint64_t bytePeriod = period / stride;
        const uint64_t base = 4 * period;
        Bytes(base + bytePeriod - 1024);
        Bytes(base + bytePeriod + 1024);
        // Repeated premature sample wraps caused by a byte-derived sample
        // cursor. The old accumulator loses frames at each crossing.
        for (unsigned i = 2; i < 18; ++i) {
            Samples(base + i * bytePeriod - 1024, true);
            Samples(base + i * bytePeriod + 1024, true);
        }
        // TIME_MS rollover (~49.7 days) at both rates; then a second epoch.
        const uint64_t msWrapFrame = (period * rate + 999) / 1000;
        Milliseconds(msWrapFrame - 2048);
        Milliseconds(msWrapFrame + 2048);
        Milliseconds(2 * msWrapFrame + 40000);
        // One bad report must neither freeze FFT nor display queued audio.
        const uint64_t p = 2 * msWrapFrame + 100000;
        SetPosition(p);
        device = {TIME_SAMPLES, uint32_t(p + queue * 4), false}; // ahead of all submissions
        Check(p - 1024);
        SetPosition(p + 40000); device = {TIME_SAMPLES, 0, true};
        Check(p + 40000 - 1024); // waveOutGetPosition error
        SetPosition(p + 80000); device = {999, 0, false};
        Check(p + 80000 - 1024); // unsupported time type
        Samples(p + 120000); // automatically resynchronizes
        const uint64_t last = sink.deviceFramesPlayed_;
        device.raw -= 512; // transient backwards jitter within same queue
        Check(last);
        sink.SetPaused(true);
        assert(!sink.GetSpectrumSnapshot().valid);
        sink.SetPaused(false);
        Check(last);
        sink.Stop();
        assert(!sink.GetSpectrumSnapshot().valid);
        const uint64_t submitted = sink.deviceFramesSubmitted_;
        sink.PrepareForPlayback();
        assert(sink.deviceFramesSubmitted_ == submitted); // same device epoch
        assert(!sink.GetSpectrumSnapshot().valid); // no previous-track history
        Samples(p + 160000); // new track recovers without device reset
    }
};
int main() {
    for (unsigned rate : {44100u, 48000u}) for (unsigned bits : {16u, 32u}) {
        WaveOutSinkLongRunTest fixture(rate, bits);
        fixture.Run();
        // Initial query after multiple 32-bit wraps is also independent of
        // previously observed raw counters.
        WaveOutSinkLongRunTest firstQuery(rate, bits);
        firstQuery.Samples(5 * WaveOutSinkLongRunTest::period + 100000);
        std::cout << rate << " Hz / " << bits << " bit: long-run cursor, wraps, errors and FFT OK\n";
    }
}
