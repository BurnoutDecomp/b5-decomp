#ifndef GAMESOURCE_DIRECTOR_ARBITRATOR_BRN_DIRECTOR_ARBITRATOR_STATE_CONTAINER_H
#define GAMESOURCE_DIRECTOR_ARBITRATOR_BRN_DIRECTOR_ARBITRATOR_STATE_CONTAINER_H

#include "types.hpp"
#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorState.h"  // BrnDirector::ArbitratorState / ArbStateSharedInfo
#include "GameSource/Director/Arbitrator/States/BrnArbStateRoaming.h"   // BrnDirector::ArbStateRoaming (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateCrashMode.h" // BrnDirector::ArbStateCrashMode (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateRaceIntro.h" // BrnDirector::ArbStateRaceIntro (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateRankUp.h"    // BrnDirector::ArbStateRankUp (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateOnlineCarSelect.h" // BrnDirector::ArbStateOnlineCarSelect (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateOnlineRaceIntro.h" // BrnDirector::ArbStateOnlineRaceIntro (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStatePostEvent.h" // BrnDirector::ArbStatePostEvent (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateDriveThru.h" // BrnDirector::ArbStateDriveThru (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateCarSelect.h" // BrnDirector::ArbStateCarSelect (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateCrashing.h"  // BrnDirector::ArbStateCrashing (real layout)
#include "GameSource/Director/Arbitrator/States/BrnArbStateTakedown.h"  // BrnDirector::ArbStateTakedown (real layout)
#include "GameSource/Director/Utils/BrnICEMoviePlayer.h"                // BrnDirector::SharedPlaylists
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert text

// ----------------------------------------------------------------------------
// BrnDirector::ArbitratorStateContainer -- the fixed set of 11 director arbitrator
// states, each embedded BY VALUE, plus an 11-entry pointer table (one per EState)
// and the current-state pointer. ConstructAll seeds the table with the address of
// each embedded state, runs each state's Construct, and asserts the table holds no
// nulls / no duplicates. UpdateAll/ReleaseAll dispatch the corresponding virtual
// through the table.
//
// Layout/member order recovered from the DecFIGS DWARF
// (BrnDirectorArbitratorStateContainer.h) and the X360 pseudocode/asm
// (ConstructAll @0x8224F020, UpdateAll @0x821F5DC0, ReleaseAll @0x821F5EA0).
//
// LAYOUT NOTE: the source build embeds each state at a fixed absolute offset (the
// states are full-sized objects there). Our rebuilt state/SharedPlaylists sizes
// differ, so members are declared in their recorded ORDER and parity is BY NAME, not
// by reproducing absolute offsets (same convention as BrnICEMoviePlayer.h).
// ----------------------------------------------------------------------------
namespace BrnDirector
{
    // The 11 concrete arbitrator states. Each is a distinct ArbitratorState subtype;
    // their Construct/Update/Release overrides and per-state members live in their own
    // TUs. MINIMAL PLACEHOLDER HOMES: declared here as empty ArbitratorState subclasses
    // purely so the container can embed them by value and dispatch their virtuals --
    // GROW each into its real layout (additively) when its own TU lands. (Parity is by
    // name; the container does not touch any per-state member.)
    //
    // ArbStateRoaming, ArbStateCrashMode, ArbStateRaceIntro, ArbStateRankUp,
    // ArbStateOnlineCarSelect, ArbStateOnlineRaceIntro, ArbStatePostEvent and ArbStateDriveThru
    // now have their real layouts (BrnArbStateRoaming.h / BrnArbStateCrashMode.h /
    // BrnArbStateRaceIntro.h / BrnArbStateRankUp.h / BrnArbStateOnlineCarSelect.h /
    // BrnArbStateOnlineRaceIntro.h / BrnArbStatePostEvent.h / BrnArbStateDriveThru.h,
    // #included above) -- de-forked from the placeholders so each TU and the container share
    // one definition.
    // ⭐⭐⭐ ArbStateCrashing IS DE-FORKED (2026-08-29, crash-camera wave). Its placeholder --
    // `class ArbStateCrashing : public ArbitratorState {};` -- was the single most consequential
    // empty shell in this file: E_STATE_CRASHING is the state ArbStateRoaming ENTERS on a crash
    // (it only TESTS crash mode), so every crash in the game drove a do-nothing base Update that
    // never wrote meState and had no exit edge. That is why crashes kept the ordinary chase
    // camera and never slowed down. The real header is #included above.
    // ⛔ It de-forks together with MainDirector's mbCrashActive writer, deliberately: with only
    // the writer, the arbitrator would finally reach the shell and freeze the camera for the
    // rest of the session out of a green build.
    // ⭐⭐⭐ ArbStateTakedown IS DE-FORKED (takedown-camera wave). Its placeholder --
    // `class ArbStateTakedown : public ArbitratorState {};` -- was the last empty shell in this
    // file, and it sat on the same edge the crashing shell did: E_STATE_TAKEDOWN is a real
    // destination in the container's table, so every takedown drove a do-nothing base Update
    // that never wrote meState and had no exit back to roaming. The real header is #included
    // above; its five sub-players, the impact-shake controller and the moment selector all come
    // with it, and its Update's CHANGING_TO_ROAMING arm is the exit edge the shell never had.
    // ✅ ArbStateCarSelect is DE-FORKED here as of 2026-07-30: its placeholder is gone and the
    // real header is #included above, exactly as the eight sibling states did. The blocker the
    // old note described -- the six CollisionPolicy / VisibilityCollisionPolicy /
    // CollisionPolicyAttachedToVehicle / Utils::{CameraShake,Looker,Tweaker} C2011s that
    // BrnBehaviourIceAnim.h's private forks caused -- has been retired in favour of the
    // canonical homes (BrnCollisionPolicy.h / BrnCameraShake.h / BrnLooker.h /
    // BrnCameraTweaker.h), so the state's .cpp compiles and its layout is shared with this
    // container.

