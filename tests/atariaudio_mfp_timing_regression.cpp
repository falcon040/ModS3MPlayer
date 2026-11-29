// SNDH hardware timing tests. Standalone YM keeps its legacy sample clock.
#include "../third_party/atariaudio/src/AtariMachine.h"
#include <cassert>
#include <iostream>
#include <cstdint>
int main(){
    // The same MFP counter state must result from different update partitions.
    for(unsigned div=1;div<=7;++div){
        Mk68901 a,b;for(auto* m:{&a,&b}){
            m->Reset(44100);m->EnableCycleTiming();m->Write8(0x1f,0);
            m->Write8(0x19,uint8_t(div));m->Write8(7,0x20);m->Write8(0x13,0x20);
        }
        const uint64_t first=a.CyclesUntilEvent();assert(first>0);
        a.AdvanceCycles(first-1);assert(!a.TakeInterrupt(0));a.AdvanceCycles(1);assert(a.TakeInterrupt(0));
        b.AdvanceCycles(first);assert(b.TakeInterrupt(0));
        assert(a.Read8(0x1f)==b.Read8(0x1f));assert(a.CyclesUntilEvent()==b.CyclesUntilEvent());
        for(int i=0;i<1000;++i)a.AdvanceCycles(97);
        b.AdvanceCycles(97000);assert(a.Read8(0x1f)==b.Read8(0x1f));assert(a.CyclesUntilEvent()==b.CyclesUntilEvent());
        assert(a.TakeInterrupt(0)==b.TakeInterrupt(0));
    }
    std::cout<<"7 prescalers: exact deadlines, zero=256 and split clock equivalence PASS\n";
    // Disabled IER does not freeze the hardware counter; IMR gates delivery,
    // not the pending latch. Enable must not restart the running prescaler.
    Mk68901 m;m.Reset(176400);m.EnableCycleTiming();m.Write8(0x1f,4);m.Write8(0x19,1);
    m.AdvanceCycles(14);assert(m.Read8(0x1f)==3);m.Write8(7,0x20);assert(m.Read8(0x1f)==3);
    m.AdvanceCycles(m.CyclesUntilEvent());assert(m.Read8(0x0b)&0x20);assert(!m.TakeInterrupt(0));
    m.Write8(0x13,0x20);assert(m.TakeInterrupt(0));
    std::cout<<"Free-running counter / IER / IMR PASS\n";
    // Real 68000 interrupt routine: addq.l #1,$2000; rte.
    // MFP timer A = 2457600/(4*100)=6144 Hz, exactly 614 IRQs in 100 ms.
    for(bool experimental:{false,true})for(unsigned rate:{88200u,96000u,176400u,192000u,352800u,384000u}){
        AtariMachine a;assert(a.Startup(rate,true,experimental));
        const uint8_t init[]={0x4e,0x75};
        const uint8_t irq[]={0x52,0xb9,0x00,0x00,0x20,0x00,0x4e,0x73};
        assert(a.Upload(init,0x10000,sizeof(init)));assert(a.Upload(irq,0x11000,sizeof(irq)));assert(a.Jsr(0x10000,1));
        a.memWrite16(0x134,1);a.memWrite16(0x136,0x1000);
        a.memWrite8(0xfffa1f,100);a.memWrite8(0xfffa07,0x20);a.memWrite8(0xfffa13,0x20);a.memWrite8(0xfffa19,1);
        for(unsigned i=0;i<rate/10;++i)a.ComputeNextSample();
        unsigned n=(a.memRead16(0x2000)<<16)|a.memRead16(0x2002);
        assert(a.Healthy()&&n==614);std::cout<<(experimental?"Experimental ":"Reference ")<<rate<<" Hz: "<<n<<" real 68000 IRQ calls PASS\n";
    }
}
