#pragma once
#include "tracker_codec.h"
#include <algorithm>
#include <array>
#include <optional>
#include <cwctype>
#include <string>

// Keep this list conservative: it describes the decoders compiled into THIS
// build, not all formats that full libopenmpt / upstream UADE can support.
enum class TrackFormatFamily { Mod, S3m, Xm, ExtraTracker, Amiga, Sid, Other, Ym, Sndh, Gme, Vgm, VgmShared, Asap, AsapShared, MikMod, Sc68 };

inline std::wstring CodecLower(std::wstring text) {
    for (wchar_t& c : text) c = static_cast<wchar_t>(std::towlower(c));
    return text;
}
inline std::wstring CodecExtension(const std::wstring& path) {
    const auto slash = path.find_last_of(L"/\\");
    const auto dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot <= slash)) return {};
    return CodecLower(path.substr(dot));
}
// Generated from third_party/uade/resources/eagleplayer.conf (embedded by
// uaderesgen). Keep the exact case-folded list in sync with that resource.
inline constexpr const wchar_t* kUadeFormatTags[] = {
    L"!pm!", L"40a", L"40b", L"41a", L"4v", L"50a", L"60a", L"61a", L"aam", L"abk", L"ac1", L"ac1d",
    L"adpcm", L"adsc", L"agi", L"ahx", L"alp", L"amc", L"aon", L"aon4", L"aon8", L"aps", L"arp", L"ash",
    L"ast", L"aval", L"avp", L"bd", L"bds", L"bfc", L"bp", L"bp3", L"bsi", L"bss", L"bye", L"chan", L"cin",
    L"cm", L"core", L"cp", L"cplx", L"crb", L"cus", L"cust", L"custom", L"dat", L"db", L"dh", L"di", L"digi",
    L"dl", L"dl_deli", L"dlm1", L"dlm2", L"dln", L"dm", L"dm1", L"dm2", L"dmu", L"dmu2", L"dns", L"doda",
    L"dp", L"dsc", L"dsr", L"dss", L"dum", L"dw", L"dwold", L"dz", L"dzp", L"ea", L"emod", L"ems", L"emsv6",
    L"eu", L"ex", L"fc", L"fc-bsi", L"fc-m", L"fc13", L"fc14", L"fc3", L"fc4", L"fcm", L"fp", L"fred", L"ft",
    L"ftm", L"fuz", L"fuzz", L"fw", L"glue", L"gm", L"gmc", L"gray", L"gv", L"hd", L"hip", L"hip7", L"hipc",
    L"hmc", L"hn", L"hot", L"hrt", L"hrt!", L"hst", L"ice", L"ims", L"is", L"is20", L"ism", L"it1", L"jam",
    L"jb", L"jc", L"jcb", L"jcbo", L"jd", L"jmf", L"jo", L"jp", L"jpn", L"jpnd", L"jpo", L"jpold", L"js",
    L"jt", L"kef", L"kef7", L"kh", L"kim", L"kris", L"krs", L"ksm", L"lax", L"lion", L"lme", L"ma", L"max",
    L"mc", L"mcmd", L"mcmd_org", L"mco", L"mcr", L"md", L"mdat", L"mdst", L"med", L"mexxmp", L"mfp", L"mg",
    L"midi", L"mii", L"mk2", L"mkii", L"mkiio", L"ml", L"mm4", L"mm8", L"mmd0", L"mmd1", L"mmd2", L"mmd3",
    L"mmdc", L"mms", L"mod", L"mod15", L"mod15_mst", L"mod15_st-iv", L"mod15_ust", L"mod3", L"mod_adsc4",
    L"mod_comp", L"mod_doc", L"mod_flt4", L"mod_ntk", L"mod_ntk1", L"mod_ntk2", L"mod_ntkamp", L"mok",
    L"mon", L"mon_old", L"mosh", L"mpro", L"mso", L"mth", L"mtp2", L"mug", L"mug2", L"mus", L"mw",
    L"noisepacker2", L"noisepacker3", L"np", L"np1", L"np2", L"np3", L"npp", L"nr", L"nru", L"ntp", L"ntpk",
    L"octamed", L"okt", L"okta", L"oldw", L"one", L"osp", L"oss", L"p10", L"p21", L"p30", L"p40a", L"p40b",
    L"p41a", L"p4x", L"p50a", L"p5a", L"p5x", L"p60", L"p60a", L"p61", L"p61a", L"p6x", L"pap", L"pat",
    L"pha", L"pin", L"pm", L"pm0", L"pm01", L"pm1", L"pm10c", L"pm18a", L"pm2", L"pm20", L"pm4", L"pm40",
    L"pmz", L"pn", L"polk", L"powt", L"pp10", L"pp20", L"pp21", L"pp30", L"ppk", L"pr1", L"pr2", L"prom",
    L"prt", L"pru", L"pru1", L"pru2", L"prun", L"prun1", L"prun2", L"ps", L"psa", L"psf", L"pt", L"ptm",
    L"puma", L"pvp", L"pwr", L"pyg", L"pygm", L"pygmy", L"qc", L"qpa", L"qts", L"rh", L"rho", L"riff", L"rj",
    L"rjp", L"rk", L"rkb", L"s-c", L"s7g", L"sa", L"sa-p", L"sa_old", L"sas", L"sb", L"sc", L"scn", L"scr",
    L"sct", L"scumm", L"sdata", L"sdc", L"sdr", L"sfx", L"sfx13", L"sfx20", L"sg", L"sid", L"sid1", L"sid2",
    L"sj", L"sjs", L"skt", L"skyt", L"sm", L"sm1", L"sm2", L"sm3", L"smn", L"smod", L"smpro", L"smus",
    L"sndmon", L"sng", L"snk", L"snt", L"snt!", L"snx", L"soc", L"sog", L"sonic", L"spl", L"sqt", L"ss",
    L"st", L"st2", L"st26", L"st30", L"star", L"stpk", L"sun", L"syn", L"synmod", L"tcb", L"tf", L"tfhd1.5",
    L"tfhd7v", L"tfhdpro", L"tfmx", L"tfmx1.5", L"tfmx7v", L"tfmxpro", L"thm", L"thn", L"thx", L"tiny",
    L"tits", L"tme", L"tmk", L"tp", L"tp1", L"tp2", L"tp3", L"tpu", L"trc", L"tro", L"tron", L"tronic",
    L"tw", L"two", L"uds", L"ufo", L"un2", L"unic", L"unic2", L"vss", L"wb", L"wn", L"xan", L"xann", L"ym",
    L"ymst", L"zen", L"zm",
};
// Historical player hints and virtual aliases absent from the UADE map.
inline constexpr const wchar_t* kUadeExtraTags[] = {
    L"hp", L"hpc", L"smod", L"tfm", L"tfx"
};
inline std::wstring CodecBasename(const std::wstring& path) {
    const auto slash = path.find_last_of(L"/\\");
    return path.substr(slash == std::wstring::npos ? 0 : slash + 1);
}
inline std::wstring UadeNameTag(const std::wstring& path) {
    const auto base = CodecLower(CodecBasename(path));
    const auto first = base.find(L'.'), last = base.rfind(L'.');
    if (first == std::wstring::npos || first == 0 || last + 1 == base.size()) return {};
    const auto known = [](const std::wstring& t) {
        for (const auto* tag : kUadeFormatTags) if (t == tag) return true;
        for (const auto* tag : kUadeExtraTags) if (t == tag) return true;
        return false;
    };
    const auto prefix = base.substr(0, first);
    const auto suffix = base.substr(last + 1);
    if (known(prefix)) return prefix;
    if (known(suffix)) return suffix;
    // A few configuration tags themselves contain a dot (TFMX1.5).
    for (const auto* raw : kUadeFormatTags) {
        const std::wstring tag(raw);
        if (tag.find(L'.') == std::wstring::npos) continue;
        if (base.rfind(tag + L".", 0) == 0 ||
            (base.size() > tag.size() &&
             base.compare(base.size() - tag.size() - 1, tag.size() + 1, L"." + tag) == 0)) return tag;
    }
    return {};
}
// Native StSound names. YM is shared with UADE's unrelated YMST replayer;
// format selection still requires a successful content probe.
inline bool YmNameCandidate(const std::wstring& path) {
    if (CodecExtension(path)==L".ym" || UadeNameTag(path)==L"ym") return true;
    const auto base=CodecLower(CodecBasename(path));
    const auto ext=CodecExtension(base);
    for (const auto* tag : {L"ym4", L"ymt1", L"ymt2", L"ymt"}) {
        const std::wstring name(tag);
        if (ext==L"."+name || base.rfind(name+L".",0)==0) return true;
    }
    return false;
}
inline bool SndhNameCandidate(const std::wstring& path) {
    const auto e=CodecExtension(path); return e==L".sndh" || e==L".snd";
}
inline bool Sc68NameCandidate(const std::wstring& path) {
    const auto e=CodecExtension(path);const auto base=CodecLower(CodecBasename(path));
    return SndhNameCandidate(path)||e==L".sc68"||e==L".ice"||
        (base.size()>8&&base.compare(base.size()-8,8,L".sc68.gz")==0)||
        (base.size()>8&&base.compare(base.size()-8,8,L".sndh.gz")==0)||
        (base.size()>7&&base.compare(base.size()-7,7,L".snd.gz")==0);
}
inline constexpr const wchar_t* kGmeTags[]={L"ay",L"gbs",L"gym",L"hes",L"kss",L"nsf",L"nsfe",L"sap",L"spc",L"vgm",L"vgz"};
inline constexpr const wchar_t* kVgmTags[]={L"vgm",L"vgz",L"gym",L"s98",L"dro"};
inline constexpr const wchar_t* kAsapTags[]={L"sap",L"cmc",L"cm3",L"cmr",L"cms",L"dmc",L"dlt",L"mpt",L"mpd",L"md1",L"md2",L"d15",L"d8",L"rmt",L"tmc",L"tm8",L"tm2",L"fc"};
inline bool AsapNameCandidate(const std::wstring& path){const auto ext=CodecExtension(path);for(auto tag:kAsapTags)if(ext==std::wstring(L".")+tag)return true;return false;}
inline bool AsapModulePairName(const std::wstring& path){auto e=CodecExtension(path);return e==L".md1"||e==L".md2";}
inline bool AsapSampleName(const std::wstring& path){auto e=CodecExtension(path);return e==L".d15"||e==L".d8";}
inline bool VgmNameCandidate(const std::wstring& path) {const auto ext=CodecExtension(path);for(auto tag:kVgmTags)if(ext==std::wstring(L".")+tag)return true;return false;}
inline bool GmeNameCandidate(const std::wstring& path) {
    const auto ext=CodecExtension(path);for(auto tag:kGmeTags)if(ext==std::wstring(L".")+tag)return true;return false;
}
inline bool IsSampleCompanionName(const std::wstring& path) {
    return CodecLower(CodecBasename(path)).rfind(L"smpl.", 0) == 0;
}
inline bool ExtraTrackerName(const std::wstring& path) { const auto ext=CodecExtension(path); return ext==L".it" || ext==L".stm" || ext==L".mtm" || ext==L".669"; }
inline constexpr const wchar_t* kMikModOnlyTags[]={L"amf",L"asy",L"dsm",L"far",L"gdm",L"imf",L"stx",L"ult",L"umx",L"uni",L"apun"};
inline bool MikModOnlyName(const std::wstring& path){const auto e=CodecExtension(path);for(auto t:kMikModOnlyTags)if(e==std::wstring(L".")+t)return true;return false;}
// Extended OpenMPT candidates are validated by the actual loader, not just the name.
inline bool OpenMPTExtraNameCandidate(const std::wstring& path) {
    const auto e=CodecExtension(path); const auto tag=UadeNameTag(path);
    return (MikModOnlyName(path) && e!=L".uni" && e!=L".apun") || e==L".med" || e==L".okt" || tag==L"med" || tag==L"octamed" || tag==L"okt" || tag==L"mmd0" || tag==L"mmd1" || tag==L"mmd2";
}
inline bool MikModNameCandidate(const std::wstring& path){const auto e=CodecExtension(path);const auto tag=UadeNameTag(path);return MikModOnlyName(path)||ExtraTrackerName(path)||e==L".mod"||e==L".s3m"||e==L".xm"||e==L".med"||e==L".okt"||tag==L"med"||tag==L"octamed"||tag==L"okt";}
inline bool UadeCanTry(const std::wstring& path, bool tfmxTune = false) {
    if (tfmxTune) return true;
    if (IsSampleCompanionName(path) || ExtraTrackerName(path)) return false;
    const auto ext = CodecExtension(path);
    // Existing tracker/SID families have priority over ambiguous UADE names
    // (the UADE map also contains DAT for Paul Robotham).
    if (ext == L".s3m" || ext == L".xm" || ext == L".sid" || ext == L".dat" ||
        ext == L".inf" || ext == L".info" || ext == L".zip" || ext == L".lha" || ext == L".lzh") return false;
    return !UadeNameTag(path).empty();
}
inline bool MusicNameCandidate(const std::wstring& path) {
    if (IsSampleCompanionName(path)) return false;
    const auto ext = CodecExtension(path);
    return MikModOnlyName(path) || ExtraTrackerName(path) || ext == L".mod" || ext == L".s3m" || ext == L".xm" ||
           ext == L".sid" || ext == L".dat" || AsapNameCandidate(path) || GmeNameCandidate(path) || VgmNameCandidate(path) || Sc68NameCandidate(path) || YmNameCandidate(path) || UadeCanTry(path);
}
inline bool ArchiveMemberCandidate(const std::wstring& path) {
    const auto ext = CodecExtension(path);
    return MusicNameCandidate(path) || IsSampleCompanionName(path) ||
           ext == L".inf" || ext == L".info";
}
inline bool ArchiveMemberCandidateBytes(const std::string& name, void*) {
    std::wstring hint;
    for (unsigned char c : name) hint.push_back(static_cast<wchar_t>(c));
    return ArchiveMemberCandidate(hint);
}
inline std::wstring MusicDialogFilter() {
    std::wstring patterns = L"*.zip;*.lha;*.lzh;*.mod;*.s3m;*.xm;*.it;*.stm;*.mtm;*.669;*.sid;*.dat;*.sndh;*.snd;*.sc68;*.sc68.gz;*.sndh.gz;*.snd.gz;*.ice";
    const auto append = [&](const wchar_t* tag) {
        patterns += L";*."; patterns += tag;
        patterns += L";"; patterns += tag; patterns += L".*";
    };
    for (const auto* tag : kUadeFormatTags) append(tag);
    for (const auto* tag : kGmeTags) { patterns += L";*."; patterns += tag; }
    patterns += L";*.s98;*.dro";
    for (const auto* tag : kAsapTags) { patterns += L";*."; patterns += tag; }
    for (const auto* tag : kMikModOnlyTags) { patterns += L";*."; patterns += tag; }
    for (const auto* tag : kUadeExtraTags) append(tag);
    for (const auto* tag : {L"ym4", L"ymt1", L"ymt2", L"ymt"}) append(tag);
    std::wstring filter = L"Musik / ZIP / LHA";
    filter += L'\0'; filter += patterns; filter += L'\0';
    filter += L"Alle Dateien (*.*)"; filter += L'\0'; filter += L"*.*";
    filter += L'\0'; filter += L'\0';
    return filter;
}
// Alternate names are used only inside the UADE RAM VFS. Original filenames
// and the native decoder's duration probe remain untouched.
inline std::wstring UadeAliasTag(const std::wstring& path) {
    const auto tag = UadeNameTag(path);
    if (tag == L"hpc") return L"hipc";
    if (tag == L"soc" || tag == L"sog") return L"hst";
    return {};
}
inline std::wstring UadeAliasName(const std::wstring& path) {
    const auto tag = UadeAliasTag(path);
    if (tag.empty()) return {};
    const auto base = CodecBasename(path);
    const auto first = base.find(L'.');
    if (CodecLower(base.substr(0, first)) == UadeNameTag(path))
        return tag + base.substr(first);
    return base.substr(0, base.rfind(L'.') + 1) + tag;
}
inline TrackFormatFamily ClassifyTrackCodec(const std::wstring& path, bool amiga) {
    const auto ext = CodecExtension(path);
    if (ext == L".sid" || ext == L".dat") return TrackFormatFamily::Sid;
    if (ext == L".mod") return TrackFormatFamily::Mod;
    if (ext == L".s3m") return TrackFormatFamily::S3m;
    if (ext == L".xm") return TrackFormatFamily::Xm;
    if (ExtraTrackerName(path)) return TrackFormatFamily::ExtraTracker;
    if (MikModOnlyName(path)) return TrackFormatFamily::MikMod;
    if (amiga) return TrackFormatFamily::Amiga;
    return TrackFormatFamily::Other;
}
inline bool CodecAvailable(TrackFormatFamily family, TrackerCodec codec, bool uadeCandidate) {
    switch (codec) {
    case TrackerCodec::Sc68: return family == TrackFormatFamily::Sc68 || family == TrackFormatFamily::Sndh;
    case TrackerCodec::MikMod: return family == TrackFormatFamily::MikMod;
    case TrackerCodec::Asap: return family == TrackFormatFamily::Asap || family == TrackFormatFamily::AsapShared;
    case TrackerCodec::Vgm: return family == TrackFormatFamily::Vgm || family == TrackFormatFamily::VgmShared;
    case TrackerCodec::Gme: return family == TrackFormatFamily::Gme || family == TrackFormatFamily::VgmShared || family == TrackFormatFamily::AsapShared;
    case TrackerCodec::Nsp: return family == TrackFormatFamily::Mod || family == TrackFormatFamily::S3m;
    case TrackerCodec::OpenMPT: return family == TrackFormatFamily::Mod || family == TrackFormatFamily::S3m || family == TrackFormatFamily::Xm || family == TrackFormatFamily::ExtraTracker;
    case TrackerCodec::Uade: return uadeCandidate && (family == TrackFormatFamily::Mod ||
                                                       family == TrackFormatFamily::Amiga ||
                                                       family == TrackFormatFamily::Other);
    case TrackerCodec::AtariAudio: return family == TrackFormatFamily::Sndh || family == TrackFormatFamily::Ym;
    case TrackerCodec::SidplayFP: return false; // needs a successful PSID/RSID content probe
    case TrackerCodec::Frodo:
    case TrackerCodec::FastSID:
    case TrackerCodec::ReSID: return family == TrackFormatFamily::Sid;
    case TrackerCodec::Native: return family == TrackFormatFamily::Amiga || family == TrackFormatFamily::Sid || family == TrackFormatFamily::Ym;
    }
    return false;
}
// Fixed *per-song* automatic priority: NSP > reduced OpenMPT > native FC/Amiga
// (also the SID engine) > UADE. This does not turn a disabled button on.
inline TrackerCodec DefaultTrackCodec(TrackFormatFamily family, bool uadeCandidate) {
    for (TrackerCodec codec : {TrackerCodec::Nsp, TrackerCodec::OpenMPT,
                               TrackerCodec::Native, TrackerCodec::Uade, TrackerCodec::AtariAudio, TrackerCodec::Vgm, TrackerCodec::Asap, TrackerCodec::Gme, TrackerCodec::MikMod, TrackerCodec::Sc68}) {
        if (CodecAvailable(family, codec, uadeCandidate)) return codec;
    }
    return TrackerCodec::Native; // unknown file: old decoder reports the error
}
inline TrackerCodec ResolvedTrackCodec(TrackFormatFamily family, TrackerCodec manual,
                                      bool manualSelected, bool uadeCandidate) {
    return manualSelected && CodecAvailable(family, manual, uadeCandidate)
        ? manual : DefaultTrackCodec(family, uadeCandidate);
}