    class ArbitratorStateContainer
    {
    public:
        // The per-EState index into mArrayOfStatePointers (DWARF
        // BrnDirectorArbitratorStateContainer.h:65).
        enum EState
        {
            E_STATE_DRIVETHRU          = 0,
            E_STATE_ROAMING            = 1,
            E_STATE_CRASHING           = 2,
            E_STATE_TAKEDOWN           = 3,
            E_STATE_CRASH_MODE         = 4,
            E_STATE_POST_EVENT         = 5,
            E_STATE_RACE_INTRO         = 6,
            E_STATE_ONLINE_RACE_INTRO  = 7,
            E_STATE_CAR_SELECT         = 8,
            E_STATE_RANK_UP            = 9,
            E_STATE_ONLINE_CAR_SELECT  = 10,
            E_NUM_STATES               = 11
        };

        // X360 0x827E2D18. The constructor default-constructs each embedded state and
        // the shared playlists (the source build's synthesized ctor writes each embedded
        // ArbitratorState subobject's vtable pointer + initialises its members to the -1
        // sentinel at the subobject's interior offsets, and runs SharedPlaylists' ctor).
        // By-name parity: each ArbStateXxx member runs ArbitratorState() and mSharedPlaylists
        // default-constructs; the pointer table / mpCurrentState are seeded later by
        // ConstructAll (the source ctor leaves them untouched too).
        ArbitratorStateContainer();

        void ConstructAll();
        void UpdateAll(ArbStateSharedInfo& lrSharedInfo);
        void ReleaseAll(ArbStateSharedInfo& lrSharedInfo);

        // DWARF h:101 / h:104, header-inline (ARTIST's assert file is this header): the non-const
        // body asserts at h:131 (out-of-line copy 0x821F5A60), the const one at h:140 (0x821F5C24).
        ArbitratorState& GetCurrentState();
        const ArbitratorState& GetCurrentState() const;

