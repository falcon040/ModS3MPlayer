// Raw SidplayFP float samples before player FIR (single and multi-SID).
#include <sidplayfp/sidplayfp.h>
#include <sidplayfp/SidTune.h>
#include <sidplayfp/SidTuneInfo.h>
#include <residfp.h>
#include <vector>
#include <cassert>
#include <cmath>
#include <iostream>
int main(int argc,char**argv){assert(argc>=2);for(int f=1;f<argc;++f)for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
 SidTune tune(argv[f]);assert(tune.getStatus());auto info=tune.getInfo();unsigned chips=info->sidChips();tune.selectSong(info->startSong());ReSIDfpBuilder builder("Float32 precision");assert(builder.create(chips)==chips);builder.setVoiceStereo(chips==1);sidplayfp player;auto cfg=player.config();cfg.frequency=rate;cfg.playback=SidConfig::STEREO;cfg.sidEmulation=&builder;cfg.powerOnDelay=0;assert(player.config(cfg)&&player.load(&tune));
 std::vector<float> pcm(2*1009);std::vector<short> scope(3*1009);unsigned count=0;for(unsigned i=0;i<rate/1009;++i){assert(player.playFloat(pcm.data(),unsigned(pcm.size()),chips==1?scope.data():nullptr)==pcm.size());for(float v:pcm){assert(std::isfinite(v)&&v>=-1&&v<=1);count+=std::abs(v*32768.-std::round(v*32768.))>0.001;}}
 assert(count>0);std::cout<<argv[f]<<" "<<rate<<" fractional="<<count<<" PASS\n";}}
