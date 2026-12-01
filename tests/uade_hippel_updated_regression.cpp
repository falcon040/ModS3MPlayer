// Real engine test using the original user-provided Astaroth SOG module.
// g++ -std=c++17 -O2 -pthread -Itests/mock_winmm tests/uade_hippel_updated_regression.cpp <build>/libuadeengine.a -lm -o hippel_updated_test
// ./hippel_updated_test astaroth.sog
#define main previous_main
#include "uade_oversampling_real_test.cpp"
#undef main
#include <iomanip>
int main(int argc,char**argv){
 if(argc!=2) return 2;
 std::ifstream in(argv[1],std::ios::binary); std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)),{});
 if(!in || !NeedsHippelStTailRepair(bytes.data(),bytes.size())) return 2;
 unsigned rate=384000, secs=10;
 for(int sub=1;sub<=7;++sub){
 std::wstring error; std::atomic_bool cancel{false};
 auto e=LoadModule(bytes.data(),bytes.size(),L"astaroth.sog",rate,cancel,error);
 if(!e){std::cout<<sub<<","<<"updated"<<",loadfail\n";return 3;}
 if(sub!=1 && UADE_SetSubsong(e.get(),sub)<0){std::cout<<sub<<","<<"updated"<<",subfail\n";return 3;}
 UADE_Info info{};UADE_GetInfo(e.get(),&info);
 if(info.hippel_st_replayer!=2 || info.current_subsong!=sub || info.min_subsong!=1 || info.max_subsong!=7) return 4;
 std::vector<float> a(4096);std::vector<int16_t> scopes(8192); unsigned frames=0; double peak=0,sq=0;bool active[4]{};uint64_t hash=14695981039346656037ULL;unsigned nonfinite=0;int n=0;
 while(frames<rate*secs){n=UADE_RenderFloatWithScopes(e.get(),a.data(),scopes.data(),std::min(2048u,rate*secs-frames));if(n<=0)break;
 for(int i=0;i<n*2;i++){float v=a[i];if(!std::isfinite(v))nonfinite++; peak=std::max(peak,std::abs(double(v)));sq+=double(v)*v;uint32_t x;memcpy(&x,&v,4);hash=(hash^x)*1099511628211ULL;}
 for(int i=0;i<n;i++)for(int c=0;c<4;c++)active[c]|=scopes[4*i+c]!=0;frames+=n;}
 if(n<0 || nonfinite || !frames || (sub<=3 && frames!=rate*secs)) return 5;
 std::cout<<sub<<","<<"updated"<<","<<info.current_subsong<<","<<frames<<","<<peak<<","<<sqrt(sq/std::max(1u,frames*2))<<","<<active[0]<<active[1]<<active[2]<<active[3]<<","<<std::hex<<hash<<std::dec<<","<<nonfinite<<","<<n<<std::endl;
 }
}
