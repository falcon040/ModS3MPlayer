#include "gme.h"
#include <cstdio>
#include <vector>
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <cassert>
// Dual-FM KSS regression: group 0 = PSG/SCC, 1 = YM2413, 2 = Y8950 FM, 3 = ADPCM.
// Pass the two original KSS files as arguments (not redistributed).
int main(int argc,char**argv){assert(argc>=2);for(int i=1;i<argc;i++){printf("%s\n",argv[i]);for(int lane: {0,1,2,3}){Music_Emu* e=nullptr;assert(!gme_open_file(argv[i],&e,44100));assert(gme_voice_count(e)==32);gme_ignore_silence(e,1);gme_set_autoload_playback_limit(e,0);assert(!gme_start_track(e,0));uint32_t keep=0;for(int v=0;v<gme_voice_count(e);++v){const int group=v<8?0:v<22?1:v<31?2:3;if(lane==group)keep|=uint32_t(1)<<v;}gme_mute_voices(e,int(~keep));std::vector<short> b(44100*2);int peak=0,first=-1;uint64_t count=0;for(int s=0;s<30;s++){assert(!gme_play(e,b.size(),b.data()));for(auto x:b){peak=std::max(peak,abs(int(x)));if(x){count++;if(first<0)first=s;}}}printf("group=%d peak=%d nonzero=%llu first_sec=%d\n",lane,peak,(unsigned long long)count,first);if(lane>0)assert(peak>0 && count>0);gme_delete(e);}}}
