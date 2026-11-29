#include "uadeengine.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <vector>
#include <memory>
#include <algorithm>
#include <cstring>
#include <random>
namespace fs=std::filesystem;
using Engine=std::unique_ptr<UADE_Engine,decltype(&UADE_Destroy)>;
int test_archive(const fs::path &root);
static int errors=0;
static void check(bool ok,const std::string &s){std::cout<<(ok?"PASS ":"FAIL ")<<s<<std::endl;if(!ok)errors++;}
static std::vector<unsigned char> read(const fs::path&p){std::ifstream f(p,std::ios::binary);return {(std::istreambuf_iterator<char>(f)),{}};}
static std::vector<int16_t> decode(UADE_Engine*e,int frames){std::vector<int16_t>b(2*frames);int n=0;while(n<frames){int want=std::min(777,frames-n),r=UADE_Render(e,b.data()+2*n,want);if(r<=0){if(r<0)std::cerr<<UADE_GetLastError(e)<<'\n';break;}n+=r;}b.resize(n*2);return b;}
static bool nonzero(const std::vector<int16_t>&b){return std::any_of(b.begin(),b.end(),[](int16_t x){return x!=0;});}
static int test(const fs::path& root,int repeats){errors+=test_archive(root.parent_path()/"resources");const char* names[]={"4mat - Madness.mod","Dr.Awesome - Intromusic3.mod","GLOBULUS.HIP","J.Hippel-Astaroth.FC4","auf_wiedersehen_monty.fc3","rings_of_medusa.hp"};Engine e(UADE_Create(44100),UADE_Destroy);check(!!e,"Create 44100");if(!e)return 1;check(UADE_Create(44100)==nullptr,"Single-instance guard");
 for(auto name:names){auto path=root/name;auto bytes=read(path);check(!bytes.empty(),std::string("Input ")+name);int a=UADE_LoadMemory(e.get(),bytes.data(),bytes.size(),name);check(a==0,std::string("RAM load ")+name);if(a!=0){std::cerr<<UADE_GetLastError(e.get())<<'\n';continue;}auto pcm=decode(e.get(),22050);check(pcm.size()==44100&&nonzero(pcm),std::string("PCM ")+name);check(UADE_Stop(e.get())==0,std::string("Stop ")+name);int d=UADE_LoadFile(e.get(),path.wstring().c_str());check(d==0,std::string("File load ")+name);if(d==0){auto disk=decode(e.get(),22050);check(disk==pcm,std::string("File/RAM PCM identical ")+name);check(UADE_Stop(e.get())==0,"Stop disk");}}
 auto unsupported=read(root/"bizzarre-funfair.s3m");check(UADE_LoadMemory(e.get(),unsupported.data(),unsupported.size(),"bizzarre-funfair.s3m")==UADE_ERROR_FORMAT,"S3M explicitly unsupported by bundled player table");
 auto bytes=read(root/names[0]);check(UADE_Stop(e.get())==0,"Stop after rejection");check(UADE_LoadMemoryEx(e.get(),bytes.data(),bytes.size(),names[0],UADE_MEMORY_REFERENCE)==0,"Reference load");auto first=decode(e.get(),4096);check(UADE_Reset(e.get())==0,"Reset song");check(decode(e.get(),4096)==first,"Reset deterministic PCM");check(UADE_Stop(e.get())==0,"Stop reference");
 auto hip=read(root/names[2]);check(UADE_LoadMemory(e.get(),hip.data(),hip.size(),names[2])==0,"Hippel load for subsong");UADE_Info info{};check(UADE_GetInfo(e.get(),&info)==0&&info.max_subsong>info.min_subsong,"Hippel subsong range");check(UADE_SetSubsong(e.get(),info.max_subsong)==0,"Subsong selection");check(UADE_GetSubsong(e.get())==info.max_subsong,"Subsong reported");check(nonzero(decode(e.get(),22050)),"Subsong PCM");UADE_Stop(e.get());
 unsigned char tiny[]={0,1,2,3};check(UADE_LoadMemory(e.get(),tiny,sizeof tiny,"invalid.bin")<0,"Invalid format handled");check(UADE_LoadMemory(e.get(),nullptr,42,"invalid.mod")<0,"Null buffer handled");UADE_Stop(e.get());
 std::mt19937 rng(12345);bool bad_ok=true;for(int i=0;i<128;i++){std::vector<unsigned char> junk(1+rng()%8192);for(auto &b:junk)b=(unsigned char)rng();int rc=UADE_LoadMemory(e.get(),junk.data(),junk.size(),"random.bin");if(rc==0){bad_ok=false;break;}if(UADE_Stop(e.get())!=0){bad_ok=false;break;}}check(bad_ok,"128 randomized unknown-format buffers rejected");
 bool loop=true;for(int i=0;i<repeats;i++){if(UADE_LoadMemory(e.get(),bytes.data(),bytes.size(),names[0])||decode(e.get(),1024).size()!=2048||UADE_Stop(e.get())){loop=false;break;}}check(loop,"Repeated load/render/stop: "+std::to_string(repeats));e.reset();for(int i=0;i<3;i++){e.reset(UADE_Create(48000));bool ok=!!e;if(ok)ok=UADE_LoadMemory(e.get(),bytes.data(),bytes.size(),names[0])==0&&nonzero(decode(e.get(),24000));check(ok,"Destroy/recreate at 48000: "+std::to_string(i+1));e.reset();}std::cout<<"Errors: "<<errors<<std::endl;return errors?1:0;}
#ifdef _WIN32
int wmain(int argc,wchar_t**argv){try{return test(argc>1?fs::path(argv[1]):fs::path(L"Songs"),argc>2?std::stoi(argv[2]):20);}catch(...){return 2;}}
#else
int main(int argc,char**argv){try{return test(argc>1?fs::path(argv[1]):fs::path("Songs"),argc>2?std::stoi(argv[2]):20);}catch(...){return 2;}}
#endif
