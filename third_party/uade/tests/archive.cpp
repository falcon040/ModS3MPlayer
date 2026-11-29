#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <vector>
#include <memory>
#include <algorithm>
#include "vfs.h"
#include "uade_resources.h"
#include "resource_lzma.h"
namespace fs=std::filesystem;
using File=std::unique_ptr<UadeVFile,decltype(&uv_close)>;
int test_archive(const fs::path &root){
    size_t count=0,bytes=0,packed=0,compressed=0,compared=0;
    bool ok=true;
    for(const UadeResource *r=uade_resources;r->name;++r){
        ++count;bytes+=r->size;packed+=r->packed_size;compressed+=r->method==1;
        File f(uv_open(r->name,"rb"),uv_close);
        if(!f||uv_size(f.get())!=r->size){ok=false;std::cerr<<"Open failed: "<<r->name<<'\n';continue;}
        std::vector<unsigned char> data(r->size?r->size:1);
        if(uv_read(data.data(),1,r->size,f.get())!=r->size||uade_resource_crc32(data.data(),r->size)!=r->crc32){ok=false;continue;}
        if(uv_seek(f.get(),0,SEEK_SET)!=0||uv_tell(f.get())!=0){ok=false;continue;}
        size_t size=0;std::unique_ptr<void,decltype(&free)> copy(uv_read_file(r->name,&size),free);
        if(!copy||size!=r->size||memcmp(copy.get(),data.data(),size)!=0){ok=false;continue;}
        auto p=root/fs::path(r->name+6);
        if(fs::is_regular_file(p)){
            std::ifstream in(p,std::ios::binary);std::vector<unsigned char> original((std::istreambuf_iterator<char>(in)),{});
            ++compared;if(original.size()!=size||(size&&memcmp(original.data(),data.data(),size)!=0))ok=false;
        }
        if(r->method==1){
            const auto *src=uade_resource_archive+r->offset;
            std::vector<unsigned char> corrupt(src,src+r->packed_size);corrupt[0]=1;
            if(uade_lzma_decode(corrupt.data(),corrupt.size(),data.data(),r->size))ok=false;
            if(uade_lzma_decode(src,r->packed_size-1,data.data(),r->size))ok=false;
        }
    }
    // Each open owns its decompression buffer; closing one must not invalidate another.
    {File a(uv_open("/uade/players/PTK-Prowiz","rb"),uv_close),b(uv_open("/uade/players/PTK-Prowiz","rb"),uv_close);
     if(!a||!b)ok=false;else{unsigned char x=0,y=0;ok=(uv_read(&x,1,1,a.get())==1)&&ok;a.reset();ok=(uv_read(&y,1,1,b.get())==1&&x==y)&&ok;}}
    if(uv_open("/uade/players/does-not-exist","rb"))ok=false;
    uv_clear_open_files();
    ok=ok&&count>0&&packed==uade_resource_archive_size&&compressed>0;
    std::cout<<(ok?"PASS":"FAIL")<<" Archive: "<<count<<" files, "<<compressed<<" compressed, "<<bytes<<" -> "<<packed<<" bytes, "<<compared<<" compared with source files; CRC, seek, two open handles, invalid and truncated streams\n";
    return ok?0:1;
}
