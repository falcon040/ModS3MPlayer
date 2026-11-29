#pragma once
#include "Windows.h"
using MMRESULT = unsigned;
struct FakeWaveOut;
using HWAVEOUT = FakeWaveOut*;
constexpr MMRESULT MMSYSERR_NOERROR = 0;
constexpr unsigned MAXERRORLENGTH = 256;
constexpr UINT WAVE_MAPPER = static_cast<UINT>(-1);
constexpr DWORD CALLBACK_EVENT = 0x50000;
constexpr UINT WAVE_FORMAT_PCM = 1;
constexpr UINT WAVE_FORMAT_IEEE_FLOAT = 3;
constexpr DWORD WHDR_DONE = 0x00000001;
constexpr UINT TIME_MS = 1;
constexpr UINT TIME_SAMPLES = 2;
constexpr UINT TIME_BYTES = 4;
struct WAVEFORMATEX {
    unsigned short wFormatTag{}, nChannels{};
    unsigned long nSamplesPerSec{}, nAvgBytesPerSec{};
    unsigned short nBlockAlign{}, wBitsPerSample{}, cbSize{};
};
struct WAVEHDR {
    char* lpData{};
    DWORD dwBufferLength{}, dwFlags{}, dwLoops{};
};
struct MMTIME {
    UINT wType{};
    union { DWORD ms; DWORD sample; DWORD cb; } u{};
};
MMRESULT waveOutOpen(HWAVEOUT*, UINT, const WAVEFORMATEX*, DWORD_PTR, DWORD_PTR, DWORD);
MMRESULT waveOutClose(HWAVEOUT);
MMRESULT waveOutPause(HWAVEOUT);
MMRESULT waveOutRestart(HWAVEOUT);
MMRESULT waveOutReset(HWAVEOUT);
MMRESULT waveOutWrite(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutPrepareHeader(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutUnprepareHeader(HWAVEOUT, WAVEHDR*, UINT);
MMRESULT waveOutGetErrorTextW(MMRESULT, wchar_t*, UINT);
MMRESULT waveOutGetPosition(HWAVEOUT, MMTIME*, UINT);
