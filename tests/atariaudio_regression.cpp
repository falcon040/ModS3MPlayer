// Portable capture test; does not open a Windows audio device.
#include "atari_codec.h"
#include "audio_waveout.h"
#include "audio_info_model.h"
#include "codec_support.h"
#include "../third_party/atariaudio/src/ym2149c.h"
#include "../third_party/atariaudio/src/SteDac.h"
#include "../third_party/atariaudio/src/Mk68901.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <filesystem>
#include <fstream>
#include <iterator>
static std::atomic_bool* stop;
static unsigned frames, limit, peak, scopeFrames;
static bool stereo;
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Open(std::wstring&){return true;}
bool WaveOutSink::Reconfigure(AudioSettings cfg,std::wstring&){settings_=cfg;return true;}
bool WaveOutSink::WriteFloat(const float* p,unsigned n){assert(scopeFrames==n);for(unsigned i=0;i<n;++i){assert(std::isfinite(p[2*i])&&std::isfinite(p[2*i+1]));peak=std::max(peak,unsigned(std::abs(p[2*i])*32768));stereo|=p[2*i]!=p[2*i+1];}frames+=n;if(frames>=limit)stop->store(true);return true;}
void WaveOutSink::WriteChannelSamples(const int16_t*,unsigned n,unsigned ch){assert(ch==1||ch==3||ch==4);scopeFrames=n;}
void WaveOutSink::Stop(){}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(int argc,char** argv){
 assert(DefaultTrackCodec(TrackFormatFamily::Sndh,false)==TrackerCodec::AtariAudio);
 assert(DefaultTrackCodec(TrackFormatFamily::Ym,false)==TrackerCodec::Native);
 assert(GearCodecSlot(0,false,true)==TrackerCodec::AtariAudio);
 assert(GearCodecSlot(0,true)==TrackerCodec::SidplayFP);
 assert(MusicNameCandidate(L"test.sndh")&&ArchiveMemberCandidate(L"test.SND"));
 for(auto rate:{44100u,48000u,88200u,96000u,176400u,192000u,352800u,384000u}){
    Ym2149c ym;ym.Reset(rate,2000000,true);auto wr=[&](int r,int v){ym.WritePort(0,r);ym.WritePort(2,v);};wr(0,125);wr(1,0);wr(7,0x3e);wr(8,15);int prev=0,rising=0;for(unsigned i=0;i<rate*2;++i){int v=ym.ComputeNextSample();if(i>=rate&&v>0&&prev<=0)++rising;prev=v;}assert(rising==1000);std::cout<<"TONE "<<rate<<" "<<rising<<" PASS\n";
 }
 // Synthetic STE DMA: opposite-polarity stereo bytes, all four hardware rates.
 for(unsigned mode=0;mode<4;++mode){SteDac d;Mk68901 m;m.Reset(384000);d.Reset(384000);int8_t ram[4]={100,-100,100,-100};d.Write8(0x13,4);d.Write8(0x21,uint8_t(mode));d.Write8(1,3);for(unsigned i=0;i<1000;++i)assert(d.ComputeNextSample(ram,4,m)==0);assert(d.Side()==12800);std::cout<<"DMA stereo mode "<<mode<<" PASS\n";}
 // Reject malformed SNDH and ICE without accessing beyond the input.
 AtariTrackInfo bad;std::vector<uint8_t> junk(64,0);junk[0]=0x60;junk[2]=0xff;junk[3]=0xff;std::copy_n("SNDH",4,junk.begin()+12);assert(!ReadAtariInfoMemory(junk,false,bad));std::copy_n("ICE!",4,junk.begin());assert(!ReadAtariInfoMemory(junk,false,bad));
 for(int arg=1;arg<argc;++arg){auto path=std::filesystem::path(argv[arg]);bool ym=path.extension()==".ym"||path.extension()==".YM"||path.extension()==".lha";AtariTrackInfo info;if(!ReadAtariInfo(path.wstring(),ym,info)){std::cerr<<"REJECT "<<argv[arg]<<'\n';return 1;}
 for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u}){
    WaveOutSink sink;std::wstring err;AudioSettings cfg{rate,os,bits,0};sink.Reconfigure(cfg,err);std::atomic_bool cancel{false};std::atomic<uint64_t> total{0};stop=&cancel;frames=peak=scopeFrames=0;limit=rate;stereo=false;
    bool result=PlayAtari(path.wstring(),ym,info.defaultSong,cancel,sink,err,total);
    if(!err.empty()||(!result&&!cancel)||peak==0){std::wcerr<<err<<L'\n';std::cerr<<"FAIL "<<argv[arg]<<" "<<rate<<" "<<os<<" "<<bits<<" peak="<<peak<<"\n";return 1;}
    auto view=audio_info::Build(cfg,L"AtariAudio",true,L"Playback",50,100,12,2,6,2048);assert(view.status.find(L"AtariAudio")!=std::wstring::npos);
    std::cout<<path.filename().string()<<" "<<rate<<" "<<os<<" "<<bits<<" peak="<<peak<<" stereo="<<stereo<<" frames="<<frames<<" PASS"<<std::endl;
 }}
}
