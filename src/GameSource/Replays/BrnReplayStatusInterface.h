#pragma once

// Canonical home for BrnReplays::ReplayIO::StatusInterface.
// DWARF home: GameSource/Replays/BrnReplayStatusInterface.h:38.
//
// Replay record/playback status interface: a status-flags word, a fixed array of
// named reel slots, the current record/playback reel indices, and a trailing
// playback-seconds-remaining float. Carried BY POINTER through the RaceCarEntity/World/Sound/
// Effects/Gui IO buffers (Get/SetReplayStatusInterface), and assigned by value via
// operator= when an IO buffer snapshots it.
//
// LAYOUT (X360 asm authoritative; full member list grown by this type's own TU):
//   @0x000  uint32_t mxStatusFlags         // DWARF :101
//   @0x004  Reel     maReels[6]            // 6 * sizeof(Reel)(=257) = 0x606 bytes
//   @0x60C  int32_t  miCurrentRecordReel   // DWARF :103
//   @0x610  int32_t  miCurrentPlaybackReel // DWARF :104
//   @0x614  f32      mfPlaybackTimeRemaining // target-only seconds, see below
//   sizeof  == 0x618
//
// X360-vs-DWARF discrepancies (X360 asm wins per project rule):
//   * Reel count: the PS3 DWARF declares Reel maReels[5], but the X360 build uses
//     SIX reels. GetReel/SetReel assert `index < 6` (out-of-range fire at
//     BrnReplayStatusInterface.h:321 / :314), and operator= runs its per-reel copy
//     loop exactly 6 times (asm: `li r10, 6` ... `bne` until predecrement hits 1,
//     stride 0x101). The sibling BrnReplays::ReplayModule likewise carries a reel
//     block; this interface mirrors the X360 module's 6-slot count.
//   * Trailing float: operator= copies the additional float at+0x614.
//     ARTIST8264E56C..8264E5AC produces remaining playback frames, accounting
//     for the1800-frame wrap, multiplied by1/60;8264E624 stores0 in the
//     other original branch. mfPlaybackTimeRemaining describes this attested
//     target-only value; the old debug-HUD-alpha analogy was incorrect.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Replays/BrnReplayReels.h"

#include <cstring>   // memcpy (SetReel)

// The path ARTIST bakes into this header's asserts (0x8206FD78): the header was found through the GameSource include root.
#define CGS_ARTIST_BRNREPLAYSTATUSINTERFACE_FILE "..\\..\\..\\GameSource\\Replays/BrnReplayStatusInterface.h"

namespace BrnReplays
{
    namespace ReplayIO
    {
        // The X360 build uses SIX reels (the PS3 DWARF declares five): GetReel / SetReel assert `index < 6` and
        // operator='s per-reel copy loop runs six times.
        static const s32 KI_NUMREELS = 6;

        // DWARF: BrnReplayStatusInterface.h:38
        struct StatusInterface
        {
            // ---- layout ----
            u32  mxStatusFlags;          // @0x000
            Reel maReels[KI_NUMREELS];   // @0x004  (X360: 6 slots, asm authoritative)
            s32  miCurrentRecordReel;    // @0x60C
            s32  miCurrentPlaybackReel;  // @0x610
            f32  mfPlaybackTimeRemaining; // @0x614  (X360-only trailing seconds)
            // DWARF h:52, defined in the class: neither ARTIST nor the PS3 build has an
            // out-of-line copy, and ARTIST inlines it into six IO-buffer Constructs (e.g.
            // PropEntityIO::InputBuffer_PreScene::Construct 0x822EFB30..0x822EFB88,
            // ReplayIO::OutputBuffer_PreSim::Construct 0x82652F64..0x82652FAC): the flags word,
            // the six reels' in-use flags (a counted loop, stride 0x101 from +0x104), then the
            // trailing float 0.0 and both current reels -1.
            void Construct()
            {
                mxStatusFlags = 0;
                for (s32 liReel = 0; liReel < 6; ++liReel)
                {
                    maReels[liReel].mbUsed = false;
                }
                miCurrentRecordReel     = -1;
                miCurrentPlaybackReel   = -1;
                mfPlaybackTimeRemaining = 0.0f;
            }

            // DWARF h:70. The saving flag is bit 4 of the status word: ARTIST inlines it as
            // `rlwinm r11, r11, 28, 31, 31` (ReplayCredits::UpdateRunning @0x824BA3C0).
            bool IsSaving() const { return (mxStatusFlags & 0x10) != 0; }

            // DWARF h:76. Bit 6 of the status word: ARTIST ReplayMain::UpdateRunning 0x824C2A28 extracts it with
            // `rlwinm r10,r10,0x1a,0x1f,0x1f`. The pairing of that bit with DWARF's IsFull follows DWARF's accessor
            // order (IsPlaying, IsRecording, IsSaving = bit 4 above, IsFull), two bits apart.
            bool IsFull() const { return (mxStatusFlags & 0x40) != 0; }

            // Original DWARF h:82; native cache consumers read this full word.
            u32 GetStatusFlags() const { return mxStatusFlags; }

            // ARTIST-only target value, produced8264E5AC and copied823A64E8.
            f32 GetPlaybackTimeRemaining() const { return mfPlaybackTimeRemaining; }

            // DWARF h:91 (also in the call list of ReplayModule::SetStatusInterface): both indices are the arguments of one
            // call, so a caller loads both module words before it stores either (ARTIST 0x8264E544..0x8264E550: loads of
            // +0x6250 and +0x6254, then the stores to +0x60C and +0x610). The body's statement order is not in DWARF; with
            // the record index first the scheduler emits the loads and stores in the opposite order (SetStatusInterface
            // 96.4 against exact with the playback index first).
            void SetCurrentReels(s32 liRecordIndex, s32 liPlaybackIndex)
            {
                miCurrentPlaybackReel = liPlaybackIndex;
                miCurrentRecordReel   = liRecordIndex;
            }

            // GetReel @ 0x824EB0B8 -- returns &maReels[index]. DWARF declares it h:88 (`const Reel*`, const) and the DWARF
            // compile units define it in this header (the asserts are ARTIST's h:321, streamed with the index): ARTIST
            // keeps one out-of-line copy and inlines the rest.
            const Reel* GetReel(s32 liIndex) const
            {
                CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_NUMREELS,
                                     "Index " << liIndex << " out of range\n",
                                     CGS_ARTIST_BRNREPLAYSTATUSINTERFACE_FILE, 321);
                return &maReels[liIndex];
            }

            // SetReel @ 0x8264B010 -- memcpy(&maReels[index], pSrc, sizeof(Reel)); DWARF h:85, defined in this header
            // (the DWARF compile units carry its StrStream block, h:227 in the PS3 build, ARTIST's assert is h:314).
            void SetReel(s32 liIndex, const Reel* lpReel)
            {
                CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < KI_NUMREELS,
                                     "Index " << liIndex << " out of range\n",
                                     CGS_ARTIST_BRNREPLAYSTATUSINTERFACE_FILE, 314);
                memcpy(&maReels[liIndex], lpReel, sizeof(Reel));
            }

            // ---- ledger methods owned by BrnReplayStatusInterface.cpp ----

            // operator= @ 0x823A6488 -- member-wise copy: status flags, all 6 reels
            // (bounded name copy + used flag), the two current-reel indices, and the
            // trailing playback time remaining.
            StatusInterface& operator=(const StatusInterface& rOther);
        };
    }
}
