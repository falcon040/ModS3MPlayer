#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>
#include <cassert>
#include <iostream>
using DWORD=uint32_t; using DWORD_PTR=uintptr_t; using HANDLE=void*; using LPSTR=char*; using MMRESULT=unsigned;
struct WAVEHDR { LPSTR lpData=nullptr; DWORD dwBufferLength=0, dwFlags=0; };
struct WAVEFORMATEX { unsigned wFormatTag=0,nChannels=0,nSamplesPerSec=0,wBitsPerSample=0,nBlockAlign=0,nAvgBytesPerSec=0; };
constexpr unsigned FALSE=0, WAVE_FORMAT_PCM=1,WAVE_MAPPER=0,CALLBACK_EVENT=0,MMSYSERR_NOERROR=0,MMSYSERR_ERROR=1,WHDR_DONE=1,WAIT_OBJECT_0=0,WHDR_PREPARED=2;
struct Device {bool paused=false; int starts=0, waits=0; std::deque<WAVEHDR*> queue; std::vector<int16_t> samples;};
Device d; using HWAVEOUT=Device*;
HANDLE CreateEventW(void*,int,int,void*){return &d;}
MMRESULT waveOutOpen(HWAVEOUT* h,unsigned,WAVEFORMATEX*,DWORD_PTR,unsigned,unsigned){d=Device{};*h=&d;return 0;}
MMRESULT waveOutPause(HWAVEOUT h){h->paused=true;return 0;}
MMRESULT waveOutRestart(HWAVEOUT h){h->paused=false;h->starts++;return 0;}
MMRESULT waveOutPrepareHeader(HWAVEOUT,WAVEHDR* b,size_t){b->dwFlags|=WHDR_PREPARED;return 0;}
MMRESULT waveOutWrite(HWAVEOUT h,WAVEHDR* b,size_t){assert(b->dwFlags&WHDR_PREPARED);for(auto* p:h->queue)assert(p!=b);b->dwFlags&=~WHDR_DONE;h->queue.push_back(b);return 0;}
void play_one(){assert(!d.paused&&!d.queue.empty());auto b=d.queue.front();d.queue.pop_front();auto p=reinterpret_cast<int16_t*>(b->lpData);d.samples.insert(d.samples.end(),p,p+b->dwBufferLength/2);b->dwFlags|=WHDR_DONE;}
DWORD WaitForSingleObject(HANDLE,DWORD){d.waits++;play_one();return WAIT_OBJECT_0;}
MMRESULT waveOutReset(HWAVEOUT h){for(auto p:h->queue)p->dwFlags|=WHDR_DONE;h->queue.clear();return 0;}
MMRESULT waveOutUnprepareHeader(HWAVEOUT h,WAVEHDR* b,size_t){for(auto p:h->queue)assert(p!=b);b->dwFlags&=~WHDR_PREPARED;return 0;}
MMRESULT waveOutClose(HWAVEOUT h){assert(h->queue.empty());return 0;}
void CloseHandle(HANDLE){}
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
int main(){
 {WaveOut a(44100);assert(a.ok());std::array<int16_t,4096> b{};for(int i=1;i<=6;i++){b.fill(i);assert(a.write(b.data(),2048));assert(d.waits==0);assert(d.paused==(i<6));}assert(d.starts==1&&d.queue.size()==6);b.fill(7);assert(a.write(b.data(),2048));assert(d.waits==1&&d.queue.size()==6);b.fill(8);assert(a.write(b.data(),17));b.fill(999);assert(a.drain());assert(d.queue.empty());assert(d.samples.size()==7*4096+34);for(int i=0;i<7;i++)for(int j=0;j<4096;j++)assert(d.samples[i*4096+j]==i+1);for(size_t i=7*4096;i<d.samples.size();i++)assert(d.samples[i]==8);assert(a.underrun_count()==0);std::cout<<"PASS prefill, reuse, copied PCM, FIFO drain and partial final buffer\n";}
 {WaveOut a(44100);std::array<int16_t,10>b{};assert(a.write(b.data(),5));assert(d.paused);assert(a.drain());assert(d.starts==1&&d.samples.size()==10);std::cout<<"PASS short stream starts on drain\n";}
 {WaveOut a(44100);std::array<int16_t,4096>b{};for(int i=0;i<6;i++)assert(a.write(b.data(),2048));while(!d.queue.empty())play_one();assert(a.write(b.data(),2048));assert(a.underrun_count()==1);assert(a.drain());std::cout<<"PASS empty queue diagnostic\n";}
}
