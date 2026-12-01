//
// /home/ms/source/sidplay/libsidplay/fformat/RCS/info_.cpp,v
//
// Amiga PlaySID icon tooltype file format (.INFO) support.
//
// This is a derived work, courtesy of Peter Kunath, who has provided an
// examplary source code to examine an Amiga icon file.
//
// It has been ported and heavily modified to suit certain requirements.
//
// This replaces the old code, which was simply scanning input data for
// a first, presumedly constant, Id string. This code does not require the
// default tool to serve as a constant Id by containing "SID:PlaySID".

#include "info_.h"
#include <algorithm>
#include <cstring>
#include <cstdint>


const char text_format[] = "Raw plus PlaySID icon tooltype file (INFO)";

const char keyword_address[] = "ADDRESS=";
const char keyword_songs[] = "SONGS=";
const char keyword_speed[] = "SPEED=";
const char keyword_name[] = "NAME=";
const char keyword_author[] = "AUTHOR=";
const char keyword_copyright[] = "COPYRIGHT=";
const char keyword_musPlayer[] = "SIDSONG=YES";

const char text_noMemError[] = "ERROR: Not enough free memory";
const char text_corruptError[] = "ERROR: Info file is incomplete or corrupt";
const char text_noStringsError[] = "ERROR: Info file does not contain required strings";
const char text_dataCorruptError[] = "ERROR: C64 data file is corrupt";
#if defined(SIDTUNE_REJECT_UNKNOWN_FIELDS)
const char text_chunkError[] = "ERROR: Invalid tooltype information in icon file";
#endif

const uint safeBufferSize = 64;  // for string comparison, stream parsing

// Bounded copy for legacy INFO metadata.  Unlike strncpy, this always
// produces a NUL-terminated string and is portable across MSVC and GCC.
static void copyInfoText(char* destination, const char* source)
{
    const size_t length = std::min(static_cast<size_t>(31), std::strlen(source));
    std::memcpy(destination, source, length);
    destination[length] = '\0';
}



