#pragma once
#include "codec_support.h"
#include "asap_codec.h"
#include "zip_memory.h"
#include "tfmx_lha.h"
#include "fc_engine.h"
#include <cstring>
#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

// Virtual names are only used for format detection and metadata. The payload
// and optional SID sidecar are owned in RAM, never extracted to disk.
struct SongEntry {
    std::wstring path;
    std::shared_ptr<const std::vector<uint8_t>> memory;
    std::shared_ptr<const std::vector<uint8_t>> sidCompanion;
    std::shared_ptr<const AsapSamples> asapSamples;
};

namespace archiveplaylist {
constexpr size_t kMaxPlaylistRam = 256ULL * 1024 * 1024;
struct Member { std::wstring name; std::vector<uint8_t> bytes; };
inline bool IsLha(const std::wstring& name) {
    const auto ext = CodecExtension(name);
    return ext == L".lha" || ext == L".lzh";
}
inline bool AcceptZipMember(const std::string& name, void*) {
    std::wstring hint;
    for (unsigned char c : name) hint.push_back(static_cast<wchar_t>(c));
    return ArchiveMemberCandidate(hint) || IsLha(hint);
}
inline std::wstring Normalize(std::wstring name) {
    for (auto& c : name) {
        if (c == L'\\') c = L'/';
        else c = static_cast<wchar_t>(std::towlower(c));
    }
    return name;
}
inline std::wstring ParentPrefix(const std::wstring& name) {
    const auto slash = name.find_last_of(L"/\\");
    return slash == std::wstring::npos ? std::wstring{} : name.substr(0, slash + 1);
}
inline bool IsSidSidecar(const std::vector<uint8_t>& b) {
    return (b.size() >= 16 && std::memcmp(b.data(), "SIDPLAY INFOFILE", 16) == 0) ||
           (b.size() >= 92 && b[0] == 0xe3 && b[1] == 0x10 && b[2] == 0 && b[3] == 1);
}
inline std::wstring LhaName(const std::string& raw) {
    // Same Latin-1 filename convention as the existing LHA reader; any
    // annotation after the first NUL is not part of the virtual filename.
    std::wstring name;
    for (unsigned char c : raw) {
        if (!c) break;
        name.push_back(c == '\\' ? L'/' : c < 32 ? L' ' : static_cast<wchar_t>(c));
    }
    return name;
}

inline void AppendMembers(std::vector<Member>& members, std::vector<SongEntry>& result,
                          size_t maxSongs, size_t& used, size_t& expansionBudget,
                          bool allowLha) {
    // Resolve companions only within this container (and the same directory).
    // This prevents identical filenames in distinct LHA archives from pairing.
    std::unordered_map<std::wstring, size_t> membersByName;
    for (size_t i = 0; i < members.size(); ++i)
        if (!members[i].name.empty()) membersByName.emplace(Normalize(members[i].name), i);

    for (auto& member : members) {
        if (result.size() >= maxSongs) break;
        const auto& name = member.name;
        if (name.empty() || name.back() == L'/' || name.back() == L'\\') continue;
        if (IsLha(name)) {
            if (!allowLha || !expansionBudget || used >= kMaxPlaylistRam) continue;
            std::vector<tfmx_lha::Entry> inner;
            std::string error;
            if (!tfmx_lha::extractBounded(member.bytes, inner, error, expansionBudget)) continue;
            std::vector<Member> tracks;
            for (auto& item : inner) {
                auto innerName = LhaName(item.name);
                if (!innerName.empty() && ArchiveMemberCandidate(innerName) &&
                    !IsLha(innerName) && !item.bytes.empty())
                    tracks.push_back({std::move(innerName), std::move(item.bytes)});
            }
            AppendMembers(tracks, result, maxSongs, used, expansionBudget, false);
            continue;
        }
        const auto filename = CodecBasename(name);
        const auto ext = CodecExtension(name);
        const auto stem = name.substr(0,name.size()-ext.size());
        if (AsapSampleName(name) && (membersByName.count(Normalize(stem+L".md1")) || (ext==L".d8" && membersByName.count(Normalize(stem+L".md2"))))) continue;
        std::shared_ptr<AsapSamples> asapSamples;
        if(AsapModulePairName(name)) {
            asapSamples=std::make_shared<AsapSamples>();
            for(auto tag:{L".d15",L".d8"}) {
                auto found=membersByName.find(Normalize(stem+tag));
                if(found!=membersByName.end() && members[found->second].bytes.size()<=12320)
                    (std::wstring(tag)==L".d15"?asapSamples->d15:asapSamples->d8)=members[found->second].bytes;
            }
        }
        if (IsSampleCompanionName(name) || ext == L".inf" || ext == L".info") continue;
        if (CodecLower(filename).rfind(L"mdat.", 0) == 0 && filename.size() > 5) {
            const auto lookup = Normalize(ParentPrefix(name) + L"smpl." + filename.substr(5));
            const auto found = membersByName.find(lookup);
            if (found != membersByName.end()) {
                auto packed = MakeTfmxPak(member.bytes, members[found->second].bytes);
                if (!packed.empty()) member.bytes = std::move(packed);
            }
        }
        if (ext == L".sid" && IsSidSidecar(member.bytes)) continue;
        std::shared_ptr<const std::vector<uint8_t>> sidCompanion;
        if (ext == L".dat") {
            const auto stem = name.substr(0, name.size() - ext.size());
            for (const auto* sideExt : {L".sid", L".inf", L".info"}) {
                const auto found = membersByName.find(Normalize(stem + sideExt));
                if (found == membersByName.end()) continue;
                const auto& candidate = members[found->second].bytes;
                if (IsSidSidecar(candidate)) {
                    sidCompanion = std::make_shared<const std::vector<uint8_t>>(candidate);
                    break;
                }
            }
        }
        const size_t songBytes = member.bytes.size() + (sidCompanion ? sidCompanion->size() : 0) + (asapSamples ? asapSamples->d15.size()+asapSamples->d8.size():0);
        if (used > kMaxPlaylistRam || songBytes > kMaxPlaylistRam - used) continue;
        used += songBytes;
        result.push_back({name, std::make_shared<const std::vector<uint8_t>>(std::move(member.bytes)),
                          std::move(sidCompanion),std::move(asapSamples)});
    }
}

// Standalone LHA: new OpenMPT formats use the RAM playback path. The
// existing virtual-track machinery continues to handle legacy formats.
inline void AppendExtraTrackerLha(const std::vector<uint8_t>& archive,
                                 std::vector<SongEntry>& result, size_t maxSongs) {
    size_t used = 0;
    for (const auto& song : result) {
        if (song.memory) used += song.memory->size();
        if (song.sidCompanion) used += song.sidCompanion->size();
        if (song.asapSamples) used+=song.asapSamples->d15.size()+song.asapSamples->d8.size();
    }
    if (result.size() >= maxSongs || used >= kMaxPlaylistRam) return;
    size_t budget = kMaxPlaylistRam - used;
    std::vector<tfmx_lha::Entry> inner;
    std::string error;
    if (!tfmx_lha::extractBounded(archive, inner, error, budget)) return;
    std::vector<Member> members;
    for (auto& item : inner) {
        auto name = LhaName(item.name);
        if ((MikModOnlyName(name) || ExtraTrackerName(name) || CodecExtension(name)==L".s3m" || CodecExtension(name)==L".xm" || (AsapNameCandidate(name) && (CodecExtension(name)!=L".fc" || (item.bytes.size()>=899 && item.bytes[0]==0x26 && item.bytes[1]==0x23)))) && !item.bytes.empty())
            members.push_back({std::move(name), std::move(item.bytes)});
    }
    AppendMembers(members, result, maxSongs, used, budget, false);
}

// Name decoding is supplied by the caller: Win32 CP437/UTF-8 in the player.
// Only ZIP -> LHA/LZH is added. No unbounded recursion into arbitrary archives.
template<class DecodeName>
void AppendZipTracks(const std::vector<uint8_t>& archive, std::vector<SongEntry>& result,
                     size_t maxSongs, DecodeName decodeName) {
    if (result.size() >= maxSongs) return;
    std::vector<zipmemory::Entry> entries;
    std::string error;
    if (!zipmemory::Extract(archive, entries, error, AcceptZipMember, nullptr, maxSongs)) return;
    size_t used = 0;
    for (const auto& song : result) {
        if (song.memory) used += song.memory->size();
        if (song.sidCompanion) used += song.sidCompanion->size();
        if (song.asapSamples) used+=song.asapSamples->d15.size()+song.asapSamples->d8.size();
    }
    if (used >= kMaxPlaylistRam) return;
    std::vector<Member> members;
    members.reserve(entries.size());
    for (auto& entry : entries) {
        auto name = decodeName(entry);
        members.push_back({std::move(name), std::move(entry.bytes)});
    }
    // The outer ZIP already has its own bounded extraction. Limit additional
    // decoded LHA payloads across this ZIP, including malformed archives.
    size_t expansionBudget = kMaxPlaylistRam - used;
    AppendMembers(members, result, maxSongs, used, expansionBudget, true);
}
} // namespace archiveplaylist
