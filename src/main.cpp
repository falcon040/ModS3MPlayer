#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
// IMPORTANT: Do not define WIN32_LEAN_AND_MEAN here. The Windows SDK
// GDI+ headers need Windows COM declarations (MIDL_INTERFACE, IStream,
// PROPID). Without them GdiplusImaging.h fails and produces 100+ errors.
#include <Windows.h>
#include <objidl.h>   // COM: IStream, MIDL_INTERFACE and property IDs
#include <ole2.h>     // additional OLE/COM interfaces needed by GDI+
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>

// With NOMINMAX, the older GDI+ SDK types still expect unqualified
// min/max. Bring std::min/max into the Gdiplus namespace before gdiplus.h.
#include <algorithm>
namespace Gdiplus {
    using std::min;
    using std::max;
}
#include <gdiplus.h>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <mutex>
#include <optional>
#include <limits>
#include <system_error>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "audio_waveout.h"
#include "spectrum_colors.h"
#include "player_config.h"
#include "ui_theme.h"
#include "audio_info_model.h"
#include "ym_codec.h"
#include "atari_codec.h"
#include "sc68_codec.h"
#include "gme_codec.h"
#include "vgm_codec.h"
#include "asap_codec.h"
#include "mikmod_codec.h"
#include "playlist_popup_model.h"
#include "playlist_navigation.h"
#include "instrument_names.h"
#include "player_engine.h"
#include "openmpt_codec.h"
#include "tracker_codec.h"
#include "codec_support.h"
#include "uade_codec.h"
#include "track_display_info.h"
#include "sid_engine.h"
#include "sidfp_backend.h"
#include "tfmx_engine.h"
#include "fc_engine.h"
#include "zip_memory.h"
#include "archive_playlist.h"
#include "../resource.h"  // App icon shown in Explorer, window and taskbar

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "gdiplus.lib")

using namespace Gdiplus;
namespace fs = std::filesystem;

namespace {

// UI is authored on the same 800x240 logical canvas at every size.
// The default remains the familiar compact 70-percent window.
constexpr REAL kDefaultUiScale = 0.70f;
constexpr std::array<REAL, 3> kUiScaleSteps{ 0.50f, 0.70f, 1.00f };

constexpr UINT WM_PLAYBACK_FINISHED = WM_APP + 10;
constexpr UINT WM_UADE_METADATA = WM_APP + 11;
constexpr UINT_PTR kUiTimer = 1;
constexpr size_t kMaxPlaylistFiles = 5000;
// The UI clock is derived from the selectable WaveOut output frequency.
// Keep hit testing in sync with the active geometric scale factor.
constexpr int kDesignWidth = 800;
constexpr int kDesignHeight = 240;
constexpr int kWindowWidth = 560;  // 800 * 0.70
constexpr int kWindowHeight = 168; // compact, 240 * 0.70
static_assert(kWindowWidth == 560 && kWindowHeight == 168, "Compact player: 560 x 168 px");
constexpr int kDefaultOpacityPercent = 80;  // slider range: 10% to 90%
constexpr int kDefaultWaveformHz = 15;       // visualization refresh: 10 Hz to 30 Hz
constexpr wchar_t kAudioInfoPopupClassName[] = L"ModS3mAudioEngineInfoPopup";
constexpr wchar_t kInstrumentPopupClassName[] = L"ModS3mInstrumentListPopup";
constexpr wchar_t kPlaylistPopupClassName[] = L"ModS3mPlaylistGlassPopup";
constexpr int kInstrumentPopupMaxWidth = 370;    // physical screen pixels
constexpr int kInstrumentPopupRowHeight = 18;    // adjacent rows; no row gaps
constexpr int kInstrumentPopupPadding = 9;
constexpr int kInstrumentPopupHorizontalPadding = 12; // symmetric text margins
constexpr int kInstrumentPopupMaxHeight = 400;
constexpr int kInstrumentPopupRightGap = 8;     // physical pixels between player and info window

bool IsZipFile(const fs::path& path) {
    return _wcsicmp(path.extension().c_str(), L".zip") == 0;
}

// File names in ZIPs use UTF-8 when bit 11 is set, otherwise IBM CP437.
// Never derive a filesystem path from a ZIP member for decoding.
std::wstring ZipEntryName(const zipmemory::Entry& entry) {
    const UINT encoding = entry.utf8 ? CP_UTF8 : 437;
    const DWORD flags = entry.utf8 ? MB_ERR_INVALID_CHARS : 0;
    const int count = MultiByteToWideChar(encoding, flags, entry.name.data(),
                                          static_cast<int>(entry.name.size()), nullptr, 0);
    if (count <= 0) return {};
    std::wstring converted(static_cast<size_t>(count), L' ');
    if (MultiByteToWideChar(encoding, flags, entry.name.data(),
                            static_cast<int>(entry.name.size()), converted.data(), count) != count)
        return {};
    return converted;
}

// Pure memory playback path: the only disk read is reading the ZIP itself.
void UnzipTracks(const std::wstring& zipPath, std::vector<SongEntry>& result) {
    constexpr std::streamoff kMaxArchive = 256LL * 1024 * 1024;
    std::ifstream file(fs::path(zipPath), std::ios::binary | std::ios::ate);
    if (!file) return;
    const std::streamoff length = file.tellg();
    if (length <= 0 || length > kMaxArchive) return;
    std::vector<uint8_t> archive(static_cast<size_t>(length));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char*>(archive.data()), length)) return;
    archiveplaylist::AppendZipTracks(archive, result, kMaxPlaylistFiles, ZipEntryName);
}

std::wstring MemoryTitle(const std::wstring& name, const std::vector<uint8_t>& bytes,
                         const std::vector<uint8_t>* companion) {
    const std::wstring ext = fs::path(name).extension().wstring();
    if (_wcsicmp(ext.c_str(), L".sid") == 0 ||
        _wcsicmp(ext.c_str(), L".dat") == 0) {
        const std::string title = ReadSidSongTitleMemory(bytes, companion);
        if (!title.empty()) {
            const int n = MultiByteToWideChar(1252, 0, title.data(),
                                               static_cast<int>(title.size()), nullptr, 0);
            if (n > 0) {
                std::wstring text(static_cast<size_t>(n), L' ');
                if (MultiByteToWideChar(1252, 0, title.data(),
                    static_cast<int>(title.size()), text.data(), n) == n) return text;
            }
        }
        return fs::path(name).stem().wstring();
    }
    const bool s3m = _wcsicmp(ext.c_str(), L".s3m") == 0;
    const bool xm = _wcsicmp(ext.c_str(), L".xm") == 0;
    const bool it = _wcsicmp(ext.c_str(), L".it") == 0;
    const bool mtm = _wcsicmp(ext.c_str(), L".mtm") == 0;
    const bool f669 = _wcsicmp(ext.c_str(), L".669") == 0;
    const bool stm = _wcsicmp(ext.c_str(), L".stm") == 0;
    const size_t titleStart = xm ? 17 : (it || mtm) ? 4 : f669 ? 2 : 0;
    const size_t size = s3m ? 28 : it ? 26 : f669 ? 36 : 20;
    if ((it && (bytes.size()<192 || memcmp(bytes.data(),"IMPM",4))) ||
        (mtm && (bytes.size()<66 || memcmp(bytes.data(),"MTM",3))) ||
        (f669 && (bytes.size()<497 || (memcmp(bytes.data(),"if",2)&&memcmp(bytes.data(),"JN",2)))) ||
        (stm && (bytes.size()<48 || (bytes[28]!=0x1a&&bytes[28]!=2)||bytes[29]!=2))) return fs::path(name).stem().wstring();
    if (bytes.size() < titleStart + size ||
        (xm && (bytes.size() < 80 ||
            std::memcmp(bytes.data(), "Extended Module: ", 17) != 0)) ||
        (s3m && (bytes.size() < 48 ||
            std::memcmp(bytes.data() + 44, "SCRM", 4) != 0)))
        return fs::path(name).stem().wstring();
    size_t first = 0, last = 0;
    while (last < size && bytes[titleStart + last]) ++last;
    while (first < last && bytes[titleStart + first] <= ' ') ++first;
    while (last > first && bytes[titleStart + last - 1] <= ' ') --last;
    if (last == first) return fs::path(name).stem().wstring();
    const char* text = reinterpret_cast<const char*>(bytes.data() + titleStart + first);
    const int n = MultiByteToWideChar(437, 0, text, static_cast<int>(last - first), nullptr, 0);
    if (n <= 0) return fs::path(name).stem().wstring();
    std::wstring title(static_cast<size_t>(n), L' ');
    if (MultiByteToWideChar(437, 0, text, static_cast<int>(last - first), title.data(), n) != n)
        return fs::path(name).stem().wstring();
    for (wchar_t& c : title) if (c < 32 || c == 127) c = L' ';
    return title.find_first_not_of(L' ') == std::wstring::npos
        ? fs::path(name).stem().wstring() : title;
}

enum class PlaybackState { Idle, Playing, Paused, Stopping };
enum class UiAction { None, Open, Config, Config44100, Config48000, Config16Bit, Config32Bit,
    Config2x, Config4x, Config8x, ConfigNsp, ConfigOpenMPT, ConfigUADE, ConfigNative, ConfigReSID, ConfigFastSID, ConfigSidplayFP, ConfigAtariAudio, ConfigGme, ConfigVgm, ConfigAsap, ConfigMikMod, ConfigSc68, ConfigFrodo, OpacitySlider, WaveformRateSlider,
    StereoMonoSlider, SoftwareQueueSlider, VolumeSlider, Close, Previous, PlayStop, Next,
    Loop, Subsong, Pause, Instruments, Playlist, ToggleVisualization, ReadConfig, WriteConfig, Theme1, Theme2, Theme3, Theme4, Theme5, Theme6, Theme7, Theme8 };

struct UiLayout {
    RECT panel{};
    RECT info{};
    RECT config{};
    RECT configPopup{};
    std::array<RECT, 13> configChoices{};
    RECT open{};
    RECT close{};
    RECT progress{};
    RECT volume{}; // One unlabeled 0..120% control below the seek rail, right-aligned
    RECT previous{};
    RECT playStop{};
    RECT next{};
    RECT loop{};
    RECT subsong{};
    RECT pause{};
    RECT playbackTime{};
    RECT playlistCounter{}; // clickable current/total numbers, bottom-right
    RECT opacityPopup{};
    RECT opacitySlider{};
    RECT waveformRateSlider{};
    RECT stereoMonoSlider{};
    RECT softwareQueueSlider{};
    RECT readConfig{}, writeConfig{};
    RECT themePopup{};
    std::array<RECT,ui_theme::kCount> themeRows{};
    RECT dspPopup{};
    std::array<RECT,8> dspButtons{};
    std::array<RECT,14> dspSliders{};
    RECT waveform{};
};

RECT MakeRect(int x, int y, int width, int height) {
    RECT r{};
    r.left = x; r.top = y; r.right = x + width; r.bottom = y + height;
    return r;
}
int RectWidth(const RECT& r) { return r.right - r.left; }
int RectHeight(const RECT& r) { return r.bottom - r.top; }
RectF AsRectF(const RECT& r) {
    return RectF(static_cast<REAL>(r.left), static_cast<REAL>(r.top),
                 static_cast<REAL>(RectWidth(r)), static_cast<REAL>(RectHeight(r)));
}
PointF Midpoint(const RECT& r) {
    return PointF(static_cast<REAL>(r.left + r.right) / 2,
                  static_cast<REAL>(r.top + r.bottom) / 2);
}
void AddRoundedRectangle(GraphicsPath& path, const RectF& r, REAL radius) {
    const REAL rad = std::max(0.0f, std::min(radius, std::min(r.Width, r.Height) * 0.5f));
    const REAL d = rad * 2.0f;
    if (d <= 0.0f) { path.AddRectangle(r); return; }
    path.AddArc(r.X, r.Y, d, d, 180, 90);
    path.AddArc(r.GetRight() - d, r.Y, d, d, 270, 90);
    path.AddArc(r.GetRight() - d, r.GetBottom() - d, d, d, 0, 90);
    path.AddArc(r.X, r.GetBottom() - d, d, d, 90, 90);
    path.CloseFigure();
}
bool ContainsPoint(const RECT& r, LPARAM coordinate, REAL scale) {
    // Convert physical client coordinates to the fixed 800x240 canvas.
    POINT p{ static_cast<LONG>(GET_X_LPARAM(coordinate) / scale),
             static_cast<LONG>(GET_Y_LPARAM(coordinate) / scale) };
    return PtInRect(&r, p) != FALSE;
}

bool IsModulePath(const fs::path& path) {
    const auto name = path.wstring();
    if (IsSampleCompanionName(name)) return false;
    if (CodecExtension(name) == L".sid") {
        // Legacy SIDPLAY metadata is not a separate song.
        std::ifstream input(path, std::ios::binary);
        char signature[92]{};
        input.read(signature, sizeof(signature));
        if ((input.gcount() >= 16 && std::memcmp(signature, "SIDPLAY INFOFILE", 16) == 0) ||
            (input.gcount() >= 92 && static_cast<unsigned char>(signature[0]) == 0xe3 &&
             signature[1] == 0x10 && signature[2] == 0 && signature[3] == 1)) return false;
    }
    const auto ext = CodecExtension(name);
    if (ext == L".inf" || ext == L".info") return false;
    return MusicNameCandidate(name) || ext == L".zip" || ext == L".lha" ||
           ext == L".lzh" || IsAmigaTrack(name);
}

std::wstring DisplayFileName(const std::wstring& path) {
    if (path.empty()) return L"Noch keine Datei ausgewählt";
    std::wstring archive;size_t index=0;
    if (TfmxSplitPath(path,archive,index)) return fs::path(archive).filename().wstring();
    return fs::path(path).filename().wstring();
}

std::wstring CompactAmigaFormat(const std::wstring& raw) {
    // The decoder's descriptive format labels can exceed the filename line.
    // Retain their useful tracker identity while keeping the UI compact.
    if (raw.empty()) return L"Amiga";
    std::wstring lower = raw;
    for (wchar_t& c : lower) c = static_cast<wchar_t>(towlower(c));
    if (lower.find(L"future composer") != std::wstring::npos) {
        const size_t digits = lower.find_first_of(L"0123456789");
        if (digits != std::wstring::npos) {
            const size_t last = lower.find_first_not_of(L"0123456789.", digits);
            return L"FC " + raw.substr(digits, last - digits);
        }
        return L"FC";
    }
    if (lower.find(L"tfmx") != std::wstring::npos) {
        if (lower.find(L"7v") != std::wstring::npos ||
            lower.find(L"7-voice") != std::wstring::npos) return L"TFMX 7V";
        return L"TFMX";
    }
    if (lower.find(L"hippel") != std::wstring::npos) return L"Hippel";
    if (lower.find(L"coso") != std::wstring::npos) return L"COSO";
    if (lower.find(L"mcmd") != std::wstring::npos) return L"MCMD";
    if (lower.find(L"smod") != std::wstring::npos) return L"SMOD";
    if (lower.find(L"dynamic") != std::wstring::npos) return L"DNS";
    return raw.size() <= 16 ? raw : raw.substr(0, 15) + L"…";
}

std::wstring TrackDetails(const std::wstring& path,
                          bool amiga, const AmigaTuneInfo& info, bool hasInfo) {
    if (path.empty()) return {};
    std::wstring diskPath = path;
    std::wstring archive;
    size_t index = 0;
    const bool archived = TfmxSplitPath(path, archive, index);
    if (archived) diskPath = archive; // File name shown is the actual archive.
    std::wstring result;
    const std::wstring kb = trackdisplay::SizeInKB(fs::path(diskPath));
    if (!kb.empty()) result += L"·" + kb;

    const std::wstring ext = fs::path(diskPath).extension().wstring();
    std::wstring format;
    unsigned voices = 0;
    if (amiga || archived || TfmxIsTrack(path)) {
        format = hasInfo ? CompactAmigaFormat(info.format) : L"TFMX";
        if (hasInfo) voices = info.voices;
    } else if (_wcsicmp(ext.c_str(), L".mod") == 0) {
        format = L"MOD";
        voices = trackdisplay::TrackerChannels(fs::path(diskPath), false);
    } else if (_wcsicmp(ext.c_str(), L".s3m") == 0) {
        format = L"S3M";
        voices = trackdisplay::TrackerChannels(fs::path(diskPath), true);
    } else if (_wcsicmp(ext.c_str(), L".xm") == 0) {
        format = L"XM";
        voices = trackdisplay::XMChannels(fs::path(diskPath));
    } else if (ExtraTrackerName(diskPath)) {
        format=ext.substr(1);for(auto& c:format)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
        std::ifstream f(fs::path(diskPath),std::ios::binary); std::array<uint8_t,66> h{};
        if(f.read(reinterpret_cast<char*>(h.data()),h.size())){
            if(format==L"STM"&&h[29]==2) voices=4;
            else if(format==L"669"&&((h[0]=='i'&&h[1]=='f')||(h[0]=='J'&&h[1]=='N'))) voices=8;
            else if(format==L"MTM"&&!memcmp(h.data(),"MTM",3)&&h[33]<=32) voices=h[33];
        }
    } else if (_wcsicmp(ext.c_str(), L".sid") == 0) {
        format = L"SID";
        voices = 3; // Three voices of the supported single-SID emulation.
    } else if (_wcsicmp(ext.c_str(), L".dat") == 0) {
        format = L"SID/DAT";
        voices = 3;
    }
    if (voices > 0) result += L"·" + std::to_wstring(voices) + L" CH";
    if (!format.empty()) result += L"·" + format;
    return result;
}

std::wstring MemoryTrackDetails(const std::wstring& name,
                                const std::vector<uint8_t>& bytes,
                                bool amiga, const AmigaTuneInfo& info) {
    const uint64_t kb = (bytes.size() + 1023ULL) / 1024ULL;
    std::wstring details = L"·" + std::to_wstring(kb) + L" KB";
    const std::wstring ext = fs::path(name).extension().wstring();
    std::wstring format;
    unsigned voices = 0;
    if (amiga) {
        format = CompactAmigaFormat(info.format);
        voices = info.voices;
    } else if (_wcsicmp(ext.c_str(), L".mod") == 0) {
        format = L"MOD";
        voices = trackdisplay::TrackerChannelsMemory(bytes, false);
    } else if (_wcsicmp(ext.c_str(), L".s3m") == 0) {
        format = L"S3M";
        voices = trackdisplay::TrackerChannelsMemory(bytes, true);
    } else if (_wcsicmp(ext.c_str(), L".xm") == 0) {
        format = L"XM";
        voices = trackdisplay::XMChannelsMemory(bytes);
    } else if (ExtraTrackerName(name)) {
        format=ext.substr(1);for(auto& c:format)if(c>=L'a'&&c<=L'z')c-=L'a'-L'A';
        if(bytes.size()>=66){if(format==L"STM"&&bytes[29]==2)voices=4;
            else if(format==L"669"&&((bytes[0]=='i'&&bytes[1]=='f')||(bytes[0]=='J'&&bytes[1]=='N')))voices=8;
            else if(format==L"MTM"&&!memcmp(bytes.data(),"MTM",3)&&bytes[33]<=32)voices=bytes[33];}
    } else if (_wcsicmp(ext.c_str(), L".sid") == 0 ||
               _wcsicmp(ext.c_str(), L".dat") == 0) {
        format = L"SID"; voices = 3;
    }
    if (voices) details += L"·" + std::to_wstring(voices) + L" CH";
    if (!format.empty()) details += L"·" + format;
    return details;
}

// The filename keeps the previously requested 60-character limit. Its
// visible rectangle can be shorter to reserve space for the right-aligned
// metadata, which is drawn separately (never on top of the filename).
std::wstring DisplayFileName60(const std::wstring& filename) {
    constexpr size_t kMaxFilenameCharacters = 60;
    size_t count = std::min(filename.size(), kMaxFilenameCharacters);
    // Windows wchar_t uses UTF-16: never split a surrogate pair.
    if (count < filename.size() && count > 0 &&
        filename[count - 1] >= 0xD800 && filename[count - 1] <= 0xDBFF &&
        filename[count] >= 0xDC00 && filename[count] <= 0xDFFF) {
        --count;
    }
    return filename.substr(0, count);
}

std::wstring GetModuleTitle(const std::wstring& path) {
    if (path.empty()) return L"MOD / S3M / SID / Amiga Player";
    if (TfmxIsTrack(path)) return TfmxTitle(path);
    const std::wstring ext = fs::path(path).extension().wstring();
    if (_wcsicmp(ext.c_str(), L".sid") == 0 ||
        _wcsicmp(ext.c_str(), L".dat") == 0) {
        const std::string rawTitle = ReadSidSongTitle(path);
        if (!rawTitle.empty()) {
            const int count = MultiByteToWideChar(1252, 0, rawTitle.data(),
                static_cast<int>(rawTitle.size()), nullptr, 0);
            if (count > 0) {
                std::wstring title(static_cast<size_t>(count), L' ');
                if (MultiByteToWideChar(1252, 0, rawTitle.data(),
                    static_cast<int>(rawTitle.size()), &title[0], count) > 0)
                    return title;
            }
        }
        return fs::path(path).stem().wstring();
    }
    std::ifstream file(fs::path(path), std::ios::binary);
    char header[497]{};
    if (!file || !file.read(header, sizeof(header))) {
        // Legacy 15-instrument MODs may also have a small but valid header.
        if (file.gcount() < 28) return fs::path(path).stem().wstring();
    }
    const std::wstring extension = fs::path(path).extension().wstring();
    if (ExtraTrackerName(path)) {
        const auto n=static_cast<size_t>(file.gcount());
        return MemoryTitle(path,std::vector<uint8_t>(header,header+n),nullptr);
    }
    const bool s3m = _wcsicmp(extension.c_str(), L".s3m") == 0;
    const bool xm = _wcsicmp(extension.c_str(), L".xm") == 0;
    if ((s3m && (header[0x2c] != 'S' || header[0x2d] != 'C' ||
                 header[0x2e] != 'R' || header[0x2f] != 'M')) ||
        (xm && std::memcmp(header, "Extended Module: ", 17) != 0))
        return fs::path(path).stem().wstring();
    const int titleStart = xm ? 17 : 0;
    const int count = s3m ? 28 : 20;
    int end = 0;
    while (end < count && header[titleStart + end] != 0) ++end;
    int start = 0;
    while (start < end && static_cast<unsigned char>(header[titleStart + start]) <= ' ') ++start;
    while (end > start && static_cast<unsigned char>(header[titleStart + end - 1]) <= ' ') --end;
    if (end == start) return fs::path(path).stem().wstring();

    // Tracker titles are mostly ASCII / IBM CP437, not UTF-8.
    const int needed = MultiByteToWideChar(437, 0, header + titleStart + start, end - start, nullptr, 0);
    if (needed <= 0) return fs::path(path).stem().wstring();
    std::wstring title(static_cast<size_t>(needed), L' ');
    if (!MultiByteToWideChar(437, 0, header + titleStart + start, end - start, &title[0], needed))
        return fs::path(path).stem().wstring();
    for (wchar_t& c : title) if (c < 32 || c == 127) c = L' ';
    if (title.find_first_not_of(L' ') == std::wstring::npos)
        return fs::path(path).stem().wstring();
    return title;
}

std::wstring TimeString(double seconds) {
    const uint64_t whole = seconds > 0.0 ? static_cast<uint64_t>(seconds + 0.5) : 0;
    const uint64_t s = whole % 60;
    const uint64_t minutes = whole / 60;
    wchar_t buf[40]{};
    if (minutes >= 60)
        swprintf_s(buf, std::size(buf), L"%llu:%02llu:%02llu",
                   static_cast<unsigned long long>(minutes / 60),
                   static_cast<unsigned long long>(minutes % 60),
                   static_cast<unsigned long long>(s));
    else
        swprintf_s(buf, std::size(buf), L"%llu:%02llu",
                   static_cast<unsigned long long>(minutes),
                   static_cast<unsigned long long>(s));
    return buf;
}

void GatherDroppedModules(const std::vector<std::wstring>& items,
                          std::vector<std::wstring>& playlist) {
    const auto append = [&](const std::wstring& file) {
        if (playlist.size() >= kMaxPlaylistFiles) return;
        const fs::path p(file);
        const std::wstring ext = p.extension().wstring();
        const std::wstring name = p.filename().wstring();
        if (archiveplaylist::IsLha(file)) { playlist.push_back(file); return; }
        const bool isTfmx = name.size()>5 && _wcsnicmp(name.c_str(),L"mdat.",5)==0;
        if (isTfmx) {
            std::vector<std::wstring> selected;
            if (TfmxExpand(file,selected)) {
                for (const auto& item:selected) {
                    if (playlist.size() >= kMaxPlaylistFiles) break;
                    playlist.push_back(item);
                }
            } else if (UadeCanTry(file)) {
                // Standalone MDAT can still be recognized by UADE.
                playlist.push_back(file);
            }
        } else playlist.push_back(file);
    };
    for (const std::wstring& raw : items) {
        if (playlist.size() >= kMaxPlaylistFiles) break;
        std::error_code ec;
        const fs::path path(raw);
        if (fs::is_regular_file(path, ec)) {
            if (IsModulePath(path)) append(path.wstring());
            continue;
        }
        ec.clear();
        if (!fs::is_directory(path, ec)) continue;
        std::vector<std::wstring> folderTracks;
        fs::recursive_directory_iterator it(path, fs::directory_options::skip_permission_denied, ec);
        const fs::recursive_directory_iterator end;
        while (!ec && it != end && folderTracks.size() + playlist.size() < kMaxPlaylistFiles) {
            std::error_code fileEc;
            if (it->is_regular_file(fileEc) && IsModulePath(it->path()))
                folderTracks.push_back(it->path().wstring());
            it.increment(ec);
        }
        std::sort(folderTracks.begin(), folderTracks.end(),
            [](const std::wstring& a, const std::wstring& b) {
                return _wcsicmp(a.c_str(), b.c_str()) < 0;
            });
        for (const auto& file:folderTracks) append(file);
    }
}