bool sidTune::INFO_fileSupport(const void* dataBuffer, udword dataLength,
                               const void* infoBuffer, udword infoLength)
{
    // Remove any format description or format error string.
    info.formatString = 0;

    // Require a first minimum safety size.
    ulong minSize = 1+sizeof(struct DiskObject);
    if (!infoBuffer || infoLength < minSize || (!dataBuffer && dataLength != 0))
        return( false );

    DiskObject object{};
    std::memcpy(&object, infoBuffer, sizeof(object));
    const DiskObject* dobject = &object;

    // Require Magic_Id in the first two bytes of the file.
    if ( readEndian(dobject->Magic[0],dobject->Magic[1]) != WB_DISKMAGIC )
        return false;

    // Only version 1.x supported.
    if ( readEndian(dobject->Version[0],dobject->Version[1]) != WB_DISKVERSION )
        return false;

    // A PlaySID icon must be of type project.
    if ( dobject->Type != WB_PROJECT )
        return false;

    // Bounded parsing of both optional render objects and tooltype strings.
    size_t pos = sizeof(DiskObject);
    const auto* bytes = static_cast<const char*>(infoBuffer);
    auto take = [&](size_t n) -> const char* {
        if (pos > infoLength || n > infoLength-pos) return nullptr;
        const char* result=bytes+pos; pos+=n; return result;
    };
    const bool bitmap = (readEndian(dobject->Gadget.Flags[0],dobject->Gadget.Flags[1]) & GFLG_GADGIMAGE) != 0;
    auto skipRender = [&](const ubyte* ptr) -> bool {
        if (!(ptr[0]|ptr[1]|ptr[2]|ptr[3])) return true;
        if (!bitmap) {
            Border border{};
            const auto* p = take(sizeof(border));
            if (!p) return false;
            std::memcpy(&border, p, sizeof(border));
            return take(size_t(border.Count)*4) != nullptr;
        }
        Image image{};
        const auto* p = take(sizeof(image));
        if (!p) return false;
        std::memcpy(&image, p, sizeof(image));
        const Image* img = &image;
        const unsigned depth=readEndian(img->Depth[0],img->Depth[1]);
        // PlanePick is an 8-bit mask; reject invalid depths before shifting.
        if (depth>8) return false;
        unsigned planes=0;
        for (unsigned i=0;i<depth;++i) planes+=(unsigned(img->PlanePick)>>i)&1u;
        const uint64_t row=((uint64_t(readEndian(img->Width[0],img->Width[1]))+15)/16)*2;
        const uint64_t size=row*readEndian(img->Height[0],img->Height[1])*planes;
        return size<=infoLength-pos && take(static_cast<size_t>(size));
    };
    if (!skipRender(dobject->Gadget.pGadgetRender) || !skipRender(dobject->Gadget.pSelectRender)) return false;
    auto readLength = [&](udword& value) -> bool {
        const char* p=take(4); if (!p) return false;
        value=readEndian(p[0],p[1],p[2],p[3]); return true;
    };
    udword defaultLen=0,tableLen=0;
    if (!readLength(defaultLen)||!take(defaultLen)||!readLength(tableLen)||tableLen<4||tableLen%4) return false;
    const udword tools=tableLen/4-1;
    if (tools>(infoLength-pos)/4) return false;

    // Each tooltype fits in this small, explicitly terminated buffer.
    char cmpBuf[safeBufferSize]{};

    // Defaults.
    fileOffset = 0;	               // no header in separate data file
    info.musPlayer = false;
    info.numberOfInfoStrings = 0;
    udword oldStyleSpeed = 0;

    // Flags for required entries.
    bool hasAddress = false,
        hasName = false,
        hasAuthor = false,
        hasCopyright = false,
        hasSongs = false,
        hasSpeed = false;

    for (udword i=0;i<tools;++i) {
        udword toolLen=0;
        if (!readLength(toolLen)||toolLen>=safeBufferSize) return false;
        const char* item=take(toolLen); if (!item) return false;
        std::memcpy(cmpBuf,item,toolLen); cmpBuf[toolLen]=0;
        auto matches = [&](const char* keyword) {
            return toolLen >= std::strlen(keyword) && myStrNcaseCmp(cmpBuf, keyword) == 0;
        };

        // Now check all possible keywords.
        if ( matches(keyword_address) )
        {
#ifdef SID_HAVE_SSTREAM
            string sAddrIn(cmpBuf + strlen(keyword_address),
                           toolLen - strlen(keyword_address));
            istringstream addrIn( sAddrIn );
#else
            istrstream addrIn(cmpBuf + strlen(keyword_address),
                              toolLen - strlen(keyword_address));
#endif
            info.loadAddr = (uword)readHex( addrIn );
            info.initAddr = (uword)readHex( addrIn );
            info.playAddr = (uword)readHex( addrIn );
            if ( !addrIn )
            {
                return false;
            }
            hasAddress = true;
        }
        else if ( matches(keyword_songs) )
        {
#ifdef SID_HAVE_SSTREAM
            string sNumIn( cmpBuf + strlen(keyword_songs),
                           toolLen - strlen(keyword_songs) );
            istringstream numIn( sNumIn );
#else
            istrstream numIn( cmpBuf + strlen(keyword_songs),
                              toolLen - strlen(keyword_songs) );
#endif
            if ( !numIn )
            {
                return false;
            }
            info.songs = (uword)readDec( numIn );
            info.startSong = (uword)readDec( numIn );
            hasSongs = true;
        }
        else if ( matches(keyword_speed) )
        {
#ifdef SID_HAVE_SSTREAM
            string sSpeedIn( cmpBuf + strlen(keyword_speed),
                            toolLen - strlen(keyword_speed) );
            istringstream speedIn( sSpeedIn );
#else
            istrstream speedIn( cmpBuf + strlen(keyword_speed),
                                toolLen - strlen(keyword_speed) );
#endif
            if ( !speedIn )
            {
                return false;
            }
            oldStyleSpeed = readHex(speedIn);
            hasSpeed = true;
        }
        else if ( matches(keyword_name) )
        {
            copyInfoText(&infoString[0][0], cmpBuf + strlen(keyword_name));
            info.nameString = &infoString[0][0];
            info.infoString[0] = &infoString[0][0];
            hasName = true;
        }
        else if ( matches(keyword_author) )
        {
            copyInfoText(&infoString[1][0], cmpBuf + strlen(keyword_author));
            info.authorString = &infoString[1][0];
            info.infoString[1] = &infoString[1][0];
            hasAuthor = true;
        }
        else if ( matches(keyword_copyright) )
        {
            copyInfoText(&infoString[2][0], cmpBuf + strlen(keyword_copyright));
            info.copyrightString = &infoString[2][0];
            info.infoString[2] = &infoString[2][0];
            hasCopyright = true;
        }
        else if ( matches(keyword_musPlayer) )
        {
            info.musPlayer = true;
        }
        else
        {
#if defined(SIDTUNE_REJECT_UNKNOWN_FIELDS)
            info.formatString = text_chunkError;
            return false;
#endif
        }
    }

    // Collected ``required'' information complete ?
    if ( hasAddress && hasName && hasAuthor && hasCopyright && hasSongs && hasSpeed )
    {
        // Create the speed/clock setting table.
        convertOldStyleSpeedToTables(oldStyleSpeed);
        if (( info.loadAddr == 0 ) && ( dataLength != 0 ))
        {
            if (!dataBuffer || dataLength < 2)
            {
                info.formatString = text_dataCorruptError;
                return false;
            }
            const auto* raw = static_cast<const ubyte*>(dataBuffer);
            info.loadAddr = readEndian(raw[1], raw[0]);
            fileOffset += 2;
        }
        if ( info.initAddr == 0 )
        {
            info.initAddr = info.loadAddr;
        }
        info.numberOfInfoStrings = 3;
        // We finally accept the input data.
        info.formatString = text_format;
        return true;
    }
    else if ( hasAddress || hasName || hasAuthor || hasCopyright || hasSongs || hasSpeed )
    {
        // Something is missing (or damaged?).
        info.formatString = text_corruptError;
        return false;
    }
    else
    {
        // No PlaySID conform info strings.
        info.formatString = text_noStringsError;
        return false;
    }
}