// SID routing is content-based: legacy two-file DAT, classic PSID, and
// modern PSID/RSID do not have the same set of compatible engines.
inline bool SidCodecAvailable(TrackerCodec codec, bool legacy, bool modern) {
    if (codec == TrackerCodec::SidplayFP) return modern;
    return legacy && (codec == TrackerCodec::Native || codec == TrackerCodec::ReSID || codec == TrackerCodec::FastSID || codec == TrackerCodec::Frodo);
}
inline TrackerCodec ResolveSidCodec(TrackerCodec preferred, bool manual, bool legacy, bool modern) {
    if (manual && SidCodecAvailable(preferred, legacy, modern)) return preferred;
    return !legacy && modern ? TrackerCodec::SidplayFP : TrackerCodec::Native;
}
inline TrackerCodec GearCodecSlot(size_t slot, bool sid, bool atari=false) {
    constexpr TrackerCodec slots[] = {TrackerCodec::Nsp, TrackerCodec::OpenMPT, TrackerCodec::Uade,
        TrackerCodec::Native, TrackerCodec::ReSID, TrackerCodec::FastSID};
    if (sid && slot==1) return TrackerCodec::Frodo;
    return slot==0 && atari ? TrackerCodec::AtariAudio : sid && slot == 0 ? TrackerCodec::SidplayFP : slots[slot];
}

// UI-thread retry state, independent of the persistent manual preference.
// The first attempt is always the existing resolved codec; these priorities
// only order the remaining compatible candidates after a playback failure.
class CodecAttempts {
    static constexpr std::array<TrackerCodec, 14> order_{{
        TrackerCodec::Nsp, TrackerCodec::OpenMPT, TrackerCodec::Native,
        TrackerCodec::Uade, TrackerCodec::ReSID, TrackerCodec::FastSID,
        TrackerCodec::SidplayFP, TrackerCodec::AtariAudio, TrackerCodec::Vgm,
        TrackerCodec::Asap, TrackerCodec::Gme, TrackerCodec::MikMod, TrackerCodec::Sc68, TrackerCodec::Frodo
    }};
    std::array<bool, order_.size()> tried_{};
public:
    void Reset() noexcept { tried_.fill(false); }
    void Mark(TrackerCodec codec) noexcept {
        for (size_t i=0; i<order_.size(); ++i)
            if (order_[i]==codec) tried_[i]=true;
    }
    template<class Available>
    std::optional<TrackerCodec> Next(Available available) const {
        for (size_t i=0; i<order_.size(); ++i)
            if (!tried_[i] && available(order_[i])) return order_[i];
        return std::nullopt;
    }
};
