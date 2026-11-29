// StSound YM register playback, based on Arnaud Carre's supplied GPL-2.0-or-later
// YmMusic.cpp / Ymload.cpp. Bounded parser and shared player output adapter.
#include "ym_codec.h"
#include "audio_waveout.h"
#include "configurable_downsampler.h"
#include "../third_party/stsound/Ym2149Ex.h"
#include "../third_party/stsound/digidrum.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <memory>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>
#include "tfmx_lha.h"
namespace {
constexpr size_t maxBytes=32u*1024u*1024u;
struct Reader {
    const std::vector<uint8_t>& b; size_t p=0;
    void need(size_t n) { if(n>b.size()-p) throw std::runtime_error("truncated YM"); }
    unsigned u8(){need(1);return b[p++];}
    unsigned u16(){unsigned a=u8();return (a<<8)|u8();}
    uint32_t u32(){uint32_t a=u16();return (a<<16)|u16();}
    void skip(size_t n){need(n);p+=n;}
    std::wstring text(){std::wstring s; for(;;){unsigned c=u8();if(!c)return s;if(s.size()<4096)s+=wchar_t(c<32?32:c);}}
};
struct MixBlock { uint32_t start,length; unsigned repeats,rate; double endSeconds; };
struct TrackerSample { std::vector<uint8_t> bytes; unsigned repeat=0; };
struct Tune {
    YmTrackInfo info;
    int version=0;
    std::vector<uint8_t> regs;
    std::vector<std::vector<uint8_t>> drums;
    unsigned width=14;
    bool tracker=false;
    unsigned freqShift=0;
    std::vector<TrackerSample> trackerSamples;
    std::vector<MixBlock> mix;
    std::vector<uint8_t> samples;
};
bool sig(const std::vector<uint8_t>& b,const char* s){return b.size()>=4&&!std::memcmp(b.data(),s,4);}
// Historical YM4 has a 16-register stream, fixed Atari clock/rate and a
// short header. The old specification is inconsistent about the drum-count
// field width; accept either layout only with a matching stream and End!.
bool parseYm4(const std::vector<uint8_t>& b,Tune& t,bool wideCount){
    try {
        Reader r{b,4};r.need(8);if(std::memcmp(b.data()+4,"LeOnArD!",8))return false;
        r.p=12;t.version=4;t.width=16;t.info.format=L"YM4";t.info.clock=2000000;t.info.frameRate=50;
        t.info.frames=r.u32();const unsigned flags=r.u32(),drums=wideCount?r.u32():r.u16();t.info.loopFrame=r.u32();
        if(!t.info.frames||uint64_t(t.info.frames)*16>maxBytes||drums>128||(flags&~7u))return false;
        static constexpr unsigned table[]={62,161,265,377,580,774,1155,1575,2260,3088,4570,6233,9330,13187,21220,32767};
        for(unsigned i=0;i<drums;++i){unsigned n=r.u32();if(n>131071)return false;r.need(n);
            auto& d=t.drums.emplace_back(b.begin()+r.p,b.begin()+r.p+n);r.skip(n);
            for(auto& v:d){if(flags&4)v=uint8_t(table[v&15]>>7);else if(flags&2)v^=128;}
        }
        t.info.title=r.text();t.info.author=r.text();t.info.comment=r.text();
        const size_t n=size_t(t.info.frames)*16;r.need(n+4);
        if(b.size()-r.p!=n+4||std::memcmp(b.data()+r.p+n,"End!",4))return false;
        t.regs.resize(n);
        if(flags&1){for(unsigned c=0;c<16;++c)for(size_t f=0;f<t.info.frames;++f)t.regs[f*16+c]=b[r.p+size_t(c)*t.info.frames+f];}
        else std::copy_n(b.data()+r.p,n,t.regs.data());
        if(t.info.loopFrame>=t.info.frames)t.info.loopFrame=0;
        return true;
    } catch(const std::exception&){return false;}
}
bool parseRaw(const std::vector<uint8_t>& b,Tune& t){
    if(b.size()<4||b.size()>maxBytes)return false;
    Reader r{b,4}; bool interleaved=true;
    if(sig(b,"YM2!")||sig(b,"YM3!")||sig(b,"YM3b")){
        bool loop=sig(b,"YM3b");t.version=sig(b,"YM2!")?2:3;
        if(b.size()<(loop?8u:4u))return false;
        size_t len=b.size()-(loop?8:4);
        if(len%14||!len)return false;
        t.info.frames=uint32_t(len/14); t.info.frameRate=50;t.info.clock=2000000;
        t.info.format=loop?L"YM3b":t.version==2?L"YM2":L"YM3";
        if(loop){Reader lr{b,b.size()-4};t.info.loopFrame=lr.u32();}
    } else if(sig(b,"YM4!")){
        Tune candidate;if(parseYm4(b,candidate,true)){t=std::move(candidate);return true;}
        candidate=Tune{};if(parseYm4(b,candidate,false)){t=std::move(candidate);return true;}return false;
    } else if(sig(b,"YMT1")||sig(b,"YMT2")){
        const bool v2=sig(b,"YMT2");r.need(8);if(std::memcmp(b.data()+4,"LeOnArD!",8))return false;
        r.p=12;t.tracker=true;t.info.format=v2?L"YMT2":L"YMT1";
        t.info.channels=r.u16();t.info.frameRate=r.u16();t.info.frames=r.u32();t.info.loopFrame=r.u32();
        const unsigned count=r.u16();const auto flags=r.u32();
        if(!t.info.channels||t.info.channels>8||!count||count>255||!t.info.frames||!t.info.frameRate||t.info.frameRate>1000)return false;
        t.width=t.info.channels*4; t.freqShift=v2?flags>>28:0;interleaved=(flags&1)!=0;
        if(uint64_t(t.info.frames)*t.width>maxBytes)return false;
        t.info.title=r.text();t.info.author=r.text();t.info.comment=r.text();
        for(unsigned i=0;i<count;++i){
            unsigned n=r.u16(),repeat=n;if(v2){repeat=r.u16();r.u16();}r.need(n);
            auto& d=t.trackerSamples.emplace_back();d.repeat=std::min(repeat,n);
            d.bytes.assign(b.begin()+r.p,b.begin()+r.p+n);r.skip(n);
            // Original tracker uses unsigned 8-bit PCM with midpoint 128.
            if(flags&2)for(auto& v:d.bytes)v^=128;
        }
    } else if(sig(b,"MIX1")){
        // StSound Digi-Mix: a sequence of sample slices with repeat counts
        // and individual playback frequencies (not YM register frames).
        if(b.size()<24||std::memcmp(b.data()+4,"LeOnArD!",8))return false;
        r.p=12;const auto flags=r.u32(),sampleSize=r.u32(),blocks=r.u32();
        if(!sampleSize||sampleSize>maxBytes||!blocks||blocks>65536)return false;
        r.need(size_t(blocks)*12);
        double duration=0;
        for(uint32_t i=0;i<blocks;++i){
            const auto start=r.u32(),length=r.u32();
            const unsigned repeats=std::max(1u,r.u16()),rate=r.u16();
            // Xenon 2's original MIX1 declares a slice extending 3 bytes
            // past its sample bank. Allow this small historical tail only;
            // read missing bytes as silence, never outside the bank.
            if(!length||!rate||start>=sampleSize||uint64_t(start)+length>uint64_t(sampleSize)+3)return false;
            duration+=double(length)*repeats/rate;
            if(duration>86400.0)return false;
            t.mix.push_back({start,length,repeats,rate,duration});
        }
        t.info.title=r.text();t.info.author=r.text();t.info.comment=r.text();
        r.need(sampleSize);t.samples.assign(b.begin()+r.p,b.begin()+r.p+sampleSize);
        if(!(flags&1))for(auto& v:t.samples)v^=128;
        t.info.format=L"MIX1";t.info.channels=1;t.info.mixDuration=duration;
        return true;
    } else if(sig(b,"YM5!")||sig(b,"YM6!")){
        if(b.size()<34||std::memcmp(b.data()+4,"LeOnArD!",8))return false;
        t.version=sig(b,"YM5!")?5:6;t.width=16;t.info.format=t.version==5?L"YM5":L"YM6";
        r.p=12;t.info.frames=r.u32();unsigned flags=r.u32(),drums=r.u16();
        t.info.clock=r.u32();t.info.frameRate=r.u16();t.info.loopFrame=r.u32();unsigned extra=r.u16();
        if(drums>128)return false;
        r.skip(extra);interleaved=(flags&1)!=0;
        static constexpr unsigned table[]={62,161,265,377,580,774,1155,1575,2260,3088,4570,6233,9330,13187,21220,32767};
        for(unsigned i=0;i<drums;++i){unsigned n=r.u32();if(n>131071)return false;r.need(n);
            auto& d=t.drums.emplace_back(b.begin()+r.p,b.begin()+r.p+n);r.skip(n);
            for(auto& v:d){if(flags&4)v=uint8_t(table[v&15]>>7);else if(flags&2)v^=128;}
        }
        t.info.title=r.text();t.info.author=r.text();t.info.comment=r.text();
    } else return false;
    if(!t.info.frames||!t.info.frameRate||t.info.frameRate>1000||(!t.tracker&&(t.info.clock<100000||t.info.clock>4000000)))return false;
    if(uint64_t(t.info.frames)*t.width>maxBytes)return false;
    size_t n=size_t(t.info.frames)*t.width;r.need(n);
    t.regs.resize(n);
    if(interleaved){for(unsigned c=0;c<t.width;++c)for(size_t f=0;f<t.info.frames;++f)t.regs[f*t.width+c]=b[r.p+size_t(c)*t.info.frames+f];}
    else std::copy_n(b.data()+r.p,n,t.regs.data());
    if(t.tracker)for(size_t i=0;i<n;i+=4){
        if((t.regs[i+2]||t.regs[i+3])&&t.regs[i]!=255&&t.regs[i]>=t.trackerSamples.size())return false;
    }
    if(t.info.loopFrame>=t.info.frames)t.info.loopFrame=0;
    return true;
}
bool parse(const std::vector<uint8_t>& b,Tune& t){
    try {
        if(b.size()>maxBytes)return false;
        if(b.size()>=7&&b[2]=='-'&&b[3]=='l'&&b[4]=='h'&&b[6]=='-'){
            std::vector<tfmx_lha::Entry> members;std::string error;
            if(!tfmx_lha::extract(b,members,error))return false;
            for(auto& m:members){Tune candidate;if(parseRaw(m.bytes,candidate)){t=std::move(candidate);return true;}}
            return false;
        }
        return parseRaw(b,t);
    } catch(const std::exception&){return false;}
}
bool readFile(const std::wstring& path,std::vector<uint8_t>& b){
    std::ifstream f(std::filesystem::path(path),std::ios::binary|std::ios::ate);
    if(!f)return false;auto n=f.tellg();if(n<=0||n>std::streamoff(maxBytes))return false;
    b.resize(size_t(n));f.seekg(0);return bool(f.read(reinterpret_cast<char*>(b.data()),n));
}
int16_t mixSample(const Tune& t, double seconds, size_t& block){
    while(block<t.mix.size()&&seconds>=t.mix[block].endSeconds)++block;
    if(block==t.mix.size())return 0;
    const auto& m=t.mix[block];
    const double begin=block?t.mix[block-1].endSeconds:0;
    const double pos=std::fmod(std::max(0.0,seconds-begin)*m.rate,double(m.length));
    const uint32_t i=std::min(uint32_t(pos),m.length-1);
    auto sample=[&](uint32_t offset){
        const uint64_t at=uint64_t(m.start)+offset;
        if(at>=t.samples.size())return 0;
        const int value=t.samples[size_t(at)];return (value<128?value:value-256)*256;
    };
    const int a=sample(i),b=sample(std::min(i+1,m.length-1));
    return int16_t(std::lround(a+(b-a)*(pos-i)));
}
constexpr int dividers[]={0,4,10,16,50,64,100,200};
void drum(Tune& t,CYm2149Ex& chip,int v,unsigned n,unsigned freq){
    if(n<t.drums.size()&&!t.drums[n].empty()&&freq)chip.drumStart(v,t.drums[n].data(),uint32_t(t.drums[n].size()),int(freq));
}
void frame(Tune& t,CYm2149Ex& chip,unsigned f){
    const auto* p=t.regs.data()+size_t(f)*t.width;
    for(int i=0;i<=10;++i)chip.writeRegister(i,p[i]);
    for(int v=0;v<3;++v)chip.sidStop(v);chip.syncBuzzerStop();
    if(t.version==2){
        if(p[13]!=255){chip.writeRegister(11,p[11]);chip.writeRegister(12,0);chip.writeRegister(13,10);}
        unsigned n=p[10]&127;
        if((p[10]&128)&&n<40&&p[12]){chip.writeRegister(7,chip.readRegister(7)|0x24);chip.drumStart(2,sampleAdress[n],uint32_t(sampleLen[n]),614400/p[12]);}
        return;
    }
    chip.writeRegister(11,p[11]);chip.writeRegister(12,p[12]);if(p[13]!=255)chip.writeRegister(13,p[13]);
    if(t.version==4){
        int v=((p[1]>>4)&3)-1;unsigned d=dividers[p[6]>>5]*p[14];
        if(v>=0&&d)chip.sidStart(v,2457600/d,p[5]>>4,(p[1]&64)!=0);
        v=((p[3]>>4)&3)-1;d=dividers[p[8]>>5]*p[15];if(v>=0&&d)drum(t,chip,v,p[8+v]&31,2457600/d);
    } else if(t.version==5){
        int v=((p[1]>>4)&3)-1;unsigned d=dividers[p[6]>>5]*p[14];if(v>=0&&d)chip.sidStart(v,2457600/d,p[8+v]&15);
        v=((p[3]>>4)&3)-1;d=dividers[p[8]>>5]*p[15];if(v>=0&&d)drum(t,chip,v,p[8+v]&31,2457600/d);
    } else if(t.version==6){
        for(int k=0;k<2;++k){unsigned code=p[k?3:1]&0xf0;int v=int((code&0x30)>>4)-1;unsigned d=dividers[p[k?8:6]>>5]*p[k?15:14];if(v<0||!d)continue;unsigned hz=2457600/d;
            switch(code&0xc0){case 0:chip.sidStart(v,hz,p[8+v]&15);break;case 0x40:drum(t,chip,v,p[8+v]&31,hz);break;case 0x80:chip.sidSinStart(v,hz,p[8+v]&15);break;case 0xc0:chip.syncBuzzerStart(hz,p[8+v]&15);break;}
        }
    }
}
// YMT1/2 sample tracker, derived from the supplied StSound YmMusic.cpp
// ymTrackerPlayer/ymTrackerVoiceAdd. Fixed-point position avoids overflow,
// loops are bounded even for large frequency shifts, and playback is timed
// by the actual file's frame rate rather than the original fixed 50 Hz.
struct TrackerVoice { const TrackerSample* sample=nullptr; uint64_t pos=0,step=0; unsigned volume=0; bool loop=false,running=false; };
using TrackerVoices=std::array<TrackerVoice,8>;
void trackerFrame(const Tune& t,TrackerVoices& voices,unsigned f,unsigned rate){
    const auto* p=t.regs.data()+size_t(f)*t.width;
    for(unsigned c=0;c<t.info.channels;++c,p+=4){
        auto& v=voices[c];unsigned hz=(unsigned(p[2])<<8)|p[3];
        if(!hz){v.running=false;continue;}
        v.step=(uint64_t(hz)<< (16+t.freqShift))/rate;v.volume=p[1]&63;v.loop=(p[1]&64)!=0;
        if(p[0]!=255){v.sample=&t.trackerSamples[p[0]];v.pos=0;v.running=!v.sample->bytes.empty();}
    }
}
void trackerSample(const Tune& t,TrackerVoices& voices,int16_t* lr,int16_t* scopes){
    int mid=0,side=0,lanes[4]{};const unsigned ch=t.info.channels;
    for(unsigned c=0;c<ch;++c){auto& v=voices[c];if(!v.running)continue;
        const auto& b=v.sample->bytes;const uint64_t end=uint64_t(b.size())<<16,rep=uint64_t(v.sample->repeat)<<16;
        if(v.pos>=end){v.running=false;continue;}
        const size_t i=size_t(v.pos>>16);const int a=int(b[i])-128;
        const size_t next=i+1<b.size()?i+1:(v.loop&&rep?b.size()-v.sample->repeat:i);
        const int delta=int(b[next])-128-a;
        const int interp=a*65536+delta*int(v.pos&65535);
        const int value=int(int64_t(interp)*(256/ch)*v.volume/(64*65536));
        mid+=value;if(ch>1)side+=(c%2? -value:value);
        lanes[ch<=4?c:c*4/ch]+=value;
        v.pos+=v.step;if(v.pos>=end){if(v.loop&&rep)v.pos=end-rep+(v.pos-end)%rep;else v.running=false;}
    }
    // Keep the original normalized mono sum; limit stereo difference to
    // the available headroom. The common stereo/mono control still applies.
    mid=std::clamp(mid,-32768,32767);const int headroom=std::min(32767-mid,mid+32768);
    side=std::clamp(side,-headroom,headroom);lr[0]=int16_t(mid+side);lr[1]=int16_t(mid-side);
    for(unsigned c=0;c<4;++c)scopes[c]=int16_t(std::clamp(lanes[c],-32768,32767));
}

}
bool ReadYmInfoMemory(const std::vector<uint8_t>& bytes,YmTrackInfo& info){Tune t;if(!parse(bytes,t))return false;info=std::move(t.info);return true;}
bool ReadYmInfo(const std::wstring& path,YmTrackInfo& info){std::vector<uint8_t> b;return readFile(path,b)&&ReadYmInfoMemory(b,info);}
bool PlayYmMemory(const std::vector<uint8_t>& bytes,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& totalFrames){
    Tune t;if(!parse(bytes,t)){error=L"YM-Datei ungueltig oder nicht unterstuetzt.";return false;}
    auto settings=audio.Settings();if(!settings.Valid()||cancel.load())return false;
    const bool digi=!t.mix.empty();
    const uint64_t length=digi?uint64_t(std::ceil(t.info.DurationSeconds()*settings.sampleRate)):
        (uint64_t(t.info.frames)*settings.sampleRate+t.info.frameRate-1)/t.info.frameRate;
    totalFrames.store(length,std::memory_order_release);if(!audio.Open(error))return false;
    std::unique_ptr<CYm2149Ex> chip;
    if(!digi&&!t.tracker)chip=std::make_unique<CYm2149Ex>(t.info.clock,1,settings.MixerRate());
    ConfigurableDownsampler fir(settings,true);if(settings.resampler)fir.SetOutputFade(settings.sampleRate/50,length);size_t mixBlock=0;TrackerVoices trackerVoices{};
    constexpr unsigned block=1024;std::vector<int16_t> high(block*settings.oversampling*2),scopes(block*4);std::vector<float> pcm(block*2);
    uint64_t done=0,highPos=0;uint32_t active=UINT32_MAX;
    while(done<length&&!cancel.load()){
        unsigned n=unsigned(std::min<uint64_t>(block,length-done));
        for(unsigned i=0;i<n;++i){int sums[4]{};for(unsigned k=0;k<settings.oversampling;++k,++highPos){
            uint32_t f=uint32_t(highPos*t.info.frameRate/settings.MixerRate());int16_t v[4]{};auto* lr=&high[2*(i*settings.oversampling+k)];
            if(digi){v[0]=mixSample(t,double(highPos)/settings.MixerRate(),mixBlock);lr[0]=lr[1]=v[0];}
            else if(f>=t.info.frames){lr[0]=lr[1]=0;}else if(t.tracker){if(f!=active){trackerFrame(t,trackerVoices,f,settings.MixerRate());active=f;}trackerSample(t,trackerVoices,lr,v);}else{if(f!=active){frame(t,*chip,f);active=f;}chip->stereoSample(lr,v);}
            for(int c=0;c<4;++c)sums[c]+=v[c];
        }for(int c=0;c<4;++c)scopes[4*i+c]=int16_t(sums[c]/int(settings.oversampling));}
        if(cancel.load())return false;
        if(fir.Process(high.data(),n*settings.oversampling,pcm.data())!=n){error=L"YM-Downsampling fehlgeschlagen.";return false;}
        const uint64_t fade=settings.sampleRate/50;
        for(unsigned i=0;i<n;++i){uint64_t at=done+i;uint64_t edge=std::min(at,length-1-at);if(!settings.resampler&&edge<fade){const float gain=float(edge)/float(fade);pcm[2*i]*=gain;pcm[2*i+1]*=gain;}}
        audio.WriteChannelSamples(scopes.data(),n,std::min(t.info.channels,4u));if(!audio.WriteFloat(pcm.data(),n)){error=audio.LastError();return false;}done+=n;
    }
    if(cancel.load())return false;return audio.Drain();
}
bool PlayYm(const std::wstring& path,std::atomic_bool& cancel,WaveOutSink& audio,std::wstring& error,std::atomic<uint64_t>& totalFrames){std::vector<uint8_t> b;if(!readFile(path,b)){error=L"YM-Datei konnte nicht gelesen werden.";return false;}return PlayYmMemory(b,cancel,audio,error,totalFrames);}

