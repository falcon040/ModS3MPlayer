// From project root:
// python3 tests/nested_archive_fixture.py /tmp/nested.zip
// g++ -std=c++17 -O2 tests/nested_archive_regression.cpp src/zip_memory.cpp src/tfmx_lha.cpp -o /tmp/nested_test
// /tmp/nested_test /tmp/nested.zip tests/fixtures/7rsi_rise_up_15sample.mod
#include "../src/archive_playlist.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>

// Stub only the existing TFMX packing function; test the exact production
// playlist grouping, ZIP inflater and LHA decoder without Windows or audio.
std::vector<uint8_t> MakeTfmxPak(const std::vector<uint8_t>& m, const std::vector<uint8_t>& s) {
    if (m.empty() || s.empty()) return {};
    auto p=m; p.insert(p.end(), s.begin(), s.end()); return p;
}
static std::vector<uint8_t> Read(const char* path) {
    std::ifstream f(path, std::ios::binary);
    assert(f);
    return {std::istreambuf_iterator<char>(f), {}};
}
static std::string Bytes(const std::vector<uint8_t>& b) { return {b.begin(), b.end()}; }
static std::wstring Decode(const zipmemory::Entry& e) { return {e.name.begin(),e.name.end()}; }
int main(int argc, char** argv) {
    assert(argc==3);
    const auto zip=Read(argv[1]), mod=Read(argv[2]);
    std::vector<SongEntry> songs;
    archiveplaylist::AppendZipTracks(zip,songs,5000,Decode);
    assert(songs.size()==13);
    assert(songs[0].path==L"direct.mod" && *songs[0].memory==mod);
    assert(songs[1].path==L"folder/mdat.test" && Bytes(*songs[1].memory)=="M1S1");
    assert(songs[2].path==L"folder/song.dat" && Bytes(*songs[2].sidCompanion)=="SIDPLAY INFOFILE\nfirst");
    assert(songs[3].path==L"folder/actual.MOD" && *songs[3].memory==mod);
    assert(songs[4].path==L"Fred.song" && Bytes(*songs[4].memory)=="FRED");
    assert(songs[5].path==L"folder/mdat.test" && Bytes(*songs[5].memory)=="M2S2");
    assert(songs[6].path==L"folder/song.dat" && Bytes(*songs[6].sidCompanion)=="SIDPLAY INFOFILE\nsecond");
    for (size_t i=0;i<4;++i) {
        assert(songs[7+i].path==L"compressed"+std::to_wstring(4+i)+L".xm");
        assert(*songs[7+i].memory==std::vector<uint8_t>(257, uint8_t(69+i)));
    }
    assert(songs[11].path==L"folder/song.dat" && Bytes(*songs[11].sidCompanion)=="SIDPLAY INFOFILE\nouter");
    assert(songs[12].path==L"last.kss");
    songs.clear(); archiveplaylist::AppendZipTracks(zip,songs,3,Decode); assert(songs.size()==3);
    archiveplaylist::AppendZipTracks(zip,songs,3,Decode); assert(songs.size()==3);
    std::vector<zipmemory::Entry> members; std::string error;
    assert(zipmemory::Extract(zip,members,error,archiveplaylist::AcceptZipMember,nullptr));
    assert(members.size()==7);
    std::vector<tfmx_lha::Entry> inner;
    size_t budget=2;
    assert(!tfmx_lha::extractBounded(members[1].bytes,inner,error,budget) && inner.empty() && budget==0);
    budget=100;
    assert(!tfmx_lha::extractBounded(members[2].bytes,inner,error,budget) && inner.empty() && budget==97);
    // No archive files or unsupported documents in the final playlist.
    std::cout<<"ZIP Stored/Deflate -> LHA LH0/4/5/6/7; real MOD bytes, mixed members, companion isolation, malformed CRC, limits OK\n";
}
