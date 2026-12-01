#include "../src/sid_engine.h"
#include "../src/audio_waveout.h"
#include "../src/soxr_stream.h"
#include "../sid/resid_hooks.h"
#include <algorithm>
#include <cmath>
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#include <cstdio>
#include <cstring>
#include <filesystem>
namespace {
std::atomic_bool* stop;std::atomic<uint64_t>* duration;
unsigned blocks,scopeFrames,active,limit=5;std::vector<float> samples;bool fractional;
std::vector<uint8_t> load(const char* name){std::ifstream f(name,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
std::vector<uint8_t> fixture(unsigned flags){std::vector<uint8_t>b(0x7c,0);b[0]='P';b[1]='S';b[2]='I';b[3]='D';b[5]=2;b[7]=0x7c;b[8]=0x10;b[10]=0x10;b[15]=1;b[17]=1;b[0x77]=uint8_t(flags);
 for(auto reg:{std::pair<unsigned,unsigned>{0,0},{1,0x20},{5,0},{6,0xf0},{4,0x21},{24,15}})b.insert(b.end(),{0xa9,uint8_t(reg.second),0x8d,uint8_t(reg.first),0xd4});b.push_back(0x60);b[12]=0x10;b[13]=uint8_t(b.size()-0x7c);b.push_back(0x60);return b;}
}
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Reconfigure(AudioSettings s,std::wstring&){settings_=s;return true;}
bool WaveOutSink::Open(std::wstring&){assert(duration->load()>0);return true;}
bool WaveOutSink::WriteFloat(const float* pcm,unsigned n){assert(n==2048&&scopeFrames==n);unsigned skip=0;
#ifdef MODS3M_ENABLE_SOXR
 if(auto* s=SoxrStream::Active())skip=s->SkipPrefix(n);
#endif
 for(unsigned i=2*skip;i<2*n;++i){assert(std::isfinite(pcm[i]));samples.push_back(pcm[i]);fractional|=std::abs(pcm[i]*32768.f-std::round(pcm[i]*32768.f))>.001f;}scopeFrames=0;if(++blocks==limit)stop->store(true);return true;}
void WaveOutSink::WriteChannelSamples(const int16_t* p,unsigned n,unsigned ch){assert(ch==3&&n==2048&&scopeFrames==0);scopeFrames=n;for(unsigned i=0;i<n;++i){assert(p[4*i+3]==0);for(unsigned c=0;c<3;++c)if(p[4*i+c])++active;}}
bool WaveOutSink::Drain(){assert(false);return false;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(int argc,char**argv){WaveOutSink sink;std::wstring error;std::atomic_bool cancel{false};std::atomic<uint64_t> frames{0};stop=&cancel;duration=&frames;unsigned cases=0;
 auto run=[&](const std::vector<uint8_t>& data,AudioSettings cfg,SidClockMode clock,const std::vector<uint8_t>* companion=nullptr,const wchar_t* path=nullptr){assert(sink.Reconfigure(cfg,error));cancel=false;frames=0;blocks=scopeFrames=active=0;samples.clear();fractional=false;error.clear();
  bool ok=path?PlaySid(path,cancel,sink,error,frames,clock,0,SidBackend::Frodo):PlaySidMemory(data,cancel,sink,error,frames,clock,0,companion,SidBackend::Frodo);
  if(!( !ok&&cancel&&blocks==limit&&active>0&&error.empty()&&!gResidHooks))std::cerr<<"case="<<cases<<" ok="<<ok<<" cancel="<<cancel<<" blocks="<<blocks<<" active="<<active<<" hooks="<<gResidHooks<<" rate="<<cfg.sampleRate<<" OS="<<cfg.oversampling<<" rs="<<cfg.resampler<<"\n";if(!error.empty())std::wcerr<<error<<L'\n';assert(!ok&&cancel&&blocks==limit&&active>0&&error.empty()&&!gResidHooks);assert(frames==uint64_t(cfg.sampleRate)*300);bool separated=false;double peak=0;for(unsigned i=0;i<samples.size();i+=2){separated|=std::abs(samples[i]-samples[i+1])>.001f;peak=std::max(peak,double(std::abs(samples[i])));}assert(separated&&peak>.001&&fractional);++cases;};
 for(unsigned rate:{44100u,48000u})for(unsigned os:{2u,4u,8u})for(unsigned bits:{16u,32u})for(unsigned rs:{0u,1u})for(unsigned flags:{0x14u,0x28u}){AudioSettings s{rate,os,bits};s.resampler=rs;run(fixture(flags),s,SidClockMode::Auto);}
 for(unsigned flags:{0u,0x10u,0x20u,0x30u}) { SidSubsongInfo info{}; assert(ReadSidSubsongInfoMemory(fixture(flags),info)); assert(info.frodoModel==(flags==0x20u?8580u:6581u)); }
 // Raw DAT + text SID pair with same synthetic program.
 auto ps=fixture(0x14);std::vector<uint8_t> dat{0,0x10};dat.insert(dat.end(),ps.begin()+0x7c,ps.end());char info[256];std::snprintf(info,sizeof(info),"SIDPLAY INFOFILE\nADDRESS=0,1000,10%02X\nSONGS=1,1\nSPEED=0\nNAME=Frodo fixture\nAUTHOR=Test\nCOPYRIGHT=Test\n",ps[13]);std::vector<uint8_t> companion(info,info+std::strlen(info));run(dat,{44100,4,32},SidClockMode::PAL,&companion); SidSubsongInfo datInfo{}; assert(ReadSidSubsongInfoMemory(dat,datInfo,&companion)&&datInfo.frodoModel==6581u);
 // Single-file test uses a temporary synthetic fixture, not an extracted real song.
 const auto temp=std::filesystem::current_path()/"mods3m_frodo_test.sid";
 {std::ofstream f(temp,std::ios::binary);f.write(reinterpret_cast<const char*>(ps.data()),ps.size());}
 const auto path=temp.wstring();SidSubsongInfo diskInfo{};assert(ReadSidSubsongInfo(path,diskInfo)&&diskInfo.frodoModel==6581u);run(ps,{44100,4,32},SidClockMode::NTSC,nullptr,path.c_str());std::filesystem::remove(temp);
 for(bool initLoop:{false,true}){
  auto bad=ps;const auto offset=initLoop?0x7cu:0x7cu+ps[13];const unsigned address=initLoop?0x1000u:0x1000u+ps[13];bad.resize(offset+3);bad[offset]=0x4c;bad[offset+1]=uint8_t(address);bad[offset+2]=uint8_t(address>>8);
  cancel=false;frames=0;blocks=scopeFrames=active=0;error.clear();assert(sink.Reconfigure({44100,4,32},error));
  bool ok=PlaySidMemory(bad,cancel,sink,error,frames,SidClockMode::Auto,0,nullptr,SidBackend::Frodo);
  assert(!ok&&!cancel&&!error.empty()&&!gResidHooks&&!gResidExecutionGuard);++cases;
 }
 limit=48;for(int i=1;i<argc;++i){auto b=load(argv[i]);assert(!b.empty());run(b,{44100,4,32},SidClockMode::Auto);std::cout<<argv[i]<<" PASS\n";}
 std::cout<<cases<<" Frodo real adapter cases: Float32, stereo, scopes, cancellation, format loader\n";}