bool PrepareAtariYm(const std::vector<uint8_t>& bytes, std::vector<uint8_t>& raw, YmTrackInfo& info){
    auto check=[&](const std::vector<uint8_t>& b){
        Tune t; if(!parseRaw(b,t)||t.drums.size()>128||t.trackerSamples.size()>255) return false;
        // Native AtariAudio validates up to 128 drums or 255 tracker samples; empty samples are ignored.
        raw=b; info=t.info;
        // Native MIX1 renderer must never read beyond its sample bank. StSound's
        // validated historical three-byte tolerance is implemented with silence.
        if(!t.mix.empty()) {
            Reader rd{b,12};unsigned flags=rd.u32(), bank=rd.u32(), blocks=rd.u32();
            rd.skip(size_t(blocks)*12);rd.text();rd.text();rd.text();rd.skip(bank);
            raw.resize(rd.p);raw.insert(raw.end(),3,(flags&1)?0:128);
        }
        return true;
    };
    try { if(bytes.size()>maxBytes) return false;
        if(bytes.size()>=7&&bytes[2]=='-'&&bytes[3]=='l'&&bytes[4]=='h'&&bytes[6]=='-'){
            std::vector<tfmx_lha::Entry> members;std::string err;
            if(!tfmx_lha::extract(bytes,members,err)) return false;
            for(auto& m:members) if(check(m.bytes)) return true;
            return false;
        } return check(bytes);
    } catch(...) { return false; }
}
