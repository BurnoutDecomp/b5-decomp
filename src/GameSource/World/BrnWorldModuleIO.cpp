// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO.cpp
//
// Out-of-line bodies for the 32 class:BrnWorldIO::UpdateInputBuffer accessors the X360
// build emitted out-of-line. Each body tests the buffer status flag (write-lock
// status>>3&1 / read-lock status>>4&1) then acts on the named member:
//   - const getters assert read-lock  ("Not locked for reading")  and return &member;
//   - mutable getters / Append / Set mutators assert write-lock ("Not locked for writing")
//     and return &member or perform the store-for-store mutation.
// ARTIST compiled these accessors from BrnWorldModuleIO.h (one line each), so every copy bakes
// that header's path and the accessor's header line, and streams its "Not locked for ...\n"
// message through StrStream (r3 = gpcMessageBuffer): StreamMessageAt reproduces that, with the
// line read from each copy's `li r5` (e.g. GetControllerActive li r5,0x12F == h:303 at
// 0x827A3EC4). Offsets are layout-derived (member-by-name), not hardcoded.
#include "GameSource/World/BrnWorldModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the accessors' streamed lock asserts
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"
// The header path and lines ARTIST bakes into the setters' tripwires: ARTIST compiled their bodies
// from BrnWorldModuleIO.h (e.g. SetRaceCarColourIndex: li r5,0x2A5 == h:677 at 0x823A8370).
#define KAC_WORLD_MODULE_IO_H_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"

#include <cstring>   // memcpy

namespace BrnWorldIO
{

// Pin the X360-proven leading-array byte offsets (store-for-store load-bearing). Non-inline +
// uncalled, but a non-template member function body IS compiled by MSVC, so these fire.
// X360 SetRaceCarColourIndex stores u16 at this+2+2*idx, the valid flag at this+34+idx, etc.
void UpdateInputBuffer::_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mau16RaceCarColourIndex)         ==  2), "colour@2");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mau16RaceCarPaintFinishIndex)    == 18), "paint@18");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabRaceCarColourIndexValid)      == 34), "colourValid@34");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabRaceCarPaintFinishIndexValid) == 42), "paintValid@42");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabLostContactThisFrame)         == 50), "lostContact@50");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabRegainedContactThisFrame)     == 58), "regained@58");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabCarSelectStatus)              == 66), "carSelect@66");
    CGS_STATIC_ASSERT((offsetof(UpdateInputBuffer, mabCarSelectStatusValid)         == 74), "carSelectValid@74");
}

// ---- lifecycle -----------------------------------------------------------------

// X360 0x827C9E90 tail seed: the eight-word block at the online-scoring interface + 32 is
// written to -1. The interface interior is not named yet, so the seed is applied through the
// payload by offset [FLAG: serialized-opaque payload, interior owned by its own TU].
void OnlineScoringInterface::Construct()
{
    s32* lpiSlots = reinterpret_cast<s32*>(maData + 32);
    for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        lpiSlots[liSlot] = -1;
}

