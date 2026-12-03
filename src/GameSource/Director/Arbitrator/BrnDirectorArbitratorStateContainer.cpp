#include "GameSource/Director/Arbitrator/BrnDirectorArbitratorStateContainer.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // [diag] gpDebugPrint
#include <cstdlib>                                          // [diag] getenv
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#include "types.hpp"

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Director/Arbitrator/BrnDirectorArbitratorStateContainer.cpp"
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnDirector::ArbitratorStateContainer::ConstructAll @ 0x8224F020
//   BrnDirector::ArbitratorStateContainer::UpdateAll    @ 0x821F5DC0
//   BrnDirector::ArbitratorStateContainer::ReleaseAll   @ 0x821F5EA0
//
// ConstructAll constructs the embedded SharedPlaylists, then seeds the per-EState
// pointer table with the address of each embedded state, sanity-checks the table
// (no nulls, no duplicates), runs every state's Construct, and clears the current
// state. UpdateAll/ReleaseAll walk the table calling Update / Release on each state.

namespace BrnDirector
{
    // X360 0x827E2D18. The source build's synthesized constructor: it default-constructs
    // every embedded subobject -- writing each ArbitratorState subobject's vtable pointer
    // (the off_820C... loads) and initialising its interior members to the -1 sentinel
    // (the `stw -1, <subobject-offset>(this)` stores), and running mSharedPlaylists' ctor
    // (the inlined sub_827DC838 + the playlist vtable stores). Those are per-subobject
    // interior writes at the source build's absolute offsets, which our by-name layout
    // reproduces by letting each member run its own constructor: every ArbStateXxx runs
    // ArbitratorState(), and mSharedPlaylists default-constructs. The constructor does NOT
    // touch mArrayOfStatePointers / mpCurrentState (ConstructAll seeds those), matching the
    // asm -- so the body is the implicit member-wise construction with nothing further.
    ArbitratorStateContainer::ArbitratorStateContainer()
    {
    }

    // X360 0x821F5A60. Return the active state, asserting it has been set
    // (BrnDirectorArbitratorStateContainer.h:131 "mpCurrentState != NULL"). The source
    // reads/returns the +0x35CC word; here that is mpCurrentState, accessed by name.
    // GetCurrentState is header-inline (DWARF h:101/:104): BrnDirectorArbitratorStateContainer.h.

    void ArbitratorStateContainer::ConstructAll()
    {
        mSharedPlaylists.Construct();

        // Zero the table, then point each EState slot at its embedded state object.
        for (u32 luLoop = 0; luLoop < E_NUM_STATES; ++luLoop)
        {
            mArrayOfStatePointers[luLoop] = 0;
        }

        mArrayOfStatePointers[E_STATE_ROAMING]           = &mArbStateRoaming;
        mArrayOfStatePointers[E_STATE_CRASHING]          = &mArbStateCrashing;
        mArrayOfStatePointers[E_STATE_TAKEDOWN]          = &mArbStateTakedown;
        mArrayOfStatePointers[E_STATE_CRASH_MODE]        = &mArbStateCrashMode;
        mArrayOfStatePointers[E_STATE_POST_EVENT]        = &mArbStatePostEvent;
        mArrayOfStatePointers[E_STATE_RACE_INTRO]        = &mArbStateRaceIntro;
        mArrayOfStatePointers[E_STATE_ONLINE_RACE_INTRO] = &mArbStateOnlineRaceIntro;
        mArrayOfStatePointers[E_STATE_DRIVETHRU]         = &mArbStateDriveThru;
        mArrayOfStatePointers[E_STATE_CAR_SELECT]        = &mArbStateCarSelect;
        mArrayOfStatePointers[E_STATE_RANK_UP]           = &mArbStateRankUp;
        mArrayOfStatePointers[E_STATE_ONLINE_CAR_SELECT] = &mArbStateOnlineCarSelect;

        // Every slot must be set; construct each state in EState order.
        for (u32 luLoop = 0; luLoop < E_NUM_STATES; ++luLoop)
        {
            CGS_ASSERT_STREAM_AT(mArrayOfStatePointers[luLoop] != 0, "Uninitialised state pointer", CGS_ARTIST_FILE, 55);
            mArrayOfStatePointers[luLoop]->Construct();
        }

        // No two slots may alias the same state object.
        for (u32 luLoop = 0; luLoop < E_NUM_STATES; ++luLoop)
        {
            for (u32 luLoopStates = luLoop + 1; luLoopStates < E_NUM_STATES; ++luLoopStates)
            {
                CGS_ASSERT_STREAM_AT(mArrayOfStatePointers[luLoop] != mArrayOfStatePointers[luLoopStates],
                                      "Duplicate state pointer", CGS_ARTIST_FILE, 66);
            }
        }

        mpCurrentState = 0;
    }

    void ArbitratorStateContainer::UpdateAll(ArbStateSharedInfo& lrSharedInfo)
    {
        for (u32 luLoop = 0; luLoop < E_NUM_STATES; ++luLoop)
        {
            CGS_ASSERT_STREAM_AT(mArrayOfStatePointers[luLoop] != 0, "Uninitialised state pointer", CGS_ARTIST_FILE, 83);
            mArrayOfStatePointers[luLoop]->Update(lrSharedInfo);
            mArrayOfStatePointers[luLoop]->ClearCycleCameraThisFrame();
        }
    }

    void ArbitratorStateContainer::ReleaseAll(ArbStateSharedInfo& lrSharedInfo)
    {
        for (u32 luLoop = 0; luLoop < E_NUM_STATES; ++luLoop)
        {
            CGS_ASSERT_STREAM_AT(mArrayOfStatePointers[luLoop] != 0, "Uninitialised state pointer", CGS_ARTIST_FILE, 98);
            bool lbReleased = mArrayOfStatePointers[luLoop]->Release(lrSharedInfo);
            CGS_ASSERT_AT(lbReleased, "mArrayOfStatePointers[luLoop]->Release(lSharedInfo)", CGS_ARTIST_FILE, 99);
        }
    }
}

#undef CGS_ARTIST_FILE
