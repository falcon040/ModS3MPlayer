#include "../src/archive_playlist.h"
#include "../src/mikmod_codec.h"
#include <cassert>
#include <fstream>
#include <iterator>
#include <iostream>
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>&, const std::vector<uint8_t>&){return {};}
static std::vector<uint8_t> read(const char* name){std::ifstream f(name,std::ios::binary);assert(f);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){assert(argc==3);std::vector<SongEntry>a,b;
archiveplaylist::AppendExtraTrackerLha(read(argv[1]),a,5000);
archiveplaylist::AppendZipTracks(read(argv[2]),b,5000,[](const zipmemory::Entry&e){return std::wstring(e.name.begin(),e.name.end());});
assert(a.size()==3&&b.size()==3);for(size_t i=0;i<a.size();++i){assert(a[i].path==b[i].path&&*a[i].memory==*b[i].memory&&MikModOnlyName(a[i].path));}
std::cout<<"Standalone LHA and ZIP->LHA, 3 MikMod fixtures: identical bytes PASS\n";}
