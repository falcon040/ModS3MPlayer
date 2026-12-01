"""Portable tests of actual UI completion/codec selection methods with a mock worker.
Native Windows playback is not exercised. Run with Python 3 and a C++17 compiler.
"""
from pathlib import Path
import os, subprocess, tempfile
root = Path(__file__).resolve().parents[1]
s = (root/'src/main.cpp').read_text(encoding='utf-8-sig')
def section(a,b):
    start=s.index(a)
    return s[start:s.index(b,start)]
active=section('    bool CanUseCodec(', '    // Reuse an incompatible MOD slot')
finish=section('    void PlaybackFinished()', '    void Layout(')
preference=section('    bool SetCodecPreference(', '    static fs::path ConfigPath()')
start=section('    void Start(bool retryCodec', '        stopRequested_.store(false);')
assert 'fallbackCodec_.reset();\n        codecAttempts_.Reset();' in section('    void SelectCurrentMetadata()', '    void StopWorkerForSwitch()')
assert 'c.codec=static_cast<int>(trackerCodec_); c.manualCodec=manualCodecSelected_' in s
assert 'currentArchivedMod_=CodecExtension(name)==L".mod";' in s
assert 'codec==TrackerCodec::Nsp) && mikmodArchiveMemory_' in s
assert 'else if (codec == TrackerCodec::Nsp) {' in s
code=r'''
#include "codec_support.h"
#include "playlist_navigation.h"
#include <atomic>
#include <cassert>
#include <cstdint>
#include <iostream>
#include <vector>
using C=TrackerCodec;
enum class PlaybackState{Idle,Playing,Paused,Stopping};
constexpr int MB_OK=0, MB_ICONWARNING=0;
int messages=0; void MessageBoxW(void*, const wchar_t*, const wchar_t*,int){++messages;}
bool TfmxIsTrack(const std::wstring&){return false;}
std::wstring TfmxTitle(const std::wstring& s){return s;}
struct Mock {
    std::vector<int> tracks_{0,1,2}; size_t index_=0; std::vector<C> starts;
    struct Worker { bool joinable()const{return false;} void join(){} } worker_;
    struct Sink { bool hasFrames=true, paused=false, reconfigure=true; std::wstring error; int stops=0;
        void Stop(){++stops;paused=false;} bool HasMusicFrames()const{return hasFrames;}
        std::wstring LastError()const{return error;} void SetPaused(bool p){paused=p;}
        bool Reconfigure(int,std::wstring& e){e=error;return reconfigure;}
    } audio_;
    struct {bool playable=true;bool Playable()const{return playable;}} sidFpInfo_;
    PlaybackState state_=PlaybackState::Idle; std::atomic_bool stopRequested_{false};
    std::atomic<uint64_t> totalFrames_{0};
    bool workerSucceeded_=false,pendingStart_=false,repeatCurrent_=false,manualCodecSelected_=false;
    bool audioConfigPending_=false,resumeAfterConfig_=false,pauseAfterConfig_=false,pauseAfterCodecSwitch_=false;
    bool currentArchivedMod_=false,currentMikModFile_=true,currentAtariCompatible_=false,currentOpenMPTExtra_=false,currentSidLegacy_=false,currentSc68_=false;
    bool uade=true; TrackFormatFamily family=TrackFormatFamily::Mod;
    C trackerCodec_=C::Nsp; CodecAttempts codecAttempts_; std::optional<C> fallbackCodec_;
    playlistnav::Navigation playlistNavigation_; int selectedAudio_=0; void* window=nullptr;
    int metadataSelections=0; std::wstring status;
    bool HasTrack()const{return index_<tracks_.size();} bool IsSidTrack()const{return family==TrackFormatFamily::Sid;}
    TrackFormatFamily CurrentFormatFamily()const{return family;} bool CurrentUadeCandidate()const{return uade;}
    std::wstring SelectedPath()const{return L"test.mod";}
    void Invalidate(){} void SetStatus(const std::wstring& s){status=s;}
    void RefreshCodecMetadata(C c,bool){assert(c==ActiveCodec());}
    void SelectCurrentMetadata(){++metadataSelections;fallbackCodec_.reset();codecAttempts_.Reset();}
    void StopWorkerForSwitch(){stopRequested_.store(true);state_=PlaybackState::Stopping;audio_.Stop();}
'''+active+start+r'''
        stopRequested_.store(false); pendingStart_=false; state_=PlaybackState::Playing;
        workerSucceeded_=false; audio_.error.clear();audio_.hasFrames=true;
        starts.push_back(ActiveCodec());
    }
'''+finish+preference+r'''
    void Fail(){workerSucceeded_=false;PlaybackFinished();}
    void Succeed(){workerSucceeded_=true;PlaybackFinished();}
};
int main(){
    constexpr C order[]={C::Nsp,C::OpenMPT,C::Native,C::Uade,C::ReSID,C::FastSID,C::SidplayFP,C::AtariAudio,C::Vgm,C::Asap,C::Gme,C::MikMod,C::Sc68,C::Frodo};
    unsigned sets=0;
    for(unsigned mask=0;mask<16384;++mask)for(C first:order){
        CodecAttempts a;a.Mark(first);
        auto available=[&](C c){return (mask&(1u<<unsigned(c)))!=0;};
        for(C expected:order)if(available(expected)&&expected!=first){auto n=a.Next(available);assert(n&&*n==expected);a.Mark(*n);}
        assert(!a.Next(available));a.Reset();assert(bool(a.Next(available))==(mask!=0));++sets;
    }
    {Mock m;m.Start();m.Fail();m.Fail();m.Fail();assert(m.index_==0&&m.starts==std::vector<C>({C::Nsp,C::OpenMPT,C::Uade,C::MikMod}));m.Fail();assert(m.index_==1&&m.starts.back()==C::Nsp&&m.metadataSelections==1);}
    {Mock m;m.trackerCodec_=C::MikMod;m.manualCodecSelected_=true;m.Start();m.Fail();assert(m.ActiveCodec()==C::Nsp&&m.index_==0);m.Succeed();assert(m.index_==1&&m.ActiveCodec()==C::MikMod&&m.manualCodecSelected_);}
    {Mock m;m.repeatCurrent_=true;m.Start();m.Fail();m.Succeed();assert(m.index_==0&&m.ActiveCodec()==C::OpenMPT);m.Fail();assert(m.ActiveCodec()==C::Nsp);}
    {Mock m;m.family=TrackFormatFamily::Sid;m.currentSidLegacy_=true;m.currentMikModFile_=false;m.Start();m.Fail();m.Fail();m.Fail();assert(m.starts==std::vector<C>({C::Native,C::ReSID,C::FastSID,C::SidplayFP}));m.Fail();assert(m.index_==0&&m.ActiveCodec()==C::Frodo);m.Fail();assert(m.index_==1);}
    {Mock m;m.family=TrackFormatFamily::Sid;m.currentSidLegacy_=false;m.currentMikModFile_=false;m.Start();assert(m.ActiveCodec()==C::SidplayFP);m.Fail();assert(m.index_==1);}
    {Mock m;m.family=TrackFormatFamily::VgmShared;m.currentMikModFile_=false;m.Start();m.Fail();assert(m.ActiveCodec()==C::Gme&&m.index_==0);m.Fail();assert(m.index_==1);}
    {Mock m;m.family=TrackFormatFamily::AsapShared;m.currentMikModFile_=false;m.Start();m.Fail();assert(m.ActiveCodec()==C::Gme&&m.index_==0);}
    {Mock m;m.family=TrackFormatFamily::Sndh;m.currentAtariCompatible_=true;m.currentSc68_=true;m.currentMikModFile_=false;m.Start();assert(m.ActiveCodec()==C::AtariAudio);m.Fail();assert(m.ActiveCodec()==C::Sc68&&m.index_==0);m.Fail();assert(m.index_==1);}
    {Mock m;m.family=TrackFormatFamily::Sc68;m.currentSc68_=true;m.currentMikModFile_=false;m.Start();assert(m.ActiveCodec()==C::Sc68);m.Fail();assert(m.index_==1);}
    {Mock m;m.family=TrackFormatFamily::Ym;m.currentAtariCompatible_=true;m.currentMikModFile_=false;m.Start();m.Fail();assert(m.ActiveCodec()==C::AtariAudio&&m.index_==0);}
    {Mock m;m.family=TrackFormatFamily::Other;m.currentArchivedMod_=true;m.Start();assert(m.ActiveCodec()==C::Uade);m.Fail();assert(m.ActiveCodec()==C::Nsp);m.Fail();assert(m.ActiveCodec()==C::OpenMPT);m.Fail();assert(m.ActiveCodec()==C::MikMod);}
    {Mock m;m.index_=2;m.playlistNavigation_.ManualStep(m.index_,3,-1);m.Start();for(int i=0;i<3;++i){m.Fail();assert(m.index_==1);}m.Fail();assert(m.index_==0);m.Succeed();assert(m.index_==1);}
    {Mock m;m.index_=2;m.Start();for(int i=0;i<4;++i)m.Fail();assert(m.state_==PlaybackState::Idle&&m.index_==2);m.Start();assert(m.ActiveCodec()==C::Nsp);}
    {Mock m;m.Start();m.stopRequested_.store(true);m.Fail();assert(m.state_==PlaybackState::Idle&&m.starts.size()==1&&m.index_==0);}
    {Mock m;m.Start();m.Fail();m.index_=1;m.SelectCurrentMetadata();m.pendingStart_=true;m.StopWorkerForSwitch();m.Fail();assert(m.ActiveCodec()==C::Nsp&&m.index_==1&&m.starts.size()==3);}
    {Mock m;m.Start();m.Fail();m.SetTrackerCodec(C::Uade);m.Fail();assert(m.ActiveCodec()==C::Uade&&m.manualCodecSelected_&&m.index_==0);m.Fail();assert(m.ActiveCodec()==C::Nsp);}
    {Mock m;m.Start();m.Fail();m.SetTrackerCodec(C::OpenMPT);assert(m.ActiveCodec()==C::OpenMPT&&m.manualCodecSelected_&&m.starts.size()==2);m.Fail();assert(m.ActiveCodec()==C::Uade);}
    {Mock m;m.Start();m.Fail();m.SetCodecPreference(C::Nsp,false,true);assert(m.ActiveCodec()==C::OpenMPT&&m.starts.size()==2);}
    {Mock m;m.Start();m.state_=PlaybackState::Paused;m.Fail();assert(m.ActiveCodec()==C::OpenMPT&&m.state_==PlaybackState::Paused&&m.audio_.paused);}
    {Mock m;m.Start();m.Fail();m.audioConfigPending_=m.resumeAfterConfig_=true;m.StopWorkerForSwitch();m.Fail();assert(m.ActiveCodec()==C::OpenMPT&&m.index_==0);m.Fail();assert(m.ActiveCodec()==C::Nsp);}
    {Mock m;m.Start();m.audio_.error=L"device";m.Fail();assert(m.state_==PlaybackState::Idle&&m.index_==0&&m.starts.size()==1&&messages==1);}
    {Mock m;m.Start();m.audio_.hasFrames=false;m.Succeed();assert(m.ActiveCodec()==C::OpenMPT&&m.index_==0);}
    std::cout<<sets<<" exhaustive candidate/primary combinations; 22 UI completion scenarios passed\n";
}
'''
with tempfile.TemporaryDirectory() as directory:
    path=Path(directory); cpp=path/'test.cpp'; cpp.write_text(code); exe=path/'test'
    subprocess.run([os.environ.get('CXX','g++'),'-std=c++17','-O2','-Wall','-Wextra','-Werror','-I'+str(root/'src'),str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
