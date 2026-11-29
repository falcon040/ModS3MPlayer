#include "uadeengine.h"
#include <filesystem>
#include <array>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <vector>
#include <memory>
#include <string>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <limits>
#include <atomic>
#include <csignal>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#pragma comment(lib,"winmm.lib")
#endif
namespace fs=std::filesystem;
struct Wav {
 std::ofstream f; uint32_t bytes=0,rate;
 void u16(uint16_t v){char b[2]={(char)v,(char)(v>>8)};f.write(b,2);}
 void u32(uint32_t v){u16((uint16_t)v);u16((uint16_t)(v>>16));}
 Wav(const fs::path &p,uint32_t r):f(p,std::ios::binary),rate(r){f.write("RIFF",4);u32(0);f.write("WAVEfmt ",8);u32(16);u16(1);u16(2);u32(rate);u32(rate*4);u16(4);u16(16);f.write("data",4);u32(0);}
 bool write(const int16_t *p,size_t n){if(n>(0xffffffffu-36u-bytes)/4u)return false;for(size_t i=0;i<n*2;i++)u16((uint16_t)p[i]);bytes+=(uint32_t)n*4;return !!f;}
 ~Wav(){if(f){f.seekp(4);u32(bytes+36);f.seekp(40);u32(bytes);}}
};
#ifdef _WIN32
// Example only: the engine has no WinMM dependency. Each queued buffer is
// owned by this object until the driver marks its header WHDR_DONE.
class WaveOut {
public:
 static constexpr uint32_t block_frames=2048;
 static constexpr size_t buffer_count=6;
private:
 struct Slot { std::array<int16_t,block_frames*2> pcm{}; WAVEHDR hdr{}; bool prepared=false, queued=false; };
 std::array<Slot,buffer_count> slots{};
 HWAVEOUT h=nullptr;
 HANDLE event=nullptr;
 size_t next=0, primed=0;
 bool ready=false, started=false;
 unsigned underruns=0;
 MMRESULT last=MMSYSERR_NOERROR;
 bool call(MMRESULT result){last=result;return result==MMSYSERR_NOERROR;}
 bool wait(Slot &s){
  if(!s.queued)return true;
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
  while(!(s.hdr.dwFlags&WHDR_DONE)){
   const auto left=std::chrono::duration_cast<std::chrono::milliseconds>(deadline-std::chrono::steady_clock::now()).count();
   if(left<=0 || WaitForSingleObject(event,static_cast<DWORD>(left))!=WAIT_OBJECT_0){
    if(s.hdr.dwFlags&WHDR_DONE)break;
    last=MMSYSERR_ERROR;return false;
   }
  }
  s.queued=false;return true;
 }
 bool start(){if(started)return true;if(!primed)return true;if(!call(waveOutRestart(h)))return false;started=true;return true;}
public:
 explicit WaveOut(uint32_t rate){
  event=CreateEventW(nullptr,FALSE,FALSE,nullptr);if(!event)return;
  WAVEFORMATEX fmt{};fmt.wFormatTag=WAVE_FORMAT_PCM;fmt.nChannels=2;fmt.nSamplesPerSec=rate;fmt.wBitsPerSample=16;fmt.nBlockAlign=4;fmt.nAvgBytesPerSec=4*rate;
  if(!call(waveOutOpen(&h,WAVE_MAPPER,&fmt,(DWORD_PTR)event,0,CALLBACK_EVENT))){h=nullptr;return;}
  if(!call(waveOutPause(h)))return;
  for(auto &s:slots){s.hdr.lpData=reinterpret_cast<LPSTR>(s.pcm.data());s.hdr.dwBufferLength=block_frames*4;
   if(!call(waveOutPrepareHeader(h,&s.hdr,sizeof s.hdr)))return;s.prepared=true;
  }
  ready=true;
 }
 WaveOut(const WaveOut&)=delete;
 WaveOut& operator=(const WaveOut&)=delete;
 bool ok()const{return ready;}
 MMRESULT error()const{return last;}
 unsigned underrun_count()const{return underruns;}
 bool write(const int16_t *data,uint32_t frames){
  if(!ready||!data||!frames||frames>block_frames)return false;
  Slot &s=slots[next];
  // Wait only if we are about to reuse a buffer still owned by the driver.
  if(!wait(s))return false;
  if(started){bool pending=false;for(const auto &b:slots)if(b.queued&&!(b.hdr.dwFlags&WHDR_DONE)){pending=true;break;}if(!pending)++underruns;}
  std::memcpy(s.pcm.data(),data,frames*4);s.hdr.dwBufferLength=frames*4;
  if(!call(waveOutWrite(h,&s.hdr,sizeof s.hdr)))return false;
  s.queued=true;next=(next+1)%buffer_count;
  if(!started&&++primed==buffer_count)return start();
  return true;
 }
 bool drain(){
  // Short songs may end before the initial queue is full.
  if(!ready||!start())return false;
  for(size_t i=0;i<buffer_count;++i)if(!wait(slots[(next+i)%buffer_count]))return false;
  return true;
 }
 ~WaveOut(){
  if(h){waveOutReset(h);for(auto &s:slots)if(s.prepared)waveOutUnprepareHeader(h,&s.hdr,sizeof s.hdr);waveOutClose(h);}
  if(event)CloseHandle(event);
 }
};
#endif
// Track decoded peak and full-scale samples before applying output gain.
// A full-scale sample is an indicator, not proof of upstream clipping.
struct PeakMeter {
 uint32_t peak=0;
 uint64_t full_scale=0;
 void add(int16_t sample){const int v=sample;const auto a=static_cast<uint32_t>(v<0?-v:v);peak=std::max(peak,a);if(v==-32768||v==32767)++full_scale;}
 double dbfs()const{return peak?20.0*std::log10(peak/32768.0):-std::numeric_limits<double>::infinity();}
};
// Ctrl+C requests a cooperative stop; no engine or audio calls in the handler.
static std::atomic<bool> interrupted{false};
static_assert(std::atomic<bool>::is_always_lock_free, "Signal flag must be lock free");
static void on_interrupt(int){interrupted.store(true,std::memory_order_relaxed);}
static constexpr uint32_t sample_rate=44100;
static std::string duration_text(uint64_t frames){
 const uint64_t ms=(frames*1000+sample_rate/2)/sample_rate;
 std::ostringstream out;out<<std::setfill('0');
 if(ms/3600000)out<<ms/3600000<<':'<<std::setw(2)<<(ms/60000)%60;
 else out<<std::setw(2)<<ms/60000;
 out<<':'<<std::setw(2)<<(ms/1000)%60<<'.'<<std::setw(3)<<ms%1000;
 return out.str();
}
static unsigned parse_seconds(const fs::path &arg,unsigned max){
 const auto text=arg.string();size_t used=0;
 const auto value=std::stoul(text,&used);
 if(used!=text.size()||!value||value>max)throw std::invalid_argument("Invalid duration: "+text);
 return static_cast<unsigned>(value);
}
static int run(const std::vector<fs::path> &args){
 if(args.size()<2){std::cerr<<"Usage: uadeexample <song> [--memory] [--wav output.wav] [--seconds N] [--gain 0..1] [--once|--repeat] [--scan-seconds N|--no-scan]\n";return 2;}
 bool memory=false,scan=true;int repeat_option=-1;unsigned seconds=0,scan_seconds=512;double gain=0.5;fs::path wav;
 for(size_t i=2;i<args.size();i++){
  if(args[i]=="--memory")memory=true;
  else if(args[i]=="--wav"&&i+1<args.size())wav=args[++i];
  else if(args[i]=="--seconds"&&i+1<args.size())seconds=parse_seconds(args[++i],3600);
  else if(args[i]=="--scan-seconds"&&i+1<args.size())scan_seconds=parse_seconds(args[++i],512);
  else if(args[i]=="--no-scan")scan=false;
  else if(args[i]=="--once")repeat_option=0;
  else if(args[i]=="--repeat")repeat_option=1;
  else if(args[i]=="--gain"&&i+1<args.size()){
   const auto value=args[++i].string();size_t used=0;gain=std::stod(value,&used);
   if(used!=value.size()||!std::isfinite(gain)||gain<0||gain>1){std::cerr<<"Gain must be between 0 and 1\n";return 2;}
  }else return 2;
 }
#ifndef _WIN32
 if(wav.empty())wav="output.wav";
#endif
 // WaveOut repeats indefinitely by default. File export remains bounded.
 const bool repeat=repeat_option<0?wav.empty():repeat_option!=0;
 if(!wav.empty()&&!seconds)seconds=60;
 std::signal(SIGINT,on_interrupt);
 std::unique_ptr<UADE_Engine,decltype(&UADE_Destroy)> e(UADE_Create(sample_rate),UADE_Destroy);
 if(!e){std::cerr<<"Engine initialization failed\n";return 1;}
 int rc;auto path=args[1];
 if(memory){std::ifstream in(path,std::ios::binary);if(!in)return 1;std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});rc=UADE_LoadMemory(e.get(),bytes.data(),bytes.size(),path.filename().u8string().c_str());}
 else rc=UADE_LoadFile(e.get(),path.wstring().c_str());
 if(rc<0){std::cerr<<"Load: "<<rc<<" "<<UADE_GetLastError(e.get())<<'\n';return 1;}
 UADE_Info info{};UADE_GetInfo(e.get(),&info);
 std::cout<<info.player<<" / "<<info.format<<" / "<<info.module<<"\nSubsongs: "<<info.min_subsong<<".."<<info.max_subsong<<", current: "<<info.current_subsong<<'\n';
 constexpr uint32_t block_frames=2048;
 std::array<int16_t,block_frames*2> pcm{};
 uint64_t length_frames=0;
 bool length_known=false;
 if(scan){
  // The stock engine has a 512-second safety timeout. Reaching this boundary
  // must not be reported as a detected natural song end. Scan only this subsong.
  const uint64_t scan_limit=uint64_t(sample_rate)*scan_seconds;
  std::cout<<"Scanning song length (up to "<<scan_seconds<<" s of audio)..."<<std::endl;
  while(length_frames<scan_limit&&!interrupted.load(std::memory_order_relaxed)){
   const auto request=static_cast<uint32_t>(std::min<uint64_t>(block_frames,scan_limit-length_frames));
   const int n=UADE_Render(e.get(),pcm.data(),request);
   if(n<0){std::cerr<<"Length scan failed: "<<UADE_GetLastError(e.get())<<'\n';return 1;}
   length_frames+=static_cast<uint32_t>(n);
   if(!n||UADE_IsFinished(e.get())){length_known=length_frames<scan_limit;break;}
  }
  if(interrupted.load(std::memory_order_relaxed)){std::cout<<"Stopped.\n";return UADE_Stop(e.get())<0?1:0;}
  if(length_known&&!length_frames){std::cerr<<"Song produced no audio\n";return 1;}
  if(length_known)std::cout<<"Song length: "<<duration_text(length_frames)<<" ("<<length_frames<<" frames)\n";
  else std::cout<<"Song length: unknown (no confirmed end within "<<scan_seconds<<" s; possibly looping)\n";
  // Reset the same loaded module to the beginning before actual playback.
  if(UADE_Reset(e.get())<0){std::cerr<<"Reset failed: "<<UADE_GetLastError(e.get())<<'\n';return 1;}
 }else std::cout<<"Song length: not scanned\n";
 std::cout<<"Repeat: "<<(repeat?"ON":"OFF")<<" | "<<(seconds?"time limit: "+std::to_string(seconds)+" s":"no time limit")<<" | Ctrl+C to stop"<<std::endl;
 std::unique_ptr<Wav> output;
