// Optional standalone codec validation; see README. No UADE core involved.
#include "resource_lzma.h"
#include "resource_lzma_encode.h"
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>
int main(){
    std::mt19937 rng(123456);unsigned tests=0;
    for(unsigned n=0;n<180;n++){
        size_t size=n<10?n:n<150?rng()%8192:65536+rng()%65536;
        std::vector<unsigned char> data(size),out(size?size:1);
        for(size_t i=0;i<size;i++)data[i]=(unsigned char)(n%3==0?rng():n%3==1?i%73:rng()%16);
        auto packed=uade_lzma_encode(data);
        if(!uade_lzma_decode(packed.data(),packed.size(),out.data(),size)||!std::equal(data.begin(),data.end(),out.begin()))return 1;
        if(uade_lzma_decode(packed.data(),packed.size()-1,out.data(),size))return 2;
        for(unsigned j=0;j<20;j++){
            auto mutated=packed;mutated[rng()%mutated.size()]^=(unsigned char)(1u<<(rng()%8));
            // A bit flip is not always semantically observable. If it decodes,
            // the VFS separately checks CRC32. The sanitizer checks bounds.
            uade_lzma_decode(mutated.data(),mutated.size(),out.data(),size);++tests;
        }
    }
    for(unsigned i=0;i<5000;i++){
        std::vector<unsigned char> data(5+rng()%256),out(rng()%1024+1);
        for(auto &b:data)b=(unsigned char)rng();data[0]=0;
        uade_lzma_decode(data.data(),data.size(),out.data(),out.size());++tests;
    }
    std::cout<<"PASS 180 generated round trips, 180 truncations, "<<tests<<" malformed/mutated streams (ASan/UBSan)\n";
}
