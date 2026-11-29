// Portable adapter / RAM / oversampling regression; no Windows audio device.
#include "vgm_codec.h"
#include "audio_waveout.h"
#include "codec_support.h"
#include "zip_memory.h"
#include <cassert>
#include <cstring>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
static std::atomic_bool* stop;static unsigned frames,scopeFrames,limit;static double peak;static uint64_t detail;static std::array<int,4> peaks;static unsigned active;static uint64_t hash;
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Open(std::wstring&){return true;}
bool WaveOutSink::Reconfigure(AudioSettings cfg,std::wstring&){settings_=cfg;return true;}
bool WaveOutSink::WriteFloat(const float* p,unsigned n){assert(scopeFrames==n);for(unsigned i=0;i<2*n;++i){assert(std::isfinite(p[i]));uint32_t word;std::memcpy(&word,p+i,4);hash=(hash^word)*1099511628211ull;peak=std::max(peak,std::abs(double(p[i])));detail+=std::abs(double(p[i])*32768-std::round(double(p[i])*32768))>0.001;}frames+=n;if(frames>=limit)stop->store(true);return true;}
void WaveOutSink::WriteChannelSamples(const int16_t* p,unsigned n,unsigned ch){assert(ch>=1&&ch<=4);active=ch;for(unsigned i=0;i<n;++i)for(unsigned lane=0;lane<4;++lane){if(lane>=ch)assert(!p[4*i+lane]);peaks[lane]=std::max(peaks[lane],std::abs(int(p[4*i+lane])));}scopeFrames=n;}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(int argc,char** argv){assert(argc>=2);for(auto tag:kVgmTags)assert(MusicNameCandidate(std::wstring(L"test.")+tag));assert(DefaultTrackCodec(TrackFormatFamily::Vgm,false)==TrackerCodec::Vgm);GmeTrackInfo bad;assert(!ReadVgmInfoMemory({1,2,3,4},L"bad.vgm",bad));
 for(int f=1;f<argc;++f){auto path=std::filesystem::path(argv[f]).wstring();GmeTrackInfo info;assert(ReadVgmInfo(path,info));assert(info.songs&&info.voices);for(unsigned r:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u}){WaveOutSink a;std::wstring err;a.Reconfigure({r,os,bits},err);std::atomic_bool c{false};std::atomic<uint64_t> total{0};stop=&c;frames=scopeFrames=0;peak=0;detail=0;peaks={};active=0;hash=14695981039346656037ull;limit=CodecExtension(path)==L".dro"?4096:512;bool ok=PlayVgm(path,c,a,err,total);if(!err.empty())std::wcerr<<err<<L'\n';assert((ok||c)&&err.empty()&&peak>0.0001&&frames>0&&detail>0&&total>0&&active==std::min(4u,info.voices));assert(std::count_if(peaks.begin(),peaks.end(),[](int v){return v>0;})>=1);std::cout<<argv[f]<<" "<<r<<" "<<os<<" "<<bits<<" frames="<<frames<<" peak="<<peak<<" fractional="<<detail<<" scope="<<peaks[0]<<","<<peaks[1]<<","<<peaks[2]<<","<<peaks[3]<<" hash="<<hash<<" PASS\n";}}
}