#ifdef _WIN32
 std::unique_ptr<WaveOut> audio;if(wav.empty()){audio=std::make_unique<WaveOut>(sample_rate);if(!audio->ok()){std::cerr<<"WaveOut unavailable; use --wav\n";return 1;}}
#endif
 if(!wav.empty()){output=std::make_unique<Wav>(wav,sample_rate);if(!output->f)return 1;}
 uint64_t frames=0,cycle_frames=0,repeats=0;
 const uint64_t limit=seconds?uint64_t(sample_rate)*seconds:std::numeric_limits<uint64_t>::max();
 double render_seconds=0,max_render_ms=0;
 unsigned slow_blocks=0;
 PeakMeter decoded_peak, output_peak;
 const auto begin=std::chrono::steady_clock::now();
 while(frames<limit&&!interrupted.load(std::memory_order_relaxed)){
  const auto t0=std::chrono::steady_clock::now();
  int n=UADE_Render(e.get(),pcm.data(),(uint32_t)std::min<uint64_t>(block_frames,limit-frames));
  const double elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
  if(n<0){std::cerr<<UADE_GetLastError(e.get())<<'\n';return 1;}
  if(n==0){
   if(!repeat)break;
   if(!cycle_frames){std::cerr<<"Cannot repeat a song with no audio\n";return 1;}
   // Keep existing WaveOut buffers queued. Do not drain between repeats.
   if(UADE_Reset(e.get())<0){std::cerr<<"Repeat reset failed: "<<UADE_GetLastError(e.get())<<'\n';return 1;}
   ++repeats;cycle_frames=0;
   std::cout<<"Repeat #"<<repeats<<" - restarting song"<<std::endl;
   continue;
  }
  render_seconds+=elapsed;max_render_ms=std::max(max_render_ms,elapsed*1000.0);
  if(elapsed>n/44100.0)++slow_blocks;
  frames+=(uint32_t)n;cycle_frames+=(uint32_t)n;
  for(size_t i=0;i<static_cast<size_t>(n)*2;++i){
   decoded_peak.add(pcm[i]);
   if(gain!=1.0)pcm[i]=static_cast<int16_t>(std::lround(pcm[i]*gain));
   output_peak.add(pcm[i]);
  }
  if(output){if(!output->write(pcm.data(),n))return 1;}
#ifdef _WIN32
  else if(!audio->write(pcm.data(),n)){std::cerr<<"WaveOut write failed: "<<audio->error()<<'\n';return 1;}
#endif
 }
