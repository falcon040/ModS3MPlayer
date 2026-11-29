// Portable: g++ -std=c++17 -O2 -pthread tests/uade_format_registry_test.cpp
// src/zip_memory.cpp <UADE build>/libuadeengine.a -lm -o registry_test
// Run from the project root, optionally pass an external collection ZIP.
#include "../src/codec_support.h"
#include "../src/zip_memory.h"
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <sstream>
extern "C" void* uv_read_file(const char*, size_t*);
std::set<std::wstring> Tags(const std::string& conf) {
    std::set<std::wstring> result;
    std::istringstream lines(conf);
    std::string line;
    while (std::getline(lines,line)) {
        const auto pos = line.find("prefixes=");
        if (pos == std::string::npos) continue;
        const auto end = line.find_first_of(" \t\r",pos+9);
        std::istringstream tags(line.substr(pos+9,end == std::string::npos ? end : end-pos-9));
        std::string tag;
        while (std::getline(tags,tag,',')) result.insert(CodecLower(std::wstring(tag.begin(),tag.end())));
    }
    return result;
}
int main(int argc,char** argv) {
    size_t size = 0;
    auto* raw = static_cast<char*>(uv_read_file("/uade/eagleplayer.conf",&size));
    assert(raw && size);
    const std::string conf(raw,size); std::free(raw);
    const std::set<std::wstring> expected(std::begin(kUadeFormatTags),std::end(kUadeFormatTags));
    assert(Tags(conf) == expected);
    std::ifstream f("third_party/uade/resources/eagleplayer.conf",std::ios::binary);
    const std::string source((std::istreambuf_iterator<char>(f)),{});
    assert(Tags(source) == expected);
    const auto filter = MusicDialogFilter();
    for (const auto& tag : expected) {
        assert(UadeNameTag(L"folder/song." + tag) == tag);
        assert(UadeNameTag(L"folder/" + tag + L".song") == tag);
        assert(MusicNameCandidate(L"song." + tag));
        assert(MusicNameCandidate(tag + L".song"));
        assert(filter.find(L"*." + tag + L";") != std::wstring::npos);
    }
    assert(UadeCanTry(L"folder\\FRED.Song"));
    assert(UadeCanTry(L"folder\\Song.HP"));
    assert(UadeCanTry(L"song.hpc"));
    assert(UadeAliasName(L"folder\\HPC.Song") == L"hipc.Song");
    assert(UadeAliasName(L"folder/song.SOC") == L"song.hst");
    assert(UadeAliasName(L"song.sog") == L"song.hst");
    assert(!MusicNameCandidate(L"readme.txt"));
    assert(!MusicNameCandidate(L"smpl.song.mod"));
    assert(ArchiveMemberCandidate(L"smpl.song.mod"));
    assert(ArchiveMemberCandidate(L"song.inf"));
    assert(!UadeCanTry(L"song.sid") && !UadeCanTry(L"song.dat"));
    assert(!UadeCanTry(L"song.s3m") && !UadeCanTry(L"song.xm"));
    assert(DefaultTrackCodec(ClassifyTrackCodec(L"song.bp", false), true) == TrackerCodec::Uade);
    assert(DefaultTrackCodec(ClassifyTrackCodec(L"song.fc4", true), true) == TrackerCodec::Native);
    std::ifstream zip(argc > 1 ? argv[1] : "examples/ZIP_RAM_Demo.zip",std::ios::binary);
    const std::vector<uint8_t> data((std::istreambuf_iterator<char>(zip)),{});
    std::vector<zipmemory::Entry> files; std::string error;
    assert(zipmemory::Extract(data,files,error,ArchiveMemberCandidateBytes,nullptr));
    std::cout << expected.size() << " embedded tags, " << files.size() << " extracted ZIP candidates\n";
    if (argc == 1) assert(files.size() == 4);
    else for(const auto& file:files) std::cout << file.name << '\n';
}