class PlayerWindow {
public:
    HWND window = nullptr;
    explicit PlayerWindow(HINSTANCE instance) : instance_(instance) {}
    ~PlayerWindow() {
        stopRequested_.store(true);
        audio_.Stop();
        if (worker_.joinable()) worker_.join();
    }
    void SetInitialArgument(const std::wstring& path) {
        LoadInputSongs({path}, true);
    }
    void InitializeStartup(bool restorePlaylist = true) {
        // The HWND and initial layered opacity are ready, but the window has
        // not been shown and command-line playback has not started yet.
        // Restore the portable preferences before opening the audio device.
        ReadPlayerConfig(true);
        std::wstring audioStartError;
        if (!audio_.Reconfigure(selectedAudio_, audioStartError))
            SetStatus(audioStartError.empty() ? L"Audioausgabe nicht verfügbar" : audioStartError);
        // As before, a failed endpoint can be retried by the decoder.
        if (restorePlaylist) RestorePlaylistSources();
    }
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        if (message == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
            auto* self = static_cast<PlayerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            self->window = hwnd;
        }
        auto* self = reinterpret_cast<PlayerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->HandleMessage(message, w, l) : DefWindowProcW(hwnd, message, w, l);
    }

    static LRESULT CALLBACK PlaylistPopupProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        if (message == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
            auto* self = static_cast<PlayerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto* self = reinterpret_cast<PlayerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->HandlePlaylistPopup(hwnd, message, w, l)
                    : DefWindowProcW(hwnd, message, w, l);
    }

    static LRESULT CALLBACK InstrumentPopupProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        if (message == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
            auto* self = static_cast<PlayerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto* self = reinterpret_cast<PlayerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->HandleInstrumentPopup(hwnd, message, w, l)
                    : DefWindowProcW(hwnd, message, w, l);
    }

    static LRESULT CALLBACK AudioInfoPopupProc(HWND hwnd, UINT message, WPARAM w, LPARAM l) {
        if (message == WM_NCCREATE) {
            const auto* cs = reinterpret_cast<CREATESTRUCTW*>(l);
            auto* self = static_cast<PlayerWindow*>(cs->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        }
        auto* self = reinterpret_cast<PlayerWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        return self ? self->HandleAudioInfoPopup(hwnd, message, w, l)
                    : DefWindowProcW(hwnd, message, w, l);
    }

private:
    // Original system-font text rendering: no bitmap atlases or custom glyphs.
    // Preserve existing text rectangles, color, alignments and GUI geometry.
    void DrawGuiText(Graphics& g, const wchar_t* value, Font& font,
                     const RectF& bounds, const StringFormat* format,
                     SolidBrush& brush) const {
        g.DrawString(value, -1, &font, bounds, format, &brush);
    }
    // Double-click on the player surface cycles 50 -> 70 -> 100 -> 50.
    size_t scaleStep_ = 1; // 70% if no saved preference
    REAL uiScale_ = kDefaultUiScale;
    HINSTANCE instance_{};
    UiLayout layout_{};
    std::vector<SongEntry> tracks_;
    std::vector<player_config::PlaylistSource> playlistSources_;
    bool closing_ = false;
    // Cache metadata for visited Amiga tracks to avoid another full song
    // duration dry-run when navigating back and forth in the playlist.
    std::unordered_map<std::wstring, AmigaTuneInfo> amigaInfoCache_;
    size_t index_ = 0;
    std::wstring moduleTitle_ = L"MOD / S3M / SID Player";
    std::wstring trackDetails_; // Cached size, format and native voice count.
    struct UadeMetadataSlot {
        std::mutex mutex;
        std::optional<UadeTrackMetadata> pending;
    };
    // One slot per playback. Old workers can never overwrite a new title's
    // metadata, even when switching while UADE is still loading.
    std::shared_ptr<UadeMetadataSlot> uadeSlot_;
    std::optional<UadeTrackMetadata> uadeMetadata_; // UI thread only

    void ResetUadeMetadata() {
        uadeSlot_.reset();
        uadeMetadata_.reset();
    }
    void ReceiveUadeMetadata() {
        if (!uadeSlot_ || !HasTrack() || ActiveCodec() != TrackerCodec::Uade) return;
        {
            std::lock_guard<std::mutex> lock(uadeSlot_->mutex);
            if (!uadeSlot_->pending) return;
            uadeMetadata_ = std::move(uadeSlot_->pending);
            uadeSlot_->pending.reset();
        }
        if (state_ != PlaybackState::Idle && audioInfoDecoder_==L"UADE" && uadeMetadata_ && !uadeMetadata_->replayer.empty())
            audioInfoHardware_.detail=L"UAE 68000 / "+uadeMetadata_->replayer;
        if (instrumentPopupWindow_) {
            CloseInstrumentPopup();
            ToggleInstrumentPopup();
        }
        Invalidate();
    }
    std::wstring UadeDetails() const {
        if (!uadeMetadata_ || ActiveCodec() != TrackerCodec::Uade) return trackDetails_;
        // Keep the existing file-size prefix and order: size, channels, format.
        std::wstring details;
        if (trackDetails_.rfind(L"·",0)==0) {
            const auto end = trackDetails_.find(L'·',1);
            const auto size = trackDetails_.substr(1,end==std::wstring::npos ? end : end-1);
            if (size.size() >= 3 && size.compare(size.size()-3,3,L" KB")==0) details=L"·"+size;
        }
        const auto& meta = *uadeMetadata_;
        details += meta.channels ? L"·"+std::to_wstring(meta.channels)+L" CH" : L"·4 Paula";
        if (!meta.format.empty()) details += L"·"+meta.format;
        else {
            const auto tag=UadeNameTag(SelectedPath());
            if (!tag.empty()) details += L"·"+tag;
        }
        return details;
    }
    std::vector<std::wstring> UadeInfoLines() const {
        std::vector<std::wstring> lines;
        if (!uadeMetadata_) return {L"UADE: Informationen beim Laden verfügbar"};
        const auto& meta=*uadeMetadata_;
        if (!meta.module.empty()) lines.push_back(L"Modul: "+meta.module);
        if (!meta.format.empty()) lines.push_back((meta.formatReported ? L"Format: " : L"Format (Replayer): ")+meta.format);
        if (!meta.replayer.empty()) lines.push_back(L"Replayer: "+meta.replayer);
        if (meta.channels) lines.push_back(L"Kanäle: "+std::to_wstring(meta.channels));
        else lines.push_back(L"Modul-Kanäle: unbekannt");
        lines.push_back(L"Paula: 4 Hardware-Kanäle");
        if (meta.minSubsong >= 0 && meta.maxSubsong >= meta.minSubsong &&
            meta.currentSubsong >= meta.minSubsong && meta.currentSubsong <= meta.maxSubsong)
            lines.push_back(L"Subsong: "+std::to_wstring(meta.currentSubsong-meta.minSubsong+1)+L" / "+
                            std::to_wstring(meta.maxSubsong-meta.minSubsong+1));
        lines.insert(lines.end(),meta.extra.begin(),meta.extra.end());
        return lines;
    }
    std::wstring workerError_; // internal only; never displayed in a message box
    bool workerSucceeded_ = false; // read on the UI thread only after worker.join()
    std::wstring status_ = L"Bereit";
    std::thread worker_;
    std::atomic_bool stopRequested_{false};
    std::atomic<uint64_t> totalFrames_{0};
    WaveOutSink audio_;
    PlaybackState state_ = PlaybackState::Idle;
    UiAction hovered_ = UiAction::None;
    UiAction pressed_ = UiAction::None;
    bool audioInfoRightPressed_ = false;
    bool atariFilterRightPressed_ = false;
    bool closeRightPressed_ = false;
    HWND audioInfoPopup_ = nullptr;
    audio_info::View audioInfoView_;
    unsigned audioInfoSidChips_ = 0;
    unsigned audioInfoFrodoModel_ = 0; // snapshot of the active worker
    unsigned selectedFrodoModel_ = 0; // same legacy loader as playback
    bool selectedSidNtsc_ = false;
    audio_info::Hardware audioInfoHardware_; // UI-thread snapshot of active playback
    struct TrackerHardwareSlot {
        std::mutex mutex;
        std::optional<audio_info::Hardware> info;
    };
    std::shared_ptr<TrackerHardwareSlot> trackerHardwareSlot_; // one per worker
    std::wstring audioInfoDecoder_; // UI-thread snapshot of the running worker
    bool subsongRightPressed_ = false; // track right-click separately from left-click
    bool pendingStart_ = false;
    playlistnav::Navigation playlistNavigation_;
    bool repeatCurrent_ = false; // repeat-one mode; manual track changes still work
    bool currentYmFile_ = false;
    bool currentGmeFile_=false, currentVgmFile_=false; GmeTrackInfo gmeInfo_, vgmInfo_;
    bool currentAsapFile_=false; AsapTrackInfo asapInfo_;
    bool currentMikModFile_=false; MikModTrackInfo mikmodInfo_;
    bool currentArchivedMod_=false; // virtual LHA member, not a TFMX sample pair
    bool currentOpenMPTExtra_=false; OpenMPTExtraInfo openmptExtraInfo_;
    std::shared_ptr<const std::vector<uint8_t>> mikmodArchiveMemory_;
    bool currentSndhFile_ = false, currentAtariCompatible_ = false;
    AtariTrackInfo atariInfo_;
    bool currentSc68_=false;
    Sc68TrackInfo sc68Info_;
    YmTrackInfo ymInfo_;
    std::shared_ptr<const std::vector<uint8_t>> ymArchiveMemory_;
    bool currentAmigaFile_ = false; // cached once per selected track, not per UI frame
    bool currentTfmxNative_ = false;
    bool currentDatUade_ = false;
    bool currentSidLegacy_ = false;
    SidFpInfo sidFpInfo_;
    uint16_t sidSubsong_ = 0;    // 1-based selected subtune; 0 for non-SID/invalid files
    uint16_t sidSubsongCount_ = 0;
    bool opacityPopupOpen_ = false;
    bool themePopupOpen_ = false;
    bool themeRightPressed_ = false;
    int themeIndex_ = 1; // Flat Glas: original, unmodified palette
    bool configPopupOpen_ = false;
    AudioSettings selectedAudio_{};
    TrackerCodec trackerCodec_ = TrackerCodec::Nsp;
    bool manualCodecSelected_ = false; // retained until another manual selection
    CodecAttempts codecAttempts_;
    std::optional<TrackerCodec> fallbackCodec_; // current title only, never saved
    bool audioConfigPending_ = false;
    bool resumeAfterConfig_ = false;
    bool pauseAfterConfig_ = false;
    bool pauseAfterCodecSwitch_ = false;
    HWND instrumentPopupWindow_ = nullptr; // separate owned glass mini-window
    HWND playlistPopupWindow_ = nullptr;   // separate owned glass playlist window
    int playlistScroll_ = 0;               // first displayed playlist entry
    int playlistHover_ = -1;
    int playlistWheelRemainder_ = 0;
    int playlistMeasuredScroll_ = -1;
    int playlistMeasuredHeight_ = 0;
    int playlistNumberWidth_ = 18;
    int playlistContentWidth_ = 1;
    std::vector<std::wstring> instrumentNames_;
    std::vector<int> instrumentPopupInkInsets_; // actual left ink bearing per row
    std::vector<int> instrumentPopupInkWidths_; // actual visible width per row
    int instrumentScroll_ = 0;
    int instrumentPopupWidth_ = 2 * kInstrumentPopupHorizontalPadding + 1;
    bool draggingOpacity_ = false;
    bool draggingWaveformRate_ = false;
    bool draggingStereoMono_ = false;
    bool draggingSoftwareQueue_ = false;
    bool dspPopupOpen_ = false;
    bool dspGearRightPressed_ = false;
    int dspPressed_ = -1, dspLastSlider_ = -1;
    audio_dsp::Settings dspSettings_{};
    bool draggingVolume_ = false;
    int volumePercent_ = 100; // 100% default; 100..120% is the amber boost range
    int opacityPercent_ = kDefaultOpacityPercent;
    int waveformRateHz_ = kDefaultWaveformHz;
    bool spectrumMode_ = false; // original four scopes unless config restores FFT
    spectrum_colors::Selection spectrumColors_; // survives track and mode changes; saved explicitly
    spectrum::Levels spectrumLevels_{}; // GUI-thread cache, updated by the visualization timer
    int stereoMonoPercent_ = 50; // default: 50% normalized crossfeed
    int softwareQueueBlocks_ = WaveOutSink::kDefaultSoftwareQueueBlocks; // retained across song changes
    UiAction lastTouchedSlider_ = UiAction::OpacitySlider;
    bool highResolutionTimer_ = false;

    Color ThemeColor(int alpha, int r, int g, int b) const {
        const auto c=ui_theme::Tint(themeIndex_, {r,g,b});
        return Color(static_cast<BYTE>(alpha),static_cast<BYTE>(c.r),static_cast<BYTE>(c.g),static_cast<BYTE>(c.b));
    }
    void SetTheme(int index) {
        if (!ui_theme::Valid(index) || themeIndex_==index) return;
        themeIndex_=index;
        Invalidate();
        if(audioInfoPopup_) InvalidateRect(audioInfoPopup_,nullptr,FALSE);
        if(instrumentPopupWindow_) InvalidateRect(instrumentPopupWindow_,nullptr,FALSE);
        if(playlistPopupWindow_) InvalidateRect(playlistPopupWindow_,nullptr,FALSE);
    }
    static bool IsThemeAction(UiAction action) {
        return action>=UiAction::Theme1 && action<=UiAction::Theme8;
    }
    void Invalidate() { if (window) InvalidateRect(window, nullptr, FALSE); }
    void SetStatus(const std::wstring& s) { status_ = s; Invalidate(); }
    bool HasTrack() const { return !tracks_.empty() && index_ < tracks_.size(); }
    const std::wstring& SelectedPath() const { return tracks_[index_].path; }
    std::shared_ptr<const std::vector<uint8_t>> SelectedMemory() const {
        return HasTrack() ? tracks_[index_].memory : nullptr;
    }
    std::shared_ptr<const std::vector<uint8_t>> SelectedCompanion() const {
        return HasTrack() ? tracks_[index_].sidCompanion : nullptr;
    }
    std::wstring SelectedCacheKey() const {
        // ZIP archives may contain different songs with identical member names.
        // Cache by playlist position as well as virtual name in that case.
        return SelectedMemory() ? L"{ZIP}:" + std::to_wstring(index_) + L":" + SelectedPath()
                                : SelectedPath();
    }


    bool IsSidTrack() const {
        if (!HasTrack()) return false;
        const std::wstring ext = fs::path(SelectedPath()).extension().wstring();
        return !currentYmFile_ && !currentAmigaFile_ && !currentDatUade_ && (_wcsicmp(ext.c_str(), L".sid") == 0 ||
               _wcsicmp(ext.c_str(), L".dat") == 0);
    }

    TrackFormatFamily CurrentFormatFamily() const {
        if (!HasTrack() || currentDatUade_) return TrackFormatFamily::Other;
        if (currentAsapFile_) return currentGmeFile_ ? TrackFormatFamily::AsapShared : TrackFormatFamily::Asap;
        if (currentVgmFile_) return currentGmeFile_ ? TrackFormatFamily::VgmShared : TrackFormatFamily::Vgm;
        if (currentGmeFile_) return TrackFormatFamily::Gme;
        if (currentSndhFile_) return TrackFormatFamily::Sndh;
        if (currentSc68_) return TrackFormatFamily::Sc68;
        if (currentYmFile_) return TrackFormatFamily::Ym;
        // Synthetic TFMX/LHA paths are not automatically native-compatible.
        if (!SelectedMemory() && TfmxIsTrack(SelectedPath()))
            return currentTfmxNative_ ? TrackFormatFamily::Amiga : TrackFormatFamily::Other;
        if (SelectedMemory() && TfmxIsTrack(SelectedPath()))
            return currentAmigaFile_ ? TrackFormatFamily::Amiga : TrackFormatFamily::Other;
        return ClassifyTrackCodec(SelectedPath(), currentAmigaFile_);
    }
    bool CurrentUadeCandidate() const {
        return HasTrack() && (currentDatUade_ || UadeCanTry(SelectedPath(), TfmxIsTrack(SelectedPath())));
    }
    bool CanUseCodec(TrackerCodec codec) const {
        if (!HasTrack()) return false;
        if (currentArchivedMod_ && (codec==TrackerCodec::Nsp || codec==TrackerCodec::OpenMPT)) return true;
        if (codec==TrackerCodec::AtariAudio) return currentAtariCompatible_;
        if (codec==TrackerCodec::Sc68) return currentSc68_;
        if (codec==TrackerCodec::MikMod) return currentMikModFile_;
        if (codec==TrackerCodec::OpenMPT && currentOpenMPTExtra_) return true;
        if (IsSidTrack()) return SidCodecAvailable(codec, currentSidLegacy_, sidFpInfo_.Playable());
        return CodecAvailable(CurrentFormatFamily(), codec, CurrentUadeCandidate());
    }
    TrackerCodec ActiveCodec() const {
        if (!HasTrack()) return trackerCodec_;
        if (fallbackCodec_) return *fallbackCodec_;
        if (IsSidTrack()) return ResolveSidCodec(trackerCodec_, manualCodecSelected_, currentSidLegacy_, sidFpInfo_.Playable());
        if (manualCodecSelected_ && CanUseCodec(trackerCodec_)) return trackerCodec_;
        // Preserve existing default (MikMod for its formats, UADE for MED/OKT).
        // If the original decoder cannot load a newly shared tracker, use OpenMPT.
        if (currentOpenMPTExtra_ && !currentMikModFile_ &&
            (MikModOnlyName(TfmxIsTrack(SelectedPath())?TfmxTitle(SelectedPath()):SelectedPath()) || !CurrentUadeCandidate()))
            return TrackerCodec::OpenMPT;
        return DefaultTrackCodec(CurrentFormatFamily(), CurrentUadeCandidate());
    }
    // Reuse an incompatible MOD slot for FP. Draw and hit-test use the same mapping.
    TrackerCodec ConfigCodecAt(size_t slot) const {
        if(currentSc68_){if(slot==0&&!currentAtariCompatible_)return TrackerCodec::Sc68;if(slot==3&&currentAtariCompatible_)return TrackerCodec::Sc68;}
        if(currentMikModFile_ && slot==4)return TrackerCodec::MikMod;
        if(currentAsapFile_){if(slot==0)return TrackerCodec::Asap;if(slot==3)return TrackerCodec::Gme;}
        if(currentVgmFile_){if(slot==0)return TrackerCodec::Vgm;if(slot==3)return TrackerCodec::Gme;}
        return slot==0 && currentGmeFile_ ? TrackerCodec::Gme : GearCodecSlot(slot, IsSidTrack(), currentYmFile_ || currentSndhFile_);
    }

    bool IsTfmxTrack() const { return HasTrack() && TfmxIsTrack(SelectedPath()); }
    bool IsFcTrack() const { return HasTrack() && currentAmigaFile_; }

    bool ShowSubsongButton() const {
        // Only display the numbered control when there is actually another
        // subsong to select. This applies equally to SID/DAT and Amiga tunes.
        // HitTest() and both mouse-button handlers use this same condition.
        return (IsSidTrack() || IsTfmxTrack() || IsFcTrack() || currentSndhFile_ || currentSc68_ || currentGmeFile_ || currentVgmFile_ || currentAsapFile_) &&
               sidSubsongCount_ > 1 &&
               (state_ == PlaybackState::Playing || state_ == PlaybackState::Paused);
    }

    bool HasInstrumentMetadata() const {
        if (!HasTrack()) return false;
        if (currentOpenMPTExtra_ || currentMikModFile_ || currentAsapFile_ || currentVgmFile_ || currentGmeFile_ || currentYmFile_ || currentSndhFile_ || currentSc68_ || ActiveCodec() == TrackerCodec::Uade) return true;
        if (currentDatUade_) return false;
        if (IsTfmxTrack() || IsFcTrack()) return true;
        const std::wstring ext = fs::path(SelectedPath()).extension().wstring();
        return _wcsicmp(ext.c_str(), L".mod") == 0 ||
               _wcsicmp(ext.c_str(), L".s3m") == 0 ||
               _wcsicmp(ext.c_str(), L".xm") == 0 || ExtraTrackerName(SelectedPath()) ||
               _wcsicmp(ext.c_str(), L".sid") == 0 ||
               _wcsicmp(ext.c_str(), L".dat") == 0;
    }

    // Technical popup: independent of instrument metadata and audio threads.
    std::wstring SelectedAudioDecoder() const {
        if (!HasTrack()) return {};
        const auto codec = ActiveCodec();
        if (codec == TrackerCodec::MikMod) return L"MikMod";
        if (codec == TrackerCodec::OpenMPT) return L"OpenMPT";
        if (codec == TrackerCodec::Asap) return L"ASAP";
        if (codec == TrackerCodec::Vgm) return L"VGM";
        if (codec == TrackerCodec::Gme) return L"Game Music Emu";
        if (codec == TrackerCodec::Sc68) return L"SC68";
        if (codec == TrackerCodec::Frodo) return L"Frodo";
        if (codec == TrackerCodec::AtariAudio) return currentSndhFile_?L"AtariAudio ST/STE":L"AtariAudio YM";
        if (currentYmFile_) return L"StSound";
        if (codec == TrackerCodec::Uade) return L"UADE";
        if (IsTfmxTrack() || currentAmigaFile_) return IsTfmxTrack() ? L"TFMX intern" : L"FC intern";
        if (IsSidTrack()) return codec == TrackerCodec::SidplayFP ? L"SidplayFP" : codec == TrackerCodec::FastSID ? L"FastSID" :
            codec == TrackerCodec::ReSID ? L"reSID" : L"Sidplay";
        return codec == TrackerCodec::OpenMPT || CurrentFormatFamily() == TrackFormatFamily::Xm
            ? L"OpenMPT" : L"NSP MOD";
    }

    audio_info::Hardware SelectedAudioHardware(const std::wstring& decoder) const {
        audio_info::Hardware hw;
        if (decoder.empty() || !HasTrack()) return hw;
        const auto voices=[](unsigned n) {return n?L" / "+std::to_wstring(n)+L" voices":std::wstring{};};
        if (decoder==L"SidplayFP" || decoder==L"Frodo" || decoder==L"reSID" || decoder==L"FastSID" || decoder==L"Sidplay") {
            if (decoder==L"SidplayFP" ? bool(sidFpInfo_) : selectedFrodoModel_!=0)
                hw.system=std::wstring(L"Commodore 64 / ")+( (decoder==L"SidplayFP"?sidFpInfo_.ntsc:selectedSidNtsc_) ? L"NTSC":L"PAL");
            if(decoder==L"SidplayFP")hw.chip=sidFpInfo_.soundChips;
        } else if (decoder==L"Game Music Emu" || decoder==L"VGM" || decoder==L"ASAP") {
            const auto& info=decoder==L"VGM"?vgmInfo_:decoder==L"ASAP"?static_cast<const GmeTrackInfo&>(asapInfo_):gmeInfo_;
            hw.system=info.system;hw.chip=info.soundChips;
            hw.detail=decoder==L"VGM"?L"libvgm":decoder==L"ASAP"?L"6502 / ASAP":L"GME 0.6.5";
            if(!info.format.empty())hw.detail+=L" / "+info.format;
            hw.detail+=voices(info.voices);
        } else if (decoder==L"SC68") {
            const size_t sub=sidSubsong_?sidSubsong_-1:0;
            if(sub<sc68Info_.systems.size()) hw.system=sc68Info_.systems[sub];
            if(sub<sc68Info_.soundChips.size()) hw.chip=sc68Info_.soundChips[sub];
            hw.detail=L"emu68 68000 / BLEP";
            if(sub<sc68Info_.replayers.size()&&!sc68Info_.replayers[sub].empty())hw.detail+=L" / "+sc68Info_.replayers[sub];
        } else if(decoder==L"AtariAudio YM" || decoder==L"StSound") {
            const bool sample=ymInfo_.format==L"MIX1" || ymInfo_.format.rfind(L"YMT",0)==0;
            // YM logs need not have originated on an Atari computer.
            hw.system=sample?L"Sample music / system unknown":L"YM register music / system unknown";
            hw.chip=sample?L"Software sample mixer":L"YM2149";
            hw.detail=ymInfo_.format;
            if(!sample&&ymInfo_.clock) hw.detail+=L" / "+audio_info::Number(ymInfo_.clock)+L" Hz";
            if(!sample&&decoder==L"AtariAudio YM")hw.detail+=L" / "+std::wstring(audio_.Settings().atariAnalogFilter==1?L"STF":audio_.Settings().atariAnalogFilter==2?L"PWM":L"Unfiltered");
        } else if(decoder==L"NSP MOD" || decoder==L"OpenMPT" || decoder==L"MikMod" || decoder==L"FC intern" || decoder==L"TFMX intern") {
            // Reuse the already validated/cached tracker metadata. No file IO
            // or decoder initialization in the popup refresh or paint path.
            const auto pos=trackDetails_.find_last_of(L'·');
            std::wstring format=pos==std::wstring::npos?std::wstring{}:trackDetails_.substr(pos+1);
            unsigned channels=0;
            if(decoder==L"MikMod"&&currentMikModFile_) {format=mikmodInfo_.format;channels=mikmodInfo_.channels;}
            if(decoder==L"OpenMPT"&&currentOpenMPTExtra_) {format=openmptExtraInfo_.type;channels=openmptExtraInfo_.channels;}
            if(format==L"MOD")hw.system=L"Amiga-origin tracker / software";
            else if(format==L"S3M"||format==L"XM"||format==L"IT"||format==L"STM"||format==L"MTM"||format==L"669")hw.system=L"PC-origin tracker / software";
            if(!format.empty()&&format.find(L" KB")==std::wstring::npos&&format.find(L" CH")==std::wstring::npos)hw.detail=format+voices(channels);
            if(decoder==L"OpenMPT")hw.chip=L"Software tracker mixer";
        }
        return hw;
    }

    audio_info::View CurrentAudioInfo() const {
        // During an asynchronous restart, use the old worker's identity and
        // the currently configured endpoint, not the newly selected buttons.
        const bool live = state_ != PlaybackState::Idle;
        const std::wstring state = state_ == PlaybackState::Stopping ? L"Switching / stopping" :
            state_ == PlaybackState::Paused ? L"Paused" :
            state_ == PlaybackState::Playing ? L"Playback" : HasTrack() ? L"Idle / selected" : L"No track";
        const bool open = audio_.IsOpen();
        auto hardware=live?audioInfoHardware_:SelectedAudioHardware(SelectedAudioDecoder());
        if(live && audioInfoDecoder_==L"OpenMPT" && trackerHardwareSlot_) {
            std::lock_guard<std::mutex> lock(trackerHardwareSlot_->mutex);
            if(trackerHardwareSlot_->info)hardware=*trackerHardwareSlot_->info;
        }
        return audio_info::Build(audio_.Settings(), live ? audioInfoDecoder_ : SelectedAudioDecoder(),
            open, state, stereoMonoPercent_, volumePercent_, audio_.SoftwareQueueBlocks(),
            WaveOutSink::kStartQueueBlocks, WaveOutSink::kBufferCount, WaveOutSink::kFramesPerBlock, live ? audioInfoSidChips_ : sidFpInfo_.chips,
            dspSettings_, live ? audioInfoFrodoModel_ : selectedFrodoModel_,
            std::move(hardware));
    }

    void CloseAudioInfoPopup() {
        if (!audioInfoPopup_) return;
        HWND popup = audioInfoPopup_;
        audioInfoPopup_ = nullptr;
        DestroyWindow(popup);
    }

    static const std::wstring& AudioInfoBuildLabel() {
        static const std::wstring label = L"\u00b7  " + audio_info::BuildLabel(__DATE__, __TIME__);
        return label;
    }

    struct AudioInfoGeometry {
        int width = 1, height = 1;
        REAL scale = 1, leftWidth = 0, rightWidth = 0, titleWidth = 0;
    };
    AudioInfoGeometry audioInfoGeometry_;
    // Measure the very same GDI+ fonts used for drawing. No fixed column
    // widths, no text trimming; both columns fit their own longest strings.
    AudioInfoGeometry MeasureAudioInfo(const audio_info::View& view, REAL scale) const {
        Bitmap bitmap(1, 1, PixelFormat32bppARGB);
        Graphics g(&bitmap);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Font font(L"Verdana", 19.0f*scale, FontStyleRegular, UnitPixel);
        Font heading(L"Verdana", 17.0f*scale, FontStyleRegular, UnitPixel);
        Font title(L"Verdana", 20.0f*scale, FontStyleBold, UnitPixel);
        StringFormat format;
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        const auto width = [&](const std::wstring& s, Font& f) {
            RectF bounds;
            g.MeasureString(s.c_str(), -1, &f, PointF(0, 0), &format, &bounds);
            return std::ceil(bounds.Width);
        };
        const auto column = [&](const std::vector<audio_info::Row>& rows) {
            REAL w = 0, h = 0;
            for (const auto& r : rows) {
                w = std::max(w, r.value.empty() ? width(r.label, heading) :
                    width(r.label, font) + 14*scale + width(r.value, font));
                h += (r.value.empty() ? 29 : 24)*scale;
            }
            return std::pair<REAL, REAL>{w, h};
        };
        const auto left = column(view.left), right = column(view.right);
        const REAL titleWidth = width(view.title, title);
        const REAL contentWidth = std::max({left.first+right.first+28*scale,
            titleWidth+6*scale+width(AudioInfoBuildLabel(), heading)+18*scale+width(view.status, font),
            width(view.output, heading), width(view.detail, title), width(view.dataRate, heading)});
        return {static_cast<int>(std::ceil(contentWidth+28*scale)),
                static_cast<int>(std::ceil(std::max(left.second,right.second)+(view.dataRate.empty() ? 104 : 122)*scale)),
                scale, left.first, right.first, titleWidth};
    }

    void PositionAudioInfoPopup() {
        if (!audioInfoPopup_ || !window) return;
        RECT owner{}; GetWindowRect(window, &owner);
        MONITORINFO mi{sizeof(mi)};
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &mi))
            mi.rcWork = RECT{0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
        const RECT work = mi.rcWork;
        const int workW = std::max(1, RectWidth(work)), workH = std::max(1, RectHeight(work));
        auto geom = MeasureAudioInfo(audioInfoView_, uiScale_);
        // Small displays: fit proportionally rather than truncate text.
        if (geom.width > workW || geom.height > workH) {
            const REAL fit = std::min(static_cast<REAL>(workW)/geom.width, static_cast<REAL>(workH)/geom.height);
            geom = MeasureAudioInfo(audioInfoView_, uiScale_*fit*0.98f);
        }
        audioInfoGeometry_ = geom;
        const int w = geom.width, h = geom.height, gap = 8;
        int x = static_cast<int>(owner.right) + gap, y = static_cast<int>(owner.top);
        if (x + w > work.right) {
            if (owner.left - gap - w >= work.left) x = static_cast<int>(owner.left) - gap - w;
            else if (owner.bottom + gap + h <= work.bottom) { x = static_cast<int>(owner.left); y = static_cast<int>(owner.bottom) + gap; }
            else if (owner.top - gap - h >= work.top) { x = static_cast<int>(owner.left); y = static_cast<int>(owner.top) - gap - h; }
        }
        x = std::clamp(x, static_cast<int>(work.left), std::max(static_cast<int>(work.left), static_cast<int>(work.right)-w));
        y = std::clamp(y, static_cast<int>(work.top), std::max(static_cast<int>(work.top), static_cast<int>(work.bottom)-h));
        const int radius = std::max(2, static_cast<int>(20*geom.scale));
        HRGN region = CreateRoundRectRgn(0, 0, w+1, h+1, radius, radius);
        if (region && !SetWindowRgn(audioInfoPopup_, region, TRUE)) DeleteObject(region);
        SetWindowPos(audioInfoPopup_, HWND_TOP, x, y, w, h, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
        InvalidateRect(audioInfoPopup_, nullptr, FALSE);
    }

    void RefreshAudioInfoPopup() {
        if (!audioInfoPopup_) return;
        auto view = CurrentAudioInfo();
        if (view == audioInfoView_) return;
        audioInfoView_ = std::move(view);
        PositionAudioInfoPopup();
    }

    void ToggleAudioInfoPopup() {
        if (audioInfoPopup_) { CloseAudioInfoPopup(); return; }
        CloseInstrumentPopup();
        ClosePlaylistPopup();
        themePopupOpen_ = configPopupOpen_ = opacityPopupOpen_ = dspPopupOpen_ = false;
        audioInfoView_ = CurrentAudioInfo();
        audioInfoPopup_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kAudioInfoPopupClassName, L"Audio Engine Infos", WS_POPUP,
            0, 0, 1, 1, window, nullptr, instance_, this);
        if (!audioInfoPopup_) return;
        SetLayeredWindowAttributes(audioInfoPopup_, 0, static_cast<BYTE>((opacityPercent_*255+50)/100), LWA_ALPHA);
        PositionAudioInfoPopup();
    }

    void PaintAudioInfoPopup(HWND popup) {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(popup, &ps);
        RECT rc{}; GetClientRect(popup, &rc);
        const int w = RectWidth(rc), h = RectHeight(rc);
        if (w > 0 && h > 0) {
            Bitmap bitmap(w, h, PixelFormat32bppPARGB);
            if (bitmap.GetLastStatus() == Ok) {
                Graphics g(&bitmap);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                const REAL s = audioInfoGeometry_.scale, pad = 14*s;
                const RectF pane(0, 0, static_cast<REAL>(w), static_cast<REAL>(h));
                g.Clear(ThemeColor(255,39,47,67));
                LinearGradientBrush glass(pane, ThemeColor(255,65,74,92), ThemeColor(255,39,47,67), 90.0f);
                g.FillRectangle(&glass, pane);
                Font font(L"Verdana",19*s,FontStyleRegular,UnitPixel);
                Font heading(L"Verdana",17*s,FontStyleRegular,UnitPixel);
                Font title(L"Verdana",20*s,FontStyleBold,UnitPixel);
                SolidBrush label(ThemeColor(255,184,197,215)), value(ThemeColor(255,224,231,241)), accent(ThemeColor(255,150,171,197));
                Pen line(ThemeColor(100,132,147,165), std::max(1.0f,s));
                const auto text = [&](const std::wstring& str, Font& f, SolidBrush& b, REAL x, REAL y, REAL width, REAL height, StringAlignment align) {
                    StringFormat fmt; fmt.SetFormatFlags(StringFormatFlagsNoWrap);
                    fmt.SetAlignment(align); fmt.SetLineAlignment(StringAlignmentCenter);
                    g.DrawString(str.c_str(),-1,&f,RectF(x,y,width,height),&fmt,&b);
                };
                const auto sep = [&](REAL x, REAL y, REAL width) { g.DrawLine(&line,x,y,x+width,y); };
                const REAL inner = w-2*pad;
                const REAL titleWidth = audioInfoGeometry_.titleWidth;
                text(audioInfoView_.title,title,value,pad,6*s,titleWidth,28*s,StringAlignmentNear);
                const REAL buildX = pad+titleWidth+6*s;
                text(AudioInfoBuildLabel(),heading,label,buildX,6*s,
                     std::max(0.0f, w-pad-buildX),28*s,StringAlignmentNear);
                text(audioInfoView_.status,font,label,pad,6*s,inner,28*s,StringAlignmentFar);
                sep(pad,36*s,inner);
                const auto drawCol = [&](const std::vector<audio_info::Row>& rows, REAL x, REAL width) {
                    REAL y=40*s;
                    for (const auto& r : rows) {
                        if (r.value.empty()) {
                            if (y > 40*s) sep(x,y+2*s,width);
                            text(r.label,heading,accent,x,y+3*s,width,24*s,StringAlignmentNear);
                            y+=29*s;
                        } else {
                            text(r.label,font,label,x,y,width,24*s,StringAlignmentNear);
                            text(r.value,font,value,x,y,width,24*s,StringAlignmentFar);
                            y+=24*s;
                        }
                    }
                };
                drawCol(audioInfoView_.left,pad,audioInfoGeometry_.leftWidth);
                drawCol(audioInfoView_.right,pad+audioInfoGeometry_.leftWidth+28*s,audioInfoGeometry_.rightWidth);
                const REAL footer=h-(audioInfoView_.dataRate.empty() ? 58 : 76)*s;
                sep(pad,footer,inner);
                text(audioInfoView_.output,heading,accent,pad,footer+3*s,inner,23*s,StringAlignmentCenter);
                text(audioInfoView_.detail,title,value,pad,footer+25*s,inner,29*s,StringAlignmentCenter);
                if (!audioInfoView_.dataRate.empty())
                    text(audioInfoView_.dataRate,heading,label,pad,footer+53*s,inner,19*s,StringAlignmentCenter);
                Graphics output(dc);
                output.DrawImage(&bitmap,0,0,w,h);
            }
        }
        EndPaint(popup,&ps);
    }

    LRESULT HandleAudioInfoPopup(HWND popup, UINT message, WPARAM w, LPARAM l) {
        switch (message) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT: PaintAudioInfoPopup(popup); return 0;
        case WM_NCDESTROY:
            if (popup == audioInfoPopup_) audioInfoPopup_ = nullptr;
            break;
        }
        return DefWindowProcW(popup,message,w,l);
    }

    void CloseInstrumentPopup() {
        if (instrumentPopupWindow_) {
            HWND popup = instrumentPopupWindow_;
            instrumentPopupWindow_ = nullptr;
            DestroyWindow(popup);
        }
        instrumentNames_.clear();
        instrumentPopupInkInsets_.clear();
        instrumentPopupInkWidths_.clear();
        instrumentScroll_ = 0;
    }

    void ClosePlaylistPopup() {
        if (playlistPopupWindow_) {
            HWND popup = playlistPopupWindow_;
            playlistPopupWindow_ = nullptr;
            DestroyWindow(popup);
        }
        playlistHover_ = -1;
        playlistWheelRemainder_ = 0;
        playlistScroll_ = 0;
        playlistMeasuredScroll_ = -1;
        playlistMeasuredHeight_ = 0;
    }

    void MeasurePlaylistPopupWidth(int height) {
        const int rows = playlistpopup::VisibleRows(height);
        const auto metrics = playlistpopup::MetricsForHeight(height);
        if (playlistMeasuredScroll_ == playlistScroll_ &&
            playlistMeasuredHeight_ == height) return;
        // Use the same physical pixel font and rendering hint as WM_PAINT.
        Bitmap bitmap(1, 1, PixelFormat32bppARGB);
        Graphics g(&bitmap);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        Font font(L"Verdana", metrics.fontPixels, FontStyleRegular, UnitPixel);
        StringFormat format;
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        format.SetAlignment(StringAlignmentNear);
        format.SetTrimming(StringTrimmingNone);
        const auto measure = [&](const std::wstring& text) {
            RectF bounds(0, 0, 0, 0);
            g.MeasureString(text.c_str(), -1, &font, PointF(0.0f, 0.0f),
                            &format, &bounds);
            return std::max(0, static_cast<int>(std::ceil(bounds.Width)));
        };
        // Fixed numbering column across the entire list, even while scrolling.
        playlistNumberWidth_ = measure(std::to_wstring(tracks_.size()) + L".");
        int widestInk = 0;
        for (int row = 0; row < rows; ++row) {
            const size_t i = static_cast<size_t>(playlistScroll_ + row);
            if (i >= tracks_.size()) break;
            const auto filename = DisplayFileName(tracks_[i].path);
            const int measured = measure(filename);
            // Measure actual glyph pixels, just as in the i-popup. Use a
            // larger canvas for long archive member names; use the layout
            // measurement if the raster is unavailable or would be clipped.
            int inkRight = measured;
            if (measured > 0 && measured <= 16320) {
                const int canvasWidth = std::max(128, measured + 64);
                const auto ink = MeasurePopupInk(filename, canvasWidth, metrics.rowHeight,
                                                  metrics.fontPixels);
                if (ink.inkWidth > 0 && ink.leftInset + ink.inkWidth < canvasWidth - 32)
                    inkRight = ink.leftInset + ink.inkWidth;
            }
            widestInk = std::max(widestInk, inkRight);
        }
        playlistContentWidth_ = playlistpopup::ContentWidth(playlistNumberWidth_, widestInk);
        playlistMeasuredScroll_ = playlistScroll_;
        playlistMeasuredHeight_ = height;
    }

    void PositionPlaylistPopup() {
        if (!playlistPopupWindow_ || !window) return;
        RECT owner{};
        if (!GetWindowRect(window, &owner)) return;
        MONITORINFO monitor{ sizeof(monitor) };
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
            monitor.rcWork = RECT{ 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        const RECT work = monitor.rcWork;
        const int playerWidth = RectWidth(owner);
        const int height = RectHeight(owner); // exactly the same height as the player
        const int workWidth = RectWidth(work);
        // Size to visible text using the same compact font as WM_PAINT.
        const bool resized = playlistMeasuredHeight_ > 0 && playlistMeasuredHeight_ != height;
        if (resized) {
            playlistScroll_ = playlistpopup::ResizeScroll(playlistScroll_, index_,
                tracks_.size(), playlistMeasuredHeight_, height);
            playlistHover_ = -1;
        } else {
            playlistScroll_ = playlistpopup::ClampScroll(playlistScroll_, tracks_.size(), height);
        }
        MeasurePlaylistPopupWidth(height);
        const int remaining = workWidth - playerWidth - kInstrumentPopupRightGap;
        const int width = playlistpopup::FitWidth(playlistContentWidth_, remaining);
        // On a sufficiently wide monitor, shift the player left rather than
        // opening the list on the wrong side or outside the work area.
        if (playerWidth + kInstrumentPopupRightGap + width <= workWidth) {
            const int rightmostLeft = static_cast<int>(work.right) - playerWidth -
                                      kInstrumentPopupRightGap - width;
            if (owner.left > rightmostLeft) {
                SetWindowPos(window, nullptr, rightmostLeft, owner.top, 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                GetWindowRect(window, &owner);
            }
        }
        const int x = static_cast<int>(owner.right) + kInstrumentPopupRightGap;
        const int y = std::clamp(static_cast<int>(owner.top),
                                 static_cast<int>(work.top),
                                 std::max(static_cast<int>(work.top),
                                          static_cast<int>(work.bottom) - height));
        HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, 20, 20);
        if (region && !SetWindowRgn(playlistPopupWindow_, region, TRUE)) DeleteObject(region);
        SetWindowPos(playlistPopupWindow_, HWND_TOP, x, y, width, height,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
        if (resized) InvalidateRect(playlistPopupWindow_, nullptr, FALSE);
    }

    void EnsurePlaylistSelectionVisible() {
        if (!playlistPopupWindow_) return;
        RECT client{};
        GetClientRect(playlistPopupWindow_, &client);
        const int oldScroll = playlistScroll_;
        playlistScroll_ = playlistpopup::EnsureVisible(
            playlistScroll_, index_, tracks_.size(), RectHeight(client));
        if (playlistScroll_ != oldScroll) PositionPlaylistPopup();
        playlistHover_ = -1;
        InvalidateRect(playlistPopupWindow_, nullptr, FALSE);
    }

    void TogglePlaylistPopup() {
        CloseAudioInfoPopup();
        if (playlistPopupWindow_) { ClosePlaylistPopup(); Invalidate(); return; }
        if (tracks_.empty()) return;
        CloseInstrumentPopup();
        themePopupOpen_ = opacityPopupOpen_ = false;
        configPopupOpen_ = false;
        dspPopupOpen_ = false;
        playlistWheelRemainder_ = 0;
        playlistHover_ = -1;
        playlistPopupWindow_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kPlaylistPopupClassName, L"", WS_POPUP,
            0, 0, 1, 1, window, nullptr, instance_, this);
        if (!playlistPopupWindow_) return;
        const BYTE alpha = static_cast<BYTE>((opacityPercent_ * 255 + 50) / 100);
        SetLayeredWindowAttributes(playlistPopupWindow_, 0, alpha, LWA_ALPHA);
        RECT owner{};
        GetWindowRect(window, &owner);
        playlistScroll_ = playlistpopup::InitialScroll(index_, tracks_.size(), RectHeight(owner));
        playlistMeasuredScroll_ = -1;
        PositionPlaylistPopup();
        InvalidateRect(playlistPopupWindow_, nullptr, FALSE);
        Invalidate();
    }

    void PaintPlaylistPopup(HWND popup) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(popup, &ps);
        RECT client{};
        GetClientRect(popup, &client);
        const int w = RectWidth(client), h = RectHeight(client);
        if (w > 0 && h > 0) {
            HDC memory = CreateCompatibleDC(hdc);
            if (memory) {
                HBITMAP image = CreateCompatibleBitmap(hdc, w, h);
                if (image) {
                    HGDIOBJ previous = SelectObject(memory, image);
                    {
                        Graphics g(memory);
                        g.SetSmoothingMode(SmoothingModeAntiAlias);
                        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                        const RectF pane(0.0f, 0.0f, static_cast<REAL>(w), static_cast<REAL>(h));
                        GraphicsPath rounded;
                        AddRoundedRectangle(rounded, pane, 10.0f);
                        LinearGradientBrush glass(pane, ThemeColor(255, 65, 74, 92),
                                                      ThemeColor(255, 39, 47, 67), 90.0f);
                        g.FillPath(&glass, &rounded);
                        Pen edge(ThemeColor(135, 235, 240, 255), 1.0f);
                        g.DrawPath(&edge, &rounded);
                        // Keep the glass palette and Verdana face, with compact
                        // physical-pixel rows/fonts for each player height.
                        const auto metrics = playlistpopup::MetricsForHeight(h);
                        Font font(L"Verdana", metrics.fontPixels, FontStyleRegular, UnitPixel);
                        const REAL rowHeight = static_cast<REAL>(metrics.rowHeight);
                        const REAL pointOffset = std::max<REAL>(0.0f,
                            (rowHeight - font.GetHeight(&g)) * 0.5f);
                        // High Contrast White: fixed light ink on every
                        // theme, with a slightly softer numbering column.
                        const auto filenameRgb = playlistpopup::kFilenameInk;
                        const auto numberRgb = playlistpopup::kNumberInk;
                        const auto selectedNumberRgb = playlistpopup::kSelectedNumberInk;
                        SolidBrush filenameInk(Color(255, filenameRgb.r, filenameRgb.g, filenameRgb.b));
                        SolidBrush numberInk(Color(255, numberRgb.r, numberRgb.g, numberRgb.b));
                        SolidBrush selectedNumberInk(Color(255, selectedNumberRgb.r,
                            selectedNumberRgb.g, selectedNumberRgb.b));
                        // GDI+ must draw the track number and the filename in
                        // independent rectangles. A single "<number>. <name>"
                        // string shifts the filename at 10/100/1000 tracks.
                        StringFormat numberFormat;
                        numberFormat.SetFormatFlags(StringFormatFlagsNoWrap);
                        numberFormat.SetAlignment(StringAlignmentFar);
                        numberFormat.SetLineAlignment(StringAlignmentCenter);
                        StringFormat filenameFormat;
                        filenameFormat.SetFormatFlags(StringFormatFlagsNoWrap);
                        filenameFormat.SetAlignment(StringAlignmentNear);
                        filenameFormat.SetLineAlignment(StringAlignmentCenter);
                        filenameFormat.SetTrimming(StringTrimmingEllipsisCharacter);
                        StringFormat fullFilenameFormat;
                        fullFilenameFormat.SetFormatFlags(StringFormatFlagsNoWrap);
                        fullFilenameFormat.SetAlignment(StringAlignmentNear);
                        fullFilenameFormat.SetTrimming(StringTrimmingNone);
                        const auto columns = playlistpopup::CalculateTextColumns(
                            w, playlistNumberWidth_);
                        const int visible = playlistpopup::VisibleRows(h);
                        for (int row = 0; row < visible; ++row) {
                            const int i = playlistScroll_ + row;
                            if (i < 0 || static_cast<size_t>(i) >= tracks_.size()) break;
                            const REAL y = static_cast<REAL>(playlistpopup::RowTop(row, h));
                            const bool current = static_cast<size_t>(i) == index_;
                            const bool hover = i == playlistHover_;
                            if (current || hover) {
                                constexpr int inset = playlistpopup::kHighlightInset;
                                const RectF mark(static_cast<REAL>(inset), y,
                                    static_cast<REAL>(std::max(0, w - 2 * inset)), rowHeight);
                                SolidBrush highlight(current ? ThemeColor(53, 215, 229, 245)
                                                             : ThemeColor(25, 224, 232, 245));
                                g.FillRectangle(&highlight, mark);
                            }
                            const std::wstring number = std::to_wstring(i + 1) + L".";
                            const std::wstring filename =
                                DisplayFileName(tracks_[static_cast<size_t>(i)].path);
                            const RectF numberRect(static_cast<REAL>(columns.numberLeft),
                                                   y,
                                                   static_cast<REAL>(columns.numberWidth),
                                                   rowHeight);
                            const RectF filenameRect(static_cast<REAL>(columns.filenameLeft),
                                                     y,
                                                     static_cast<REAL>(columns.filenameWidth),
                                                     rowHeight);
                            SolidBrush& indexInk = current ? selectedNumberInk : numberInk;
                            g.DrawString(number.c_str(), -1, &font, numberRect, &numberFormat, &indexInk);
                            // A point origin avoids GDI+ layout padding cutting
                            // off a name that fits exactly by its painted pixels.
                            // Keep ellipsis trimming if monitor space limits width.
                            if (w >= playlistContentWidth_) {
                                g.DrawString(filename.c_str(), -1, &font,
                                             PointF(filenameRect.X, filenameRect.Y + pointOffset),
                                             &fullFilenameFormat, &filenameInk);
                            } else if (columns.filenameWidth > 0) {
                                g.DrawString(filename.c_str(), -1, &font,
                                             filenameRect, &filenameFormat, &filenameInk);
                            }
                        }
                    }
                    BitBlt(hdc, 0, 0, w, h, memory, 0, 0, SRCCOPY);
                    SelectObject(memory, previous);
                    DeleteObject(image);
                }
                DeleteDC(memory);
            }
        }
        EndPaint(popup, &ps);
    }

    // Use the same stop/restart sequencing as Prev/Next. A click always
    // starts playback, even when the player was previously idle or paused.
    void PlayPlaylistPosition(size_t selectedIndex) {
        if (selectedIndex >= tracks_.size()) return;
        ClosePlaylistPopup();
        pauseAfterCodecSwitch_ = false;
        StopWorkerForSwitch();
        playlistNavigation_.Reset();
        index_ = selectedIndex;
        pendingStart_ = true;
        SelectCurrentMetadata();
        if (state_ == PlaybackState::Idle) Start();
        else SetStatus(L"Wechsle Titel ...");
        Invalidate();
    }

    LRESULT HandlePlaylistPopup(HWND popup, UINT message, WPARAM w, LPARAM l) {
        switch (message) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT: PaintPlaylistPopup(popup); return 0;
        case WM_SETCURSOR: {
            POINT pt{};
            RECT client{};
            if (GetCursorPos(&pt) && ScreenToClient(popup, &pt) &&
                GetClientRect(popup, &client) &&
                playlistpopup::RowAt(pt.x, pt.y, RectWidth(client), RectHeight(client),
                                     playlistScroll_, tracks_.size()) >= 0) {
                SetCursor(LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
            return DefWindowProcW(popup, message, w, l);
        }
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT ev{ sizeof(ev), TME_LEAVE, popup, 0 };
            TrackMouseEvent(&ev);
            RECT client{};
            GetClientRect(popup, &client);
            const int hovering = playlistpopup::RowAt(
                GET_X_LPARAM(l), GET_Y_LPARAM(l), RectWidth(client), RectHeight(client),
                playlistScroll_, tracks_.size());
            if (hovering != playlistHover_) {
                playlistHover_ = hovering;
                InvalidateRect(popup, nullptr, FALSE);
            }
            return 0;
        }
        case WM_MOUSELEAVE:
            playlistHover_ = -1;
            InvalidateRect(popup, nullptr, FALSE);
            return 0;
        case WM_MOUSEWHEEL: {
            RECT client{};
            GetClientRect(popup, &client);
            const int notches = playlistpopup::WheelNotches(
                GET_WHEEL_DELTA_WPARAM(w), playlistWheelRemainder_);
            const bool fast = (GET_KEYSTATE_WPARAM(w) & MK_RBUTTON) != 0;
            if (notches) {
                const int oldScroll = playlistScroll_;
                playlistScroll_ = playlistpopup::ScrollWheel(
                    playlistScroll_, notches, tracks_.size(), RectHeight(client), fast);
                if (playlistScroll_ != oldScroll) PositionPlaylistPopup();
                playlistHover_ = -1;
                InvalidateRect(popup, nullptr, FALSE);
            }
            return 0;
        }
        case WM_LBUTTONUP: return 0;
        case WM_LBUTTONDOWN: {
            RECT client{};
            GetClientRect(popup, &client);
            const int selected = playlistpopup::RowAt(
                GET_X_LPARAM(l), GET_Y_LPARAM(l), RectWidth(client), RectHeight(client),
                playlistScroll_, tracks_.size());
            if (selected >= 0) PlayPlaylistPosition(static_cast<size_t>(selected));
            return 0;
        }
        case WM_NCDESTROY:
            if (popup == playlistPopupWindow_) playlistPopupWindow_ = nullptr;
            return DefWindowProcW(popup, message, w, l);
        default: return DefWindowProcW(popup, message, w, l);
        }
    }

    // Measure the *visible pixels* of the same GDI+ Verdana DrawString
    // operation used to paint the popup. MeasureString includes font side
    // bearings/overhang and may reserve invisible space, which made the
    // right edge look much farther from the text than the left edge.
    // The instrument popup keeps its original physical font size; the playlist
    // supplies its compact row/font metrics explicitly.
    struct PopupInkMetrics {
        int leftInset = 0; // painted glyph's left edge relative to DrawString origin
        int inkWidth = 0;  // width of the painted glyph pixels
    };

    static PopupInkMetrics MeasurePopupInk(const std::wstring& value, int canvasWidth = 1024,
                                           int canvasHeight = kInstrumentPopupRowHeight,
                                           REAL fontPixels = 13.5f) {
        if (value.empty()) return {};
        constexpr int originX = 32;
        Bitmap bitmap(canvasWidth, canvasHeight, PixelFormat32bppARGB);
        if (bitmap.GetLastStatus() != Ok) return {};
        Graphics inkGraphics(&bitmap);
        inkGraphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        inkGraphics.Clear(Color(0, 0, 0, 0));
        Font font(L"Verdana", fontPixels, FontStyleRegular, UnitPixel);
        SolidBrush white(Color(255, 255, 255, 255));
        StringFormat format;
        format.SetFormatFlags(StringFormatFlagsNoWrap);
        format.SetTrimming(StringTrimmingNone);
        if (inkGraphics.DrawString(value.c_str(), -1, &font,
                                   PointF(static_cast<REAL>(originX), 0.0f),
                                   &format, &white) != Ok) return {};
        Rect lockRect(0, 0, canvasWidth, canvasHeight);
        BitmapData data{};
        if (bitmap.LockBits(&lockRect, ImageLockModeRead, PixelFormat32bppARGB,
                            &data) != Ok) return {};
        int first = canvasWidth;
        int last = -1;
        for (int y = 0; y < canvasHeight; ++y) {
            const auto* line = static_cast<const std::uint8_t*>(data.Scan0) +
                               static_cast<std::ptrdiff_t>(y) * data.Stride;
            for (int x = 0; x < canvasWidth; ++x) {
                // With PixelFormat32bppARGB the fourth byte is alpha.
                if (line[static_cast<size_t>(x) * 4 + 3] > 0) {
                    first = std::min(first, x);
                    last = std::max(last, x);
                }
            }
        }
        bitmap.UnlockBits(&data);
        if (last < first) return {};
        return { first - originX, last - first + 1 };
    }

    void MeasureInstrumentPopupWidth(int visibleRows) {
        // Pixel bounds are cached once per popup opening, so moving the
        // player window doesn't trigger expensive text rasterization.
        int widestInk = 0;
        for (int row = 0; row < visibleRows; ++row) {
            const size_t index = static_cast<size_t>(instrumentScroll_ + row);
            if (index >= instrumentPopupInkWidths_.size()) break;
            widestInk = std::max(widestInk, instrumentPopupInkWidths_[index]);
        }
        // The optical margin on each side is the same 12 physical pixels.
        // No artificial minimum width beyond those two margins.
        instrumentPopupWidth_ = std::min(kInstrumentPopupMaxWidth,
            std::max(1, widestInk + 2 * kInstrumentPopupHorizontalPadding));
    }

    int VisibleInstrumentRows() const {
        if (!instrumentPopupWindow_) return 1;
        RECT client{};
        GetClientRect(instrumentPopupWindow_, &client);
        return std::max(1, (RectHeight(client) - 2 * kInstrumentPopupPadding) /
                           kInstrumentPopupRowHeight);
    }

    void PositionInstrumentPopup() {
        if (!instrumentPopupWindow_ || !window) return;
        RECT owner{};
        GetWindowRect(window, &owner);
        MONITORINFO monitor{ sizeof(monitor) };
        if (!GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor))
            monitor.rcWork = RECT{ 0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN) };
        const RECT work = monitor.rcWork;
        // Screen/window coordinates are LONG in Win32; use int consistently
        // for pixel calculations so this compiles with MSVC x64.
        const int workLeft = static_cast<int>(work.left);
        const int workRight = static_cast<int>(work.right);
        const int workTop = static_cast<int>(work.top);
        const int workBottom = static_cast<int>(work.bottom);
        const int desiredHeight = std::min(kInstrumentPopupMaxHeight,
            2 * kInstrumentPopupPadding +
            static_cast<int>(instrumentNames_.size()) * kInstrumentPopupRowHeight);
        const int height = std::max(1, std::min(desiredHeight, workBottom - workTop));
        const int visibleRows = std::max(1,
            (height - 2 * kInstrumentPopupPadding) / kInstrumentPopupRowHeight);
        // Size to the text actually visible at the current scroll position.
        // Previously invisible trailing spaces and off-screen long entries
        // could leave a large, apparently empty area at the right edge.
        MeasureInstrumentPopupWidth(visibleRows);
        const int workWidth = workRight - workLeft;
        const int playerWidth = RectWidth(owner);
        // Keep both windows on the same display whenever its work area is
        // wide enough. On narrower screens use as much room as is available.
        const int maxRightWidth = workWidth - playerWidth - kInstrumentPopupRightGap;
        const int width = std::max(1, std::min(instrumentPopupWidth_,
            maxRightWidth > 0 ? maxRightWidth : instrumentPopupWidth_));

        // The info popup ALWAYS goes to the RIGHT of the player, never above
        // or below it. If needed, shift the player left just enough that the
        // full popup can be seen, rather than switching the popup's side.
        if (playerWidth + kInstrumentPopupRightGap + width <= workWidth) {
            const int rightmostPlayerLeft = workRight - playerWidth -
                                            kInstrumentPopupRightGap - width;
            const int ownerLeft = static_cast<int>(owner.left);
            if (ownerLeft > rightmostPlayerLeft) {
                SetWindowPos(window, nullptr, rightmostPlayerLeft,
                             static_cast<int>(owner.top), 0, 0,
                             SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
                // WM_WINDOWPOSCHANGED also updates the popup while the owner
                // is moving. Fetch the final rectangle for this placement.
                GetWindowRect(window, &owner);
            }
        }

        const int x = static_cast<int>(owner.right) + kInstrumentPopupRightGap;
        // Align tops where possible. Vertical clamping never changes sides.
        const int y = std::clamp(static_cast<int>(owner.top), workTop,
                                 std::max(workTop, workBottom - height));
        HRGN region = CreateRoundRectRgn(0, 0, width + 1, height + 1, 20, 20);
        if (region && !SetWindowRgn(instrumentPopupWindow_, region, TRUE)) DeleteObject(region);
        SetWindowPos(instrumentPopupWindow_, HWND_TOP, x, y, width, height,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }

    void ToggleInstrumentPopup() {
        CloseAudioInfoPopup();
        ClosePlaylistPopup();
        if (instrumentPopupWindow_) { CloseInstrumentPopup(); return; }
        if (!HasInstrumentMetadata()) return;
        const std::wstring ext = fs::path(SelectedPath()).extension().wstring();
        const bool uade = ActiveCodec() == TrackerCodec::Uade;
        // UADE-only formats must not be interpreted as MOD/SID headers.
        const bool nativeInfo = !uade || IsFcTrack() || IsTfmxTrack() ||
                               CurrentFormatFamily() == TrackFormatFamily::Mod;
        if (ActiveCodec()==TrackerCodec::MikMod) {
            instrumentNames_=mikmodInfo_.metadata;
        } else if (currentOpenMPTExtra_ && ActiveCodec()==TrackerCodec::OpenMPT) {
            instrumentNames_=openmptExtraInfo_.metadata;
        } else if (currentAsapFile_ && ActiveCodec()==TrackerCodec::Asap) {
            instrumentNames_=asapInfo_.metadata;
            instrumentNames_.push_back(L"Subsong: "+std::to_wstring(sidSubsong_));
        } else if (currentVgmFile_ && ActiveCodec()==TrackerCodec::Vgm) {
            instrumentNames_=vgmInfo_.metadata;
        } else if (currentGmeFile_) {
            instrumentNames_=gmeInfo_.metadata;
            instrumentNames_.push_back(L"Subsong: "+std::to_wstring(sidSubsong_));
        } else if (ActiveCodec()==TrackerCodec::Sc68) {
            instrumentNames_=sc68Info_.Metadata();
            instrumentNames_.push_back(L"Subsong: "+std::to_wstring(sidSubsong_));
        } else if (ActiveCodec()==TrackerCodec::AtariAudio) {
            instrumentNames_=atariInfo_.Metadata();
        } else if (currentYmFile_) {
            instrumentNames_.clear();
            if (!ymInfo_.title.empty()) instrumentNames_.push_back(L"Titel: " + ymInfo_.title);
            if (!ymInfo_.author.empty()) instrumentNames_.push_back(L"Autor: " + ymInfo_.author);
            instrumentNames_.push_back(L"Format: " + ymInfo_.format);
            instrumentNames_.push_back(ymInfo_.format==L"MIX1" ? L"Decoder: StSound / Digi-Mix" : ymInfo_.format.rfind(L"YMT",0)==0 ? L"Decoder: StSound / YM-Tracker" : L"Decoder: StSound / YM2149");
            instrumentNames_.push_back(L"Kanäle: " + std::to_wstring(ymInfo_.channels));
            if (ymInfo_.clock) instrumentNames_.push_back(L"Chip-Takt: " + std::to_wstring(ymInfo_.clock) + L" Hz");
            if (ymInfo_.frameRate) instrumentNames_.push_back((ymInfo_.format.rfind(L"YMT",0)==0 ? L"Trackerrate: " : L"Registerrate: ") + std::to_wstring(ymInfo_.frameRate) + L" Hz");
            instrumentNames_.push_back(L"Laufzeit: " + TimeString(ymInfo_.DurationSeconds()));
            if (!ymInfo_.comment.empty()) instrumentNames_.push_back(L"Kommentar: " + ymInfo_.comment);
        }
        else if (IsSidTrack() && ActiveCodec() == TrackerCodec::SidplayFP) instrumentNames_ = sidFpInfo_.Metadata();
        else if (!nativeInfo) instrumentNames_.clear();
        else if (SelectedMemory()) {
            if (IsFcTrack()) {
                const auto cached = amigaInfoCache_.find(SelectedCacheKey());
                instrumentNames_ = cached != amigaInfoCache_.end()
                    ? AmigaMetadataFromInfo(cached->second) : std::vector<std::wstring>{};
            } else if (_wcsicmp(ext.c_str(), L".sid") == 0 ||
                       _wcsicmp(ext.c_str(), L".dat") == 0) {
                instrumentNames_ = ReadSidMetadataLinesMemory(*SelectedMemory(), SelectedCompanion().get());
            } else {
                instrumentNames_ = ReadInstrumentNamesMemory(SelectedPath(), *SelectedMemory());
            }
        }
        else if (IsTfmxTrack())
            instrumentNames_ = TfmxMetadata(SelectedPath());
        else if (IsFcTrack()) {
            const auto cached = amigaInfoCache_.find(SelectedCacheKey());
            instrumentNames_ = cached != amigaInfoCache_.end()
                ? AmigaMetadataFromInfo(cached->second)
                : AmigaMetadata(SelectedPath());
        }
        else if (_wcsicmp(ext.c_str(), L".sid") == 0 ||
                 _wcsicmp(ext.c_str(), L".dat") == 0)
            instrumentNames_ = ReadSidMetadataLines(SelectedPath());
        else
            instrumentNames_ = ReadInstrumentNames(SelectedPath());
        if (uade || currentYmFile_ || currentSndhFile_ || currentSc68_ || currentGmeFile_ || currentVgmFile_ || currentAsapFile_) {
            auto lines=uade ? UadeInfoLines() : std::move(instrumentNames_);
            if (currentYmFile_ || currentSndhFile_ || currentSc68_) instrumentNames_.clear();
            // UADE names/credits can be longer than the original popup cap.
            // Wrap only the new metadata; keep other decoder layouts intact.
            std::vector<std::wstring> wrapped;
            for (auto line : lines) {
                while (!line.empty()) {
                    size_t count=line.size();
                    const int maxInk=kInstrumentPopupMaxWidth-2*kInstrumentPopupHorizontalPadding;
                    while (count>1 && MeasurePopupInk(line.substr(0,count)).inkWidth>maxInk)
                        count=(count*3)/4;
                    if (count<line.size()) {
                        const auto space=line.rfind(L' ',count);
                        if (space!=std::wstring::npos && space>0) count=space;
                    }
                    wrapped.push_back(line.substr(0,count));
                    line.erase(0,count);
                    const auto first=line.find_first_not_of(L' ');
                    if (first==std::wstring::npos) break;
                    line.erase(0,first);
                }
            }
            lines=std::move(wrapped);
            lines.insert(lines.end(),instrumentNames_.begin(),instrumentNames_.end());
            instrumentNames_=std::move(lines);
        }
        // Show the actual opened output stream, never probe driver capabilities.
        if (audio_.IsOpen()) {
            const AudioSettings cfg = audio_.Settings();
            instrumentNames_.insert(instrumentNames_.begin(), std::wstring(L"Audio: ") +
                (cfg.sampleRate == 48000 ? L"48 kHz / " : L"44,1 kHz / ") +
                (cfg.outputBits == 32 ? L"32 Bit Float" : L"16 Bit PCM"));
        } else {
            instrumentNames_.insert(instrumentNames_.begin(), L"Audioausgabe nicht aktiv");
        }
        if (instrumentNames_.empty()) return;
        instrumentScroll_ = 0;
        // Remove invisible leading/trailing whitespace from metadata lines.
        // Such padding must not inflate the bubble's right margin.
        for (std::wstring& line : instrumentNames_) {
            constexpr wchar_t whitespace[] = L" \t\r\n";
            const size_t first = line.find_first_not_of(whitespace);
            if (first == std::wstring::npos) { line.clear(); continue; }
            const size_t last = line.find_last_not_of(whitespace);
            line = line.substr(first, last - first + 1);
        }
        instrumentNames_.erase(std::remove_if(instrumentNames_.begin(), instrumentNames_.end(),
            [](const std::wstring& line) { return line.empty(); }), instrumentNames_.end());
        if (instrumentNames_.empty()) return;
        // Cache the actual rendered widths/bearings once; each scroll step
        // then fits the bubble to the rows visible at that position.
        instrumentPopupInkInsets_.clear();
        instrumentPopupInkWidths_.clear();
        instrumentPopupInkInsets_.reserve(instrumentNames_.size());
        instrumentPopupInkWidths_.reserve(instrumentNames_.size());
        for (const auto& name : instrumentNames_) {
            const PopupInkMetrics ink = MeasurePopupInk(name);
            instrumentPopupInkInsets_.push_back(ink.leftInset);
            instrumentPopupInkWidths_.push_back(ink.inkWidth);
        }
        themePopupOpen_ = opacityPopupOpen_ = dspPopupOpen_ = false;
        instrumentPopupWindow_ = CreateWindowExW(
            WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
            kInstrumentPopupClassName, L"", WS_POPUP,
            0, 0, 1, 1, window, nullptr, instance_, this);
        if (!instrumentPopupWindow_) { instrumentNames_.clear(); return; }
        const BYTE alpha = static_cast<BYTE>((opacityPercent_ * 255 + 50) / 100);
        SetLayeredWindowAttributes(instrumentPopupWindow_, 0, alpha, LWA_ALPHA);
        PositionInstrumentPopup();
    }

    void PaintInstrumentPopup(HWND popup) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(popup, &ps);
        RECT client{};
        GetClientRect(popup, &client);
        const int w = RectWidth(client), h = RectHeight(client);
        if (w > 0 && h > 0) {
            HDC memory = CreateCompatibleDC(hdc);
            HBITMAP image = CreateCompatibleBitmap(hdc, w, h);
            HGDIOBJ previous = SelectObject(memory, image);
            {
                Graphics g(memory);
                g.SetSmoothingMode(SmoothingModeAntiAlias);
                g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
                const RectF pane(0.0f, 0.0f, static_cast<REAL>(w), static_cast<REAL>(h));
                GraphicsPath rounded;
                AddRoundedRectangle(rounded, pane, 10.0f);
                LinearGradientBrush glass(pane, ThemeColor(255, 65, 74, 92),
                                              ThemeColor(255, 39, 47, 67), 90.0f);
                g.FillPath(&glass, &rounded);
                Pen edge(ThemeColor(135, 235, 240, 255), 1.0f);
                g.DrawPath(&edge, &rounded);
                // Compact names (MOD/S3M) or SID/DAT metadata lines.
                // No heading, icons, separators or inter-row padding.
                Font font(L"Verdana", 13.5f, FontStyleRegular, UnitPixel);
                SolidBrush textBrush(ThemeColor(255, 214, 222, 233));
                StringFormat oneLine;
                oneLine.SetFormatFlags(StringFormatFlagsNoWrap);
                oneLine.SetTrimming(StringTrimmingNone);
                const int rowCount = VisibleInstrumentRows();
                for (int row = 0; row < rowCount; ++row) {
                    const size_t i = static_cast<size_t>(instrumentScroll_ + row);
                    if (i >= instrumentNames_.size()) break;
                    const REAL y = static_cast<REAL>(kInstrumentPopupPadding +
                                                    row * kInstrumentPopupRowHeight);
                    const int leftBearing = i < instrumentPopupInkInsets_.size()
                        ? instrumentPopupInkInsets_[i] : 0;
                    const GraphicsState saved = g.Save();
                    // Keep precisely 12 physical pixels between the painted
                    // glyphs and both window edges. Overlong lines are clipped
                    // inside that area rather than inflating the popup.
                    g.SetClip(RectF(static_cast<REAL>(kInstrumentPopupHorizontalPadding), y,
                        static_cast<REAL>(std::max(0,
                            w - 2 * kInstrumentPopupHorizontalPadding)),
                        static_cast<REAL>(kInstrumentPopupRowHeight)), CombineModeIntersect);
                    g.DrawString(instrumentNames_[i].c_str(), -1, &font,
                        PointF(static_cast<REAL>(kInstrumentPopupHorizontalPadding - leftBearing), y),
                        &oneLine, &textBrush);
                    g.Restore(saved);
                }
            }
            BitBlt(hdc, 0, 0, w, h, memory, 0, 0, SRCCOPY);
            SelectObject(memory, previous);
            DeleteObject(image);
            DeleteDC(memory);
        }
        EndPaint(popup, &ps);
    }

    LRESULT HandleInstrumentPopup(HWND popup, UINT message, WPARAM w, LPARAM l) {
        switch (message) {
        case WM_ERASEBKGND: return 1;
        case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
        case WM_PAINT: PaintInstrumentPopup(popup); return 0;
        case WM_MOUSEWHEEL: {
            const int steps = GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA;
            if (steps) {
                const int maxScroll = std::max(0, static_cast<int>(instrumentNames_.size()) -
                                                  VisibleInstrumentRows());
                instrumentScroll_ = std::clamp(instrumentScroll_ - steps * 3, 0, maxScroll);
                // After scrolling, the longest *visible* name may change.
                // Refit the bubble while keeping symmetric horizontal margins.
                PositionInstrumentPopup();
                InvalidateRect(popup, nullptr, FALSE);
            }
            return 0;
        }
        case WM_NCDESTROY:
            if (popup == instrumentPopupWindow_) instrumentPopupWindow_ = nullptr;
            return DefWindowProcW(popup, message, w, l);
        default: return DefWindowProcW(popup, message, w, l);
        }
    }

    void ShowSharedTrackerMetadata(TrackerCodec codec, const std::wstring& name) {
        const bool useOpen=codec==TrackerCodec::OpenMPT;
        const auto& title=useOpen?openmptExtraInfo_.title:mikmodInfo_.title;
        moduleTitle_=title.empty()?fs::path(name).stem().wstring():title;
        const auto mem=mikmodArchiveMemory_?mikmodArchiveMemory_:SelectedMemory();
        const auto size=mem?std::to_wstring((mem->size()+1023ULL)/1024ULL)+L" KB":trackdisplay::SizeInKB(fs::path(SelectedPath()));
        trackDetails_=(size.empty()?L"":L"·"+size)+L"·"+std::to_wstring(useOpen?openmptExtraInfo_.channels:mikmodInfo_.channels)+L" CH·"+(useOpen?openmptExtraInfo_.type:mikmodInfo_.format);
    }

    void SelectCurrentMetadata() {
        // Keep the explicit codec preference across song changes. ActiveCodec()
        // uses the automatic priority for incompatible tracks without discarding
        // the preference, so it applies again to the next compatible track.
        fallbackCodec_.reset();
        codecAttempts_.Reset();
        CloseInstrumentPopup();
        ResetUadeMetadata();
        sidSubsong_ = 0;
        sidSubsongCount_ = 0;
        currentAmigaFile_ = false;
        currentTfmxNative_ = false;
        currentDatUade_ = false;
        currentSidLegacy_ = false;
        selectedFrodoModel_ = 0;
        selectedSidNtsc_ = false;
        sidFpInfo_ = {};
        currentYmFile_ = false;
        currentSndhFile_=currentAtariCompatible_=false; atariInfo_={};
        currentSc68_=false;sc68Info_={};
        currentGmeFile_=false;currentVgmFile_=false;currentAsapFile_=false;gmeInfo_={};vgmInfo_={};asapInfo_={};
        ymInfo_ = {};
        ymArchiveMemory_.reset();
        currentMikModFile_=false;currentArchivedMod_=false;mikmodInfo_={};mikmodArchiveMemory_.reset();
        currentOpenMPTExtra_=false;openmptExtraInfo_={};
        if (HasTrack()) {
            std::wstring archive; size_t archiveIndex=0;
            const bool archived=TfmxSplitPath(SelectedPath(),archive,archiveIndex);
            const auto name=archived ? TfmxTitle(SelectedPath()) : SelectedPath();
            if (MikModNameCandidate(name) || OpenMPTExtraNameCandidate(name)) {
                if (archived) {
                    std::vector<TfmxTune> tunes;std::wstring error;
                    if(ListTfmxTunes(archive,tunes,error,true)&&archiveIndex<tunes.size()&&tunes[archiveIndex].smpl.empty()){
                        currentMikModFile_=MikModNameCandidate(name)&&ReadMikModInfoMemory(tunes[archiveIndex].mdat,name,mikmodInfo_);
                        currentOpenMPTExtra_=OpenMPTExtraNameCandidate(name)&&ReadOpenMPTExtraInfoMemory(tunes[archiveIndex].mdat,openmptExtraInfo_);
                        currentArchivedMod_=CodecExtension(name)==L".mod";
                        if(currentMikModFile_||currentOpenMPTExtra_||currentArchivedMod_)mikmodArchiveMemory_=std::make_shared<const std::vector<uint8_t>>(std::move(tunes[archiveIndex].mdat));
                    }
                } else {
                    currentMikModFile_=MikModNameCandidate(name)&&(SelectedMemory()?ReadMikModInfoMemory(*SelectedMemory(),name,mikmodInfo_):ReadMikModInfo(SelectedPath(),mikmodInfo_));
                    currentOpenMPTExtra_=OpenMPTExtraNameCandidate(name)&&(SelectedMemory()?ReadOpenMPTExtraInfoMemory(*SelectedMemory(),openmptExtraInfo_):ReadOpenMPTExtraInfo(SelectedPath(),openmptExtraInfo_));
                }
                if((currentMikModFile_||currentOpenMPTExtra_)&&MikModOnlyName(name)){
                    ShowSharedTrackerMetadata(ActiveCodec(),name);
                    totalFrames_.store(0,std::memory_order_release);EnsurePlaylistSelectionVisible();Invalidate();return;
                }
            }
            if (GmeNameCandidate(name) || VgmNameCandidate(name) || AsapNameCandidate(name)) {
                if (archived) {
                    std::vector<TfmxTune> tunes; std::wstring error;
                    if (ListTfmxTunes(archive,tunes,error,true) && archiveIndex<tunes.size() && tunes[archiveIndex].smpl.empty()  ) {
                        const auto& data=tunes[archiveIndex].mdat;
                        currentAsapFile_=AsapNameCandidate(name)&&ReadAsapInfoMemory(data,name,asapInfo_);
                        currentVgmFile_=VgmNameCandidate(name)&&ReadVgmInfoMemory(data,name,vgmInfo_);
                        currentGmeFile_=GmeNameCandidate(name)&&ReadGmeInfoMemory(data,name,gmeInfo_);
                        if(currentGmeFile_||currentVgmFile_||currentAsapFile_)ymArchiveMemory_=std::make_shared<const std::vector<uint8_t>>(std::move(tunes[archiveIndex].mdat));
                    }
                } else {
                    currentAsapFile_=AsapNameCandidate(name)&&(SelectedMemory()?ReadAsapInfoMemory(*SelectedMemory(),name,asapInfo_,tracks_[index_].asapSamples.get()):ReadAsapInfo(SelectedPath(),asapInfo_));
                    currentVgmFile_=VgmNameCandidate(name)&&(SelectedMemory()?ReadVgmInfoMemory(*SelectedMemory(),name,vgmInfo_):ReadVgmInfo(SelectedPath(),vgmInfo_));
                    currentGmeFile_=GmeNameCandidate(name)&&(SelectedMemory()?ReadGmeInfoMemory(*SelectedMemory(),name,gmeInfo_):ReadGmeInfo(SelectedPath(),gmeInfo_));
                }
                if(currentGmeFile_||currentVgmFile_||currentAsapFile_) {
                    const auto& info=ActiveCodec()==TrackerCodec::Asap?static_cast<const GmeTrackInfo&>(asapInfo_):ActiveCodec()==TrackerCodec::Vgm?vgmInfo_:gmeInfo_;
                    sidSubsong_=ActiveCodec()==TrackerCodec::Asap?asapInfo_.defaultSong:1;sidSubsongCount_=static_cast<uint16_t>(info.songs);
                    moduleTitle_=info.title.empty()?fs::path(name).stem().wstring():info.title;
                    const auto mem=ymArchiveMemory_?ymArchiveMemory_:SelectedMemory();
                    const auto size=mem?std::to_wstring((mem->size()+1023ULL)/1024ULL)+L" KB":trackdisplay::SizeInKB(fs::path(SelectedPath()));
                    trackDetails_=(size.empty()?L"":L"·"+size)+L"·"+std::to_wstring(info.voices)+L" Voices·"+info.format;
                    totalFrames_.store(0,std::memory_order_release);EnsurePlaylistSelectionVisible();Invalidate();return;
                }
            }
            if (Sc68NameCandidate(name)) {
                // Content validation is independent for both Atari engines.
                // Preserve the established AtariAudio priority for native SNDH.
                if (archived) {
                    std::vector<TfmxTune> tunes;std::wstring error;
                    if(ListTfmxTunes(archive,tunes,error,true)&&archiveIndex<tunes.size()&&tunes[archiveIndex].smpl.empty()){
                        const auto& data=tunes[archiveIndex].mdat;
                        currentAtariCompatible_=SndhNameCandidate(name)&&ReadAtariInfoMemory(data,false,atariInfo_);
                        currentSc68_=ReadSc68InfoMemory(data,sc68Info_);
                        if(currentAtariCompatible_||currentSc68_)ymArchiveMemory_=std::make_shared<const std::vector<uint8_t>>(std::move(tunes[archiveIndex].mdat));
                    }
                } else {
                    const auto mem=SelectedMemory();
                    currentAtariCompatible_=SndhNameCandidate(name)&&(mem?ReadAtariInfoMemory(*mem,false,atariInfo_):ReadAtariInfo(SelectedPath(),false,atariInfo_));
                    currentSc68_=mem?ReadSc68InfoMemory(*mem,sc68Info_):ReadSc68Info(SelectedPath(),sc68Info_);
                }
                currentSndhFile_=currentAtariCompatible_;
                if(currentSc68_||currentSndhFile_) {
                    RefreshCodecMetadata(ActiveCodec(),false);
                    totalFrames_.store(0,std::memory_order_release);EnsurePlaylistSelectionVisible();Invalidate();return;
                }
            }
            if (YmNameCandidate(name)) {
                if (archived) {
                    std::vector<TfmxTune> tunes; std::wstring error;
                    if (ListTfmxTunes(archive,tunes,error,true) && archiveIndex<tunes.size() &&
                        tunes[archiveIndex].smpl.empty() && ReadYmInfoMemory(tunes[archiveIndex].mdat,ymInfo_)) {
                        ymArchiveMemory_=std::make_shared<const std::vector<uint8_t>>(std::move(tunes[archiveIndex].mdat));
                        currentYmFile_=true;
                    }
                } else currentYmFile_=SelectedMemory() ? ReadYmInfoMemory(*SelectedMemory(),ymInfo_) : ReadYmInfo(SelectedPath(),ymInfo_);
                if (currentYmFile_) {
                    const auto mem=ymArchiveMemory_?ymArchiveMemory_:SelectedMemory();
                    currentAtariCompatible_=mem?ReadAtariInfoMemory(*mem,true,atariInfo_):ReadAtariInfo(SelectedPath(),true,atariInfo_);
                    moduleTitle_=ymInfo_.title.empty()?fs::path(name).stem().wstring():ymInfo_.title;
                    const auto size=ymArchiveMemory_ ? std::to_wstring((ymArchiveMemory_->size()+1023ULL)/1024ULL)+L" KB" :
                        SelectedMemory() ? std::to_wstring((SelectedMemory()->size()+1023ULL)/1024ULL)+L" KB" : trackdisplay::SizeInKB(fs::path(SelectedPath()));
                    trackDetails_=(size.empty()?L"":L"·"+size)+std::wstring(L"·")+std::to_wstring(ymInfo_.channels)+L" CH·"+ymInfo_.format;
                    totalFrames_.store(0,std::memory_order_release);
                    EnsurePlaylistSelectionVisible(); Invalidate(); return;
                }
            }
        }
        AmigaTuneInfo amigaInfo;
        bool hasAmigaInfo = false;
        if (HasTrack()) {
            const auto cached = amigaInfoCache_.find(SelectedCacheKey());
            if (cached != amigaInfoCache_.end()) {
                amigaInfo = cached->second;
                hasAmigaInfo = true;
                currentTfmxNative_ = !SelectedMemory() && TfmxIsTrack(SelectedPath());
                currentAmigaFile_ = !currentTfmxNative_;
            } else if (SelectedMemory()) {
                // No disk I/O: inspect the selected ZIP member directly.
                const std::wstring ext = fs::path(SelectedPath()).extension().wstring();
                const bool trackerOrSid = _wcsicmp(ext.c_str(), L".mod") == 0 ||
                    _wcsicmp(ext.c_str(), L".s3m") == 0 ||
                    _wcsicmp(ext.c_str(), L".xm") == 0 || ExtraTrackerName(SelectedPath()) ||
                    _wcsicmp(ext.c_str(), L".sid") == 0 ||
                    _wcsicmp(ext.c_str(), L".dat") == 0;
                if ((!trackerOrSid || TfmxIsTrack(SelectedPath())) && ProbeAmigaMemory(*SelectedMemory(), amigaInfo)) {
                    currentAmigaFile_ = true;
                    hasAmigaInfo = true;
                    amigaInfoCache_.emplace(SelectedCacheKey(), amigaInfo);
                }
            } else if (TfmxIsTrack(SelectedPath())) {
                // Archives use the same actual decoder's metadata/voice count.
                // Probe only the selected entry; never all playlist entries.
                hasAmigaInfo = ReadTfmxTrackInfo(SelectedPath(), amigaInfo);
                currentTfmxNative_ = hasAmigaInfo;
                if (hasAmigaInfo) amigaInfoCache_.emplace(SelectedCacheKey(), amigaInfo);
            } else if (ClassifyTrackCodec(SelectedPath(), false) == TrackFormatFamily::Other &&
                       (UadeCanTry(SelectedPath()) || IsAmigaTrack(SelectedPath())) &&
                       ReadAmigaTrackInfo(SelectedPath(), amigaInfo)) {
                currentAmigaFile_ = true;
                hasAmigaInfo = true;
                amigaInfoCache_.emplace(SelectedCacheKey(), amigaInfo);
            }
        }
        if (IsFcTrack()) {
            sidSubsongCount_ = static_cast<uint16_t>(std::min(65535u, amigaInfo.songs));
            if (sidSubsongCount_ > 0) sidSubsong_ = 1;
        } else if (IsTfmxTrack() && !SelectedMemory()) {
            // Numbered TFMX song-table entries reuse the SID subtune button.
            sidSubsongCount_ = static_cast<uint16_t>(TfmxSubtuneCount(SelectedPath()));
            if (sidSubsongCount_ > 0) sidSubsong_ = 1;
        } else if (IsSidTrack()) {
            sidFpInfo_ = SelectedMemory() ? ReadSidFpInfoMemory(*SelectedMemory()) : ReadSidFpInfo(SelectedPath());
            SidSubsongInfo info{};
            const bool loaded = SelectedMemory()
                ? ReadSidSubsongInfoMemory(*SelectedMemory(), info, SelectedCompanion().get())
                : ReadSidSubsongInfo(SelectedPath(), info);
            selectedFrodoModel_ = loaded ? info.frodoModel : 0;
            selectedSidNtsc_ = loaded && info.ntsc;
            currentSidLegacy_ = loaded && (!sidFpInfo_ || (!sidFpInfo_.rsid && sidFpInfo_.version <= 2 && sidFpInfo_.chips == 1));
            if (sidFpInfo_) {
                sidSubsong_ = static_cast<uint16_t>(sidFpInfo_.startSong);
                sidSubsongCount_ = static_cast<uint16_t>(sidFpInfo_.songs);
            } else if (loaded) {
                sidSubsong_ = info.startSong;
                sidSubsongCount_ = info.count;
            } else if (CodecExtension(SelectedPath()) == L".dat") {
                // DAT is also a real UADE format (Paul Robotham). SID wins
                // when its loader accepts the file, otherwise UADE may try.
                currentDatUade_ = true;
            }
        }
        moduleTitle_ = HasTrack() ?
            (currentAmigaFile_
                ? (!amigaInfo.title.empty()
                    ? amigaInfo.title : fs::path(SelectedPath()).stem().wstring())
                : (SelectedMemory()
                    ? MemoryTitle(SelectedPath(), *SelectedMemory(), SelectedCompanion().get())
                    : GetModuleTitle(SelectedPath())))
            : L"MOD / S3M / SID / Amiga Player";
        trackDetails_ = HasTrack()
            ? (SelectedMemory()
                ? MemoryTrackDetails(SelectedPath(), *SelectedMemory(),
                                     currentAmigaFile_, amigaInfo)
                : TrackDetails(SelectedPath(), currentAmigaFile_, amigaInfo, hasAmigaInfo))
            : std::wstring{};
        if (IsSidTrack() && sidFpInfo_) {
            if (!sidFpInfo_.title.empty()) moduleTitle_ = sidFpInfo_.title;
            const auto size = SelectedMemory() ? std::to_wstring((SelectedMemory()->size()+1023ULL)/1024ULL)+L" KB" : trackdisplay::SizeInKB(fs::path(SelectedPath()));
            trackDetails_ = (size.empty()?L"":L"·"+size)+std::wstring(L"·")+std::to_wstring(sidFpInfo_.chips*3)+L" CH·"+sidFpInfo_.format;
        }
        if (HasTrack() && CurrentFormatFamily() == TrackFormatFamily::Other && CurrentUadeCandidate()) {
            if (!SelectedMemory() && TfmxIsTrack(SelectedPath())) {
                moduleTitle_ = TfmxTitle(SelectedPath());
                std::wstring archive;
                size_t tuneIndex = 0;
                if (!TfmxSplitPath(SelectedPath(), archive, tuneIndex)) archive = SelectedPath();
                const auto size = trackdisplay::SizeInKB(fs::path(archive));
                auto tag = UadeNameTag(moduleTitle_);
                for (auto& c : tag) c = static_cast<wchar_t>(std::towupper(c));
                trackDetails_ = size.empty() ? L"" : L"·" + size;
                if (!tag.empty()) trackDetails_ += L"·" + tag;
            } else {
                // Do not interpret executable Amiga music data as a MOD title.
                moduleTitle_ = fs::path(SelectedPath()).stem().wstring();
                auto tag = currentDatUade_ ? std::wstring(L"dat") : UadeNameTag(SelectedPath());
                for (auto& c : tag) c = static_cast<wchar_t>(std::towupper(c));
                const auto size = SelectedMemory()
                    ? std::to_wstring((SelectedMemory()->size() + 1023ULL) / 1024ULL) + L" KB"
                    : trackdisplay::SizeInKB(fs::path(SelectedPath()));
                trackDetails_ = size.empty() ? L"" : L"·" + size;
                if (!tag.empty()) trackDetails_ += L"·" + tag;
            }
        }
        if(currentOpenMPTExtra_ && (ActiveCodec()==TrackerCodec::OpenMPT || ActiveCodec()==TrackerCodec::MikMod))
            ShowSharedTrackerMetadata(ActiveCodec(),TfmxIsTrack(SelectedPath())?TfmxTitle(SelectedPath()):SelectedPath());
        totalFrames_.store(0, std::memory_order_release);
        EnsurePlaylistSelectionVisible();
        Invalidate();
    }

    void StopWorkerForSwitch() {
        if (state_ == PlaybackState::Idle) return;
        stopRequested_.store(true);
        audio_.Stop();
        state_ = PlaybackState::Stopping;
    }

    void SetPlaylistEntries(std::vector<SongEntry> files, bool startNow) {
        if (files.empty()) return;
        ClosePlaylistPopup();
        StopWorkerForSwitch();
        tracks_ = std::move(files);
        pauseAfterCodecSwitch_ = false;
        amigaInfoCache_.clear();
        playlistNavigation_.Reset();
        index_ = 0;
        pendingStart_ = startNow;
        SelectCurrentMetadata();
        if (state_ == PlaybackState::Idle) {
            if (startNow) Start();
            else SetStatus(L"Bereit – Play zum Starten");
        } else SetStatus(L"Wechsle zur neuen Playlist ...");
    }

    void SetPlaylist(std::vector<std::wstring> files, bool startNow) {
        std::vector<SongEntry> songs;
        songs.reserve(files.size());
        for (auto& path : files) songs.push_back({std::move(path), nullptr});
        if (!songs.empty()) playlistSources_.clear();
        SetPlaylistEntries(std::move(songs), startNow);
    }

    void RestorePlaylistSources() {
        const auto saved = playlistSources_;
        std::vector<std::wstring> inputs;
        for (const auto& source : saved) {
            try {
                const auto path = fs::u8path(source.path);
                if (!path.is_absolute()) continue;
                std::error_code ec;
                const bool available = source.kind == player_config::PlaylistSourceKind::Folder
                    ? fs::is_directory(path, ec)
                    : fs::is_regular_file(path, ec) && IsZipFile(path);
                if (available) inputs.push_back(path.wstring());
            } catch (...) {
                // Invalid/unavailable paths must never prevent startup.
            }
        }
        if (!inputs.empty()) LoadInputSongs(inputs, false);
        // Keep unavailable roots, e.g. a temporarily disconnected USB drive,
        // for the next launch. Explicitly loading a new playlist replaces them.
        playlistSources_ = saved;
    }

    void LoadInputSongs(const std::vector<std::wstring>& items, bool playNow) {
        std::vector<SongEntry> songs;
        std::vector<player_config::PlaylistSource> sources;
        for (const auto& item : items) {
            if (songs.size() >= kMaxPlaylistFiles) break;
            const size_t before = songs.size();
            const fs::path input(item);
            std::error_code ec;
            const bool zip = fs::is_regular_file(input, ec) && IsZipFile(input);
            ec.clear();
            const bool folder = fs::is_directory(input, ec);
            if (zip) {
                try { UnzipTracks(item, songs); } catch (...) {
                    // Invalid or oversized archives must not crash the player.
                }
            } else {
                std::vector<std::wstring> normal;
                GatherDroppedModules({item}, normal);
                for (auto& path : normal) {
                    if (songs.size() >= kMaxPlaylistFiles) break;
                    if (IsZipFile(fs::path(path))) {
                        try { UnzipTracks(path, songs); } catch (...) {}
                    } else if (archiveplaylist::IsLha(path)) {
                        try {
                            std::vector<std::wstring> selected;
                            if (TfmxExpand(path, selected)) {
                                for (auto& track : selected) {
                                    if (songs.size() >= kMaxPlaylistFiles) break;
                                    songs.push_back({std::move(track), nullptr});
                                }
                            }
                            if (songs.size() < kMaxPlaylistFiles) {
                                std::ifstream file(fs::path(path), std::ios::binary | std::ios::ate);
                                const auto length = file ? file.tellg() : std::streampos(-1);
                                if (length > std::streampos(0) && length <= std::streampos(256LL * 1024 * 1024)) {
                                    std::vector<uint8_t> bytes(static_cast<size_t>(length));
                                    file.seekg(0);
                                    if (file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())))
                                        archiveplaylist::AppendExtraTrackerLha(bytes, songs, kMaxPlaylistFiles);
                                }
                            }
                        } catch (...) {}
                    } else songs.push_back({std::move(path), nullptr});
                }
            }
            // Store only successful top-level folder/ZIP inputs, not nested
            // ZIPs, expanded TFMX tracks, ordinary songs or archive members.
            if (songs.size() > before && (folder || zip)) {
                try {
                    ec.clear();
                    const auto absolute = fs::absolute(input, ec);
                    if (!ec && absolute.is_absolute()) {
                        player_config::PlaylistSource source{
                            folder ? player_config::PlaylistSourceKind::Folder : player_config::PlaylistSourceKind::Zip,
                            absolute.u8string()};
                        if (player_config::ValidSource(source)) sources.push_back(std::move(source));
                    }
                } catch (...) {}
            }
        }
        // Only suppress a sample file if its matching main module is in the same disk playlist.
        std::unordered_set<std::wstring> asapMainNames;
        for(const auto& song:songs) if(!song.memory && AsapModulePairName(song.path)) asapMainNames.insert(CodecLower(song.path));
        songs.erase(std::remove_if(songs.begin(),songs.end(),[&](const SongEntry& song){
            if(song.memory || !AsapSampleName(song.path))return false;
            auto ext=CodecExtension(song.path);auto stem=CodecLower(song.path.substr(0,song.path.size()-ext.size()));
            return asapMainNames.count(stem+L".md1") || (ext==L".d8" && asapMainNames.count(stem+L".md2"));
        }),songs.end());
        if (!songs.empty()) {
            themePopupOpen_ = opacityPopupOpen_ = false;
            configPopupOpen_ = false;
            dspPopupOpen_ = false;
            playlistSources_ = std::move(sources);
            SetPlaylistEntries(std::move(songs), playNow);
        }
    }

    void ChangeTrack(int direction) {
        if (!HasTrack()) return;
        playlistNavigation_.ManualStep(index_, tracks_.size(), direction);
        const bool playImmediately = state_ != PlaybackState::Idle;
        pauseAfterCodecSwitch_ = false;
        StopWorkerForSwitch();
        pendingStart_ = playImmediately;
        SelectCurrentMetadata();
        if (state_ == PlaybackState::Idle) SetStatus(L"Ausgewählt – Play zum Starten");
        else SetStatus(L"Wechsle Titel ...");
    }

    void ChangeSubsong(int direction) {
        if (!ShowSubsongButton()) return;
        playlistNavigation_.Reset();
        // The SID/DAT subtune numbers are 1-based. Left-click moves forward;
        // right-click moves backward; both directions wrap at the ends.
        // Keep the playlist index and automatic PAL/NTSC detection unchanged.
        if (direction < 0) {
            sidSubsong_ = sidSubsong_ <= 1
                ? sidSubsongCount_
                : static_cast<uint16_t>(sidSubsong_ - 1);
        } else {
            sidSubsong_ = sidSubsong_ >= sidSubsongCount_
                ? 1
                : static_cast<uint16_t>(sidSubsong_ + 1);
        }
        CloseInstrumentPopup();
        // Restart the same SID/DAT file with the selected subtune, using the
        // existing stop-and-restart mechanism (also used for manual Next).
        pendingStart_ = true;
        StopWorkerForSwitch();
        SetStatus(L"Wechsle Subsong ...");
    }

    void OpenMultipleFiles() {
        std::vector<wchar_t> storage(65536, 0);
        OPENFILENAMEW dlg{};
        dlg.lStructSize = sizeof(dlg);
        dlg.hwndOwner = window;
        const std::wstring filter = MusicDialogFilter();
        dlg.lpstrFilter = filter.c_str();
        dlg.lpstrFile = storage.data();
        dlg.nMaxFile = static_cast<DWORD>(storage.size());
        dlg.lpstrTitle = L"Musikdateien oder ZIP-Archiv auswählen";
        dlg.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_EXPLORER |
                    OFN_ALLOWMULTISELECT | OFN_NOCHANGEDIR;
        if (!GetOpenFileNameW(&dlg)) return;
        const wchar_t* first = storage.data();
        std::vector<std::wstring> selected;
        const size_t firstLen = wcslen(first);
        if (storage[firstLen + 1] == 0) selected.emplace_back(first);
        else {
            const fs::path directory(first);
            const wchar_t* name = first + firstLen + 1;
            while (*name && selected.size() < kMaxPlaylistFiles) {
                selected.push_back((directory / name).wstring());
                name += wcslen(name) + 1;
            }
        }
        LoadInputSongs(selected, state_ != PlaybackState::Idle);
    }

    void Start(bool retryCodec = false) {
        if (state_ != PlaybackState::Idle || !HasTrack()) return;
        if (worker_.joinable()) worker_.join();
        if (!retryCodec) codecAttempts_.Reset();
        codecAttempts_.Mark(ActiveCodec());
        stopRequested_.store(false);
        audio_.PrepareForPlayback();
        spectrumLevels_.fill(0.0f); // never show the previous track's spectrum
        workerError_.clear();
        workerSucceeded_ = false;
        totalFrames_.store(0, std::memory_order_release);
        pendingStart_ = false;
        state_ = PlaybackState::Playing;
        SetStatus(L"Ermittle Laufzeit ...");
        const std::wstring file = SelectedPath();
        const uint16_t subSong = sidSubsong_;
        const bool isAmiga = currentAmigaFile_;
        const TrackerCodec codec = ActiveCodec();
        const auto inMemory = (codec==TrackerCodec::MikMod || codec==TrackerCodec::OpenMPT || codec==TrackerCodec::Nsp) && mikmodArchiveMemory_ ? mikmodArchiveMemory_ : ymArchiveMemory_ ? ymArchiveMemory_ : SelectedMemory();
        const bool isYm = currentYmFile_;
        const bool needsBasicRom = IsSidTrack() && sidFpInfo_.requiresBasicRom;
        const auto sidCompanion = SelectedCompanion();
        const auto asapSamples=tracks_[index_].asapSamples;
        audioInfoDecoder_ = SelectedAudioDecoder();
        audioInfoSidChips_ = sidFpInfo_.chips;
        audioInfoFrodoModel_ = selectedFrodoModel_;
        audioInfoHardware_ = SelectedAudioHardware(audioInfoDecoder_);
        ResetUadeMetadata();
        if (codec == TrackerCodec::Uade) uadeSlot_=std::make_shared<UadeMetadataSlot>();
        const auto uadeSlot=uadeSlot_;
        trackerHardwareSlot_ = codec==TrackerCodec::OpenMPT ? std::make_shared<TrackerHardwareSlot>() : nullptr;
        const auto trackerSlot=trackerHardwareSlot_;
        const HWND target=window;
        worker_ = std::thread([this, file, subSong, isAmiga, isYm, needsBasicRom, inMemory, sidCompanion, asapSamples, codec, uadeSlot, trackerSlot, target] {
            // Give decoding a modest scheduling advantage under sustained CPU
            // load, without raising the entire application process priority.
            // WaveOutSink's pump still has the higher scheduling priority.
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
            // Recover from decoder/file exceptions as well as ordinary return
            // errors. PlaybackFinished tries the remaining compatible codecs first.
            try {
                const std::wstring ext = fs::path(file).extension().wstring();
                const UadeMetadataCallback metadata = [uadeSlot,target](const UadeTrackMetadata& info) {
                    if (!uadeSlot) return;
                    {
                        std::lock_guard<std::mutex> lock(uadeSlot->mutex);
                        uadeSlot->pending=info;
                    }
                    PostMessageW(target, WM_UADE_METADATA, 0, 0);
                };
                const OpenMPTPlaybackInfo trackerInfo=[trackerSlot](const std::wstring& format,unsigned channels,bool opl) {
                    if(!trackerSlot)return;
                    audio_info::Hardware hw;
                    hw.system=format==L"MOD"?L"Amiga-origin tracker / software":
                        format==L"S3M"||format==L"XM"||format==L"IT"||format==L"STM"||format==L"MTM"||format==L"669"?L"PC-origin tracker / software":L"Tracker / cross-platform";
                    hw.chip=opl?L"OPL (Opal) / software PCM":L"Software PCM mixer";
                    hw.detail=format+(channels?L" / "+std::to_wstring(channels)+L" channels":std::wstring{});
                    std::lock_guard<std::mutex> lock(trackerSlot->mutex);
                    trackerSlot->info=std::move(hw);
                };
                if (needsBasicRom) {
                    workerError_ = L"RSID BASIC benötigt C64 BASIC-/KERNAL-ROMs; diese sind nicht integriert.";
                    workerSucceeded_ = false;
                } else if (codec == TrackerCodec::Nsp) {
                    workerSucceeded_=inMemory?PlayModuleMemory(*inMemory,stopRequested_,audio_,workerError_,totalFrames_):PlayModule(file,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::OpenMPT) {
                    workerSucceeded_=inMemory?PlayOpenMPTMemory(*inMemory,stopRequested_,audio_,workerError_,totalFrames_,trackerInfo):PlayOpenMPT(file,stopRequested_,audio_,workerError_,totalFrames_,trackerInfo);
                } else if (codec == TrackerCodec::MikMod) {
                    workerSucceeded_=inMemory?PlayMikModMemory(*inMemory,stopRequested_,audio_,workerError_,totalFrames_):PlayMikMod(file,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::Asap) {
                    workerSucceeded_=inMemory?PlayAsapMemory(*inMemory,TfmxIsTrack(file)?TfmxTitle(file):file,subSong,stopRequested_,audio_,workerError_,totalFrames_,asapSamples.get()):PlayAsap(file,subSong,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::Vgm) {
                    workerSucceeded_=inMemory?PlayVgmMemory(*inMemory,TfmxIsTrack(file)?TfmxTitle(file):file,stopRequested_,audio_,workerError_,totalFrames_):PlayVgm(file,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::Gme) {
                    workerSucceeded_=inMemory?PlayGmeMemory(*inMemory,TfmxIsTrack(file)?TfmxTitle(file):file,subSong,stopRequested_,audio_,workerError_,totalFrames_):PlayGme(file,subSong,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::Sc68) {
                    workerSucceeded_=inMemory?PlaySc68Memory(*inMemory,subSong,stopRequested_,audio_,workerError_,totalFrames_):PlaySc68(file,subSong,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::AtariAudio) {
                    workerSucceeded_=inMemory?PlayAtariMemory(*inMemory,isYm,subSong,stopRequested_,audio_,workerError_,totalFrames_):PlayAtari(file,isYm,subSong,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (isYm) {
                    workerSucceeded_ = inMemory ? PlayYmMemory(*inMemory,stopRequested_,audio_,workerError_,totalFrames_)
                                                : PlayYm(file,stopRequested_,audio_,workerError_,totalFrames_);
                } else if (codec == TrackerCodec::SidplayFP) {
                    workerSucceeded_ = inMemory ? PlaySidFpMemory(*inMemory,stopRequested_,audio_,workerError_,totalFrames_,subSong)
                                                : PlaySidFp(file,stopRequested_,audio_,workerError_,totalFrames_,subSong);
                } else if (codec == TrackerCodec::Uade && !inMemory && TfmxIsTrack(file)) {
                    workerSucceeded_ = PlayUADETfmx(file, subSong, stopRequested_,
                                                    audio_, workerError_, totalFrames_, metadata);
                } else if (codec == TrackerCodec::Uade) {
                    workerSucceeded_ = inMemory
                        ? PlayUADEMemory(*inMemory, file, subSong, stopRequested_, audio_,
                                         workerError_, totalFrames_, metadata)
                        : PlayUADEFile(file, subSong, stopRequested_, audio_,
                                       workerError_, totalFrames_, metadata);
                } else workerSucceeded_ = inMemory
                    ? (isAmiga
                        ? PlayAmigaMemory(*inMemory, subSong > 0 ? subSong - 1 : 0,
                                          stopRequested_, audio_, workerError_, totalFrames_)
                        : (_wcsicmp(ext.c_str(), L".sid") == 0 ||
                           _wcsicmp(ext.c_str(), L".dat") == 0)
                            ? PlaySidMemory(*inMemory, stopRequested_, audio_, workerError_,
                                            totalFrames_, SidClockMode::Auto, subSong,
                                            sidCompanion.get(), codec == TrackerCodec::Frodo ? SidBackend::Frodo : codec == TrackerCodec::FastSID ? SidBackend::FastSID : codec == TrackerCodec::ReSID ? SidBackend::ReSID : SidBackend::Sidplay)
                            : ((_wcsicmp(ext.c_str(), L".xm") == 0) || ExtraTrackerName(file) ||
                              (codec == TrackerCodec::OpenMPT &&
                               (_wcsicmp(ext.c_str(), L".mod") == 0 ||
                                _wcsicmp(ext.c_str(), L".s3m") == 0))
                                ? PlayOpenMPTMemory(*inMemory, stopRequested_, audio_,
                                                    workerError_, totalFrames_)
                                : PlayModuleMemory(*inMemory, stopRequested_, audio_,
                                                   workerError_, totalFrames_)))
                    : TfmxIsTrack(file)
                    ? PlayTfmx(file, subSong>0?subSong-1:0, stopRequested_,
                               audio_, workerError_, totalFrames_)
                    : isAmiga
                    ? PlayAmigaTrack(file, subSong>0?subSong-1:0,
                                     stopRequested_, audio_, workerError_, totalFrames_)
                    : (_wcsicmp(ext.c_str(), L".sid") == 0 ||
                       _wcsicmp(ext.c_str(), L".dat") == 0)
                        ? PlaySid(file, stopRequested_, audio_, workerError_, totalFrames_,
                                  SidClockMode::Auto, subSong, codec == TrackerCodec::Frodo ? SidBackend::Frodo : codec == TrackerCodec::FastSID ? SidBackend::FastSID : codec == TrackerCodec::ReSID ? SidBackend::ReSID : SidBackend::Sidplay)
                        : ((_wcsicmp(ext.c_str(), L".xm") == 0) || ExtraTrackerName(file) ||
                          (codec == TrackerCodec::OpenMPT &&
                           (_wcsicmp(ext.c_str(), L".mod") == 0 ||
                            _wcsicmp(ext.c_str(), L".s3m") == 0))
                            ? PlayOpenMPT(file, stopRequested_, audio_, workerError_, totalFrames_)
                            : PlayModule(file, stopRequested_, audio_, workerError_, totalFrames_));
            } catch (...) {
                workerSucceeded_ = false;
                // Protect the next song from a device left open by an exception.
                audio_.Stop();
            }
            PostMessageW(window, WM_PLAYBACK_FINISHED, 0, 0);
        });
    }

    void TogglePlayStop() {
        if (state_ == PlaybackState::Idle) { Start(); return; }
        playlistNavigation_.Reset();
        pendingStart_ = false;
        if (state_ != PlaybackState::Stopping) StopWorkerForSwitch();
        SetStatus(L"Stoppe ...");
    }

    void TogglePause() {
        if (state_ == PlaybackState::Playing) {
            audio_.SetPaused(true);
            spectrumLevels_.fill(0.0f);
            state_ = PlaybackState::Paused;
            SetStatus(L"Pausiert");
        } else if (state_ == PlaybackState::Paused) {
            audio_.SetPaused(false);
            state_ = PlaybackState::Playing;
            SetStatus(L"Spielt ab");
        }
    }

    void PlaybackFinished() {
        if (worker_.joinable()) worker_.join();
        if (audioConfigPending_) {
            audioConfigPending_ = false;
            const bool restart = resumeAfterConfig_ && HasTrack();
            const bool rePause = pauseAfterConfig_;
            resumeAfterConfig_ = pauseAfterConfig_ = false;
            std::wstring error;
            if (!audio_.Reconfigure(selectedAudio_, error)) {
                playlistNavigation_.Reset();
                state_ = PlaybackState::Idle;
                totalFrames_.store(0);
                SetStatus(error.empty() ? L"Audioausgabe konnte nicht umgestellt werden" : error);
                return;
            }
            state_ = PlaybackState::Idle;
            if (restart) {
                Start();
                if (rePause) { audio_.SetPaused(true); state_ = PlaybackState::Paused; }
            }
            Invalidate();
            return;
        }
        const bool stopped = stopRequested_.load();
        // A manually selected title or a new dropped playlist always wins.
        // Do not advance the old playlist when the worker was cancelled.
        if (pendingStart_) {
            pendingStart_ = false;
            state_ = PlaybackState::Idle;
            Start();
            if (pauseAfterCodecSwitch_) {
                audio_.SetPaused(true);
                state_ = PlaybackState::Paused;
                pauseAfterCodecSwitch_ = false;
            }
            return;
        }
        // A decoder can return success after producing no music frames at all.
        // Do not confuse real silent samples (or volume 0) with no output.
        if (!stopped && workerSucceeded_ && !audio_.HasMusicFrames()) workerSucceeded_ = false;
        // Only a real failure of the current worker can trigger a fallback.
        // User stop/switch/configuration requests above take precedence.
        if (!stopped && !workerSucceeded_) {
            const auto audioError = audio_.LastError();
            const bool rePause = state_ == PlaybackState::Paused;
            audio_.Stop(); // discard failed decoder's unsubmitted PCM
            // A shared endpoint/resampler error is not a music format error.
            // Do not burn through the playlist or change output settings.
            if (!audioError.empty()) {
                playlistNavigation_.Reset();
                state_ = PlaybackState::Idle;
                totalFrames_.store(0, std::memory_order_release);
                SetStatus(audioError);
                MessageBoxW(window, audioError.c_str(), L"Audioausgabe", MB_OK | MB_ICONWARNING);
                return;
            }
            if (const auto next = codecAttempts_.Next([this](TrackerCodec c) { return CanUseCodec(c); })) {
                fallbackCodec_ = *next;
                RefreshCodecMetadata(*next, true);
                state_ = PlaybackState::Idle;
                Start(true); // same title/subsong, retain the attempted set
                if (rePause) { audio_.SetPaused(true); state_ = PlaybackState::Paused; }
                return;
            }
            // All eligible codecs exhausted. A later explicit Play starts
            // with the original preference, not the final failed alternative.
            const auto previous = ActiveCodec();
            fallbackCodec_.reset();
            if (previous != ActiveCodec()) RefreshCodecMetadata(ActiveCodec(), true);
        }
        // A failed manual Previous candidate must not bounce forward onto
        // the song we just left. Keep scanning backwards, bounded to one
        // complete playlist pass. Natural ends retain repeat/forward behavior.
        const auto action = playlistNavigation_.Finished(index_, tracks_.size(),
            stopped, workerSucceeded_, repeatCurrent_);
        if (action != playlistnav::FinishAction::Stop) {
            state_ = PlaybackState::Idle;
            if (action != playlistnav::FinishAction::Repeat) SelectCurrentMetadata();
            Start();
            return;
        }
        state_ = PlaybackState::Idle;
        if (stopped || !workerSucceeded_) {
            // Do not show 'error', and do not fill the progress bar for a
            // failed last file. Detailed errors remain internal only.
            totalFrames_.store(0, std::memory_order_release);
            SetStatus(L"Gestoppt");
        } else {
            SetStatus(L"Wiedergabe beendet");
        }
    }

    void Layout(int width, int height) {
        if (width <= 50 || height <= 50) return;
        // The glass card fills the whole window. The old 15-pixel dark margin
        // was responsible for the visible black rectangular outer border.
        layout_.panel = MakeRect(0, 0, width, height);
        const int x = layout_.panel.left, y = layout_.panel.top;
        const int w = RectWidth(layout_.panel), h = RectHeight(layout_.panel);
        // Small information button to the left of the existing ellipsis.
        // It opens MOD/S3M instrument names or SID/DAT metadata.
        layout_.info = MakeRect(x + w - 161, y + 22, 36, 36);
        layout_.config = MakeRect(x + w - 205, y + 22, 36, 36);
        // Keep the full-sized popup inside the shorter canvas, just left
        // of the header controls so its choices cannot overlap their hit areas.
        constexpr int kConfigPopupWidth = 420;
        layout_.configPopup = MakeRect(layout_.config.left - 5 - kConfigPopupWidth,
                                       y + 6, kConfigPopupWidth, 228);
        // Four button rows: samplerate and output bits share the first row.
        const int gearY1 = layout_.configPopup.top + 14;
        const int gearY2 = gearY1 + 52;
        const int gearY3 = gearY2 + 52;
        const int gearY4 = gearY3 + 52;
        const int choiceX = layout_.configPopup.left + 16;
        constexpr int kChoiceGap = 10;
        constexpr int kChoiceInnerWidth = kConfigPopupWidth - 32;
        // Give the longer 44,1 kHz caption extra room at the existing font size.
        constexpr int kRate441Width = 110;
        constexpr int kRate48Width = 88;
        constexpr int kBitsWidth = (kChoiceInnerWidth - 3 * kChoiceGap - kRate441Width - kRate48Width) / 2;
        constexpr int kChoiceThreeWidth = (kChoiceInnerWidth - 2 * kChoiceGap + 2) / 3;
        constexpr int kChoiceThreeLastWidth = kChoiceInnerWidth - 2 * (kChoiceThreeWidth + kChoiceGap);
        constexpr int kChoiceThreeStep = kChoiceThreeWidth + kChoiceGap;
        constexpr int kChoiceHeight = 44;
        const int rate48X = choiceX + kRate441Width + kChoiceGap;
        const int bits16X = rate48X + kRate48Width + kChoiceGap;
        const int bits32X = bits16X + kBitsWidth + kChoiceGap;
        layout_.configChoices = {{
            MakeRect(choiceX, gearY1, kRate441Width, kChoiceHeight),
            MakeRect(rate48X, gearY1, kRate48Width, kChoiceHeight),
            MakeRect(bits16X, gearY1, kBitsWidth, kChoiceHeight),
            MakeRect(bits32X, gearY1, kBitsWidth, kChoiceHeight),
            MakeRect(choiceX, gearY2, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + kChoiceThreeStep, gearY2, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + 2 * kChoiceThreeStep, gearY2, kChoiceThreeLastWidth, kChoiceHeight),
            MakeRect(choiceX, gearY3, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + kChoiceThreeStep, gearY3, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + 2 * kChoiceThreeStep, gearY3, kChoiceThreeLastWidth, kChoiceHeight),
            MakeRect(choiceX, gearY4, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + kChoiceThreeStep, gearY4, kChoiceThreeWidth, kChoiceHeight),
            MakeRect(choiceX + 2 * kChoiceThreeStep, gearY4, kChoiceThreeLastWidth, kChoiceHeight)
        }};
        layout_.open = MakeRect(x + w - 117, y + 22, 44, 36);
        layout_.close = MakeRect(x + w - 61, y + 22, 34, 36);
        layout_.progress = MakeRect(x + 30, y + 110, w - 60, 8);
        layout_.playbackTime = MakeRect(layout_.progress.left, layout_.progress.bottom + 4, 360, 23);
        const int middle = x + w / 2;
        const int buttonsY = y + 146;
        layout_.pause = MakeRect(middle - 220, buttonsY + 12, 52, 52);
        layout_.previous = MakeRect(middle - 128, buttonsY + 12, 52, 52);
        layout_.playStop = MakeRect(middle - 37, buttonsY, 74, 74);
        layout_.next = MakeRect(middle + 76, buttonsY + 12, 52, 52);
        // Compact, unlabeled volume rail below the playback progress bar.
        // Starts at the Next Song button's left edge; ends at the same right
        // inset as the progress rail.
        layout_.volume = MakeRect(layout_.next.left, layout_.progress.bottom + 13,
                                  layout_.progress.right - layout_.next.left, 6);
        layout_.loop = MakeRect(middle + 163, buttonsY + 12, 52, 52);
        // Subsong button immediately to the right of Repeat.
        layout_.subsong = MakeRect(middle + 236, buttonsY + 12, 52, 52);
        // No footer row: place the clickable counter in the lower-right
        // corner, beside the bottom of the transport row and below Subsong.
        layout_.playlistCounter = MakeRect(x + w - 210, y + h - 28, 180, 24);
        // Four VERTICAL oscilloscope traces in four side-by-side narrow lanes,
        // immediately LEFT of Pause. Exactly the same height as the Pause
        // button, so no extra vertical room is needed for the visualization.
        constexpr int kWaveWidth = 132; // logical px -> 92.4 physical px
        constexpr int kWaveGapToPause = 12;
        layout_.waveform = MakeRect(layout_.pause.left - kWaveGapToPause - kWaveWidth,
                                    layout_.pause.top, kWaveWidth,
                                    RectHeight(layout_.pause));
        // Compact flat settings popup: restore its original 360px width.
        // Keep the right edge, height and row spacing aligned with the gear popup.
        constexpr int kSettingsPopupWidth = 360;
        layout_.opacityPopup = MakeRect(layout_.configPopup.right - kSettingsPopupWidth,
                                        layout_.configPopup.top, kSettingsPopupWidth,
                                        RectHeight(layout_.configPopup));
        constexpr int kSliderInset = 24;
        constexpr int kSliderWidth = kSettingsPopupWidth - 2 * kSliderInset;
        const int sliderX = layout_.opacityPopup.left + kSliderInset;
        // Keep the flat slider menu's original vertical geometry independent of gear rows.
        const int choiceY1 = layout_.opacityPopup.top + 10;
        const int choiceY2 = choiceY1 + 43;
        const int choiceY3 = choiceY2 + 43;
        const int choiceY4 = choiceY3 + 43;
        layout_.opacitySlider = MakeRect(sliderX, choiceY1 + 30, kSliderWidth, 6);
        layout_.waveformRateSlider = MakeRect(sliderX, choiceY2 + 30, kSliderWidth, 6);
        layout_.softwareQueueSlider = MakeRect(sliderX, choiceY3 + 30, kSliderWidth, 6);
        layout_.stereoMonoSlider = MakeRect(sliderX, choiceY4 + 30, kSliderWidth, 6);
        // Existing four slider rows stay unchanged; use the remaining bottom row.
        const int configButtonY = layout_.opacityPopup.top + 189;
        const int configButtonW = (kSliderWidth - 10) / 2;
        layout_.readConfig = MakeRect(sliderX, configButtonY, configButtonW, 29);
        layout_.writeConfig = MakeRect(sliderX + configButtonW + 10, configButtonY, configButtonW, 29);
        layout_.themePopup=layout_.opacityPopup;
        for(int i=0;i<ui_theme::kCount;++i)
            layout_.themeRows[i]=MakeRect(layout_.themePopup.left+10,layout_.themePopup.top+27+i*24,340,24);
        // New flat DSP menu uses the whole unobscured left side, keeping
        // the 800x240 main window and all original header hit areas.
        const int dx=x+6,dy=y+6;
        layout_.dspPopup=MakeRect(dx,dy,layout_.config.left-dx-5,228);
        layout_.dspButtons={{MakeRect(dx+12,dy+8,100,30),MakeRect(dx+119,dy+8,84,30),
            MakeRect(dx+210,dy+8,142,30),MakeRect(dx+359,dy+8,209,30),
            MakeRect(dx+12,dy+48,192,29),MakeRect(dx+213,dy+48,112,29),
            MakeRect(dx+346,dy+115,127,25),MakeRect(dx+479,dy+115,89,25)}};
        for(int i=0;i<10;++i) layout_.dspSliders[i]=MakeRect(dx+12+i*32,dy+103,30,87);
        layout_.dspSliders[10]=MakeRect(dx+350,dy+62,214,6);
        layout_.dspSliders[11]=MakeRect(dx+350,dy+98,214,6);
        layout_.dspSliders[12]=MakeRect(dx+350,dy+163,214,6);
        layout_.dspSliders[13]=MakeRect(dx+350,dy+202,214,6);
        // Clip the resizable HWND to the same rounded silhouette as the
        // glass card. Windows will then show the desktop outside the corners.
        RECT client{};
        GetClientRect(window, &client);
        const int cornerDiameter = static_cast<int>(std::lround(60.0f * uiScale_));
        HRGN region = CreateRoundRectRgn(0, 0, RectWidth(client) + 1,
                                         RectHeight(client) + 1,
                                         cornerDiameter, cornerDiameter);
        if (region && !SetWindowRgn(window, region, TRUE)) DeleteObject(region);
    }

    RECT SliderHitRect(const RECT& slider) const {
        // Each slider owns its full logical row; gaps are not clickable.
        return MakeRect(slider.left - 14, slider.top - 30,
                        RectWidth(slider) + 28, 44);
    }

    UiAction HitTest(LPARAM coordinate) const {
        if (ContainsPoint(layout_.config, coordinate, uiScale_)) return UiAction::Config;
        if (ContainsPoint(layout_.info, coordinate, uiScale_)) return UiAction::Instruments;
        if (ContainsPoint(layout_.open, coordinate, uiScale_)) return UiAction::Open;
        if (ContainsPoint(layout_.close, coordinate, uiScale_)) return UiAction::Close;
        if (themePopupOpen_) {
            for(int i=0;i<ui_theme::kCount;++i)
                if(ContainsPoint(layout_.themeRows[i],coordinate,uiScale_))
                    return static_cast<UiAction>(static_cast<int>(UiAction::Theme1)+i);
            return UiAction::None;
        }
        if (dspPopupOpen_) return UiAction::None;
        if (configPopupOpen_) {
            static constexpr UiAction choices[] = { UiAction::Config44100,
                UiAction::Config48000, UiAction::Config16Bit, UiAction::Config32Bit, UiAction::Config2x, UiAction::Config4x,
                UiAction::Config8x, UiAction::ConfigNsp, UiAction::ConfigOpenMPT,
                UiAction::ConfigUADE, UiAction::ConfigNative, UiAction::ConfigReSID, UiAction::ConfigFastSID };
            for (size_t i = 0; i < layout_.configChoices.size(); ++i)
                if (ContainsPoint(layout_.configChoices[i], coordinate, uiScale_)) {
                    if (i >= 7) {
                        const auto codec = ConfigCodecAt(i - 7);
                        if (!CanUseCodec(codec)) return UiAction::None;
                        if (codec == TrackerCodec::SidplayFP) return UiAction::ConfigSidplayFP;
                        if (codec == TrackerCodec::Sc68) return UiAction::ConfigSc68;
                        if (codec == TrackerCodec::Frodo) return UiAction::ConfigFrodo;
                        if (codec == TrackerCodec::AtariAudio) return UiAction::ConfigAtariAudio;
                        if (codec == TrackerCodec::Gme) return UiAction::ConfigGme;
                        if (codec == TrackerCodec::Vgm) return UiAction::ConfigVgm;
                        if (codec == TrackerCodec::Asap) return UiAction::ConfigAsap;
                        if (codec == TrackerCodec::MikMod) return UiAction::ConfigMikMod;
                    }
                    return choices[i];
                }
            return UiAction::None; // block all underlying controls
        }
        if (opacityPopupOpen_) {
            if (ContainsPoint(SliderHitRect(layout_.opacitySlider), coordinate, uiScale_))
                return UiAction::OpacitySlider;
            if (ContainsPoint(SliderHitRect(layout_.waveformRateSlider), coordinate, uiScale_))
                return UiAction::WaveformRateSlider;
            if (ContainsPoint(SliderHitRect(layout_.softwareQueueSlider), coordinate, uiScale_))
                return UiAction::SoftwareQueueSlider;
            if (ContainsPoint(SliderHitRect(layout_.stereoMonoSlider), coordinate, uiScale_))
                return UiAction::StereoMonoSlider;
            if (ContainsPoint(layout_.readConfig, coordinate, uiScale_)) return UiAction::ReadConfig;
            if (ContainsPoint(layout_.writeConfig, coordinate, uiScale_)) return UiAction::WriteConfig;
            // Clicks on or outside the popup cannot activate obscured buttons.
            return UiAction::None;
        }
        // Catch the wider draggable volume area without overlapping the row
        // of transport controls or the original playback progress bar.
        const RECT volumeHit = MakeRect(layout_.volume.left - 8,
                                        layout_.volume.top - 7,
                                        RectWidth(layout_.volume) + 16,
                                        RectHeight(layout_.volume) + 17);
        if (ContainsPoint(volumeHit, coordinate, uiScale_)) return UiAction::VolumeSlider;
        // Toggle the visualization in place, with the same scaled hit rectangle.
        if (ContainsPoint(layout_.waveform, coordinate, uiScale_)) return UiAction::ToggleVisualization;
        if (ContainsPoint(layout_.previous, coordinate, uiScale_)) return UiAction::Previous;
        if (ContainsPoint(layout_.playStop, coordinate, uiScale_)) return UiAction::PlayStop;
        if (ContainsPoint(layout_.next, coordinate, uiScale_)) return UiAction::Next;
        if (ContainsPoint(layout_.loop, coordinate, uiScale_)) return UiAction::Loop;
        if (ShowSubsongButton() && ContainsPoint(layout_.subsong, coordinate, uiScale_))
            return UiAction::Subsong;
        if (ContainsPoint(layout_.pause, coordinate, uiScale_)) return UiAction::Pause;
        if (HasTrack() && ContainsPoint(layout_.playlistCounter, coordinate, uiScale_))
            return UiAction::Playlist;
        return UiAction::None;
    }

    void SetOpacityPercent(int percent) {
        percent = std::clamp(percent, 10, 90);
        if (opacityPercent_ == percent) return;
        opacityPercent_ = percent;
        // 10% = 26 / 255; 90% = 230 / 255.
        const BYTE alpha = static_cast<BYTE>((opacityPercent_ * 255 + 50) / 100);
        SetLayeredWindowAttributes(window, 0, alpha, LWA_ALPHA);
        if (instrumentPopupWindow_)
            SetLayeredWindowAttributes(instrumentPopupWindow_, 0, alpha, LWA_ALPHA);
        if (playlistPopupWindow_)
            SetLayeredWindowAttributes(playlistPopupWindow_, 0, alpha, LWA_ALPHA);
        if (audioInfoPopup_)
            SetLayeredWindowAttributes(audioInfoPopup_, 0, alpha, LWA_ALPHA);
        Invalidate();
    }

    void SetOpacityFromMouse(LPARAM coordinate) {
        const double logicalX = static_cast<double>(GET_X_LPARAM(coordinate)) / uiScale_;
        const RECT rect = layout_.opacitySlider;
        const double fraction = std::clamp(
            (logicalX - rect.left) / RectWidth(rect),
            0.0, 1.0);
        SetOpacityPercent(10 + static_cast<int>(std::lround(fraction * 80.0)));
    }

    void SetWaveformRateHz(int hz) {
        hz = std::clamp(hz, 10, 30);
        if (waveformRateHz_ == hz) return;
        waveformRateHz_ = hz;
        // A WM_TIMER interval is expressed in whole milliseconds. 10 Hz ->
        // 100 ms, 30 Hz -> approximately 33 ms; intermediate values are rounded.
        // Both visualization modes use this timer. FFT levels are cached so
        // unrelated repaints cannot increase the spectrum update rate.
        // Replacing the timer does not change the audio playback rate.
        const UINT intervalMs = static_cast<UINT>(std::lround(1000.0 / hz));
        SetTimer(window, kUiTimer, intervalMs, nullptr);
        Invalidate();
    }

    void SetWaveformRateFromMouse(LPARAM coordinate) {
        const double logicalX = static_cast<double>(GET_X_LPARAM(coordinate)) / uiScale_;
        const RECT rect = layout_.waveformRateSlider;
        const double fraction = std::clamp(
            (logicalX - rect.left) / static_cast<double>(RectWidth(rect)), 0.0, 1.0);
        SetWaveformRateHz(10 + static_cast<int>(std::lround(fraction * 20.0)));
    }

    void SetStereoMonoPercent(int percent) {
        percent = std::clamp(percent, 0, 100);
        if (stereoMonoPercent_ == percent) return;
        stereoMonoPercent_ = percent;
        audio_.SetStereoMonoPercent(percent);
        Invalidate();
    }

    void SetStereoMonoFromMouse(LPARAM coordinate) {
        const double logicalX = static_cast<double>(GET_X_LPARAM(coordinate)) / uiScale_;
        const RECT rect = layout_.stereoMonoSlider;
        const double fraction = std::clamp(
            (logicalX - rect.left) / static_cast<double>(RectWidth(rect)), 0.0, 1.0);
        SetStereoMonoPercent(static_cast<int>(std::lround(fraction * 100.0)));
    }

    int DspSliderValue(int id) const {
        if(id<10) return dspSettings_.bands[static_cast<size_t>(id)];
        if(id==10) return dspSettings_.preamp;
        if(id==11) return dspSettings_.crystal;
        if(id==12) return dspSettings_.feed;
        return dspSettings_.cutoff;
    }
    static int DspSliderMin(int id) { return id<10?-12:id==10?-24:id==11?0:id==12?10:300; }
    static int DspSliderMax(int id) { return id<10?12:id==10?12:id==11?audio_dsp::kCrystalizerMax:id==12?150:2000; }
    void SetDspSlider(int id,int value) {
        if(id<0||id>=14) return;
        value=std::clamp(value,DspSliderMin(id),DspSliderMax(id));
        if(id<10) dspSettings_.bands[static_cast<size_t>(id)]=value;
        else if(id==10) dspSettings_.preamp=value;
        else if(id==11) dspSettings_.crystal=value;
        else if(id==12) dspSettings_.feed=value;
        else dspSettings_.cutoff=value;
        audio_.SetDspSettings(dspSettings_);Invalidate();
    }
    void SetDspFromMouse(int id,LPARAM coordinate) {
        if(id<0||id>=14) return;
        const auto& r=layout_.dspSliders[static_cast<size_t>(id)];
        const double x=double(GET_X_LPARAM(coordinate))/uiScale_, y=double(GET_Y_LPARAM(coordinate))/uiScale_;
        const double fraction=std::clamp(id<10?(r.bottom-y)/RectHeight(r):(x-r.left)/RectWidth(r),0.,1.);
        int v=static_cast<int>(std::lround(DspSliderMin(id)+fraction*(DspSliderMax(id)-DspSliderMin(id))));
        if(id==13) v=static_cast<int>(std::lround(v/10.))*10;
        SetDspSlider(id,v);
    }
    bool DspButtonEnabled(int button) const {
        if(button<0||button>=static_cast<int>(layout_.dspButtons.size())) return false;
        if(button<4&&audioConfigPending_) return false;
        return (button!=2&&button!=3)||selectedAudio_.resampler==1;
    }
    int DspHit(LPARAM coordinate) const {
        for(size_t i=0;i<layout_.dspButtons.size();++i)
            if(ContainsPoint(layout_.dspButtons[i],coordinate,uiScale_))
                return DspButtonEnabled(static_cast<int>(i)) ? 100+static_cast<int>(i) : -1;
        for(size_t i=0;i<layout_.dspSliders.size();++i) {
            RECT r=layout_.dspSliders[i];
            if(i>=10) r=MakeRect(r.left-5,r.top-17,RectWidth(r)+10,25);
            if(ContainsPoint(r,coordinate,uiScale_)) return static_cast<int>(i);
        }
        return -1;
    }
    std::wstring BauerPreset() const {
        if(dspSettings_.cutoff==700&&dspSettings_.feed==45) return L"Default";
        if(dspSettings_.cutoff==700&&dspSettings_.feed==60) return L"C. Moy";
        if(dspSettings_.cutoff==650&&dspSettings_.feed==95) return L"J. Meier";
        return L"Custom";
    }
    void DspButton(int button) {
        if(!DspButtonEnabled(button)) return;
        if(button==0||button==1) {
            if(selectedAudio_.resampler!=static_cast<unsigned>(button)) {selectedAudio_.resampler=static_cast<unsigned>(button);ApplyAudioConfiguration();}
        } else if(button==2) {
            selectedAudio_.soxrQuality=selectedAudio_.soxrQuality==7?4:selectedAudio_.soxrQuality+1;
            if(selectedAudio_.resampler) ApplyAudioConfiguration();
        } else if(button==3) {
            selectedAudio_.soxrPhase=selectedAudio_.soxrPhase==50?25:selectedAudio_.soxrPhase==25?0:50;
            if(selectedAudio_.resampler) ApplyAudioConfiguration();
        } else if(button==4) dspSettings_.equalizer=!dspSettings_.equalizer;
        else if(button==5) dspSettings_.bands.fill(0);
        else if(button==6) dspSettings_.bauer=!dspSettings_.bauer;
        else if(button==7) {
            const auto preset=BauerPreset();
            if(preset==L"Default") {dspSettings_.feed=60;dspSettings_.cutoff=700;}
            else if(preset==L"C. Moy") {dspSettings_.feed=95;dspSettings_.cutoff=650;}
            else {dspSettings_.feed=45;dspSettings_.cutoff=700;}
        }
        audio_.SetDspSettings(dspSettings_);Invalidate();
    }
    void ToggleThemePopup() {
        const bool open=!themePopupOpen_;
        opacityPopupOpen_=configPopupOpen_=dspPopupOpen_=false;
        dspPressed_=dspLastSlider_=-1;
        themePopupOpen_=open;
        Invalidate();
    }
    void ToggleDspPopup() {
        themePopupOpen_=false;
        CloseInstrumentPopup();ClosePlaylistPopup();
        opacityPopupOpen_=configPopupOpen_=false;
        dspPopupOpen_=!dspPopupOpen_;
        dspPressed_=-1;dspLastSlider_=-1;
        Invalidate();
    }

    void SetSoftwareQueueBlocks(int blocks) {
        blocks = std::clamp(blocks, static_cast<int>(WaveOutSink::kMinSoftwareQueueBlocks),
                            static_cast<int>(WaveOutSink::kMaxSoftwareQueueBlocks));
        if (softwareQueueBlocks_ == blocks) return;
        audio_.SetSoftwareQueueBlocks(static_cast<unsigned>(blocks));
        softwareQueueBlocks_ = blocks;
        Invalidate();
    }

    void SetSoftwareQueueFromMouse(LPARAM coordinate) {
        const double logicalX = static_cast<double>(GET_X_LPARAM(coordinate)) / uiScale_;
        const RECT rect = layout_.softwareQueueSlider;
        const double fraction = std::clamp(
            (logicalX - rect.left) / static_cast<double>(RectWidth(rect)), 0.0, 1.0);
        SetSoftwareQueueBlocks(static_cast<int>(WaveOutSink::kMinSoftwareQueueBlocks) +
            static_cast<int>(std::lround(fraction * (WaveOutSink::kMaxSoftwareQueueBlocks -
                                                      WaveOutSink::kMinSoftwareQueueBlocks))));
    }

    void SetVolumePercent(int percent) {
        percent = std::clamp(percent, 0, 120);
        if (volumePercent_ == percent) return;
        volumePercent_ = percent;
        audio_.SetVolumePercent(volumePercent_);
        Invalidate();
    }

    void SetVolumeFromMouse(LPARAM coordinate) {
        const double logicalX = static_cast<double>(GET_X_LPARAM(coordinate)) / uiScale_;
        const RECT rect = layout_.volume;
        const double fraction = std::clamp(
            (logicalX - rect.left) / static_cast<double>(RectWidth(rect)), 0.0, 1.0);
        SetVolumePercent(static_cast<int>(std::lround(fraction * 120.0)));
    }

    void ApplyAudioConfiguration() {
        if (!selectedAudio_.Valid()) return;
        const bool active = state_ != PlaybackState::Idle;
        resumeAfterConfig_ = active;
        pauseAfterConfig_ = state_ == PlaybackState::Paused;
        if (active) {
            audioConfigPending_ = true;
            pendingStart_ = false;
            StopWorkerForSwitch();
            SetStatus(L"Audio wird umgestellt ...");
            return; // finish on UI thread after the old decoder exits
        }
        std::wstring error;
        if (!audio_.Reconfigure(selectedAudio_, error)) {
            SetStatus(error.empty() ? L"Audioausgabe konnte nicht umgestellt werden" : error);
        } else {
            SetStatus(L"Audioausgabe bereit");
        }
        Invalidate();
    }

    void RefreshCodecMetadata(TrackerCodec requested, bool preserveSubsong) {
        CloseInstrumentPopup(); ResetUadeMetadata();
        if(currentOpenMPTExtra_ && (requested==TrackerCodec::OpenMPT || requested==TrackerCodec::MikMod))
            ShowSharedTrackerMetadata(requested,TfmxIsTrack(SelectedPath())?TfmxTitle(SelectedPath()):SelectedPath());
        if(currentSc68_||currentSndhFile_){
            const bool sc=requested==TrackerCodec::Sc68;
            const auto& title=sc?sc68Info_.title:atariInfo_.title;
            const auto name=TfmxIsTrack(SelectedPath())?TfmxTitle(SelectedPath()):SelectedPath();
            moduleTitle_=title.empty()?fs::path(name).stem().wstring():title;
            const auto mem=ymArchiveMemory_?ymArchiveMemory_:SelectedMemory();
            const auto size=mem?std::to_wstring((mem->size()+1023ULL)/1024ULL)+L" KB":trackdisplay::SizeInKB(fs::path(SelectedPath()));
            trackDetails_=(size.empty()?L"":L"·"+size)+L"·YM2149 + DMA·"+(sc?sc68Info_.format:atariInfo_.format);
            sidSubsongCount_=static_cast<uint16_t>(sc?sc68Info_.songs:atariInfo_.songs);
            if(!preserveSubsong||!sidSubsong_||sidSubsong_>sidSubsongCount_)
                sidSubsong_=static_cast<uint16_t>(sc?sc68Info_.defaultSong:atariInfo_.defaultSong);
        }
        if(currentVgmFile_||currentAsapFile_){
            const auto& info=requested==TrackerCodec::Asap?static_cast<const GmeTrackInfo&>(asapInfo_):requested==TrackerCodec::Vgm?vgmInfo_:gmeInfo_;
            const auto name=TfmxIsTrack(SelectedPath())?TfmxTitle(SelectedPath()):SelectedPath();
            moduleTitle_=info.title.empty()?fs::path(name).stem().wstring():info.title;
            const auto mem=ymArchiveMemory_?ymArchiveMemory_:SelectedMemory();
            const auto size=mem?std::to_wstring((mem->size()+1023ULL)/1024ULL)+L" KB":trackdisplay::SizeInKB(fs::path(SelectedPath()));
            trackDetails_=(size.empty()?L"":L"·"+size)+L"·"+std::to_wstring(info.voices)+L" Voices·"+info.format;
            sidSubsongCount_=static_cast<uint16_t>(info.songs);
            if (!preserveSubsong || !sidSubsong_ || sidSubsong_>sidSubsongCount_)
                sidSubsong_=requested==TrackerCodec::Asap?asapInfo_.defaultSong:1;
        }
    }

    bool SetCodecPreference(TrackerCodec preference, bool manual, bool restart, bool explicitSelection = false) {
        const auto previous = ActiveCodec();
        if (explicitSelection || trackerCodec_ != preference || manualCodecSelected_ != manual) {
            fallbackCodec_.reset();
        }
        trackerCodec_ = preference;
        manualCodecSelected_ = manual;
        const auto requested = ActiveCodec();
        const bool actuallyChanges = HasTrack() && previous != requested;
        if (actuallyChanges) {
            playlistNavigation_.Reset();
            RefreshCodecMetadata(requested, false);
        }
        if (restart && actuallyChanges && state_ != PlaybackState::Idle) {
            pauseAfterCodecSwitch_ = (state_ == PlaybackState::Paused);
            pendingStart_ = true;
            StopWorkerForSwitch();
            SetStatus(L"Wechsle Codec ...");
        }
        Invalidate();
        return actuallyChanges;
    }

    void SetTrackerCodec(TrackerCodec requested) {
        // Only compatible codecs can be selected by the gear menu.
        if (!CanUseCodec(requested)) return;
        SetCodecPreference(requested, true, true, true);
    }

    static fs::path ConfigPath() {
        std::vector<wchar_t> name(512);
        while (name.size() <= 32768) {
            const DWORD n = GetModuleFileNameW(nullptr, name.data(), static_cast<DWORD>(name.size()));
            if (!n) return {};
            if (n < name.size()) return fs::path(std::wstring(name.data(), n)).parent_path() / L"ModS3MPlayer.conf";
            if (name.size() == 32768) break;
            name.resize(std::min<size_t>(32768, name.size()*2));
        }
        return {};
    }

    player_config::Config CurrentConfig() const {
        player_config::Config c;
        c.audio=selectedAudio_; c.dsp=dspSettings_;
        c.codec=static_cast<int>(trackerCodec_); c.manualCodec=manualCodecSelected_;
        c.volume=volumePercent_; c.opacity=opacityPercent_; c.waveformHz=waveformRateHz_;
        c.stereoMono=stereoMonoPercent_; c.queueBlocks=softwareQueueBlocks_;
        c.scalePercent=static_cast<int>(std::lround(uiScale_*100));
        c.spectrum=spectrumMode_; c.spectrumProfile=static_cast<int>(spectrumColors_.Index());
        c.repeat=repeatCurrent_; c.theme=themeIndex_;
        c.playlistSources=playlistSources_;
        return c;
    }

    void ConfigError(const wchar_t* action, const std::wstring& reason) {
        MessageBoxW(window, reason.c_str(), action, MB_OK | MB_ICONWARNING);
    }

    void WritePlayerConfig() { WriteConfigFile(ConfigPath(), CurrentConfig(), L"Write Config"); }

    void WriteConfigFile(const fs::path& path, const player_config::Config& c, const wchar_t* action) {
        if(path.empty()||!player_config::Valid(c)) {
            ConfigError(action,L"Konfiguration oder EXE-Verzeichnis ungültig.");return;
        }
        // Write to a temporary file in the same directory first. The old
        // configuration survives failed writes and failed replacements.
        const auto text=player_config::Serialize(c);
        if(text.size()>player_config::kMaxBytes) {
            ConfigError(action,L"Konfiguration überschreitet 32 KiB.");return;
        }
        auto temporary=path;
        temporary += L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        HANDLE file=CreateFileW(temporary.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE) {
            ConfigError(action,L"Temporäre Datei konnte nicht erstellt werden:\n"+temporary.wstring());return;
        }
        DWORD written=0;
        bool ok=WriteFile(file,text.data(),static_cast<DWORD>(text.size()),&written,nullptr)!=FALSE &&
            written==text.size() && FlushFileBuffers(file)!=FALSE;
        if(!CloseHandle(file)) ok=false;
        if(ok) ok=MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
        if(!ok) {
            DeleteFileW(temporary.c_str());
            ConfigError(action,L"Konfiguration konnte nicht gespeichert werden:\n"+path.wstring());return;
        }
        Invalidate();
    }

    enum class ConfigReadResult { Loaded, Missing, Error };
    ConfigReadResult ReadConfigFile(const fs::path& path, player_config::Config& c, std::wstring& reason) {
        if(path.empty()) {reason=L"EXE-Verzeichnis konnte nicht ermittelt werden.";return ConfigReadResult::Error;}
        std::ifstream in(path,std::ios::binary);
        if(!in) {
            std::error_code ec;
            reason=L"Konfiguration konnte nicht geöffnet werden:\n"+path.wstring();
            return !fs::exists(path,ec)&&!ec ? ConfigReadResult::Missing : ConfigReadResult::Error;
        }
        std::string text(player_config::kMaxBytes+1,'\0');
        in.read(text.data(),static_cast<std::streamsize>(text.size()));
        if(in.bad() || (in.fail()&&!in.eof())) {
            reason=L"Lesefehler:\n"+path.wstring();return ConfigReadResult::Error;
        }
        text.resize(static_cast<size_t>(in.gcount()));
        std::string error;
        if(!player_config::Parse(text,c,error)) {
            reason.assign(error.begin(),error.end());return ConfigReadResult::Error;
        }
        return ConfigReadResult::Loaded;
    }

    void SavePlaylistOnExit() {
        const auto path=ConfigPath();
        player_config::Config saved;
        std::wstring reason;
        const auto result=ReadConfigFile(path,saved,reason);
        if(result==ConfigReadResult::Error) {
            // An invalid existing config must not be silently overwritten.
            ConfigError(L"Playlist speichern",reason);return;
        }
        if(result==ConfigReadResult::Missing && playlistSources_.empty()) return;
        if(result==ConfigReadResult::Loaded &&
           player_config::SamePlaylistSources(saved.playlistSources,playlistSources_)) return;
        // Automatic exit saving changes only playlist roots. Manual Write
        // Config remains the user's way to persist other settings.
        saved.playlistSources=playlistSources_;
        WriteConfigFile(path,saved,L"Playlist speichern");
    }

    void ReadPlayerConfig(bool startup = false) {
        const wchar_t* action = startup ? L"Startkonfiguration" : L"Read Config";
        if(state_==PlaybackState::Stopping) {
            ConfigError(action,L"Während eines Titel- oder Audiowechsels nicht verfügbar.");return;
        }
        auto c=CurrentConfig();
        std::wstring reason;
        const auto result=ReadConfigFile(ConfigPath(),c,reason);
        if(result!=ConfigReadResult::Loaded) {
            if(!startup || result!=ConfigReadResult::Missing) ConfigError(action,reason);
            return;
        }
        if(startup) playlistSources_=c.playlistSources;
        const bool audioChanged=!player_config::SameAudio(selectedAudio_,c.audio);
        selectedAudio_=c.audio;
        SetOpacityPercent(c.opacity);SetWaveformRateHz(c.waveformHz);
        SetSoftwareQueueBlocks(c.queueBlocks);SetStereoMonoPercent(c.stereoMono);SetVolumePercent(c.volume);
        dspSettings_=c.dsp;audio_.SetDspSettings(dspSettings_);
        repeatCurrent_=c.repeat;spectrumMode_=c.spectrum;
        SetTheme(c.theme);
        spectrumColors_.SetIndex(static_cast<size_t>(c.spectrumProfile));
        const size_t scale=c.scalePercent==50?0:c.scalePercent==70?1:2;
        SetUiScaleStep(scale);
        // At most one restart. The existing audio-reconfigure lifecycle
        // preserves pause and safely waits for the old decoder to finish.
        SetCodecPreference(static_cast<TrackerCodec>(c.codec),c.manualCodec,!startup&&!audioChanged);
        // Startup opens the endpoint once, with these settings, in InitializeStartup.
        if(audioChanged&&!startup) ApplyAudioConfiguration();
        RefreshSpectrum();Invalidate();
    }

    void RunAction(UiAction action) {
        if(IsThemeAction(action)) {
            themePopupOpen_=false;
            SetTheme(1+static_cast<int>(action)-static_cast<int>(UiAction::Theme1));
            Invalidate();return;
        }
        themePopupOpen_=false;
        if (dspPopupOpen_) dspPopupOpen_=false;
        switch (action) {
        case UiAction::Config:
            ClosePlaylistPopup();
            CloseInstrumentPopup();
            opacityPopupOpen_ = false;
            configPopupOpen_ = !configPopupOpen_;
            Invalidate();
            break;
        case UiAction::Config44100: selectedAudio_.sampleRate = 44100; ApplyAudioConfiguration(); break;
        case UiAction::Config48000: selectedAudio_.sampleRate = 48000; ApplyAudioConfiguration(); break;
        case UiAction::Config16Bit: selectedAudio_.outputBits = 16; ApplyAudioConfiguration(); break;
        case UiAction::Config32Bit: selectedAudio_.outputBits = 32; ApplyAudioConfiguration(); break;
        case UiAction::Config2x: selectedAudio_.oversampling = 2; ApplyAudioConfiguration(); break;
        case UiAction::Config4x: selectedAudio_.oversampling = 4; ApplyAudioConfiguration(); break;
        case UiAction::Config8x: selectedAudio_.oversampling = 8; ApplyAudioConfiguration(); break;
        case UiAction::ConfigNsp: SetTrackerCodec(TrackerCodec::Nsp); break;
        case UiAction::ConfigOpenMPT: SetTrackerCodec(TrackerCodec::OpenMPT); break;
        case UiAction::ConfigUADE: SetTrackerCodec(TrackerCodec::Uade); break;
        case UiAction::ConfigNative: SetTrackerCodec(TrackerCodec::Native); break;
        case UiAction::ConfigReSID: SetTrackerCodec(TrackerCodec::ReSID); break;
        case UiAction::ConfigFastSID: SetTrackerCodec(TrackerCodec::FastSID); break;
        case UiAction::ConfigSidplayFP: SetTrackerCodec(TrackerCodec::SidplayFP); break;
        case UiAction::ConfigSc68: SetTrackerCodec(TrackerCodec::Sc68); break;
        case UiAction::ConfigFrodo: SetTrackerCodec(TrackerCodec::Frodo); break;
        case UiAction::ConfigAtariAudio: SetTrackerCodec(TrackerCodec::AtariAudio); break;
        case UiAction::ConfigGme: SetTrackerCodec(TrackerCodec::Gme); break;
        case UiAction::ConfigVgm: SetTrackerCodec(TrackerCodec::Vgm); break;
        case UiAction::ConfigAsap: SetTrackerCodec(TrackerCodec::Asap); break;
        case UiAction::ConfigMikMod: SetTrackerCodec(TrackerCodec::MikMod); break;
        case UiAction::Open:
            ClosePlaylistPopup();
            CloseInstrumentPopup();
            configPopupOpen_ = false;
            opacityPopupOpen_ = !opacityPopupOpen_;
            Invalidate();
            break;
        case UiAction::ReadConfig: ReadPlayerConfig(); break;
        case UiAction::WriteConfig: WritePlayerConfig(); break;
        case UiAction::Close: SendMessageW(window, WM_CLOSE, 0, 0); break;
        case UiAction::Previous: ChangeTrack(-1); break;
        case UiAction::PlayStop: TogglePlayStop(); break;
        case UiAction::Next: ChangeTrack(1); break;
        case UiAction::Loop:
            repeatCurrent_ = !repeatCurrent_;
            Invalidate();
            break;
        case UiAction::Pause: TogglePause(); break;
        case UiAction::Subsong: ChangeSubsong(+1); break;
        case UiAction::Instruments: ToggleInstrumentPopup(); Invalidate(); break;
        case UiAction::Playlist: TogglePlaylistPopup(); break;
        case UiAction::ToggleVisualization:
            spectrumMode_ = !spectrumMode_;
            // Display the current spectrum immediately on entering the mode.
            RefreshSpectrum();
            Invalidate();
            break;
        default: break;
        }
    }

    double DurationSeconds() const {
        const auto frames = totalFrames_.load(std::memory_order_acquire);
        if (!frames && currentAsapFile_ && ActiveCodec()==TrackerCodec::Asap && sidSubsong_ && sidSubsong_<=asapInfo_.lengths.size()) return asapInfo_.lengths[sidSubsong_-1]/1000.0;
        if (!frames && currentVgmFile_ && ActiveCodec()==TrackerCodec::Vgm && !vgmInfo_.lengths.empty()) return vgmInfo_.lengths[0]/1000.0;
        if (!frames && currentGmeFile_ && sidSubsong_ && sidSubsong_<=gmeInfo_.lengths.size()) return gmeInfo_.lengths[sidSubsong_-1]/1000.0;
        if (!frames && currentSc68_ && ActiveCodec()==TrackerCodec::Sc68) return sc68Info_.Duration(sidSubsong_);
        if (!frames && currentSndhFile_) { const double d=atariInfo_.Duration(sidSubsong_); return d; }
        if (!frames && currentYmFile_)
            return ymInfo_.DurationSeconds();
        return static_cast<double>(frames) / static_cast<double>(audio_.Settings().sampleRate);
    }
    double ElapsedSeconds() const {
        const double duration = DurationSeconds();
        if (state_ != PlaybackState::Playing && state_ != PlaybackState::Paused &&
            state_ != PlaybackState::Stopping) {
            return (status_ == L"Wiedergabe beendet") ? duration : 0.0;
        }
        const double played = audio_.PlaybackSeconds();
        // UADE's initial duration is an estimate. The progress fill is capped
        // separately, but the elapsed clock must continue for longer songs.
        if ((ActiveCodec() == TrackerCodec::MikMod || (duration > 0.0 && ActiveCodec() == TrackerCodec::Uade)) || (currentSndhFile_ && atariInfo_.Duration(sidSubsong_)<=0) ||
            ((ActiveCodec()==TrackerCodec::Asap || ActiveCodec()==TrackerCodec::Sc68) && duration<=0))
            return std::max(0.0, played);
        return std::clamp(played, 0.0, std::max(duration, 0.0));
    }

    void DrawButton(Graphics& g, const RECT& r, UiAction action, bool primary) const {
        const RectF rect = AsRectF(r);
        GraphicsPath path;
        AddRoundedRectangle(path, rect, primary ? 22.0f : 18.0f);
        const bool hover = hovered_ == action;
        const bool down = pressed_ == action;
        const bool selectedLoop = (action == UiAction::Loop && repeatCurrent_);
        const BYTE alpha = primary ? static_cast<BYTE>(down ? 230 : (hover ? 225 : 193))
                                   : selectedLoop ? static_cast<BYTE>(down ? 165 : (hover ? 150 : 128))
                                                  : static_cast<BYTE>(down ? 110 : (hover ? 90 : 52));
        LinearGradientBrush fill(rect, ThemeColor(alpha, 255, 255, 255),
                                 ThemeColor(primary ? 172 : (selectedLoop ? 66 : 30),
                                       237, 243, 255), 90.0f);
        g.FillPath(&fill, &path);
        Pen border(ThemeColor(primary ? 120 : (selectedLoop ? 185 : 78),
                         255, 255, 255), selectedLoop ? 1.6f : 1.2f);
        g.DrawPath(&border, &path);
    }

    void Triangle(Graphics& g, REAL centerX, REAL centerY, bool left,
                  REAL width, REAL height, const Color& col) const {
        const REAL sign = left ? -1.0f : 1.0f;
        PointF pts[3] = {
            PointF(centerX - sign * width * 0.5f, centerY - height * 0.5f),
            PointF(centerX - sign * width * 0.5f, centerY + height * 0.5f),
            PointF(centerX + sign * width * 0.5f, centerY)
        };
        SolidBrush brush(col);
        g.FillPolygon(&brush, pts, 3);
    }

    void DrawIcon(Graphics& g, UiAction action, const RECT& r) const {
        const auto c = Midpoint(r);
        const Color white = ThemeColor(245, 255, 255, 255);
        const Color dark = ThemeColor(255, 36, 43, 57);
        SolidBrush whiteBrush(white);
        SolidBrush darkBrush(dark);
        switch (action) {
        case UiAction::Config: {
            // Variant G: small, solid eight-tooth settings gear with a
            // transparent central hole. Drawn directly in GDI+ so it scales
            // with the unchanged 36x36 glass button and the 100%-canvas.
            constexpr int kTeeth = 8;
            constexpr REAL kStep = 6.28318530718f / static_cast<REAL>(kTeeth);
            constexpr REAL kRootRadius = 6.4f;
            constexpr REAL kTipRadius = 8.8f;
            constexpr REAL kHoleRadius = 2.7f;
            PointF vertices[kTeeth * 4] = {};
            for (int tooth = 0; tooth < kTeeth; ++tooth) {
                const REAL angle = -1.57079632679f + static_cast<REAL>(tooth) * kStep;
                constexpr REAL kOffsets[4] = { -0.38f, -0.23f, 0.23f, 0.38f };
                constexpr REAL kRadii[4] = { kRootRadius, kTipRadius,
                                             kTipRadius, kRootRadius };
                for (int part = 0; part < 4; ++part) {
                    const REAL a = angle + kOffsets[part] * kStep;
                    const REAL radius = kRadii[part];
                    vertices[tooth * 4 + part] = PointF(
                        c.X + radius * std::cos(a), c.Y + radius * std::sin(a));
                }
            }
            GraphicsPath gear(FillModeAlternate);
            gear.AddPolygon(vertices, kTeeth * 4);
            gear.AddEllipse(c.X - kHoleRadius, c.Y - kHoleRadius,
                            2.0f * kHoleRadius, 2.0f * kHoleRadius);
            SolidBrush gearInk(ThemeColor(235, 216, 226, 239));
            g.FillPath(&gearInk, &gear);
            break;
        }
        case UiAction::Instruments: {
            // A compact lowercase "i" in the same glass style as the other
            // header controls. 22 logical px = roughly 15 actual pixels.
            Font infoFont(L"Verdana", 22.0f, FontStyleBold, UnitPixel);
            SolidBrush infoBrush(ThemeColor(250, 218, 225, 236));
            StringFormat centered;
            centered.SetAlignment(StringAlignmentCenter);
            centered.SetLineAlignment(StringAlignmentCenter);
            RectF infoText = AsRectF(r);
            // Keep the original 3px shift in native 100% coordinates.
            infoText.Y += 3.0f;
            // Keep the original Verdana Bold info glyph.
            g.DrawString(L"i", -1, &infoFont, infoText, &centered, &infoBrush);
            break;
        }
        case UiAction::Open:
            g.FillEllipse(&whiteBrush, c.X - 12.0f, c.Y - 2.5f, 5.0f, 5.0f);
            g.FillEllipse(&whiteBrush, c.X - 2.5f, c.Y - 2.5f, 5.0f, 5.0f);
            g.FillEllipse(&whiteBrush, c.X + 7.0f, c.Y - 2.5f, 5.0f, 5.0f);
            break;
        case UiAction::Close: {
            Pen pen(white, 2.0f);
            pen.SetStartCap(LineCapRound);
            pen.SetEndCap(LineCapRound);
            g.DrawLine(&pen, c.X - 6, c.Y - 6, c.X + 6, c.Y + 6);
            g.DrawLine(&pen, c.X - 6, c.Y + 6, c.X + 6, c.Y - 6);
            break;
        }
        case UiAction::Previous:
            Triangle(g, c.X + 4, c.Y, true, 18, 19, white);
            g.FillRectangle(&whiteBrush, c.X - 14.0f, c.Y - 11.0f, 3.0f, 22.0f);
            break;
        case UiAction::Next:
            Triangle(g, c.X - 4, c.Y, false, 18, 19, white);
            g.FillRectangle(&whiteBrush, c.X + 11.0f, c.Y - 11.0f, 3.0f, 22.0f);
            break;
        case UiAction::Loop: {
            // Symbol A: two bold, rounded arrows completing a circle.
            // Both arrows share the glass palette; the button becomes brighter
            // while repeat-one is active. Draw with GDI+ (no font dependency).
            const Color ink = repeatCurrent_
                ? ThemeColor(255, 255, 255, 255)
                : ThemeColor(230, 247, 249, 255);
            Pen arrow(ink, 3.2f);
            arrow.SetStartCap(LineCapRound);
            arrow.SetEndCap(LineCapRound);
            arrow.SetLineJoin(LineJoinRound);
            const RectF circle(c.X - 15.0f, c.Y - 15.0f, 30.0f, 30.0f);
            // Upper arc clockwise toward the top-right arrowhead.
            g.DrawArc(&arrow, circle, 200.0f, 135.0f);
            const PointF upperHead[] = {
                PointF(c.X + 8.4f, c.Y - 10.1f),
                PointF(c.X + 14.3f, c.Y - 6.4f),
                PointF(c.X + 14.1f, c.Y - 13.6f)
            };
            g.DrawLines(&arrow, upperHead, 3);
            // Lower arc clockwise toward the bottom-left arrowhead.
            g.DrawArc(&arrow, circle, 20.0f, 135.0f);
            const PointF lowerHead[] = {
                PointF(c.X - 8.4f, c.Y + 10.1f),
                PointF(c.X - 14.3f, c.Y + 6.4f),
                PointF(c.X - 14.1f, c.Y + 13.6f)
            };
            g.DrawLines(&arrow, lowerHead, 3);
            break;
        }
        case UiAction::Subsong: {
            // Show the currently playing 1-based SID/DAT subtune number.
            Font numberFont(L"Verdana", 20.0f, FontStyleBold, UnitPixel);
            SolidBrush numberBrush(ThemeColor(250, 218, 225, 236));
            StringFormat centered;
            centered.SetAlignment(StringAlignmentCenter);
            centered.SetLineAlignment(StringAlignmentCenter);
            const std::wstring number = std::to_wstring(sidSubsong_);
            DrawGuiText(g, number.c_str(), numberFont, AsRectF(r),
                         &centered, numberBrush);
            break;
        }
        case UiAction::PlayStop:
            if (state_ == PlaybackState::Idle)
                Triangle(g, c.X + 3, c.Y, false, 26, 29, dark);
            else
                g.FillRectangle(&darkBrush, c.X - 11.0f, c.Y - 11.0f, 22.0f, 22.0f);
            break;
        case UiAction::Pause:
            if (state_ == PlaybackState::Paused)
                Triangle(g, c.X + 2, c.Y, false, 20, 21, white);
            else {
                g.FillRectangle(&whiteBrush, c.X - 9.0f, c.Y - 11.0f, 6.0f, 22.0f);
                g.FillRectangle(&whiteBrush, c.X + 3.0f, c.Y - 11.0f, 6.0f, 22.0f);
            }
            break;
        default: break;
        }
    }

    void DrawText(Graphics& g) const {
        const RectF panel = AsRectF(layout_.panel);
        // Keep the original GDI+ font sizes on the fixed 800x240 canvas;
        // a final image downscale preserves their ratio to the window.
        // Original Verdana / Segoe UI font sizes with GDI+ text rendering.
        Font titleFont(L"Segoe UI Semibold", 30.0f, FontStyleRegular, UnitPixel);
        Font subFont(L"Verdana", 20.0f, FontStyleRegular, UnitPixel);
        Font timeFont(L"Verdana", 18.6f, FontStyleRegular, UnitPixel);
        Font footFont(L"Verdana", 18.6f, FontStyleRegular, UnitPixel);
        SolidBrush foreground(ThemeColor(255, 222, 229, 238));
        SolidBrush secondary(ThemeColor(255, 208, 216, 229));
        // Softer emphasis for the 14px playback clocks and playlist counter.
        SolidBrush clockInk(ThemeColor(248, 184, 196, 213));
        SolidBrush muted(ThemeColor(234, 175, 187, 206));
        StringFormat trunc;
        trunc.SetFormatFlags(StringFormatFlagsNoWrap);
        trunc.SetTrimming(StringTrimmingEllipsisCharacter);
        // Retain the existing title text rectangle and UI geometry.
        DrawGuiText(g, moduleTitle_.c_str(), titleFont,
            RectF(panel.X + 30, panel.Y + 19, panel.Width - 250, 44),
            &trunc, foreground);
        // Second row: one line, filename on the left, metadata aligned to
        // the right edge. Reserve separate, non-overlapping clipping rectangles
        // with a 16px gap at the default 70% scale. The entire result
        // is resampled, preserving the same relative font/layout proportions.
        const REAL rowX = panel.X + 30.0f;
        const REAL rowY = panel.Y + 68.0f + 2.0f;
        const REAL rowRight = panel.GetRight() - 30.0f;
        const REAL rowWidth = std::max<REAL>(0.0f, rowRight - rowX);
        StringFormat subtitleFormat;
        subtitleFormat.SetFormatFlags(StringFormatFlagsNoWrap);
        subtitleFormat.SetTrimming(StringTrimmingNone);
        if (HasTrack()) {
            const std::wstring name = DisplayFileName60(DisplayFileName(SelectedPath()));
            // The detail strings currently begin with a middle dot to join
            // them to a filename. Remove only that leading separator now that
            // the information has its own right-justified text block.
            std::wstring details = UadeDetails();
            if (!details.empty() && details.front() == L'·') details.erase(0, 1);
            const REAL glyphAdvance = 8.0f / kDefaultUiScale;
            const REAL gap = 16.0f / kDefaultUiScale;
            REAL detailWidth = details.empty() ? 0.0f :
                std::min(rowWidth, std::max<REAL>(240.0f,
                    static_cast<REAL>(details.size()) * glyphAdvance + 2.0f / kDefaultUiScale));
            const bool uadeDetails = uadeMetadata_.has_value() && ActiveCodec() == TrackerCodec::Uade;
            if (uadeDetails && !details.empty()) {
                // Measure the actual string rather than clipping long replayer names.
                RectF measured;
                g.MeasureString(details.c_str(), -1, &subFont, PointF(0,0), &measured);
                detailWidth = std::min(std::max<REAL>(0.0f,rowWidth-110.0f-gap), measured.Width+4.0f);
            }
            const REAL nameWidth = std::max<REAL>(0.0f,
                rowWidth - detailWidth - (details.empty() ? 0.0f : gap));
            if (nameWidth > 0.0f)
                DrawGuiText(g, name.c_str(), subFont,
                    RectF(rowX, rowY, nameWidth, 27.0f), &subtitleFormat, secondary);
            if (detailWidth > 0.0f) {
                StringFormat detailsFormat;
                detailsFormat.SetFormatFlags(StringFormatFlagsNoWrap);
                detailsFormat.SetTrimming(uadeDetails ? StringTrimmingEllipsisCharacter : StringTrimmingNone);
                detailsFormat.SetAlignment(StringAlignmentFar);
                DrawGuiText(g, details.c_str(), subFont,
                    RectF(rowRight - detailWidth, rowY, detailWidth, 27.0f),
                    &detailsFormat, secondary);
            }
        } else {
            DrawGuiText(g, L"MOD-/S3M-/SID-/DAT-Dateien oder einen Musikordner hierher ziehen",
                subFont, RectF(rowX, rowY, rowWidth, 27.0f),
                &subtitleFormat, secondary);
        }

        const double duration = DurationSeconds();
        const double elapsed = ElapsedSeconds();
        const std::wstring timeText = TimeString(elapsed) + L" / " +
            (duration > 0 ? TimeString(duration) : L"--:--");
        DrawGuiText(g, timeText.c_str(), timeFont,
            AsRectF(layout_.playbackTime), nullptr, clockInk);
        StringFormat rightFormat;
        rightFormat.SetAlignment(StringAlignmentFar);

        // Show only the current/total playlist numbers (no "Titel" label).
        const std::wstring counter = HasTrack() ?
            std::to_wstring(index_ + 1) + L" / " + std::to_wstring(tracks_.size())
            : L"0 / 0";
        DrawGuiText(g, counter.c_str(), footFont,
            AsRectF(layout_.playlistCounter),
            &rightFormat, (hovered_ == UiAction::Playlist || playlistPopupWindow_) ? clockInk : muted);
    }

    void DrawWaveform(Graphics& g) const {
        const ChannelWaveformSnapshot waves = audio_.GetChannelWaveformSnapshot();
        if (!waves.valid) return;

        const RectF rc = AsRectF(layout_.waveform);
        constexpr REAL kChannels = static_cast<REAL>(ChannelWaveformSnapshot::kChannels);
        const REAL laneWidth = rc.Width / kChannels;
        const REAL firstY = rc.Y + 2.0f;
        const REAL yStep = (rc.Height - 4.0f) /
            static_cast<REAL>(ChannelWaveformSnapshot::kPoints - 1);
        // All four channels share the same subtle mist-blue color.
        // No zero line, glow trail or scrolling waveform history is drawn.
        const Color mistBlue = ThemeColor(66, 183, 197, 217);
        for (size_t ch = 0; ch < ChannelWaveformSnapshot::kChannels; ++ch) {
            // Horizontal deflection represents the instantaneous channel sample;
            // time runs from top to bottom (vertical oscilloscope orientation).
            const REAL centerX = rc.X + (static_cast<REAL>(ch) + 0.5f) * laneWidth;
            std::array<PointF, ChannelWaveformSnapshot::kPoints> points{};
            for (size_t i = 0; i < ChannelWaveformSnapshot::kPoints; ++i) {
                const REAL sample = std::clamp(waves.samples[ch][i] * 1.45f, -1.0f, 1.0f);
                points[i] = PointF(centerX + sample * 8.0f,
                                   firstY + static_cast<REAL>(i) * yStep);
            }
            Pen trace(mistBlue, 0.95f);
            trace.SetLineJoin(LineJoinRound);
            trace.SetStartCap(LineCapRound);
            trace.SetEndCap(LineCapRound);
            g.DrawLines(&trace, points.data(), static_cast<INT>(points.size()));
        }
    }

    void RefreshSpectrum() {
        if (!spectrumMode_ || state_ != PlaybackState::Playing || IsIconic(window)) {
            spectrumLevels_.fill(0.0f);
            return;
        }
        static const spectrum::Analyzer analyzer;
        spectrumLevels_ = analyzer.Measure(audio_.GetSpectrumSnapshot());
    }

    void DrawSpectrum(Graphics& g) const {
        // Paint only cached levels; mouse movement and menu repaints must not
        // advance the FFT. Stop/pause immediately draw an empty spectrum.
        const spectrum::Levels empty{};
        const auto& levels = state_ == PlaybackState::Playing ? spectrumLevels_ : empty;
        // Use the exact four-scope rectangle, without adding a panel or moving controls.
        const RectF rc = AsRectF(layout_.waveform);
        constexpr REAL inset = 2.0f;
        const REAL bottom = rc.GetBottom() - inset;
        const REAL height = rc.Height - 2.0f * inset;
        const REAL pitch = (rc.Width - 2.0f * inset) / static_cast<REAL>(spectrum::kBands);
        const REAL width = pitch - 1.35f;
        const auto& profile = spectrumColors_.Current();
        Pen baseline(Color(spectrum_colors::kBaselineAlpha, profile.baseline.r,
                           profile.baseline.g, profile.baseline.b), 0.8f);
        g.DrawLine(&baseline, rc.X + inset, bottom, rc.GetRight() - inset, bottom);
        for (size_t i = 0; i < levels.size(); ++i) {
            const REAL h = height * levels[i];
            if (h < 0.65f) continue;
            const REAL t = static_cast<REAL>(i) / static_cast<REAL>(levels.size() - 1);
            const auto rgb = spectrum_colors::Interpolate(profile, t);
            const RectF bar(rc.X + inset + pitch * static_cast<REAL>(i), bottom - h, width, h);
            GraphicsPath path;
            AddRoundedRectangle(path, bar, std::min(0.85f, std::min(width, h) * 0.5f));
            SolidBrush fill(Color(spectrum_colors::kBarAlpha, rgb.r, rgb.g, rgb.b));
            g.FillPath(&fill, &path);
        }
    }

    // Draw in client pixels inside the existing spectrum rectangle.
    void DrawSpectrumPalette(Graphics& g) const {
        if (!spectrumColors_.IsPressed()) return;
        using namespace spectrum_colors;
        g.ResetTransform();
        g.SetCompositingMode(CompositingModeSourceOver);
        g.SetSmoothingMode(SmoothingModeNone);
        g.SetPixelOffsetMode(PixelOffsetModeNone);
        for (int tile = 0; tile < static_cast<int>(kPaletteOrder.size()); ++tile) {
            const auto bounds = spectrumColors_.Tile(tile);
            const int x = bounds.left, y = bounds.top;
            const int width = bounds.right - x, height = bounds.bottom - y;
            const int i = kPaletteOrder[tile];
            const auto& profile = kProfiles[static_cast<size_t>(i)];
            LinearGradientBrush brush(Rect(x, y, width, height),
                Color(255, profile.low.r, profile.low.g, profile.low.b),
                Color(255, profile.high.r, profile.high.g, profile.high.b),
                LinearGradientModeHorizontal);
            g.FillRectangle(&brush, x, y, width, height);
            if (i == static_cast<int>(spectrumColors_.Index()) || i == spectrumColors_.Hover()) {
                Pen dark(Color(255, 20, 24, 30), 1.f);
                g.DrawRectangle(&dark, x, y, width - 1, height - 1);
                if (i == spectrumColors_.Hover()) {
                    Pen light(Color(255, 255, 255, 255), 1.f);
                    g.DrawRectangle(&light, x + 1, y + 1, width - 3, height - 3);
                }
            }
        }
    }

    void CancelSpectrumPalette() {
        if (!spectrumColors_.IsPressed()) return;
        spectrumColors_.Cancel();
        pressed_ = UiAction::None;
        if (GetCapture() == window) ReleaseCapture();
        Invalidate();
    }

    void DrawThemePopup(Graphics& g) const {
        const RectF panel=AsRectF(layout_.themePopup);
        GraphicsPath pane; AddRoundedRectangle(pane,panel,16);
        SolidBrush surface(ThemeColor(255,48,57,74));
        Pen border(ThemeColor(130,222,231,247),1.f);
        g.FillPath(&surface,&pane);g.DrawPath(&border,&pane);
        Font heading(L"Verdana",17.f,FontStyleBold,UnitPixel);
        Font choiceFont(L"Verdana",16.f,FontStyleRegular,UnitPixel);
        SolidBrush ink(ThemeColor(255,231,236,246));
        StringFormat left;left.SetFormatFlags(StringFormatFlagsNoWrap);left.SetLineAlignment(StringAlignmentCenter);
        StringFormat right;right.SetFormatFlags(StringFormatFlagsNoWrap);right.SetAlignment(StringAlignmentFar);right.SetLineAlignment(StringAlignmentCenter);
        DrawGuiText(g,L"Color Theme",heading,RectF(panel.X+16,panel.Y+3,panel.Width-32,23),&left,ink);
        for(int i=0;i<ui_theme::kCount;++i) {
            const int index=i+1;
            const auto action=static_cast<UiAction>(static_cast<int>(UiAction::Theme1)+i);
            const RectF row=AsRectF(layout_.themeRows[i]);
            if(index==themeIndex_||hovered_==action||pressed_==action) {
                GraphicsPath highlight;AddRoundedRectangle(highlight,row,6);
                SolidBrush fill(ThemeColor(index==themeIndex_?95:55,170,190,219));g.FillPath(&fill,&highlight);
            }
            const auto sample=ui_theme::Tint(index,{68,77,93});
            const auto accent=ui_theme::Tint(index,{170,190,219});
            const RectF chip(row.X+7,row.Y+4,36,16);
            GraphicsPath chipShape;AddRoundedRectangle(chipShape,chip,4);
            SolidBrush chipFill(Color(255,sample.r,sample.g,sample.b));
            Pen chipEdge(Color(255,accent.r,accent.g,accent.b),1.4f);
            g.FillPath(&chipFill,&chipShape);g.DrawPath(&chipEdge,&chipShape);
            DrawGuiText(g,ui_theme::kProfiles[i].name,choiceFont,RectF(row.X+52,row.Y,row.Width-90,row.Height),&left,ink);
            if(index==themeIndex_) {
                const REAL cx=row.GetRight()-16,cy=row.Y+row.Height*.5f;
                Pen check(ThemeColor(255,231,236,246),2.f);
                g.DrawLine(&check,cx-6,cy,cx-2,cy+4);g.DrawLine(&check,cx-2,cy+4,cx+6,cy-5);
            }
        }
    }

    void DrawOpacityPopup(Graphics& g) const {
        const RectF panel = AsRectF(layout_.opacityPopup);
        // One flat surface; no nested cards, gradients or drop shadows.
        GraphicsPath pane;
        AddRoundedRectangle(pane, panel, 16);
        SolidBrush surface(ThemeColor(255, 48, 57, 74));
        g.FillPath(&surface, &pane);
        Pen border(ThemeColor(130, 222, 231, 247), 1.0f);
        g.DrawPath(&border, &pane);

        Font choiceFont(L"Verdana", 18.0f, FontStyleRegular, UnitPixel);
        SolidBrush ink(ThemeColor(255, 231, 236, 246));
        StringFormat left;
        left.SetFormatFlags(left.GetFormatFlags() | StringFormatFlagsNoWrap);
        left.SetLineAlignment(StringAlignmentCenter);
        StringFormat right;
        right.SetFormatFlags(right.GetFormatFlags() | StringFormatFlagsNoWrap);
        right.SetAlignment(StringAlignmentFar);
        right.SetLineAlignment(StringAlignmentCenter);

        const auto drawSetting = [&](const RECT& rect, const wchar_t* title,
                                     const std::wstring& value, REAL fraction) {
            // Align text and the flat rail; whitespace alone separates rows.
            const RectF track = AsRectF(rect);
            DrawGuiText(g, title, choiceFont,
                RectF(track.X, track.Y - 28.0f, track.Width - 134.0f, 24.0f),
                &left, ink);
            DrawGuiText(g, value.c_str(), choiceFont,
                RectF(track.GetRight() - 126.0f, track.Y - 28.0f, 126.0f, 24.0f),
                &right, ink);

            fraction = std::clamp(fraction, 0.0f, 1.0f);
            const RectF rail(track.X, track.Y + 1.0f, track.Width, 4.0f);
            GraphicsPath railPath;
            AddRoundedRectangle(railPath, rail, 2.0f);
            SolidBrush railBack(ThemeColor(72, 222, 231, 247));
            g.FillPath(&railBack, &railPath);
            if (fraction > 0.0f) {
                RectF filled = rail;
                filled.Width *= fraction;
                GraphicsPath fillPath;
                AddRoundedRectangle(fillPath, filled, 2.0f);
                SolidBrush railFill(ThemeColor(225, 170, 190, 219));
                g.FillPath(&railFill, &fillPath);
            }
            const REAL thumbX = rail.X + rail.Width * fraction;
            const REAL thumbY = rail.Y + rail.Height * 0.5f;
            SolidBrush thumb(ThemeColor(255, 231, 236, 246));
            g.FillEllipse(&thumb, thumbX - 6.0f, thumbY - 6.0f, 12.0f, 12.0f);
        };
        drawSetting(layout_.opacitySlider, L"Deckkraft",
                    std::to_wstring(opacityPercent_) + L" %",
                    static_cast<REAL>(opacityPercent_ - 10) / 80.0f);
        drawSetting(layout_.waveformRateSlider, L"Waveform-Tempo",
                    std::to_wstring(waveformRateHz_) + L" Hz",
                    static_cast<REAL>(waveformRateHz_ - 10) / 20.0f);
        drawSetting(layout_.softwareQueueSlider, L"Audiopuffer",
                    std::to_wstring(softwareQueueBlocks_) + L" Blöcke",
                    static_cast<REAL>(softwareQueueBlocks_ - static_cast<int>(WaveOutSink::kMinSoftwareQueueBlocks)) /
                        static_cast<REAL>(WaveOutSink::kMaxSoftwareQueueBlocks - WaveOutSink::kMinSoftwareQueueBlocks));
        drawSetting(layout_.stereoMonoSlider, L"Stereo / Mono",
                    std::to_wstring(stereoMonoPercent_) + L" %",
                    static_cast<REAL>(stereoMonoPercent_) / 100.0f);
        Font buttonFont(L"Verdana", 16.0f, FontStyleRegular, UnitPixel);
        StringFormat centered;
        centered.SetFormatFlags(centered.GetFormatFlags() | StringFormatFlagsNoWrap);
        centered.SetAlignment(StringAlignmentCenter);centered.SetLineAlignment(StringAlignmentCenter);
        const auto drawConfigButton=[&](const RECT& rect, UiAction action, const wchar_t* label) {
            const RectF cell=AsRectF(rect);GraphicsPath button;AddRoundedRectangle(button,cell,8.0f);
            SolidBrush fill(ThemeColor(pressed_==action?120:hovered_==action?95:62,155,175,205));
            g.FillPath(&fill,&button);g.DrawPath(&border,&button);
            DrawGuiText(g,label,buttonFont,cell,&centered,ink);
        };
        drawConfigButton(layout_.readConfig,UiAction::ReadConfig,L"Read Config");
        drawConfigButton(layout_.writeConfig,UiAction::WriteConfig,L"Write Config");
    }

    void DrawDspPopup(Graphics& g) const {
        const RectF panel=AsRectF(layout_.dspPopup);
        GraphicsPath pane;AddRoundedRectangle(pane,panel,16);
        SolidBrush surface(ThemeColor(255,48,57,74)),ink(ThemeColor(255,231,236,246));
        SolidBrush muted(ThemeColor(255,174,191,213)),thumb(ThemeColor(255,223,233,246));
        Pen border(ThemeColor(130,222,231,247),1.f),rail(ThemeColor(115,170,190,219),3.f),zero(ThemeColor(120,222,231,247),1.f);
        g.FillPath(&surface,&pane);g.DrawPath(&border,&pane);
        Font normal(L"Verdana",14.f,FontStyleRegular,UnitPixel),smallFont(L"Verdana",12.f,FontStyleRegular,UnitPixel);
        StringFormat center,left,right;
        for(auto* f:{&center,&left,&right}) {f->SetFormatFlags(f->GetFormatFlags()|StringFormatFlagsNoWrap);f->SetLineAlignment(StringAlignmentCenter);}
        center.SetAlignment(StringAlignmentCenter);right.SetAlignment(StringAlignmentFar);
        const std::wstring labels[]={L"Blackman",L"SoXR",std::wstring(L"SoXR ")+std::to_wstring(16+4*(selectedAudio_.soxrQuality-3))+L" bit",
            selectedAudio_.soxrPhase==50?L"Linear Phase":selectedAudio_.soxrPhase==25?L"Intermediate":L"Minimum Phase",
            dspSettings_.equalizer?L"10-Band EQ: On":L"10-Band EQ: Off",L"Flat",dspSettings_.bauer?L"Bauer BS2B: On":L"Bauer BS2B: Off",BauerPreset()};
        const bool selected[]={selectedAudio_.resampler==0,selectedAudio_.resampler==1,selectedAudio_.resampler==1,selectedAudio_.resampler==1,dspSettings_.equalizer,false,dspSettings_.bauer,false};
        for(size_t i=0;i<layout_.dspButtons.size();++i) {
            const RectF r=AsRectF(layout_.dspButtons[i]);GraphicsPath p;AddRoundedRectangle(p,r,7);
            const bool enabled=DspButtonEnabled(static_cast<int>(i));
            SolidBrush fill(!enabled?ThemeColor(35,85,97,118):selected[i]?ThemeColor(165,135,157,190):ThemeColor(62,155,175,205));
            Pen disabledRim(ThemeColor(45,150,163,184),1.f);
            SolidBrush disabledInk(ThemeColor(116,180,189,204));
            g.FillPath(&fill,&p);g.DrawPath(enabled?&border:&disabledRim,&p);
            DrawGuiText(g,labels[i].c_str(),normal,r,&center,enabled?ink:disabledInk);
        }
        static constexpr const wchar_t* freq[]={L"31",L"63",L"125",L"250",L"500",L"1k",L"2k",L"4k",L"8k",L"16k"};
        for(int i=0;i<10;++i) {
            const RectF r=AsRectF(layout_.dspSliders[i]);const float x=r.X+r.Width/2, y=r.GetBottom()-r.Height*float(dspSettings_.bands[i]+12)/24;
            DrawGuiText(g,freq[i],smallFont,RectF(r.X-1,r.Y-20,r.Width+2,18),&center,muted);
            g.DrawLine(&rail,x,r.Y,x,r.GetBottom());g.DrawLine(&zero,x-8,r.Y+r.Height/2,x+8,r.Y+r.Height/2);
            g.FillEllipse(&thumb,x-6,y-5,12.f,10.f);
            const int val=dspSettings_.bands[i];const auto value=(val>0?L"+":L"")+std::to_wstring(val);
            DrawGuiText(g,value.c_str(),smallFont,RectF(r.X-1,r.GetBottom()+4,r.Width+2,18),&center,ink);
        }
        const wchar_t* horizontal[]={L"Preamp",L"Crystalizer",L"BS2B feed",L"BS2B cutoff"};
        const std::wstring values[]={std::to_wstring(dspSettings_.preamp)+L" dB",dspSettings_.crystal?audio_info::Fixed(dspSettings_.crystal/10.,1):L"Off",audio_info::Fixed(dspSettings_.feed/10.,1)+L" dB",std::to_wstring(dspSettings_.cutoff)+L" Hz"};
        for(int i=10;i<14;++i) {
            const RectF r=AsRectF(layout_.dspSliders[i]);const float y=r.Y+r.Height/2;
            const float x=r.X+r.Width*float(DspSliderValue(i)-DspSliderMin(i))/(DspSliderMax(i)-DspSliderMin(i));
            DrawGuiText(g,horizontal[i-10],smallFont,RectF(r.X,r.Y-19,r.Width*.57f,18),&left,muted);
            DrawGuiText(g,values[i-10].c_str(),smallFont,RectF(r.X+r.Width*.54f,r.Y-19,r.Width*.46f,18),&right,ink);
            g.DrawLine(&rail,r.X,y,r.GetRight(),y);g.FillEllipse(&thumb,x-5,y-5,10.f,10.f);
        }
        if(audioConfigPending_) DrawGuiText(g,L"Switching...",smallFont,RectF(panel.X+15,panel.GetBottom()-19,320,16),&left,muted);
    }

    void DrawConfigPopup(Graphics& g) const {
        const RectF rc = AsRectF(layout_.configPopup);
        GraphicsPath shadow;
        AddRoundedRectangle(shadow, RectF(rc.X + 3, rc.Y + 5, rc.Width, rc.Height), 16);
        SolidBrush shadowColor(ThemeColor(80, 9, 14, 27));
        g.FillPath(&shadowColor, &shadow);
        GraphicsPath pane;
        AddRoundedRectangle(pane, rc, 16);
        LinearGradientBrush gradient(rc, ThemeColor(255, 66, 76, 94),
                                        ThemeColor(255, 36, 45, 62), 90.0f);
        g.FillPath(&gradient, &pane);
        Pen border(ThemeColor(160, 222, 231, 247), 1.2f);
        g.DrawPath(&border, &pane);
        Font choiceFont(L"Verdana", 18.0f, FontStyleRegular, UnitPixel);
        StringFormat centered;
        centered.SetFormatFlags(centered.GetFormatFlags() | StringFormatFlagsNoWrap);
        centered.SetAlignment(StringAlignmentCenter);
        centered.SetLineAlignment(StringAlignmentCenter);
        const bool fcTrack = HasTrack() && (CodecExtension(SelectedPath()) == L".fc" ||
            CodecExtension(SelectedPath()) == L".fc3" ||
            CodecExtension(SelectedPath()) == L".fc4" ||
            CodecExtension(SelectedPath()) == L".fc13" ||
            CodecExtension(SelectedPath()) == L".fc14");
        const wchar_t* captions[] = { L"44,1 kHz", L"48 kHz", L"16 Bit", L"32 Bit", L"2x", L"4x", L"8x",
            currentAsapFile_ ? L"ASAP" : currentVgmFile_ ? L"VGM" : currentGmeFile_ ? L"GME" : currentSc68_ && !currentAtariCompatible_ ? L"SC68" : (currentYmFile_ || currentSndhFile_) ? L"AtariAudio" : IsSidTrack() ? L"SidplayFP" : L"NSP MOD", IsSidTrack() ? L"Frodo" : L"OpenMPT", L"UADE", (currentAsapFile_ || currentVgmFile_) ? L"GME" : currentSc68_ && currentAtariCompatible_ ? L"SC68" : currentYmFile_ ? L"StSound" : IsSidTrack() ? L"Sidplay" : fcTrack ? L"FC intern" : L"Intern", currentMikModFile_ ? L"MikMod" : L"reSID", L"FastSID" };
        const TrackerCodec active = ActiveCodec();
        const bool selected[] = { selectedAudio_.sampleRate == 44100,
            selectedAudio_.sampleRate == 48000, selectedAudio_.outputBits == 16,
            selectedAudio_.outputBits == 32, selectedAudio_.oversampling == 2,
            selectedAudio_.oversampling == 4, selectedAudio_.oversampling == 8,
            HasTrack() && active == ConfigCodecAt(0),
            HasTrack() && active == ConfigCodecAt(1),
            HasTrack() && active == ConfigCodecAt(2),
            HasTrack() && active == ConfigCodecAt(3),
            HasTrack() && active == ConfigCodecAt(4),
            HasTrack() && active == ConfigCodecAt(5) };
        for (size_t i = 0; i < layout_.configChoices.size(); ++i) {
            const RectF cell = AsRectF(layout_.configChoices[i]);
            const bool enabled = i < 7 || CanUseCodec(ConfigCodecAt(i - 7));
            // Always draw all slots; incompatible codecs retain the dimmed style.
            GraphicsPath button;
            AddRoundedRectangle(button, cell, 13.0f);
            SolidBrush fill(!enabled ? ThemeColor(35, 85, 97, 118)
                                    : selected[i] ? ThemeColor(175, 170, 190, 219)
                                                  : ThemeColor(75, 165, 180, 210));
            g.FillPath(&fill, &button);
            Pen rim(!enabled ? ThemeColor(45, 150, 163, 184)
                             : selected[i] ? ThemeColor(210, 236, 240, 249)
                                           : ThemeColor(95, 223, 230, 246), 1.1f);
            g.DrawPath(&rim, &button);
            SolidBrush ink(enabled ? ThemeColor(255, 231, 236, 246)
                                   : ThemeColor(116, 180, 189, 204));
            g.DrawString(captions[i], -1, &choiceFont, cell, &centered, &ink);
        }
    }

    void DrawVolumeSlider(Graphics& g) const {
        const RectF rail = AsRectF(layout_.volume);
        const REAL unityX = rail.X + rail.Width * (100.0f / 120.0f);
        const REAL thumbX = rail.X + rail.Width * (static_cast<REAL>(volumePercent_) / 120.0f);
        const REAL midY = rail.Y + rail.Height * 0.5f;

        GraphicsPath railShape;
        AddRoundedRectangle(railShape, rail, 3.0f);
        SolidBrush background(ThemeColor(84, 200, 213, 230));
        g.FillPath(&background, &railShape);

        // Permanent amber 100..120% zone, even before boost is activated.
        const RectF boostZone(unityX, rail.Y, rail.GetRight() - unityX, rail.Height);
        SolidBrush boostBackground(Color(118, 168, 117, 73));
        g.FillRectangle(&boostBackground, boostZone);
        Pen unityMarker(Color(170, 212, 170, 113), 1.2f);
        g.DrawLine(&unityMarker, unityX, rail.Y - 2.0f, unityX, rail.GetBottom() + 2.0f);

        // The full 0..100% segment uses a subtle, neutral glass white.
        const REAL normalEnd = std::min(thumbX, unityX);
        if (normalEnd > rail.X) {
            RectF normalFill(rail.X, rail.Y, normalEnd - rail.X, rail.Height);
            GraphicsPath normalShape;
            AddRoundedRectangle(normalShape, normalFill,
                                std::min(3.0f, normalFill.Width * 0.5f));
            SolidBrush normal(ThemeColor(170, 211, 221, 234));
            g.FillPath(&normal, &normalShape);
        }
        if (volumePercent_ > 100) {
            SolidBrush boosted(Color(225, 235, 168, 98));
            g.FillRectangle(&boosted,
                RectF(unityX, rail.Y, thumbX - unityX, rail.Height));
        }

        const bool boosted = volumePercent_ > 100;
        SolidBrush thumb(boosted ? Color(245, 255, 205, 145)
                                 : ThemeColor(232, 213, 223, 235));
        Pen outline(boosted ? Color(215, 145, 88, 40)
                            : ThemeColor(180, 54, 66, 84), 1.0f);
        g.FillEllipse(&thumb, thumbX - 5.5f, midY - 5.5f, 11.0f, 11.0f);
        g.DrawEllipse(&outline, thumbX - 5.5f, midY - 5.5f, 11.0f, 11.0f);
    }

    // All GUI drawing happens at one native, fixed 800 x 240 resolution.
    // Do not apply the user-selected window scale to GDI+ draw commands:
    // a fractional graphics transform can alter text hinting and make small
    // fonts irregular. Downsampling is performed only once, after this scene
    // (including the text) has been completely rasterized.
    void RenderDesignCanvas(Graphics& g) const {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        // Fill the whole rounded HWND with the same gradient as the card.
        // This avoids dark antialiasing pixels along the window edges.
        RectF whole(0.0f, 0.0f, static_cast<REAL>(kDesignWidth),
                    static_cast<REAL>(kDesignHeight));
        LinearGradientBrush edgeFill(whole, ThemeColor(255, 68, 77, 93),
                                     ThemeColor(252, 43, 51, 66), 90.0f);
        g.FillRectangle(&edgeFill, whole);
        const RectF card = AsRectF(layout_.panel);
        GraphicsPath cardPath;
        AddRoundedRectangle(cardPath, card, 29.0f);
        LinearGradientBrush glass(card, ThemeColor(255, 68, 77, 93), ThemeColor(252, 43, 51, 66), 90.0f);
        g.FillPath(&glass, &cardPath);
        LinearGradientBrush sheen(card, ThemeColor(57, 255, 255, 255), ThemeColor(0, 255, 255, 255), 90.0f);
        g.FillPath(&sheen, &cardPath);
        Pen edge(ThemeColor(112, 250, 251, 255), 1.4f);
        g.DrawPath(&edge, &cardPath);
        GraphicsPath innerPath;
        AddRoundedRectangle(innerPath,
            RectF(card.X + 2, card.Y + 2, card.Width - 4, card.Height - 4), 27.0f);
        Pen innerEdge(ThemeColor(28, 255, 255, 255), 1.0f);
        g.DrawPath(&innerEdge, &innerPath);

        // Both visualization modes occupy exactly the same logical rectangle.
        if (spectrumMode_) {
            if (!spectrumColors_.IsPressed()) DrawSpectrum(g);
        } else DrawWaveform(g);
        DrawText(g);
        const RectF track = AsRectF(layout_.progress);
        GraphicsPath backgroundProgress;
        AddRoundedRectangle(backgroundProgress, track, 4.0f);
        SolidBrush trackFill(ThemeColor(95, 235, 240, 249));
        g.FillPath(&trackFill, &backgroundProgress);
        const double duration = DurationSeconds();
        const double factor = duration > 0.0 ? std::clamp(ElapsedSeconds() / duration, 0.0, 1.0) : 0.0;
        if (factor > 0.0) {
            RectF filled = track;
            filled.Width *= static_cast<REAL>(factor);
            GraphicsPath progressPath;
            AddRoundedRectangle(progressPath, filled, std::min(4.0f, filled.Width / 2.0f));
            // The played segment is a subtle translucent ivory-white,
            // not an opaque bright-white highlight.
            SolidBrush progressBrush(ThemeColor(170, 220, 226, 238));
            g.FillPath(&progressBrush, &progressPath);
        }
        DrawVolumeSlider(g);
        const UiAction controls[] = { UiAction::Config, UiAction::Instruments, UiAction::Open, UiAction::Close,
                                      UiAction::Previous, UiAction::PlayStop, UiAction::Next,
                                      UiAction::Loop, UiAction::Pause };
        const RECT regions[] = { layout_.config, layout_.info, layout_.open, layout_.close,
                                 layout_.previous, layout_.playStop, layout_.next,
                                 layout_.loop, layout_.pause };
        for (int i = 0; i < 9; ++i) {
            DrawButton(g, regions[i], controls[i], controls[i] == UiAction::PlayStop);
            DrawIcon(g, controls[i], regions[i]);
        }
        if (ShowSubsongButton()) {
            DrawButton(g, layout_.subsong, UiAction::Subsong, false);
            DrawIcon(g, UiAction::Subsong, layout_.subsong);
        }
        if (opacityPopupOpen_) DrawOpacityPopup(g);
        if (configPopupOpen_) DrawConfigPopup(g);
        if (dspPopupOpen_) DrawDspPopup(g);
        if (themePopupOpen_) DrawThemePopup(g);
    }

    void Paint() {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(window, &ps);
        RECT client{};
        GetClientRect(window, &client);
        const int w = RectWidth(client);
        const int h = RectHeight(client);
        if (w > 0 && h > 0) {
            // Preserve the existing flicker-free, double-buffered presentation.
            HDC mem = CreateCompatibleDC(hdc);
            if (mem) {
                HBITMAP bitmap = CreateCompatibleBitmap(hdc, w, h);
                if (bitmap) {
                    HGDIOBJ oldBitmap = SelectObject(mem, bitmap);
                    {
                        Graphics output(mem);
                        // The native 100% view uses direct GDI+ rendering
                        // at the logical size.
                        if (w == kDesignWidth && h == kDesignHeight) {
                            RenderDesignCanvas(output);
                        } else {
                            // All typography and controls are rasterized on a
                            // fixed 800x240 canvas, regardless of the HWND size.
                            Bitmap fullResolution(kDesignWidth, kDesignHeight,
                                                  PixelFormat32bppPARGB);
                            if (fullResolution.GetLastStatus() == Ok) {
                                {
                                    Graphics scene(&fullResolution);
                                    RenderDesignCanvas(scene);
                                    scene.Flush(FlushIntentionSync);
                                }
                                // Reduce the entire finished image exactly once.
                                output.SetCompositingMode(CompositingModeSourceCopy);
                                output.SetInterpolationMode(InterpolationModeHighQualityBicubic);
                                output.SetPixelOffsetMode(PixelOffsetModeHighQuality);
                                output.DrawImage(&fullResolution, Rect(0, 0, w, h),
                                    0, 0, kDesignWidth, kDesignHeight, UnitPixel);
                            } else {
                                // Low-memory fallback: keep the player usable.
                                output.ScaleTransform(uiScale_, uiScale_);
                                RenderDesignCanvas(output);
                            }
                        }
                        DrawSpectrumPalette(output);
                    }
                    BitBlt(hdc, 0, 0, w, h, mem, 0, 0, SRCCOPY);
                    SelectObject(mem, oldBitmap);
                    DeleteObject(bitmap);
                }
                DeleteDC(mem);
            }
        }
        EndPaint(window, &ps);
    }

    int CurrentWindowWidth() const {
        return static_cast<int>(std::lround(kDesignWidth * uiScale_));
    }

    int CurrentWindowHeight() const {
        return static_cast<int>(std::lround(kDesignHeight * uiScale_));
    }

    void CycleUiScale() { SetUiScaleStep((scaleStep_ + 1) % kUiScaleSteps.size()); }

    void SetUiScaleStep(size_t step) {
        if (!window || step >= kUiScaleSteps.size() || step == scaleStep_) return;
        RECT before{};
        if (!GetWindowRect(window, &before)) return;
        const size_t oldStep = scaleStep_;
        scaleStep_ = step;
        uiScale_ = kUiScaleSteps[scaleStep_];
        const int width = CurrentWindowWidth();
        const int height = CurrentWindowHeight();

        // Grow and shrink around the window's previous center rather than
        // jumping to a new arbitrary position. Keep the result on-screen.
        const int centerX = static_cast<int>(before.left) + RectWidth(before) / 2;
        const int centerY = static_cast<int>(before.top) + RectHeight(before) / 2;
        int left = centerX - width / 2;
        int top = centerY - height / 2;
        MONITORINFO monitor{ sizeof(monitor) };
        if (GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor)) {
            const RECT work = monitor.rcWork;
            left = std::clamp(left, static_cast<int>(work.left),
                              std::max(static_cast<int>(work.left),
                                       static_cast<int>(work.right) - width));
            top = std::clamp(top, static_cast<int>(work.top),
                             std::max(static_cast<int>(work.top),
                                      static_cast<int>(work.bottom) - height));
        }
        if (GetCapture() == window) ReleaseCapture();
        themePopupOpen_ = opacityPopupOpen_ = false;
        configPopupOpen_ = false;
        dspPopupOpen_ = false;
        if (!SetWindowPos(window, nullptr, left, top, width, height,
                          SWP_NOZORDER | SWP_NOACTIVATE)) {
            scaleStep_ = oldStep;
            uiScale_ = kUiScaleSteps[scaleStep_];
            return;
        }
        // WM_SIZE updates the rounded window region. The same native
        // 800x240 render is resampled to the new client size on repaint.
        Invalidate();
    }

    LRESULT HandleMessage(UINT message, WPARAM w, LPARAM l) {
        switch (message) {
        case WM_CREATE: {
            DragAcceptFiles(window, TRUE);
            RECT client{}; GetClientRect(window, &client);
            Layout(kDesignWidth, kDesignHeight);
            // InitializeStartup opens the continuous idle audio stream after
            // the portable configuration has been restored.
            // The waveform and spectrum refresh rate is adjusted in the glass-settings popup.
            // The wrench popup controls the independent audio output rate.
            highResolutionTimer_ = (timeBeginPeriod(1) == TIMERR_NOERROR);
            SetTimer(window, kUiTimer,
                     static_cast<UINT>(std::lround(1000.0 / waveformRateHz_)), nullptr);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_WINDOWPOSCHANGED:
            if (audioInfoPopup_) PositionAudioInfoPopup();
            if (instrumentPopupWindow_) PositionInstrumentPopup();
            if (playlistPopupWindow_) PositionPlaylistPopup();
            break;
        case WM_SIZE: CancelSpectrumPalette(); if(w!=SIZE_MINIMIZED){Layout(kDesignWidth, kDesignHeight); Invalidate();} return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(l);
            info->ptMinTrackSize = POINT{ CurrentWindowWidth(), CurrentWindowHeight() };
            info->ptMaxTrackSize = POINT{ CurrentWindowWidth(), CurrentWindowHeight() };
            return 0;
        }
        case WM_TIMER:
            if (w == kUiTimer) {
                RefreshAudioInfoPopup();
                if (!IsIconic(window) && (state_ == PlaybackState::Playing ||
                    state_ == PlaybackState::Stopping)) {
                    if (spectrumMode_) RefreshSpectrum();
                    Invalidate();
                }
            }
            return 0;
        case WM_MOUSEMOVE: {
            if (spectrumColors_.IsPressed()) {
                if (spectrumColors_.Move(GET_X_LPARAM(l), GET_Y_LPARAM(l))) Invalidate();
                return 0;
            }
            if (dspPressed_>=0&&dspPressed_<14) {SetDspFromMouse(dspPressed_,l);return 0;}
            if (draggingVolume_) {
                SetVolumeFromMouse(l);
                return 0;
            }
            if (draggingOpacity_) {
                SetOpacityFromMouse(l);
                return 0;
            }
            if (draggingWaveformRate_) {
                SetWaveformRateFromMouse(l);
                return 0;
            }
            if (draggingStereoMono_) {
                SetStereoMonoFromMouse(l);
                return 0;
            }
            if (draggingSoftwareQueue_) {
                SetSoftwareQueueFromMouse(l);
                return 0;
            }
            TRACKMOUSEEVENT ev{ sizeof(ev), TME_LEAVE, window, 0 };
            TrackMouseEvent(&ev);
            const UiAction now = HitTest(l);
            if (now != hovered_) { hovered_ = now; Invalidate(); }
            return 0;
        }
        case WM_ACTIVATEAPP:
            if (!w) CancelSpectrumPalette();
            if (!w && themePopupOpen_) {themePopupOpen_=false;Invalidate();}
            if (!w) {CloseAudioInfoPopup();if(dspPopupOpen_){dspPopupOpen_=false;dspPressed_=-1;Invalidate();}}
            if (!w && instrumentPopupWindow_) CloseInstrumentPopup();
            if (!w && playlistPopupWindow_) ClosePlaylistPopup();
            break;
        case WM_MOUSELEAVE: hovered_ = UiAction::None; Invalidate(); return 0;
        case WM_SETCURSOR:
            if (LOWORD(l) == HTCLIENT) {
                POINT pointer{};
                if (GetCursorPos(&pointer) && ScreenToClient(window, &pointer)) {
                    const LPARAM coords = MAKELPARAM(pointer.x, pointer.y);
                    const UiAction underPointer = HitTest(coords);
                    if (underPointer == UiAction::Config ||
                        underPointer == UiAction::Instruments ||
                        underPointer == UiAction::Playlist ||
                        underPointer == UiAction::ToggleVisualization ||
                        underPointer == UiAction::ReadConfig ||
                        underPointer == UiAction::WriteConfig ||
                        underPointer == UiAction::Subsong || IsThemeAction(underPointer)) {
                        SetCursor(LoadCursorW(nullptr, IDC_HAND));
                        return TRUE;
                    }
                }
            }
            break;
        case WM_MOUSEWHEEL:
            if (playlistPopupWindow_)
                SendMessageW(playlistPopupWindow_, WM_MOUSEWHEEL, w, l);
            else if (instrumentPopupWindow_)
                SendMessageW(instrumentPopupWindow_, WM_MOUSEWHEEL, w, l);
            return 0;
        case WM_RBUTTONDBLCLK:
            // Windows replaces the second button-down with DBLCLK.
            if (HitTest(l)!=UiAction::Open && HitTest(l)!=UiAction::Config && (!spectrumMode_ || HitTest(l)!=UiAction::ToggleVisualization)) break;
            [[fallthrough]];
        case WM_RBUTTONDOWN: {
            if (spectrumColors_.IsPressed()) return 0;
            if(HitTest(l)==UiAction::Open) {
                if(!(w&MK_LBUTTON)&&GetCapture()!=window) {themeRightPressed_=true;pressed_=UiAction::Open;SetCapture(window);Invalidate();}
                return 0;
            }
            if (HitTest(l)==UiAction::Config) {
                if(!(w&MK_LBUTTON)&&GetCapture()!=window) {dspGearRightPressed_=true;pressed_=UiAction::Config;SetCapture(window);Invalidate();}
                return 0;
            }
            if (spectrumMode_ && HitTest(l) == UiAction::ToggleVisualization) {
                if (!(w & MK_LBUTTON) && pressed_ == UiAction::None &&
                    GetCapture() != window) {
                    RECT client{};
                    const RECT& area = layout_.waveform;
                    if (GetClientRect(window, &client) && spectrumColors_.Begin(true,
                        GET_X_LPARAM(l), GET_Y_LPARAM(l), spectrum_colors::ClientBounds(
                            {area.left, area.top, area.right, area.bottom},
                            RectWidth(client), RectHeight(client), kDesignWidth, kDesignHeight))) {
                        pressed_ = UiAction::ToggleVisualization;
                        SetCapture(window);
                        if (GetCapture() != window) CancelSpectrumPalette();
                        Invalidate();
                    }
                }
                return 0;
            }
            if (HitTest(l)==UiAction::Close) {
                closeRightPressed_=true;pressed_=UiAction::Close;SetCapture(window);Invalidate();return 0;
            }
            if (HitTest(l) == UiAction::ConfigAtariAudio && ActiveCodec()==TrackerCodec::AtariAudio) {
                atariFilterRightPressed_=true; pressed_=UiAction::ConfigAtariAudio;
                SetCapture(window); Invalidate(); return 0;
            }
            if (HitTest(l) == UiAction::Instruments) {
                audioInfoRightPressed_ = true;
                pressed_ = UiAction::Instruments;
                SetCapture(window);
                Invalidate();
                return 0;
            }
            if (HitTest(l) == UiAction::Subsong) {
                // Preserve the existing SID/DAT and Amiga subsong right-click.
                // Capture the mouse so releasing outside does not trigger it.
                subsongRightPressed_ = true;
                pressed_ = UiAction::Subsong;
                if (instrumentPopupWindow_) CloseInstrumentPopup();
                SetCapture(window);
                Invalidate();
                return 0;
            }
            break;
        }
        case WM_RBUTTONUP: {
            if(themeRightPressed_) {
                const bool activate=HitTest(l)==UiAction::Open;themeRightPressed_=false;pressed_=UiAction::None;
                if(GetCapture()==window) ReleaseCapture();if(activate)ToggleThemePopup();else Invalidate();return 0;
            }
            if(dspGearRightPressed_) {
                const bool activate=HitTest(l)==UiAction::Config;dspGearRightPressed_=false;pressed_=UiAction::None;
                if(GetCapture()==window) ReleaseCapture();if(activate)ToggleDspPopup();else Invalidate();return 0;
            }
            if (spectrumColors_.IsPressed()) {
                if (spectrumMode_) spectrumColors_.Release(GET_X_LPARAM(l), GET_Y_LPARAM(l));
                else spectrumColors_.Cancel();
                pressed_ = UiAction::None;
                if (GetCapture() == window) ReleaseCapture();
                Invalidate(); // recolor cached levels; do not run an extra FFT
                return 0;
            }
            if (closeRightPressed_) {
                const bool activate=HitTest(l)==UiAction::Close;
                closeRightPressed_=false;pressed_=UiAction::None;
                if(GetCapture()==window)ReleaseCapture();
                if(activate){CloseAudioInfoPopup();ClosePlaylistPopup();CloseInstrumentPopup();themePopupOpen_=opacityPopupOpen_=configPopupOpen_=dspPopupOpen_=false;ShowWindow(window,SW_MINIMIZE);}
                Invalidate();return 0;
            }
            if (atariFilterRightPressed_) {
                const bool activate=HitTest(l)==UiAction::ConfigAtariAudio && ActiveCodec()==TrackerCodec::AtariAudio;
                atariFilterRightPressed_=false; pressed_=UiAction::None;
                if(GetCapture()==window) ReleaseCapture();
                if(activate){selectedAudio_.atariAnalogFilter=(selectedAudio_.atariAnalogFilter+1)%3; ApplyAudioConfiguration();}
                Invalidate(); return 0;
            }
            if (audioInfoRightPressed_) {
                const bool activate = HitTest(l) == UiAction::Instruments;
                audioInfoRightPressed_ = false;
                pressed_ = UiAction::None;
                if (GetCapture() == window) ReleaseCapture();
                if (activate) ToggleAudioInfoPopup();
                Invalidate();
                return 0;
            }
            if (subsongRightPressed_) {
                const bool activate = HitTest(l) == UiAction::Subsong;
                subsongRightPressed_ = false;
                pressed_ = UiAction::None;
                if (GetCapture() == window) ReleaseCapture();
                Invalidate();
                if (activate) ChangeSubsong(-1);
                return 0;
            }
            break;
        }
        case WM_CONTEXTMENU:
            // The custom player provides no context menu. In particular,
            // don't open the native system menu after a subsong right-click.
            return 0;
        case WM_NCLBUTTONDBLCLK:
            // The empty surface supports dragging via HTCAPTION. Windows may
            // dispatch the second click as a non-client double click.
            if (w == HTCAPTION) { CycleUiScale(); return 0; }
            break;
        case WM_LBUTTONDBLCLK:
            if (spectrumColors_.IsPressed()) return 0;
            if(themePopupOpen_||dspPopupOpen_) return 0;
            // Volume is an interactive surface, never a window-scale shortcut.
            if (HitTest(l) == UiAction::VolumeSlider) {
                SetVolumeFromMouse(l);
                return 0;
            }
            if (HitTest(l) == UiAction::Playlist ||
                HitTest(l) == UiAction::ToggleVisualization) return 0;
            // Keep the transport buttons and settings sliders single-click.
            // A double click on the rest of the player resizes the whole GUI.
            if (HitTest(l) == UiAction::None && !opacityPopupOpen_ && !configPopupOpen_) {
                CycleUiScale();
                return 0;
            }
            break;
        case WM_LBUTTONDOWN: {
            if (themeRightPressed_ || dspGearRightPressed_ || spectrumColors_.IsPressed() || closeRightPressed_ || subsongRightPressed_ || audioInfoRightPressed_ || atariFilterRightPressed_) return 0;
            pressed_ = HitTest(l);
            if(themePopupOpen_ && (IsThemeAction(pressed_)||pressed_==UiAction::None)) {
                if(pressed_==UiAction::None) themePopupOpen_=false;
                else SetCapture(window);
                Invalidate();return 0;
            }
            if(dspPopupOpen_&&pressed_==UiAction::None) {
                dspPressed_=DspHit(l);
                if(dspPressed_>=0) {
                    if(dspPressed_<14){dspLastSlider_=dspPressed_;SetDspFromMouse(dspPressed_,l);}
                    SetCapture(window);
                } else if(!ContainsPoint(layout_.dspPopup,l,uiScale_)) dspPopupOpen_=false;
                Invalidate();return 0;
            }
            // Keep diagnostics visible while adjusting settings or changing
            // tracks. A click on the empty player surface dismisses it.
            if (audioInfoPopup_ && pressed_ == UiAction::None && !configPopupOpen_ && !opacityPopupOpen_)
                CloseAudioInfoPopup();
            if (playlistPopupWindow_ && pressed_ != UiAction::Playlist)
                ClosePlaylistPopup();
            if (instrumentPopupWindow_ && pressed_ != UiAction::Instruments)
                CloseInstrumentPopup();
            if (configPopupOpen_ && pressed_ == UiAction::None) {
                configPopupOpen_ = false;
                pressed_ = UiAction::None;
                Invalidate();
                return 0;
            }
            if (pressed_ == UiAction::VolumeSlider) {
                draggingVolume_ = true;
                SetCapture(window);
                SetVolumeFromMouse(l);
                Invalidate();
                return 0;
            }
            if (opacityPopupOpen_) {
                if (pressed_ == UiAction::OpacitySlider) {
                    lastTouchedSlider_ = UiAction::OpacitySlider;
                    draggingOpacity_ = true;
                    SetCapture(window);
                    SetOpacityFromMouse(l);
                    Invalidate();
                    return 0;
                }
                if (pressed_ == UiAction::WaveformRateSlider) {
                    lastTouchedSlider_ = UiAction::WaveformRateSlider;
                    draggingWaveformRate_ = true;
                    SetCapture(window);
                    SetWaveformRateFromMouse(l);
                    Invalidate();
                    return 0;
                }
                if (pressed_ == UiAction::StereoMonoSlider) {
                    lastTouchedSlider_ = UiAction::StereoMonoSlider;
                    draggingStereoMono_ = true;
                    SetCapture(window);
                    SetStereoMonoFromMouse(l);
                    Invalidate();
                    return 0;
                }
                if (pressed_ == UiAction::SoftwareQueueSlider) {
                    lastTouchedSlider_ = UiAction::SoftwareQueueSlider;
                    draggingSoftwareQueue_ = true;
                    SetCapture(window);
                    SetSoftwareQueueFromMouse(l);
                    Invalidate();
                    return 0;
                }
                if (pressed_ == UiAction::None) {
                    // Dismiss the popup without moving the window or
                    // accidentally activating an underlying playback button.
                    opacityPopupOpen_ = false;
                    Invalidate();
                    return 0;
                }
            }
            if (pressed_ == UiAction::None) {
                ReleaseCapture();
                SendMessageW(window, WM_NCLBUTTONDOWN, HTCAPTION, 0);
            } else {
                SetCapture(window);
                Invalidate();
            }
            return 0;
        }
        case WM_LBUTTONUP: {
            if(dspPressed_>=0) {
                const int action=dspPressed_;const bool activate=DspHit(l)==action;dspPressed_=-1;
                if(action<14)SetDspFromMouse(action,l);
                if(GetCapture()==window)ReleaseCapture();
                if(action>=100&&activate)DspButton(action-100);
                Invalidate();return 0;
            }
            if (themeRightPressed_ || dspGearRightPressed_ || spectrumColors_.IsPressed() || closeRightPressed_ || subsongRightPressed_ || audioInfoRightPressed_ || atariFilterRightPressed_) return 0;
            if (draggingVolume_) {
                SetVolumeFromMouse(l);
                draggingVolume_ = false;
                if (GetCapture() == window) ReleaseCapture();
                pressed_ = UiAction::None;
                Invalidate();
                return 0;
            }
            if (draggingOpacity_ || draggingWaveformRate_ || draggingStereoMono_ ||
                draggingSoftwareQueue_) {
                if (draggingOpacity_) SetOpacityFromMouse(l);
                if (draggingWaveformRate_) SetWaveformRateFromMouse(l);
                if (draggingStereoMono_) SetStereoMonoFromMouse(l);
                if (draggingSoftwareQueue_) SetSoftwareQueueFromMouse(l);
                draggingOpacity_ = false;
                draggingWaveformRate_ = false;
                draggingStereoMono_ = false;
                draggingSoftwareQueue_ = false;
                if (GetCapture() == window) ReleaseCapture();
                pressed_ = UiAction::None;
                Invalidate();
                return 0;
            }
            const UiAction released = HitTest(l);
            const UiAction action = (released == pressed_) ? released : UiAction::None;
            if (GetCapture() == window) ReleaseCapture();
            pressed_ = UiAction::None;
            Invalidate();
            if (action != UiAction::None) RunAction(action);
            return 0;
        }
        case WM_CANCELMODE:
            CancelSpectrumPalette();
            break;
        case WM_CAPTURECHANGED:
            if (spectrumColors_.IsPressed()) Invalidate();
            draggingVolume_ = false;
            draggingOpacity_ = false;
            draggingWaveformRate_ = false;
            draggingStereoMono_ = false;
            draggingSoftwareQueue_ = false;
            dspPressed_=-1;
            dspGearRightPressed_=false;
            themeRightPressed_=false;
            subsongRightPressed_ = false;
            audioInfoRightPressed_ = false;
            atariFilterRightPressed_ = false;
            closeRightPressed_ = false;
            spectrumColors_.Cancel();
            pressed_ = UiAction::None;
            return 0;
        case WM_KEYDOWN:
            if (spectrumColors_.IsPressed()) {
                if (w == VK_ESCAPE) CancelSpectrumPalette();
                return 0;
            }
            if(themePopupOpen_) {
                if(w==VK_ESCAPE){themePopupOpen_=false;Invalidate();}
                return 0;
            }
            if(dspPopupOpen_) {
                if(w==VK_ESCAPE) {dspPopupOpen_=false;Invalidate();return 0;}
                if(w==VK_LEFT||w==VK_RIGHT||w==VK_UP||w==VK_DOWN) {
                    if(dspLastSlider_>=0)SetDspSlider(dspLastSlider_,DspSliderValue(dspLastSlider_)+(w==VK_RIGHT||w==VK_UP?1:-1)*(dspLastSlider_==13?10:1));
                    return 0;
                }
            }
            if (audioInfoPopup_ && w == VK_ESCAPE) { CloseAudioInfoPopup(); return 0; }
            if (playlistPopupWindow_ && w == VK_ESCAPE) {
                ClosePlaylistPopup();
                Invalidate();
                return 0;
            }
            if (instrumentPopupWindow_ && w == VK_ESCAPE) {
                CloseInstrumentPopup();
                return 0;
            }
            if (opacityPopupOpen_ && (w == VK_LEFT || w == VK_RIGHT)) {
                const int delta = (w == VK_RIGHT ? 1 : -1);
                // Arrow keys modify the most recently touched slider.
                if (lastTouchedSlider_ == UiAction::WaveformRateSlider)
                    SetWaveformRateHz(waveformRateHz_ + delta);
                else if (lastTouchedSlider_ == UiAction::StereoMonoSlider)
                    SetStereoMonoPercent(stereoMonoPercent_ + delta);
                else if (lastTouchedSlider_ == UiAction::SoftwareQueueSlider)
                    SetSoftwareQueueBlocks(softwareQueueBlocks_ + delta);
                else
                    SetOpacityPercent(opacityPercent_ + delta);
                return 0;
            }
            if (configPopupOpen_ && w == VK_ESCAPE) {
                configPopupOpen_ = false;
                Invalidate();
                return 0;
            }
            if (opacityPopupOpen_ && w == VK_ESCAPE) {
                opacityPopupOpen_ = false;
                Invalidate();
                return 0;
            }
            if (w == VK_SPACE) { TogglePlayStop(); return 0; }
            if (w == VK_LEFT) { ChangeTrack(-1); return 0; }
            if (w == VK_RIGHT) { ChangeTrack(1); return 0; }
            if (w == 'P') { TogglePause(); return 0; }
            if (w == 'O') { OpenMultipleFiles(); return 0; }
            if (w == VK_ESCAPE) { SendMessageW(window, WM_CLOSE, 0, 0); return 0; }
            break;
        case WM_DROPFILES: {
            HDROP drop = reinterpret_cast<HDROP>(w);
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::wstring> names;
            for (UINT i = 0; i < count; ++i) {
                const UINT len = DragQueryFileW(drop, i, nullptr, 0);
                if (!len) continue;
                std::wstring file(static_cast<size_t>(len) + 1, L'\0');
                if (!DragQueryFileW(drop, i, &file[0], len + 1)) continue;
                file.resize(len);
                names.push_back(std::move(file));
            }
            DragFinish(drop);
            // Any ZIP is decompressed in RAM and appended in archive order;
            // regular music files and folders still follow the old path.
            LoadInputSongs(names, true);
            return 0;
        }
        case WM_UADE_METADATA: ReceiveUadeMetadata(); return 0;
        case WM_PLAYBACK_FINISHED: if(!closing_) PlaybackFinished(); return 0;
        case WM_PAINT: Paint(); return 0;
        case WM_CLOSE:
            if(closing_) return 0;
            closing_=true;
            DragAcceptFiles(window,FALSE);
            CloseAudioInfoPopup();
            ClosePlaylistPopup();
            CloseInstrumentPopup();
            stopRequested_.store(true);
            audio_.Stop();
            if (worker_.joinable()) worker_.join();
            audio_.Close();
            SavePlaylistOnExit();
            DestroyWindow(window);
            return 0;
        case WM_DESTROY:
            CloseAudioInfoPopup();
            ClosePlaylistPopup();
            CloseInstrumentPopup();
            KillTimer(window, kUiTimer);
            if (highResolutionTimer_) timeEndPeriod(1);
            PostQuitMessage(0);
            return 0;
        }
        return DefWindowProcW(window, message, w, l);
    }
};
} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    SetProcessDPIAware();
    GdiplusStartupInput startup;
    ULONG_PTR token{};
    if (GdiplusStartup(&token, &startup, nullptr) != Ok) return 1;
    const wchar_t className[] = L"ModS3mGlassPlaylistWindow";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    // No CS_DROPSHADOW: the old dark shadow looked like a black outer frame.
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = PlayerWindow::WndProc;
    wc.hInstance = instance;
    // Load the multi-resolution icon from the executable resources. Windows
    // uses the large variant in the task switcher/Explorer and the small one
    // for the window/taskbar at its current DPI.
    HICON largeIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_PLAYER_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
    HICON smallIcon = static_cast<HICON>(LoadImageW(
        instance, MAKEINTRESOURCEW(IDI_PLAYER_ICON), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
    wc.hIcon = largeIcon;
    wc.hIconSm = smallIcon;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = className;
    if (!RegisterClassExW(&wc)) { GdiplusShutdown(token); return 1; }
    WNDCLASSEXW popupClass = wc;
    popupClass.lpfnWndProc = PlayerWindow::InstrumentPopupProc;
    popupClass.lpszClassName = kInstrumentPopupClassName;
    if (!RegisterClassExW(&popupClass)) { GdiplusShutdown(token); return 1; }
    WNDCLASSEXW playlistClass = wc;
    playlistClass.lpfnWndProc = PlayerWindow::PlaylistPopupProc;
    playlistClass.lpszClassName = kPlaylistPopupClassName;
    if (!RegisterClassExW(&playlistClass)) { GdiplusShutdown(token); return 1; }
    WNDCLASSEXW audioInfoClass = wc;
    audioInfoClass.lpfnWndProc = PlayerWindow::AudioInfoPopupProc;
    audioInfoClass.lpszClassName = kAudioInfoPopupClassName;
    if (!RegisterClassExW(&audioInfoClass)) { GdiplusShutdown(token); return 1; }
    PlayerWindow app(instance);
    HWND window = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_ACCEPTFILES | WS_EX_LAYERED,
        className, L"MOD / S3M Glass Player", WS_POPUP,
        CW_USEDEFAULT, CW_USEDEFAULT, kWindowWidth, kWindowHeight,
        nullptr, nullptr, instance, &app);
    if (!window) { GdiplusShutdown(token); return 1; }
    // Explicitly set both icons on the top-level layered window. This ensures
    // that the custom WS_POPUP frame still shows the floppy icon in the taskbar.
    SendMessageW(window, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(largeIcon));
    SendMessageW(window, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(smallIcon));
    // Initial 80% opacity; the GDI+-skinned slider allows changing it
    // live in the range of 10% to 90% without recreating the window.
    const BYTE initialOpacity = static_cast<BYTE>((kDefaultOpacityPercent * 255 + 50) / 100);
    if (!SetLayeredWindowAttributes(window, 0, initialOpacity, LWA_ALPHA)) {
        DestroyWindow(window);
        GdiplusShutdown(token);
        return 1;
    }
    int argc = 0;
    LPWSTR* args = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring initialArgument;
    if (args) {
        if (argc > 1) initialArgument = args[1];
        LocalFree(args);
    }
    // A caller-supplied song, folder or ZIP takes precedence over restoration.
    app.InitializeStartup(initialArgument.empty());
    ShowWindow(window, show == SW_SHOWMINIMIZED ? SW_SHOWMINIMIZED : SW_SHOWNORMAL);
    UpdateWindow(window);
    if (!initialArgument.empty()) app.SetInitialArgument(initialArgument);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    GdiplusShutdown(token);
    return static_cast<int>(msg.wParam);
}