#ifdef _WIN32
 if(audio&&!interrupted.load(std::memory_order_relaxed)&&!audio->drain()){std::cerr<<"WaveOut drain failed: "<<audio->error()<<'\n';return 1;}
#endif
 const double wall_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
 const double audio_seconds=frames/44100.0;
 std::cout<<"Repeats completed: "<<repeats<<'\n'<<"Rendered "<<frames<<" frames\n"<<std::fixed<<std::setprecision(3)
          <<"Audio duration: "<<audio_seconds<<" s\n"
          <<"Render time: "<<render_seconds<<" s\n"
          <<"Elapsed time: "<<wall_seconds<<" s\n"
          <<"Render speed: "<<(render_seconds>0?audio_seconds/render_seconds:0)<<"x realtime\n"
          <<"Max render block: "<<max_render_ms<<" ms\n"
          <<"Slow render blocks: "<<slow_blocks<<'\n'
          <<"Output gain: "<<gain<<" ("<<(gain?20.0*std::log10(gain):-std::numeric_limits<double>::infinity())<<" dB)\n"
          <<"Decoded peak: "<<decoded_peak.peak<<" ("<<decoded_peak.dbfs()<<" dBFS)\n"
          <<"Decoded full-scale samples: "<<decoded_peak.full_scale<<'\n'
          <<"Output peak: "<<output_peak.peak<<" ("<<output_peak.dbfs()<<" dBFS)\n"
          <<"Output full-scale samples: "<<output_peak.full_scale<<'\n';
#ifdef _WIN32
 if(audio)std::cout<<"WaveOut queue empty before submit: "<<audio->underrun_count()<<'\n';
#endif
 return UADE_Stop(e.get())<0?1:0;
}
#ifdef _WIN32
int wmain(int argc,wchar_t **argv){try{std::vector<fs::path> a;for(int i=0;i<argc;i++)a.emplace_back(argv[i]);return run(a);}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
#else
int main(int argc,char **argv){try{std::vector<fs::path> a;for(int i=0;i<argc;i++)a.emplace_back(argv[i]);return run(a);}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
#endif
