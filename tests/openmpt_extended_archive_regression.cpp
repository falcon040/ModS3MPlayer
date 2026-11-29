#include "../src/archive_playlist.h"
#include "lite/lite_codec.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
#include <filesystem>
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>&, const std::vector<uint8_t>&){return {};}
static std::vector<uint8_t> read(const std::filesystem::path& name){std::ifstream f(name,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){assert(argc==2);std::filesystem::path base(argv[1]);std::vector<SongEntry>a,b;
archiveplaylist::AppendExtraTrackerLha(read(base/"extended.lha"),a,5000);
archiveplaylist::AppendZipTracks(read(base/"extended.zip"),b,5000,[](const zipmemory::Entry&e){return std::wstring(e.name.begin(),e.name.end());});
assert(a.size()==9&&b.size()==11);
for(const auto& item:b){auto path=std::filesystem::path(item.path).filename();auto fixture=base/path;if(!std::filesystem::exists(fixture))fixture=base.parent_path()/"mikmod"/path;assert(item.memory&&*item.memory==read(fixture));assert(OpenMPTExtraNameCandidate(item.path));auto*m=OpenMPTLiteCreateExtended(item.memory->data(),item.memory->size(),44100);assert(m);OpenMPTLiteDestroy(m);}
for(const auto& item:a){assert(std::any_of(b.begin(),b.end(),[&](const auto& other){return other.path==item.path&&*item.memory==*other.memory;}));}
std::cout<<"9 direct LHA entries, 11 ZIP->LHA entries: byte-identical; all 11 load in OpenMPT PASS\n";}
