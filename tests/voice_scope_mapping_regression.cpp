#include "../include/voice_scope_mapping.h"
#include <cassert>
#include <array>
#include <iostream>

int main() {
    assert(voice_scope_slot(0,0) == -1);
    for(unsigned count=1;count<=4;++count) {
        for(unsigned v=0;v<count;++v) assert(voice_scope_slot(v,count)==int(v));
        assert(voice_scope_slot(count,count)==-1);
    }
    for(unsigned voices : {5u,8u,9u,12u,16u,17u,32u,64u}) {
        for(unsigned voice=0;voice<voices;++voice)
            assert(voice_scope_slot(voice,voices)==int((voice/4)%4));
        assert(voice_scope_slot(voices, voices)==-1);
    }
    // A 3-voice SID drives only lanes 0,1,2. A 7-voice tune fills 0/1.
    assert(voice_scope_slot(2,3)==2);
    assert(voice_scope_slot(3,7)==0 && voice_scope_slot(4,7)==1);
    std::cout << "Voice grouping: 1..4 one-to-one, >4 grouped in fours / wrap at 16 OK\n";
}
