#include "../src/sid_engine.h"
#include "../src/audio_waveout.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
std::atomic_bool cancel{false}; unsigned frames=0; std::ofstream out;
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Reconfigure(AudioSettings s,std::wstring&){settings_=s;return true;}
bool WaveOutSink::Open(std::wstring&){return true;}
bool WaveOutSink::WriteFloat(const float* pcm,unsigned n){out.write(reinterpret_cast<const char*>(pcm),n*2*sizeof(float));frames+=n;if(frames>=44100*21)cancel=true;return true;}
void WaveOutSink::WriteChannelSamples(const int16_t*,unsigned,unsigned){}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError()const{return {};}
int main(int argc,char**argv){if(argc<4||argc>5){std::cerr<<"usage: afterburner_probe input output.raw frodo|resid [oversampling]\n";return 2;} const unsigned os=argc==5?unsigned(std::stoul(argv[4])):4u;if(os!=2&&os!=4&&os!=8)return 2;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(f),{}}; WaveOutSink sink; std::wstring e;std::atomic<uint64_t> t{0};sink.Reconfigure({44100,os,32},e);out.open(argv[2],std::ios::binary);auto codec=std::string(argv[3])=="frodo"?SidBackend::Frodo:SidBackend::ReSID;if(b.empty()||!out)return 2;PlaySidMemory(b,cancel,sink,e,t,SidClockMode::Auto,0,nullptr,codec);std::wcerr<<e<<L" frames="<<frames<<L'\n';return cancel&&e.empty()&&out?0:1;}
