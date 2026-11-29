"""Exercise actual config-menu geometry, hit logic and I/O methods with portable stubs.
Not a native Windows/GDI+ or WaveOut test. Run from anywhere using Python and C++17.
"""
from pathlib import Path
import os, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
s=(root/'src/main.cpp').read_text(encoding='utf-8-sig')
geometry=s[s.index('        constexpr int kSettingsPopupWidth = 360;'):s.index('        layout_.themePopup=layout_.opacityPopup;')]
hit=s[s.index('        if (opacityPopupOpen_) {',s.index('    UiAction HitTest(')):s.index('        // Catch the wider draggable volume area')]
slider=s[s.index('    RECT SliderHitRect('):s.index('    UiAction HitTest(')]
methods=s[s.index('    static fs::path ConfigPath()'):s.index('    void RunAction(UiAction action)')]
assert 'case UiAction::ReadConfig: ReadPlayerConfig(); break;' in s
assert 'case UiAction::WriteConfig: WritePlayerConfig(); break;' in s
assert 'drawConfigButton(layout_.readConfig,UiAction::ReadConfig,L"Read Config");' in s
assert 'drawConfigButton(layout_.writeConfig,UiAction::WriteConfig,L"Write Config");' in s
code=r'''
#include "player_config.h"
#include "spectrum_colors.h"
#include <filesystem>
#include <fstream>
#include <vector>
#include <cassert>
#include <cstdio>
#include <iostream>
#include <cwchar>
namespace fs=std::filesystem;
using DWORD=unsigned long;using HANDLE=FILE*;using LPARAM=long long;
constexpr HANDLE INVALID_HANDLE_VALUE=nullptr;
constexpr int GENERIC_WRITE=1,CREATE_NEW=1,FILE_ATTRIBUTE_NORMAL=1,MOVEFILE_REPLACE_EXISTING=1,MOVEFILE_WRITE_THROUGH=2,FALSE=0,MB_OK=0,MB_ICONWARNING=0;
std::wstring exe;bool failMove=false,failWrite=false;int errors=0;
DWORD GetModuleFileNameW(void*,wchar_t* out,DWORD cap){if(exe.size()>=cap)return cap;std::wmemcpy(out,exe.c_str(),exe.size()+1);return DWORD(exe.size());}
DWORD GetCurrentProcessId(){return 4321;}
HANDLE CreateFileW(const char* name,int,int,void*,int,int,void*){if(fs::exists(name))return nullptr;return fopen(name,"wb");}
bool WriteFile(HANDLE h,const char* bytes,DWORD size,DWORD* out,void*){if(failWrite)return false;*out=fwrite(bytes,1,size,h);return *out==size;}
bool FlushFileBuffers(HANDLE h){return fflush(h)==0;}
bool CloseHandle(HANDLE h){return fclose(h)==0;}
bool MoveFileExW(const char* a,const char* b,int){if(failMove)return false;return std::rename(a,b)==0;}
void DeleteFileW(const char* name){std::remove(name);}
void MessageBoxW(void*,const wchar_t*,const wchar_t*,int){++errors;}
struct RECT{int left,top,right,bottom;};
RECT MakeRect(int x,int y,int w,int h){return {x,y,x+w,y+h};}
int RectWidth(RECT r){return r.right-r.left;}int RectHeight(RECT r){return r.bottom-r.top;}
LPARAM Point(int x,int y){return x|(LPARAM(y)<<16);}
bool ContainsPoint(RECT r,LPARAM p,double scale){const int x=int(int(p&65535)/scale),y=int(int((p>>16)&65535)/scale);return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
enum class UiAction{None,OpacitySlider,WaveformRateSlider,SoftwareQueueSlider,StereoMonoSlider,ReadConfig,WriteConfig};
enum class PlaybackState{Idle,Playing,Paused,Stopping};
struct Mock {
 struct Layout{RECT configPopup,opacityPopup,opacitySlider,waveformRateSlider,softwareQueueSlider,stereoMonoSlider,readConfig,writeConfig;} layout_{};
 bool opacityPopupOpen_=true;double uiScale_=.7;void* window=nullptr;
 AudioSettings selectedAudio_{};audio_dsp::Settings dspSettings_{};
 TrackerCodec trackerCodec_=TrackerCodec::Nsp;bool manualCodecSelected_=false;
 int volumePercent_=100,opacityPercent_=80,waveformRateHz_=15,stereoMonoPercent_=50,softwareQueueBlocks_=12;
 int themeIndex_=1;void SetTheme(int i){themeIndex_=i;}
 bool spectrumMode_=false,repeatCurrent_=false;spectrum_colors::Selection spectrumColors_;
 PlaybackState state_=PlaybackState::Idle;int reconfig=0,codecRestarts=0;
 struct Sink{audio_dsp::Settings dsp{};void SetDspSettings(audio_dsp::Settings d){dsp=d;}}audio_;
 void SetOpacityPercent(int n){opacityPercent_=n;}void SetWaveformRateHz(int n){waveformRateHz_=n;}void SetSoftwareQueueBlocks(int n){softwareQueueBlocks_=n;}void SetStereoMonoPercent(int n){stereoMonoPercent_=n;}void SetVolumePercent(int n){volumePercent_=n;}
 void SetUiScaleStep(size_t i){uiScale_=i==0?.5:i==1?.7:1.;}
 void SetCodecPreference(TrackerCodec codec,bool manual,bool restart){if(restart&&trackerCodec_!=codec)++codecRestarts;trackerCodec_=codec;manualCodecSelected_=manual;}
 void ApplyAudioConfiguration(){++reconfig;}void RefreshSpectrum(){}void Invalidate(){}
 void LayoutMenu(){layout_.configPopup=MakeRect(170,6,420,228);
'''+geometry+r'''
 }
'''+slider+r'''
 UiAction Hit(LPARAM coordinate)const{
'''+hit+r'''
 return UiAction::None;}
'''+methods+r'''
};
std::string read(const fs::path& p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
int main(int argc,char** argv){assert(argc==2);auto dir=fs::absolute(argv[1]);exe=(dir/"ModS3MPlayer.exe").wstring();auto path=dir/"ModS3MPlayer.conf";
 Mock m;m.LayoutMenu();unsigned clicks=0;
 for(double scale:{.5,.7,1.}){m.uiScale_=scale;
  for(auto pair:{std::make_pair(m.layout_.opacitySlider,UiAction::OpacitySlider),std::make_pair(m.layout_.waveformRateSlider,UiAction::WaveformRateSlider),std::make_pair(m.layout_.softwareQueueSlider,UiAction::SoftwareQueueSlider),std::make_pair(m.layout_.stereoMonoSlider,UiAction::StereoMonoSlider),std::make_pair(m.layout_.readConfig,UiAction::ReadConfig),std::make_pair(m.layout_.writeConfig,UiAction::WriteConfig)}){
   auto r=pair.first;assert(m.Hit(Point(int((r.left+r.right)*.5*scale),int((r.top+r.bottom)*.5*scale)))==pair.second);++clicks;
  }
  assert(m.SliderHitRect(m.layout_.stereoMonoSlider).bottom<=m.layout_.readConfig.top);
  assert(m.layout_.writeConfig.bottom<=m.layout_.opacityPopup.bottom);
  m.opacityPopupOpen_=false;auto r=m.layout_.readConfig;assert(m.Hit(Point(int((r.left+10)*scale),int((r.top+10)*scale)))==UiAction::None);m.opacityPopupOpen_=true;++clicks;
 }
 m.themeIndex_=7;m.selectedAudio_.resampler=1;m.selectedAudio_.sampleRate=48000;m.selectedAudio_.soxrPhase=0;m.volumePercent_=71;m.dspSettings_.crystal=23;m.dspSettings_.bands[0]=-8;m.spectrumColors_.SetIndex(8);m.spectrumMode_=true;m.trackerCodec_=TrackerCodec::MikMod;m.manualCodecSelected_=true;
 auto saved=player_config::Serialize(m.CurrentConfig());m.WritePlayerConfig();assert(errors==0&&read(path)==saved);
 Mock n;n.ReadPlayerConfig();assert(errors==0&&player_config::Serialize(n.CurrentConfig())==saved&&n.audio_.dsp.crystal==23&&n.reconfig==1&&n.codecRestarts==0);
 n.ReadPlayerConfig();assert(n.reconfig==1&&n.codecRestarts==0&&n.themeIndex_==7);
 m.themeIndex_=4;m.WritePlayerConfig();n.ReadPlayerConfig();assert(n.reconfig==1&&n.codecRestarts==0&&n.themeIndex_==4);
 // A codec-only change does not reconfigure audio.
 m.trackerCodec_=TrackerCodec::OpenMPT;m.WritePlayerConfig();n.ReadPlayerConfig();assert(n.reconfig==1&&n.codecRestarts==1);
 auto prior=read(path);m.volumePercent_=22;failMove=true;m.WritePlayerConfig();assert(errors==1&&read(path)==prior&&!fs::exists(path.string()+".4321.tmp"));failMove=false;
 failWrite=true;m.WritePlayerConfig();assert(errors==2&&read(path)==prior&&!fs::exists(path.string()+".4321.tmp"));failWrite=false;
 const auto prev=player_config::Serialize(n.CurrentConfig());{std::ofstream bad(path);bad<<"format_version=1\nvolume_percent=120\ncrystalizer_tenths=31\n";}n.ReadPlayerConfig();assert(errors==3&&player_config::Serialize(n.CurrentConfig())==prev);
 n.state_=PlaybackState::Stopping;n.ReadPlayerConfig();assert(errors==4&&player_config::Serialize(n.CurrentConfig())==prev);
 fs::remove(path);n.state_=PlaybackState::Idle;n.ReadPlayerConfig();assert(errors==5&&player_config::Serialize(n.CurrentConfig())==prev);
 std::cout<<clicks<<" scaled menu hit checks; save/read, no duplicate restart, codec-only change, failed writes/replacement, invalid/missing file and busy state OK (Win32 I/O stubs)\n";
}
'''
with tempfile.TemporaryDirectory() as d:
    base=Path(d);cpp=base/'test.cpp';cpp.write_text(code);exe=base/'test';directory=base/'player';directory.mkdir()
    subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(directory)],check=True,cwd=base)
