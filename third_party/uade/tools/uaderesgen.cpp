// Native build tool: create one archive with independently compressed resources.
#include "resource_lzma.h"
#include "resource_lzma_encode.h"
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <string>
#include <stdexcept>
namespace fs=std::filesystem;
struct Entry { std::string name; uint32_t offset, packed, size, crc, method; };
static std::string quote(const std::string &s){std::string r;for(unsigned char c:s){if(c=='"'||c=='\\')r+='\\';if(c<32||c>=127)throw std::runtime_error("resource names must be ASCII");r+=(char)c;}return r;}
template<class Char> static int run(int argc,Char **argv){
    try {
        if(argc!=3){std::cerr<<"Usage: uaderesgen <resource dir> <output .c>\n";return 2;}
        fs::path root=argv[1],out=argv[2];std::vector<fs::path> files;
        for(auto &e:fs::recursive_directory_iterator(root))if(e.is_regular_file())files.push_back(e.path());
        std::sort(files.begin(),files.end());if(files.empty())throw std::runtime_error("empty resource tree");
        std::vector<Entry> entries;std::vector<unsigned char> archive;uint64_t original=0;size_t compressed=0;
        for(auto &p:files){
            std::ifstream in(p,std::ios::binary);if(!in)throw std::runtime_error("cannot read "+p.string());
            std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(in)),{});
            if(in.bad()||bytes.size()>UINT32_MAX)throw std::runtime_error("invalid resource size");
            auto packed=uade_lzma_encode(bytes);uint32_t method=0;
            if(packed.size()<bytes.size()){
                std::vector<unsigned char> verify(bytes.size());
                if(!uade_lzma_decode(packed.data(),packed.size(),verify.data(),verify.size())||verify!=bytes)
                    throw std::runtime_error("compression verification failed: "+p.string());
                method=1;++compressed;
            }else packed=bytes;
            if(packed.size()>UINT32_MAX-archive.size())throw std::runtime_error("archive exceeds 32-bit offsets");
            entries.push_back({"/uade/"+quote(fs::relative(p,root).generic_string()),(uint32_t)archive.size(),(uint32_t)packed.size(),(uint32_t)bytes.size(),uade_resource_crc32(bytes.data(),bytes.size()),method});
            archive.insert(archive.end(),packed.begin(),packed.end());original+=bytes.size();
        }
        std::ostringstream text;text<<"#include \"uade_resources.h\"\nconst unsigned char uade_resource_archive[] = {\n";
        for(size_t j=0;j<archive.size();j++){text<<(unsigned)archive[j]<<',';if(j%24==23)text<<'\n';}
        text<<"\n0};\nconst size_t uade_resource_archive_size = "<<archive.size()<<";\nconst UadeResource uade_resources[] = {\n";
        for(auto &e:entries)text<<"{\""<<e.name<<"\","<<e.offset<<"u,"<<e.packed<<"u,"<<e.size<<"u,"<<e.crc<<"u,"<<e.method<<"u},\n";
        text<<"{0,0,0,0,0,0}};\n";
        auto result=text.str();std::ifstream old(out,std::ios::binary);if(old){std::string previous((std::istreambuf_iterator<char>(old)),{});old.close();if(previous==result){std::cout<<"Archive unchanged: "<<entries.size()<<" files, "<<archive.size()<<" bytes\n";return 0;}}
        std::ofstream file(out,std::ios::binary|std::ios::trunc);if(!file||!(file<<result))throw std::runtime_error("cannot write output");
        file.close();if(!file)throw std::runtime_error("cannot close output");
        std::cout<<entries.size()<<" resources ("<<compressed<<" LZMA, "<<entries.size()-compressed<<" stored): "<<original<<" -> "<<archive.size()<<" bytes\n";return 0;
    }catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
#ifdef _WIN32
int wmain(int argc,wchar_t **argv){return run(argc,argv);}
#else
int main(int argc,char **argv){return run(argc,argv);}
#endif
