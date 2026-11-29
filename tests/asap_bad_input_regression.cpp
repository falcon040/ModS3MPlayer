#include "../third_party/asap/asap.h"
#include <fstream>
#include <iostream>
#include <filesystem>
#include <vector>
#include <iterator>
int main(int n,char**args){int cases=0;for(int f=1;f<n;++f){std::filesystem::path p(args[f]);std::ifstream in(p,std::ios::binary);std::vector<uint8_t>b{std::istreambuf_iterator<char>(in),{}};auto name=p.filename().string();for(int len:{0,1,2,3,4,5,6,10,20,29,31,64,127,255,287,288,500,898,899,int(b.size()/2),int(b.size()-1)}){if(len>=int(b.size()))continue;std::vector<uint8_t> q(b.begin(),b.begin()+len);ASAP* a=ASAP_New();ASAP_Load(a,name.c_str(),q.data(),len);ASAP_Delete(a);++cases;}}std::cout<<cases<<" truncated prefixes\n";}
