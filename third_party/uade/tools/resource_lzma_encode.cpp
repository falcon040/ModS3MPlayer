#include "resource_lzma_encode.h"
#include "resource_lzma.h"
#include "resource_lzma_model.h"
#include <algorithm>
#include <array>
#include <limits>
#include <memory>
#include <stdexcept>
namespace {
struct Encoder {
    uint64_t low=0; uint32_t range=UINT32_MAX; unsigned char cache=0;
    size_t pending=1; std::vector<unsigned char> out;
    void shift() {
        uint32_t lo=(uint32_t)low; unsigned carry=(unsigned)(low>>32);
        if(lo<0xff000000u || carry) {
            unsigned char tmp=cache;
            do {out.push_back((unsigned char)(tmp+carry));tmp=0xff;} while(--pending);
            cache=(unsigned char)(lo>>24);
        }
        ++pending; low=(uint32_t)(lo<<8);
    }
    void norm(){if(range<(1u<<24)){range<<=8;shift();}}
    void bit(UadeProb& p,unsigned b){uint32_t bound=(range>>11)*p;
        if(!b){range=bound;p+=(2048-p)>>5;}else{low+=bound;range-=bound;p-=p>>5;}norm();}
    void tree(UadeProb* p,unsigned n,unsigned v){unsigned k=1;while(n--){unsigned b=(v>>n)&1;bit(p[k],b);k=(k<<1)|b;}}
    void rev(UadeProb* p,unsigned n,unsigned v){unsigned k=1;while(n--){unsigned b=v&1;v>>=1;bit(p[k],b);k=(k<<1)|b;}}
    void direct(unsigned n,uint32_t v){while(n--){range>>=1;if((v>>n)&1)low+=range;norm();}}
    void length(UadeLenModel& m,unsigned ps,unsigned len){len-=2;if(len<8){bit(m.choice[0],0);tree(m.low[ps],3,len);}else{bit(m.choice[0],1);if(len<16){bit(m.choice[1],0);tree(m.mid[ps],3,len-8);}else{bit(m.choice[1],1);tree(m.high,8,len-16);}}}
    void distance(UadeLzmaModel& m,unsigned len,uint32_t d){unsigned slot;if(d<4)slot=d;else{unsigned lg=0;for(uint32_t x=d;x>>=1;)++lg;slot=2*lg+((d>>(lg-1))&1);}
        tree(m.slot[len<6?len-2:3],6,slot);if(slot>=4){unsigned n=(slot>>1)-1;uint32_t rem=d-((2u|(slot&1))<<n);if(slot<14)rev(m.special[slot-4],n,rem);else{direct(n-4,rem>>4);rev(m.align,4,rem&15);}}}
};
unsigned hash(const unsigned char* p){return ((unsigned)p[0]*251u*251u+(unsigned)p[1]*251u+p[2])&65535u;}
}
std::vector<unsigned char> uade_lzma_encode(const std::vector<unsigned char>& data){
    Encoder e; auto m=std::make_unique<UadeLzmaModel>();uade_probs_init(m.get(),sizeof *m);
    const size_t none=std::numeric_limits<size_t>::max();std::vector<size_t> head(65536,none),prev(data.size(),none);
    size_t pos=0; unsigned state=0;uint32_t rep=0;
    auto insert=[&](size_t p){if(data.size()-p>=3){unsigned h=hash(data.data()+p);prev[p]=head[h];head[h]=p;}};
    auto matchlen=[&](size_t q,size_t limit){size_t k=0;while(k<limit&&data[q+k]==data[pos+k])++k;return k;};
    while(pos<data.size()){
        unsigned ps=(unsigned)pos&3;size_t maxlen=std::min<size_t>(273,data.size()-pos),best=0,rep_len=0;uint32_t dist=0;
        if(pos>rep && rep<UADE_LZMA_DICT)rep_len=matchlen(pos-1-rep,maxlen);
        if(maxlen>=3){size_t q=head[hash(data.data()+pos)];unsigned tries=0;
            while(q!=none && pos-q<=UADE_LZMA_DICT && tries++<128){size_t n=matchlen(q,maxlen);if(n>best){best=n;dist=(uint32_t)(pos-q-1);if(n==maxlen)break;}q=prev[q];}}
        if(rep_len>=2 && rep_len>=best){e.bit(m->match[state][ps],1);e.bit(m->rep[state],1);e.bit(m->rep0[state],0);e.bit(m->rep0long[state][ps],1);e.length(m->replen,ps,(unsigned)rep_len);state=state<7?8:11;best=rep_len;}
        else if(best>=3){e.bit(m->match[state][ps],1);e.bit(m->rep[state],0);e.length(m->len,ps,(unsigned)best);e.distance(*m,(unsigned)best,dist);rep=dist;state=state<7?7:10;}
        else if(rep_len==1){e.bit(m->match[state][ps],1);e.bit(m->rep[state],1);e.bit(m->rep0[state],0);e.bit(m->rep0long[state][ps],0);state=state<7?9:11;best=1;}
        else {unsigned v=1;UadeProb* p=m->literal[pos?data[pos-1]>>5:0];unsigned byte=data[pos];e.bit(m->match[state][ps],0);
            /* A matched literal follows the previous match until its first different bit. */
            unsigned match=state>=7?data[pos-1-rep]:0;bool matched=state>=7;
            for(int i=7;i>=0;--i){unsigned b=(byte>>i)&1,mb=(match>>i)&1;if(matched){e.bit(p[0x100+(mb<<8)+v],b);if(b!=mb)matched=false;}else e.bit(p[v],b);v=(v<<1)|b;}
            state=uade_lit_state(state);best=1;
        }
        for(size_t i=0;i<best;i++)insert(pos+i);
        pos+=best;
    }
    e.bit(m->match[state][pos&3],1);e.bit(m->rep[state],0);e.length(m->len,(unsigned)pos&3,2);e.distance(*m,2,UINT32_MAX);
    for(int i=0;i<5;i++)e.shift();
    return e.out;
}
