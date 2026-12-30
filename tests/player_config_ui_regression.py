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
startup=s[s.index('    void InitializeStartup('):s.index('    static LRESULT CALLBACK WndProc')]
loaders=s[s.index('    void RestorePlaylistSources()'):s.index('    void ChangeTrack(')]
entry=s[s.index('int WINAPI wWinMain('):]
assert entry.index('SetLayeredWindowAttributes(window, 0, initialOpacity') < entry.index('app.InitializeStartup(initialArgument.empty());') < entry.index('ShowWindow(window,') < entry.index('app.SetInitialArgument(')
assert 'audio_.Open(' not in s[s.index('case WM_CREATE: {'):s.index('case WM_ERASEBKGND:')]
assert startup.index('ReadPlayerConfig(true);') < startup.index('audio_.Reconfigure(selectedAudio_,') < startup.index('RestorePlaylistSources();')
close=s[s.index('        case WM_CLOSE:'):s.index('        case WM_DESTROY:')]
assert close.index('worker_.join()') < close.index('SavePlaylistOnExit();') < close.index('DestroyWindow(window)')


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
#include <algorithm>
#include <memory>
#include <cstdint>
#include <unordered_set>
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
constexpr size_t kMaxPlaylistFiles=5000;
struct SongEntry{std::wstring path;std::shared_ptr<const std::vector<uint8_t>> memory;};
bool IsZipFile(const fs::path& p){return p.extension()==".zip"||p.extension()==".ZIP";}
namespace archiveplaylist{
 bool IsLha(const std::wstring&){return false;}
 void AppendExtraTrackerLha(const std::vector<uint8_t>&,std::vector<SongEntry>&,size_t){}
}
bool TfmxExpand(const std::wstring&,std::vector<std::wstring>&){return false;}
bool AsapModulePairName(const std::wstring&){return false;}
bool AsapSampleName(const std::wstring&){return false;}
std::wstring CodecLower(const std::wstring& p){return p;}
std::wstring CodecExtension(const std::wstring& p){return fs::path(p).extension().wstring();}
void GatherDroppedModules(const std::vector<std::wstring>& in,std::vector<std::wstring>& out){
 for(const auto& item:in){
  auto add=[&](const fs::path& p){if(p.extension()==".mod"||IsZipFile(p))out.push_back(p.wstring());};
  if(fs::is_regular_file(item))add(fs::path(item));
  else if(fs::is_directory(item)){for(const auto& e:fs::recursive_directory_iterator(item))if(e.is_regular_file())add(e.path());}
 }
 std::sort(out.begin(),out.end());
}
void UnzipTracks(const std::wstring& path,std::vector<SongEntry>& songs){
 std::ifstream f(fs::path(path),std::ios::binary);if(f.get()!='Z')return;
 songs.push_back({path+L"/member.mod",std::make_shared<const std::vector<uint8_t>>(1)});
}

struct Mock {
 struct Layout{RECT configPopup,opacityPopup,opacitySlider,waveformRateSlider,softwareQueueSlider,stereoMonoSlider,readConfig,writeConfig;} layout_{};
 bool opacityPopupOpen_=true,themePopupOpen_=false,configPopupOpen_=false,dspPopupOpen_=false;double uiScale_=.7;void* window=nullptr;
 std::vector<player_config::PlaylistSource> playlistSources_;
 std::vector<SongEntry> tracks_;
 bool autoplay=false;int playlistLoads=0;
 void SetPlaylistEntries(std::vector<SongEntry> files,bool playNow){tracks_=std::move(files);autoplay=playNow;++playlistLoads;}

