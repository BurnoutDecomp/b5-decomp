#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

// CgsSystem::TimerRequests / TimerRequestInterface - the per-frame start/stop/
// retime requests consumers post against the game and sim timers; ApplyToTimers
// folds them onto the two CgsSystem::Timer instances. Class shapes / member
// names / method sets verbatim from the DecFIGS DWARF
// (CgsTimerRequestInterface.h:42/:95); gated on the X360 ledger. This TU bodies
// ApplyToTimers; the rest of the surface is its own ledger functions
// (declaration-only), except the trivial flag tests the X360 header-inlines
// (the bit masks are pinned by the ApplyToTimers asm @0x828D7468: start=bit 0,
// stop=bit 1, multiplier=bit 2).
namespace CgsSystem
{
    class Timer;

    struct TimerRequests
    {
        // The muFlags request bits (ApplyToTimers @0x828D7468).
        static const u32 KU_FLAG_START      = 1u << 0;
        static const u32 KU_FLAG_STOP       = 1u << 1;
        static const u32 KU_FLAG_MULTIPLIER = 1u << 2;

        // ⭐ Clear -- HEADER-INLINE ON THE CONSOLE, and BODIED HERE 2026-08-28 (crash-slomo
        // transport wave). It has NO X360 export at all (grep the identity table: every other
        // TimerRequests method does, this one does not), because every caller inlines it. The
        // shape is pinned store-for-store by BrnGameModule::BridgeTimers @0x823BD150, which
        // inlines it TWICE over the game module's own mTimerRequestInterface:
        //     0x823BD178  lfs  f0, flt_82001C98      ; 1.0f
        //     0x823BD16C  li   r10, 0
        //     0x823BD198  stfs f0,  4(r11)           ; mGameTimer.mfMultiplier = 1.0f
        //     0x823BD19C  stw  r10, 0(r11)           ; mGameTimer.muFlags      = 0
        //     0x823BD1A0  stfs f0, 0xC(r11)          ; mSimTimer.mfMultiplier  = 1.0f
        //     0x823BD1A4  stw  r10, 8(r11)           ; mSimTimer.muFlags       = 0
        // ⚠️ THE IDENTITY MULTIPLIER IS 1.0f, NOT 0.0f. A zeroed mfMultiplier here would be the
        // project's placeholder-identity trap in its purest form -- ApplyToTimers would drive
        // the sim timer's scale target to zero and freeze the world -- so the reset value is
        // taken from the console's own store, not from "clear means zero".
        void Clear()
        {
            mfMultiplier = 1.0f;   // store order as emitted: the float first, then the flags
            muFlags      = 0u;
        }

        // DWARF h:53-77 -- their own ledger functions (declaration-only here).
        void Start();
        void Stop();
        void SetTimestepMultiplier(f32 lfMultiplier);
        f32  GetMultiplier() const;
        void Append(const TimerRequests& lrOther);

        // Header-inline on the X360 (the ApplyToTimers bit tests).
        bool IsStartRequested() const      { return (muFlags & KU_FLAG_START) != 0; }
        bool IsStopRequested() const       { return (muFlags & KU_FLAG_STOP) != 0; }
        bool IsMultiplierRequested() const { return (muFlags & KU_FLAG_MULTIPLIER) != 0; }

    private:
        u32 muFlags;       // +0x00 (DWARF h:81)
        f32 mfMultiplier;  // +0x04 (DWARF h:82)
    };

    struct TimerRequestInterface
    {
        // DWARF h:99. ⭐ BODIED 2026-08-28 as a header inline, same evidence as
        // TimerRequests::Clear above: no X360 export exists, and BridgeTimers @0x823BD150
        // inlines exactly this pair of member Clears over the whole 16-byte interface.
        // BrnGameModule::Construct @0x823C9EA8 is its other caller ("Clears the interface").
        void Clear()
        {
            mGameTimer.Clear();
            mSimTimer.Clear();
        }

        // DWARF h:100-111, header-inline: the X360 emits `addi r3, r3, 8` where it inlines the sim
        // accessor (ModeManager::FinishCurrentMode @0x8234BB80) and holds no out-of-line copy of any
        // of the four, so each body is `&mGameTimer` / `&mSimTimer` (mSimTimer at +0x08, DWARF h:121).
        const TimerRequests* GetGameTimerRequests() const { return &mGameTimer; }
        TimerRequests*       GetGameTimerRequests()       { return &mGameTimer; }
        const TimerRequests* GetSimTimerRequests() const  { return &mSimTimer; }
        TimerRequests*       GetSimTimerRequests()        { return &mSimTimer; }

        // Header-inline (DWARF lists it, with TimerRequests::Append under it, in BrnGameModule::UpdateTimers): ARTIST
        // 0x823BD00C..0x823BD020 folds the game timer's requests, then the sim timer's.
        void Append(const TimerRequestInterface& lrOther)
        {
            mGameTimer.Append(lrOther.mGameTimer);
            mSimTimer.Append(lrOther.mSimTimer);
        }

        // @0x828D7468 (this TU) -- fold the queued requests onto the two timers.
        void ApplyToTimers(Timer* lpGameTimer, Timer* lpSimTimer) const;   // const per DWARF

    private:
        TimerRequests mGameTimer;   // +0x00 (DWARF h:120)
        TimerRequests mSimTimer;    // +0x08 (DWARF h:121)
    };
}

#ifndef CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE
#define CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\System/Timer/CgsTimerRequestInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif
#ifndef CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE2
#define CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE2 "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\timer\\CgsTimerRequestInterface.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSystem {
// @ 0x821F4588 -- record a slowmo multiplier for this frame and raise its request
// bit. The guard asserts we haven't already queued a change this frame (bit2 set).
inline void TimerRequests::SetTimestepMultiplier(f32 lfMultiplier)
{
    CGS_ASSERT_STREAM_AT((muFlags & KU_FLAG_MULTIPLIER) == 0,
               "Attempt to change slowmo multiple times - we arn't allowing this cos it's dodgy\n", CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE, 156);

    mfMultiplier = lfMultiplier;
    muFlags |= KU_FLAG_MULTIPLIER;
}

// @ 0x828D73C0 -- read back the queued multiplier; asserts one was actually set.
inline f32 TimerRequests::GetMultiplier() const
{
    CGS_ASSERT_STREAM_AT(IsMultiplierRequested(), "Attempt to get multiplier when it hasn't been set\n", CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE2, 182);

    return mfMultiplier;
}

// @ 0x823A5FB0 -- fold another frame's request into this one. Two guards reject
// conflicting combinations (start/stop from both, or a second slowmo); the
// OR-merge means a pending flag on either side survives, and other's multiplier
// overwrites ours (the multiplier store precedes the flag OR, matching the asm).
inline void TimerRequests::Append(const TimerRequests& lrOther)
{
    CGS_ASSERT_STREAM_AT(
        !((IsStartRequested() || IsStopRequested()) &&
          (lrOther.IsStartRequested() || lrOther.IsStopRequested())),
        "Attempting to combine conflicting interfaces - only 1 start/stop request can be made per frame\n", CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE, 194);

    CGS_ASSERT_STREAM_AT(
        !(IsMultiplierRequested() && lrOther.IsMultiplierRequested()),
        "Attempting to combine conflicting interfaces - only 1 slowmo request can be made per frame\n", CGS_ARTIST_CGSTIMERREQUESTINTERFACE_H_FILE, 199);

    mfMultiplier = lrOther.mfMultiplier;
    muFlags |= lrOther.muFlags;
}
}