// @ 0x827C9E90 -- construct the world's per-frame Update INPUT buffer. The X360 body is the
// IOBuffer base status (`*this = 1` == eStatusConstructed) followed by the member-wise
// Construct/Clear chain over the ~25 embedded interfaces and event queues, then the trailing
// per-active-race-car clear loop over the eight leading arrays. Without it every embedded
// VariableEventQueue stays un-Constructed and the first consumer (WorldModule::
// HandleGameActions -> VariableEventQueue<13312,16>::GetFirstEvent) fires "Not Constructed".
//
// PARTIAL SLICE (FLAG) -- same shape as the sibling UpdateOutputBuffer::Construct: the members
// whose committed types expose Construct/Clear run the REAL call; the payload slices whose
// canonical interiors are not committed yet (VehicleInputInterface, TrafficNetworkInputInterface
// and the scoring/debug-controller/timer PODs) run their local zero-fill stand-in, and the
// leading zero-fill below covers every byte the X360 seeds to 0 inside them [marked deviation].
// The zero-fill starts at the first member (offset 2, pinned by _AssertLayout) so the IOBuffer
// base status/lock byte is never touched.
void UpdateInputBuffer::Construct()
{
    CgsModule::IOBuffer::Construct();                       // X360 *this = 1

    // -- the member chain, in the X360 call order (console offsets cited) --
    mVehicleInputInterface.Construct();                     // +96      VehicleInputInterface
    mVehicleDriverInputInterface.Construct();               // +142272  VehicleDriverInputInterface
    miPlayerRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID; // +147568  = -1
    mGameActionQueue.Construct();                           // +147572  VEQ<13312,16>
    mTimerStatusInterface.Clear();                          // +160900  TimerStatusInterface::Clear
    mTakedownEventQueue.Construct();                        // +160952  TakedownEvent<8>
    // +161288 VEQ<131072,16>::Construct and +292376 InRemoveTriggerEvent<256>::Construct:
    // the aggregate's header-inline Construct (DWARF BrnTriggerEntityModuleInputInterface.h:115).
    mTriggerManagementInputInterface.Construct();
    mTriggerQueryInputInterface.Construct();                // +293412  VEQ<4096,16>
    // +297524: the X360 stores the literal 3 == the "no dirty trick" EPaybackType sentinel
    // (the same value BrnGameState::PaybackManager::KE_NO_DIRTY_TRICK carries).
    meActivePaybackType      = static_cast<BrnNetwork::EPaybackType>(3);
    meActivePaybackAggressor = E_ACTIVE_RACE_CAR_INDEX_INVALID;  // +297528 = -1
    mInWorldEventQueue.Construct();                         // +297532  VEQ<4096,16>
    mTrafficNetworkInterface.Construct();                   // +301644  ActivateHull<8> + mbDiverged
    mCrashNetworkInterface.Construct();                     // +301760  CrashIO::NetworkInputInterface
    // +317264: the 13 floats and the first seven flags are zeroed in place (mbBoostBounce is
    // not written).
    mPlayerVehicleControls.Construct();                     // +317264
    mDebugController.Clear();                               // +317324  DebugController::Clear
    mRaceCarRaceDistanceInterface.Clear();                  // +317496  RaceCarRaceDistanceInterface::Clear
    mScoringInterface.Clear();                              // +317536  memset(.., 0, 2736)
    mbControllerActive = false;                             // +320272
    // +320273/+320274 == the two RequestInterface flags (covered by the member's own ctor and
    // the zero-fill; named here to keep the X360 store order visible).
    mWorldEntityRequestInterface.Construct();               // +320273
    mReplayStatusInterface.Construct();
    mAudioCarDataLoadedQueue.Construct();                   // +321840  AudioCarDataLoadedEvent<16>
    mRaceRouteRequestQueue.Construct();                     // +322240  RaceRouteRequest<1>
    mOnlineScoringInterface.Construct();                    // +322384  (+32 block seeded to -1)

    // -- the trailing per-active-race-car clear loop (X360 0x827CA094..0x827CA0E4). The
    //    increment runs through the range-guarded EActiveRaceCarIndex operator++ (its
    //    "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT" assert is the one baked at
    //    BurnoutConstants.h:39 in the X360 body).
    for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leIndex++)
    {
        mau16RaceCarColourIndex[leIndex]         = 0;
        mau16RaceCarPaintFinishIndex[leIndex]    = 0;
        mabRaceCarColourIndexValid[leIndex]      = false;
        mabRaceCarPaintFinishIndexValid[leIndex] = false;
        mabLostContactThisFrame[leIndex]         = false;
        mabRegainedContactThisFrame[leIndex]     = false;
        mabCarSelectStatus[leIndex]              = false;
        mabCarSelectStatusValid[leIndex]         = false;
    }
}

// ---- per-active-race-car colour / paint / contact / select (store-only) -----
// These X360 bodies bounds-assert the index then store into the leading arrays;
// they take no lock (the producing module fills them while write-locked, but the
// individual stores carry no per-call lock test in the binary).

// ---- ADDITIVE GROW (wave33: WorldBridgeInput* consumer-side const getters) ----

// ---- ADDITIVE GROW (2026-08-11, WorldBridgeInputToEntityModules mount) --------
// The last four consumer-side const getters BridgeInputToEntityModules @0x827ADF88
// drains the buffer through. Same read-lock shape as every sibling above; each was
// declaration-only and each was a measured unresolved external of that bridge's obj.

}   // namespace BrnWorldIO

// FOLDED FROM BrnWorldModuleIO_wBT_01.cpp
#include "GameSource/World/BrnWorldModuleIO.h"

// BrnWorldModuleIO partfile (blocked-TU wave), beside its home BrnWorldModuleIO.cpp.

namespace BrnWorldIO
{

// The update input buffer's teardown, run by IOBufferStack::DestroyIOBuffer<UpdateInputBuffer>.
// Clears the per-active-race-car colour / paint-finish / car-select state (the two contact
// flags are left alone), tears down the two variable event queues, empties the takedown
// queue, re-seeds the payback slots exactly as Construct does, then the IOBuffer base
// teardown.
void UpdateInputBuffer::Destruct()
{
    for (EActiveRaceCarIndex leIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT;
         leIndex++)
    {
        mau16RaceCarColourIndex[leIndex]         = 0;
        mau16RaceCarPaintFinishIndex[leIndex]    = 0;
        mabRaceCarColourIndexValid[leIndex]      = false;
        mabRaceCarPaintFinishIndexValid[leIndex] = false;
        mabCarSelectStatus[leIndex]              = false;
        mabCarSelectStatusValid[leIndex]         = false;
    }

    mGameActionQueue.Destruct();                            // +147572  VEQ<13312,16>
    mInWorldEventQueue.Destruct();                          // +297532  VEQ<4096,16>
    mTakedownEventQueue.Clear();                            // +160952  (miLength = 0)
    meActivePaybackType      = static_cast<BrnNetwork::EPaybackType>(3);   // +297524
    meActivePaybackAggressor = E_ACTIVE_RACE_CAR_INDEX_INVALID;            // +297528

    CgsModule::IOBuffer::Destruct();
}

}

#undef CGS_ARTIST_FILE

#undef KAC_WORLD_MODULE_IO_H_FILE