 AudioSettings selectedAudio_{};audio_dsp::Settings dspSettings_{};
 TrackerCodec trackerCodec_=TrackerCodec::Nsp;bool manualCodecSelected_=false;
 int volumePercent_=100,opacityPercent_=80,waveformRateHz_=15,stereoMonoPercent_=50,softwareQueueBlocks_=12;
 int themeIndex_=1;void SetTheme(int i){themeIndex_=i;}
 bool spectrumMode_=false,repeatCurrent_=false;spectrum_colors::Selection spectrumColors_;
 PlaybackState state_=PlaybackState::Idle;int reconfig=0,codecRestarts=0;
 struct Sink{
  audio_dsp::Settings dsp{},dspAtOpen{};AudioSettings opened{};
  int count=0,volume=100,mono=50,queue=12,volumeAtOpen=0,monoAtOpen=0,queueAtOpen=0;
  bool failOpen=false;
  void SetDspSettings(audio_dsp::Settings d){dsp=d;}
  bool Reconfigure(AudioSettings a,std::wstring& error){++count;opened=a;dspAtOpen=dsp;volumeAtOpen=volume;monoAtOpen=mono;queueAtOpen=queue;if(failOpen){error=L"mock device failure";return false;}return true;}
 }audio_;
 std::wstring status;
 void SetStatus(const std::wstring& s){status=s;}
 void SetOpacityPercent(int n){opacityPercent_=n;}void SetWaveformRateHz(int n){waveformRateHz_=n;}void SetSoftwareQueueBlocks(int n){softwareQueueBlocks_=n;audio_.queue=n;}void SetStereoMonoPercent(int n){stereoMonoPercent_=n;audio_.mono=n;}void SetVolumePercent(int n){volumePercent_=n;audio_.volume=n;}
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
'''+methods+startup+loaders+r'''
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
 m.themeIndex_=7;m.selectedAudio_.resampler=1;m.selectedAudio_.sampleRate=48000;m.selectedAudio_.outputBits=32;m.selectedAudio_.oversampling=8;m.selectedAudio_.soxrPhase=0;m.selectedAudio_.soxrQuality=7;m.selectedAudio_.atariAnalogFilter=2;
 m.volumePercent_=71;m.opacityPercent_=45;m.waveformRateHz_=30;m.stereoMonoPercent_=17;m.softwareQueueBlocks_=20;m.uiScale_=1.;m.repeatCurrent_=true;
 m.dspSettings_.crystal=23;m.dspSettings_.bands[0]=-8;m.dspSettings_.equalizer=true;m.dspSettings_.preamp=-4;m.dspSettings_.bauer=true;m.dspSettings_.cutoff=850;m.dspSettings_.feed=75;
 m.spectrumColors_.SetIndex(8);m.spectrumMode_=true;m.trackerCodec_=TrackerCodec::MikMod;m.manualCodecSelected_=true;
 auto saved=player_config::Serialize(m.CurrentConfig());m.WritePlayerConfig();assert(errors==0&&read(path)==saved);
 // The executable directory, not the current working directory, is authoritative.
 {std::ofstream decoy("ModS3MPlayer.conf");decoy<<"format_version=1\nvolume_percent=3\n";}
 Mock boot;boot.InitializeStartup();
 assert(errors==0&&read(path)==saved&&player_config::Serialize(boot.CurrentConfig())==saved);
 assert(boot.reconfig==0&&boot.codecRestarts==0&&boot.audio_.count==1);
 assert(player_config::SameAudio(boot.audio_.opened,m.selectedAudio_));
 assert(boot.audio_.dspAtOpen.crystal==23&&boot.audio_.dspAtOpen.equalizer&&boot.audio_.dspAtOpen.bauer&&boot.audio_.dspAtOpen.bands[0]==-8);
 assert(boot.audio_.volumeAtOpen==71&&boot.audio_.monoAtOpen==17&&boot.audio_.queueAtOpen==20);
 Mock failedEndpoint;failedEndpoint.audio_.failOpen=true;failedEndpoint.InitializeStartup();
 assert(failedEndpoint.audio_.count==1&&failedEndpoint.reconfig==0&&failedEndpoint.status==L"mock device failure"&&player_config::Serialize(failedEndpoint.CurrentConfig())==saved);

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
 // Fresh installations launch silently with defaults. Invalid startup
 // files are not partially applied, overwritten or deleted.
 Mock missing;auto defaults=player_config::Serialize(missing.CurrentConfig());missing.InitializeStartup();
 assert(errors==5&&missing.audio_.count==1&&missing.reconfig==0&&player_config::Serialize(missing.CurrentConfig())==defaults&&!fs::exists(path));
 {std::ofstream bad(path);bad<<"format_version=1\nvolume_percent=22\noutput_bits=24\n";}
 const auto invalid=read(path);
 Mock corrupt;corrupt.InitializeStartup();
 assert(errors==6&&corrupt.audio_.count==1&&corrupt.reconfig==0&&player_config::Serialize(corrupt.CurrentConfig())==defaults&&read(path)==invalid);
 {std::ofstream partial(path);partial<<"format_version=1\nopacity_percent=33\nvolume_percent=60\n";}
 Mock partial;partial.InitializeStartup();auto expected=player_config::Config{};expected.opacity=33;expected.volume=60;
 assert(errors==6&&partial.audio_.count==1&&partial.reconfig==0&&player_config::Serialize(partial.CurrentConfig())==player_config::Serialize(expected));
 assert(partial.audio_.volumeAtOpen==60&&partial.audio_.opened.sampleRate==44100);
 // Exercise production LoadInputSongs / RestorePlaylistSources code with
 // real temporary paths and stub archive/member expansion.
 auto folder=dir/"Music Library", zip=dir/"collection.ZIP", song=dir/"single.mod", empty=dir/"empty", badzip=dir/"bad.zip";
 fs::create_directory(folder);fs::create_directory(empty);
 {std::ofstream(folder/"a.mod")<<"M";std::ofstream(folder/"nested.zip")<<"Z";std::ofstream(zip)<<"Z";std::ofstream(song)<<"M";std::ofstream(badzip)<<"X";}
 Mock session;session.LoadInputSongs({folder.wstring(),zip.wstring(),song.wstring(),empty.wstring(),badzip.wstring()},true);
 assert(session.tracks_.size()==4&&session.autoplay&&session.playlistSources_.size()==2);
 assert(session.playlistSources_[0].kind==player_config::PlaylistSourceKind::Folder&&session.playlistSources_[0].path==folder.u8string());
 assert(session.playlistSources_[1].kind==player_config::PlaylistSourceKind::Zip&&session.playlistSources_[1].path==zip.u8string());
 // Exit saves only sources; previous saved preferences remain unchanged.
 session.volumePercent_=119;session.SavePlaylistOnExit();
 player_config::Config disk;std::string parseError;assert(player_config::Parse(read(path),disk,parseError)&&disk.volume==60&&disk.opacity==33&&disk.playlistSources.size()==2);
 assert(read(path).find("single.mod")==std::string::npos&&read(path).find("nested.zip")==std::string::npos&&read(path).find("member.mod")==std::string::npos);
 Mock restored;restored.InitializeStartup();assert(restored.tracks_.size()==3&&!restored.autoplay&&restored.playlistLoads==1&&restored.playlistSources_.size()==2);
 Mock explicitInput;explicitInput.InitializeStartup(false);assert(explicitInput.tracks_.empty()&&explicitInput.playlistLoads==0);
 explicitInput.LoadInputSongs({song.wstring()},true);assert(explicitInput.tracks_.size()==1&&explicitInput.playlistSources_.empty());
 // An unsuccessful replacement does not erase the existing roots.
 restored.LoadInputSongs({badzip.wstring()},true);assert(restored.playlistSources_.size()==2&&restored.tracks_.size()==3);
 fs::remove(zip);Mock missingRoot;missingRoot.InitializeStartup();
 assert(missingRoot.tracks_.size()==2&&!missingRoot.autoplay&&missingRoot.playlistSources_.size()==2);
 missingRoot.SavePlaylistOnExit();assert(player_config::Parse(read(path),disk,parseError)&&disk.playlistSources.size()==2);
 // A successful explicit single-song replacement clears old roots.
 explicitInput.SavePlaylistOnExit();assert(player_config::Parse(read(path),disk,parseError)&&disk.playlistSources.empty()&&disk.volume==60);
 Mock cleared;cleared.InitializeStartup();assert(cleared.tracks_.empty());
 // No settings file: save roots with default preferences, not unsaved UI.
 fs::remove(path);Mock fresh;fresh.LoadInputSongs({folder.wstring()},true);fresh.volumePercent_=25;fresh.SavePlaylistOnExit();
 assert(player_config::Parse(read(path),disk,parseError)&&disk.volume==100&&disk.playlistSources.size()==1);
 const auto old=read(path);fresh.SavePlaylistOnExit();assert(read(path)==old&&errors==6);
 fresh.LoadInputSongs({song.wstring()},true);failMove=true;fresh.SavePlaylistOnExit();failMove=false;assert(read(path)==old&&errors==7);
 {std::ofstream bad(path);bad<<"format_version=999\n";}fresh.SavePlaylistOnExit();assert(read(path)=="format_version=999\n"&&errors==8);
 std::cout<<clicks<<" scaled menu hit checks; config I/O, startup, root-only playlist persistence, ZIP/folder/mixed inputs, missing roots, explicit input priority, replacement, exit error safety OK (Win32/archive stubs)\n";
}
'''
with tempfile.TemporaryDirectory() as d:
    base=Path(d);cpp=base/'test.cpp';cpp.write_text(code);exe=base/'test';directory=base/'player';directory.mkdir()
    subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(directory)],check=True,cwd=base)
