#include "../src/codec_support.h"
#include <cassert>
int main() {
    // The default order is NSP > OpenMPT > internal FC/Amiga > UADE.
    const auto mod = ClassifyTrackCodec(L"example.mod", false);
    assert(mod == TrackFormatFamily::Mod);
    assert(CodecAvailable(mod, TrackerCodec::Nsp, true));
    assert(CodecAvailable(mod, TrackerCodec::OpenMPT, true));
    assert(!CodecAvailable(mod, TrackerCodec::Native, true));
    assert(CodecAvailable(mod, TrackerCodec::Uade, true));
    assert(DefaultTrackCodec(mod, true) == TrackerCodec::Nsp);
    assert(ResolvedTrackCodec(mod, TrackerCodec::Uade, true, true) == TrackerCodec::Uade);
    assert(ResolvedTrackCodec(mod, TrackerCodec::Uade, false, true) == TrackerCodec::Nsp);
    const auto s3m = ClassifyTrackCodec(L"example.s3m", false);
    assert(DefaultTrackCodec(s3m, false) == TrackerCodec::Nsp);
    assert(!CodecAvailable(s3m, TrackerCodec::Uade, true));
    assert(!CodecAvailable(s3m, TrackerCodec::Native, true));
    assert(CodecAvailable(s3m, TrackerCodec::OpenMPT, false));
    const auto xm = ClassifyTrackCodec(L"example.xm", false);
    assert(DefaultTrackCodec(xm, false) == TrackerCodec::OpenMPT);
    assert(!CodecAvailable(xm, TrackerCodec::Nsp, false));
    const auto fc = ClassifyTrackCodec(L"example.fc3", true);
    assert(fc == TrackFormatFamily::Amiga);
    assert(UadeCanTry(L"example.fc3"));
    assert(CodecAvailable(fc, TrackerCodec::Native, true));
    assert(CodecAvailable(fc, TrackerCodec::Uade, true));
    assert(!CodecAvailable(fc, TrackerCodec::OpenMPT, true));
    assert(DefaultTrackCodec(fc, true) == TrackerCodec::Native);
    assert(ResolvedTrackCodec(fc, TrackerCodec::Uade, true, true) == TrackerCodec::Uade);
    assert(ResolvedTrackCodec(fc, TrackerCodec::Uade, false, true) == TrackerCodec::Native);
    const auto sid = ClassifyTrackCodec(L"WIZBALL.DAT", false);
    assert(DefaultTrackCodec(sid, false) == TrackerCodec::Native);
    assert(!CodecAvailable(sid, TrackerCodec::Uade, false));
    const auto amiga = ClassifyTrackCodec(L"foo.hip", true);
    assert(DefaultTrackCodec(amiga, true) == TrackerCodec::Native);
    assert(UadeCanTry(L"{TFMX}:0|file.lha", true));
    assert(!UadeCanTry(L"song.s3m"));
    assert(!UadeCanTry(L"song.xm"));
    const auto uadeOnly = ClassifyTrackCodec(L"new.soc", false);
    assert(DefaultTrackCodec(uadeOnly, true) == TrackerCodec::Uade);
    // A manual preference survives song changes, even across a temporary
    // automatic fallback. The actual decoder remains format-dependent.
    auto preferred = TrackerCodec::OpenMPT;
    bool manualSelected = true;
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::OpenMPT);
    assert(ResolvedTrackCodec(s3m, preferred, manualSelected, false) == TrackerCodec::OpenMPT);
    assert(ResolvedTrackCodec(xm, preferred, manualSelected, false) == TrackerCodec::OpenMPT);
    assert(ResolvedTrackCodec(sid, preferred, manualSelected, false) == TrackerCodec::Native);
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::OpenMPT);
    preferred = TrackerCodec::Uade;
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::Uade);
    assert(ResolvedTrackCodec(s3m, preferred, manualSelected, false) == TrackerCodec::Nsp);
    assert(ResolvedTrackCodec(fc, preferred, manualSelected, true) == TrackerCodec::Uade);
    assert(ResolvedTrackCodec(sid, preferred, manualSelected, false) == TrackerCodec::Native);
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::Uade);
    preferred = TrackerCodec::Native;
    assert(ResolvedTrackCodec(fc, preferred, manualSelected, true) == TrackerCodec::Native);
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::Nsp);
    assert(ResolvedTrackCodec(sid, preferred, manualSelected, false) == TrackerCodec::Native);
    preferred = TrackerCodec::Nsp;
    assert(ResolvedTrackCodec(xm, preferred, manualSelected, false) == TrackerCodec::OpenMPT);
    assert(ResolvedTrackCodec(s3m, preferred, manualSelected, false) == TrackerCodec::Nsp);
    manualSelected = false;
    assert(ResolvedTrackCodec(fc, preferred, manualSelected, true) == TrackerCodec::Native);
    assert(ResolvedTrackCodec(mod, preferred, manualSelected, true) == TrackerCodec::Nsp);
    assert(CodecAvailable(sid, TrackerCodec::ReSID, false));
    assert(!CodecAvailable(mod, TrackerCodec::ReSID, true));
    assert(!CodecAvailable(amiga, TrackerCodec::ReSID, true));
    assert(ResolvedTrackCodec(sid, TrackerCodec::ReSID, true, false) == TrackerCodec::ReSID);
    assert(ResolvedTrackCodec(mod, TrackerCodec::ReSID, true, true) == TrackerCodec::Nsp);
    assert(ResolvedTrackCodec(sid, TrackerCodec::ReSID, true, false) == TrackerCodec::ReSID);
    assert(CodecAvailable(sid, TrackerCodec::FastSID, false));
    assert(!CodecAvailable(mod, TrackerCodec::FastSID, true));
    assert(!CodecAvailable(amiga, TrackerCodec::FastSID, true));
    assert(ResolvedTrackCodec(sid, TrackerCodec::FastSID, true, false) == TrackerCodec::FastSID);
    assert(ResolvedTrackCodec(mod, TrackerCodec::FastSID, true, true) == TrackerCodec::Nsp);
    assert(ResolvedTrackCodec(sid, TrackerCodec::FastSID, true, false) == TrackerCodec::FastSID);
    assert(DefaultTrackCodec(sid, false) == TrackerCodec::Native);
    assert(GearCodecSlot(0,true)==TrackerCodec::SidplayFP);
    assert(GearCodecSlot(0,false)==TrackerCodec::Nsp);
    for (unsigned slot=0;slot<6;++slot) {
        auto c=GearCodecSlot(slot,true);
        assert(SidCodecAvailable(c,false,true)==(c==TrackerCodec::SidplayFP));
    }
    assert(ResolveSidCodec(TrackerCodec::ReSID,true,false,true)==TrackerCodec::SidplayFP);
    assert(ResolveSidCodec(TrackerCodec::ReSID,true,true,true)==TrackerCodec::ReSID);
    assert(ResolveSidCodec(TrackerCodec::SidplayFP,true,true,false)==TrackerCodec::Native);
    assert(ResolveSidCodec(TrackerCodec::SidplayFP,true,true,true)==TrackerCodec::SidplayFP);
    assert(ResolveSidCodec(TrackerCodec::SidplayFP,false,true,true)==TrackerCodec::Native);
    unsigned classic=0, legacy=0;
    for(unsigned i=0;i<6;++i){classic+=SidCodecAvailable(GearCodecSlot(i,true),true,true);legacy+=SidCodecAvailable(GearCodecSlot(i,true),true,false);}
    assert(classic==4 && legacy==3);
    return 0;
}