        // DWARF h:98 / h:108 (header-inline): the pointer table by reference, and the hand-off
        // store the arbitrator states inline after a successful Prepare() of the destination
        // (ARTIST 0x82235984: `lwz r10,0x35B4(container)` / `stw r10,0x35CC(container)`, i.e.
        // mpCurrentState = mArrayOfStatePointers[leState]). The out-of-line copy 0x821F5AB8 (180 B,
        // called by every ChangeToState<> instance) range-checks leState first: see the definition below.
        ArbitratorState* (&GetArrayOfStatePointers())[E_NUM_STATES] { return mArrayOfStatePointers; }
        void ChangeToState(EState leState);

        // The shared ICE take-lists (race intro / post race / the three pause lists) this
        // container owns. ADDITIVE GROW (ArbStateCrashNav::Prepare @0x822660A8): the console
        // reaches the pause playlist as `GetPausePlaylist(sharedInfo->mpStateContainer)` --
        // i.e. it passes the CONTAINER pointer straight to a SharedPlaylists method, because
        // mSharedPlaylists is the container's first member (DWARF
        // BrnDirectorArbitratorStateContainer.h:50) and the accessor folds to nothing.
        // Reproduced as a named accessor rather than as that zero-offset coincidence.
              SharedPlaylists& GetSharedPlaylists()       { return mSharedPlaylists; }
        const SharedPlaylists& GetSharedPlaylists() const { return mSharedPlaylists; }

        // Embedded BY VALUE, in the DWARF member order (which is the source build's
        // memory order). The pointer table indexes these by EState, NOT by declaration
        // order (e.g. DriveThru is EState 0 but is declared near the end). PUBLIC, as the DWARF
        // places them (BrnDirectorArbitratorStateContainer.h:50..63 precede its `private:`): the
        // states reach a sibling through the member (`mArbStatePostEvent.Prepare`), not a lookup.
        SharedPlaylists       mSharedPlaylists;

        ArbStateRoaming       mArbStateRoaming;
        ArbStateCrashing      mArbStateCrashing;
        ArbStateTakedown      mArbStateTakedown;
        ArbStateCrashMode     mArbStateCrashMode;
        ArbStatePostEvent     mArbStatePostEvent;
        ArbStateRaceIntro     mArbStateRaceIntro;
        ArbStateOnlineRaceIntro mArbStateOnlineRaceIntro;
        ArbStateDriveThru     mArbStateDriveThru;
        ArbStateCarSelect     mArbStateCarSelect;
        ArbStateRankUp        mArbStateRankUp;
        ArbStateOnlineCarSelect mArbStateOnlineCarSelect;

    private:
        // The debug page registers per-state tweakables.
        friend class DebugComponent;

        ArbitratorState*      mArrayOfStatePointers[E_NUM_STATES];
        ArbitratorState*      mpCurrentState;
    };

    inline ArbitratorState& ArbitratorStateContainer::GetCurrentState()
    {
        CGS_ASSERT_AT(mpCurrentState != NULL, "mpCurrentState != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\arbitrator\\BrnDirectorArbitratorStateContainer.h", 131);
        return *mpCurrentState;
    }

    inline const ArbitratorState& ArbitratorStateContainer::GetCurrentState() const
    {
        CGS_ASSERT_AT(mpCurrentState != NULL, "mpCurrentState != NULL",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\arbitrator\\BrnDirectorArbitratorStateContainer.h", 140);
        return *mpCurrentState;
    }

    // Header-inline, out-of-line copy 0x821F5AB8 (180 B): ARTIST range-checks the index before the store --
    // `cmpwi r28,0xb ; bge assert ; cmpwi r28,0 ; bge store` -- and fires a STREAMED assert (Reset 0x82815E58 plus a
    // vtable-slot-1 write of the text at 0x82003BF8, file string 0x82003B90, line 0x96 = 150).
    inline void ArbitratorStateContainer::ChangeToState(EState leState)
    {
        CGS_ASSERT_STREAM_AT(leState < E_NUM_STATES && leState >= 0, "invalid state chosen",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\director\\arbitrator\\BrnDirectorArbitratorStateContainer.h", 150);
        mpCurrentState = mArrayOfStatePointers[leState];
    }
}

#endif
