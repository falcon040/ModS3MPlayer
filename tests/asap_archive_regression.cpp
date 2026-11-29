// Usage: asap_archive_regression EXAMPLE_DIR FIXTURE_LHA FIXTURE_ZIP
#include "../src/archive_playlist.h"
#include "../src/asap_codec.h"
#include "../src/audio_waveout.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <cmath>
#include <algorithm>
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>&,const std::vector<uint8_t>&){return {};}
WaveOutSink::~WaveOutSink()=default;
bool WaveOutSink::Open(std::wstring&){return true;}
static std::atomic_bool* stop;static unsigned frames;static double peak;
bool WaveOutSink::WriteFloat(const float* p,unsigned n){for(unsigned k=0;k<n*2;++k){assert(std::isfinite(p[k]));peak=std::max(peak,std::abs(double(p[k])));}frames+=n;if(frames>=22050)stop->store(true);return true;}
void WaveOutSink::WriteChannelSamples(const int16_t*,unsigned,unsigned){}
bool WaveOutSink::Drain(){return true;}
std::wstring WaveOutSink::LastError() const{return {};}
static std::vector<uint8_t> read(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){assert(argc==4);auto dir=std::filesystem::path(argv[1]);std::vector<SongEntry> a,b;
archiveplaylist::AppendExtraTrackerLha(read(argv[2]),a,5000);archiveplaylist::AppendZipTracks(read(argv[3]),b,5000,[](const zipmemory::Entry&e){return std::wstring(e.name.begin(),e.name.end());});
assert(a.size()==4&&b.size()==8);for(auto* list:{&a,&b})for(auto& song:*list){auto name=CodecBasename(song.path);AsapTrackInfo i;assert(ReadAsapInfoMemory(*song.memory,song.path,i,song.asapSamples.get()));if(AsapModulePairName(name)){assert(song.asapSamples);auto ext=CodecExtension(name);auto ref=ext==L".md1"?L"barymag.d15":L"spirit1.d8";auto& sample=ext==L".md1"?song.asapSamples->d15:song.asapSamples->d8;assert(sample==read(dir/ref));}assert(!AsapSampleName(song.path));
std::atomic_bool cancel{false};std::atomic<uint64_t> total{0};std::wstring err;WaveOutSink audio;stop=&cancel;frames=0;peak=0;
const bool ok=PlayAsapMemory(*song.memory,song.path,i.defaultSong,cancel,audio,err,total,song.asapSamples.get());assert((ok||cancel)&&err.empty()&&frames&&peak>0.0001);
}
assert(DefaultTrackCodec(TrackFormatFamily::AsapShared,false)==TrackerCodec::Asap);assert(ResolvedTrackCodec(TrackFormatFamily::AsapShared,TrackerCodec::Gme,true,false)==TrackerCodec::Gme);assert(!CodecAvailable(TrackFormatFamily::Asap,TrackerCodec::Gme,false));AsapTrackInfo info;assert(!ReadAsapInfoMemory(std::vector<uint8_t>(2048),L"amiga.fc",info));assert(!ReadAsapInfoMemory(read(dir/"barymag.md1"),L"barymag.md1",info));std::cout<<"Standalone LHA and ZIP->LHA / ZIP pair import, default/manual codec, FC distinction and missing sidecar: PASS\n";}
