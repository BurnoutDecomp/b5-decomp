#include "GameSource/Replays/BrnReplayStatusInterface.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"

#include <cstring>

// Reconstructed from BURNOUT_X360_ARTIST.XEX (BrnReplays::ReplayIO::StatusInterface).
//
//   GetReel  @ 0x824EB0B8 : range-asserts the reel index, returns &maReels[index].
//   SetReel  @ 0x8264B010 : range-asserts the index, memcpy's sizeof(Reel) bytes
//                           from the source reel into maReels[index].
//   operator=@ 0x823A6488 : member-wise copy of the status word, all six reels
//                           (bounded name copy + used flag), the two current-reel
//                           indices, and trailing playback seconds remaining.
//
// The X360 build uses SIX reels (the index guards fire on `index >= 6`, the copy
// loop runs six times); the reference PS3 DWARF declares five. X360 asm is the
// authoritative layout here.

namespace BrnReplays
{
namespace ReplayIO
{
    // GetReel (0x824EB0B8) and SetReel (0x8264B010) are header-inline members (BrnReplayStatusInterface.h).

    // @ 0x823A6488
    // Member-wise assignment. The X360 body inlines the per-reel name copy as a raw
    // NUL-terminated byte copy guarded by an over-length assert (CgsStringUtils.h:65):
    // it strlen()s the source name, and if that length is >= sizeof(macName) (256) it
    // fires "String <name> is too long. Buffer size = 256, string length = <len>\n"
    // through the CgsDev::Assert machinery (built via a stack StrStream, matching the
    // CgsNetwork::PlayerName::Construct precedent) -- it does NOT silently truncate
    // like CgsCore::StrCpy. The copy itself is then an unbounded strcpy either way.
    // The mbUsed flag and scalar tail (record/playback reels + remaining time) are
    // copied verbatim.
    StatusInterface& StatusInterface::operator=(const StatusInterface& rOther)
    {
        mxStatusFlags = rOther.mxStatusFlags;
        miCurrentPlaybackReel = rOther.miCurrentPlaybackReel;
        miCurrentRecordReel   = rOther.miCurrentRecordReel;
        mfPlaybackTimeRemaining = rOther.mfPlaybackTimeRemaining;

        for (s32 liReel = 0; liReel < KI_NUMREELS; ++liReel)
        {
            const char* lpcSrcName = rOther.maReels[liReel].macName;

            maReels[liReel].mbUsed = rOther.maReels[liReel].mbUsed;
            // CgsCore::StrCpy: the CgsStringUtils.h:65 length assert, then the strcpy.
            CgsCore::StrCpy(maReels[liReel].macName, sizeof(maReels[liReel].macName), lpcSrcName);
        }

        return *this;
    }
}
}
