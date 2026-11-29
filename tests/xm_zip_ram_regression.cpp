// Portable XM-in-ZIP regression, all audio remains in memory.
#include "../src/zip_memory.h"
#include "../third_party/openmpt/lite/lite_codec.h"
#include <cassert>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
static bool xmOnly(const std::string& name, void*) {
    return name.size() >= 3 && name.substr(name.size() - 3) == ".xm";
}
int main(int argc,char** argv) {
    if(argc != 2) return 1;
    std::ifstream input(argv[1],std::ios::binary);
    std::vector<uint8_t> zip(std::istreambuf_iterator<char>{input},{});
    std::vector<zipmemory::Entry> files;
    std::string error;
    if(!zipmemory::Extract(zip,files,error,xmOnly,nullptr) || files.size()!=1) return 2;
    const auto& xm=files.front().bytes;
    auto* decoder=OpenMPTLiteCreateXM(xm.data(),xm.size(),176400);
    if(!decoder) return 3;
    std::vector<int16_t> pcm(4096*2);
    std::size_t active=0;
    for(int i=0;i<20;++i) {
        const size_t got=OpenMPTLiteRender(decoder,pcm.data(),4096);
        for(size_t j=0;j<got*2;++j) active += pcm[j]!=0;
    }
    OpenMPTLiteDestroy(decoder);
    return active?0:4;
}
