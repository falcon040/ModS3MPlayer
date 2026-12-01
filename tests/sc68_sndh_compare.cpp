// Run one file and one subsong per process (external test music not bundled).
#include "../third_party/atariaudio/src/AtariAudioRenderer.h"
extern "C" {
#include "sc68/sc68.h"
}
#include <vector>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <algorithm>
#include <cstring>
struct Stats { uint64_t frames=0,hash=1469598103934665603ULL; double ss=0,side=0,peak=0; bool add(const float* p,int n){for(int i=0;i<n;++i){double l=p[2*i],r=p[2*i+1];if(!std::isfinite(l)||!std::isfinite(r))return false;ss+=(l*l+r*r)*.5;side+=(l-r)*(l-r)*.25;peak=std::max({peak,std::abs(l),std::abs(r)});for(int c=0;c<2;++c){uint32_t bits;std::memcpy(&bits,p+2*i+c,4);hash=(hash^bits)*1099511628211ULL;}}frames+=n;return true;} void print(){printf("%llu,%.8f,%.8f,%.8f,%016llx",(unsigned long long)frames,std::sqrt(ss/std::max<uint64_t>(1,frames)),std::sqrt(side/std::max<uint64_t>(1,frames)),peak,(unsigned long long)hash);} };
int main(int argc,char**argv){if(argc!=6)return 2;std::ifstream f(argv[2],std::ios::binary);std::vector<char>b((std::istreambuf_iterator<char>(f)),{});int sub=atoi(argv[3]),rate=atoi(argv[4]),secs=atoi(argv[5]);if(b.empty()||rate<1||secs<1)return 2;Stats stats;std::vector<float> p(2048*2);int count=0;bool ok=true;
if(argv[1][0]=='s'){sc68_init_t init{};init.flags.no_load_config=1;init.flags.no_save_config=1;if(sc68_init(&init))return 3;sc68_create_t cfg{};cfg.sampling_rate=rate;auto s=sc68_create(&cfg);if(!s)return 3;sc68_music_info_t info{};if(sc68_load_mem(s,b.data(),(int)b.size())||sc68_music_info(s,&info,SC68_DEF_TRACK,nullptr)){sc68_destroy(s);sc68_shutdown();return 4;}count=info.tracks;if(sub){ok=!sc68_cntl(s,SC68_SET_PCM,SC68_PCM_F32)&&!sc68_cntl(s,SC68_SET_PSG_STEREO,1)&&!sc68_cntl(s,SC68_SET_SINGLE_TRACK,1)&&!sc68_play(s,sub,1)&&sc68_process(s,nullptr,nullptr)!=SC68_ERROR;while(ok&&stats.frames<uint64_t(rate)*secs){int n=std::min<uint64_t>(2048,uint64_t(rate)*secs-stats.frames);int r=sc68_process(s,p.data(),&n);if(r==SC68_ERROR||n<0||n>2048){ok=false;break;}ok=stats.add(p.data(),n);if(r&(SC68_END|SC68_CHANGE))break;if(!n){ok=false;break;}}}sc68_destroy(s);sc68_shutdown();}
else{auto a=AtariAudioRenderer::Create(b.data(),(uint32_t)b.size(),rate);if(!a)return 4;count=a->GetSongInfo().subsongCount;if(sub){ok=a->InitSubSong(sub,true);while(ok&&stats.frames<uint64_t(rate)*secs){int n=std::min<uint64_t>(2048,uint64_t(rate)*secs-stats.frames);a->AudioRenderStereoFloat(p.data(),n,nullptr);ok=a->IsRunning()&&stats.add(p.data(),n);}}AtariAudioRenderer::Destroy(a);}printf("%d,%d,",count,ok);stats.print();puts("");return ok?0:5;}
