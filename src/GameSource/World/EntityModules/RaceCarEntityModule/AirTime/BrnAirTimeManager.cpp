// ============================================================================
// b5-decomp/src/GameSource/World/EntityModules/RaceCarEntityModule/AirTime/BrnAirTimeManager.cpp
//
// BrnWorld::AirTimeManager::Update (X360 0x822F8C88) -- the per-car airborne-time state
// machine, stepped each PostPhysics frame by BrnWorld::RaceCarEntityModule::PostPhysicsUpdate.
//
// The X360 reads three RaceCarState fields by their committed byte offsets:
//   +0x404 mfTimeInAir         (seconds airborne so far: > 0 while the car is in the air)
//   +0x44A mbCrashing          (the car is crashing -> drop the run)
//   +0x44E mbResetCarTransform (the car was reset -> drop the run)
// (mbIsHidden, +0x452, is NOT read here)
// and walks { meState, mfTimeSinceLastAir, mfPreviousAirTime, mfTotalAirTime } at +0/+4/+8/+0xC,
// pushing InAir events (type 69 / 'E', payload { mfTotalAirTime, mfDeltaThisFrame }) onto the
// game-event queue via VariableEventQueue<1536,16>::AddEvent.
//
// Reconstructed store-for-store from the X360 asm. The OutputAirEvent helper is inlined by
// the X360 build (the two AddEvent call sites). The default-case Begin/Fire/EndAssert triple
// is reproduced as a house CGS_ASSERT (baked file/line discarded per project convention).
// ============================================================================

#include "GameSource/World/EntityModules/RaceCarEntityModule/AirTime/BrnAirTimeManager.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                                      // CGS_ASSERT
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"                // BrnPhysics::Vehicle::RaceCarState (complete)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                        // VariableEventQueue<1536,16>

#include "GameSource/World/EntityModules/RaceCarEntityModule/AirTime/BrnAirTimeManager.h"

namespace BrnWorld
{

// DWARF BrnAirTimeManager.cpp:27 (X360 rodata flt_82004EF4 == 4.0). The "in-between-air"
// grace window, and the value mfTimeSinceLastAir is primed to on a fresh run.
static const f32 KF_TIME_BETWEEN_AIR = 4.0f;

// The InAir event payload (type 69 / 'E', 8 bytes): the run's total air time so far and the
// air-time delta accrued this frame. Read back by BurnoutSkillzManager as InAirEvent.mfTimeInAir.
struct InAirEvent : public CgsModule::Event
{
    f32 mfTotalAirTime;     // +0x0
    f32 mfDeltaThisFrame;   // +0x4
};

// ARTIST's baked __FILE__ for the three asserts below (0x822F8CB0 .. 0x822F8F0C, lines 139 / 140 / 220).
#define CGS_ARTIST_UNITY_BRNAIRTIMEMANAGER_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\" "../World/EntityModules/RaceCarEntityModule/AirTime/BrnAirTimeManager.cpp"

    // DWARF BrnAirTimeManager.cpp:62. RaceCarEntityModule::Prepare expands it (ARTIST 0x82304030..0x8230403C).
    bool AirTimeManager::Prepare()
    {
        mfTotalAirTime     = 0.0f;
        mfPreviousAirTime  = 0.0f;
        meState            = E_AIR_STATE_NONE;
        mfTimeSinceLastAir = 0.0f;
        return true;
    }

    // The four stores RaceCarEntityModule::Release makes on the manager's seat (module +0x180D8):
    // meState = NONE (3), then the three timers to 0.0f. ARTIST 0x822BD450..0x822BD464 stores +0xC,
    // +8, meState (+0), +4: the source order that makes the XDK schedule the stores that way.
    bool AirTimeManager::Release()
    {
        mfTotalAirTime     = 0.0f;
        mfPreviousAirTime  = 0.0f;
        meState            = E_AIR_STATE_NONE;
        mfTimeSinceLastAir = 0.0f;
        return true;
    }

// FOLDED FROM BrnAirTimeManager_wS34_00.cpp
// BrnAirTimeManager_wS34_00.cpp -- AirTimeManager::Release / ::Destruct. Neither has an
// out-of-line console symbol: both are inlined into the race-car module's Release / Destruct.

    // RaceCarEntityModule::Destruct makes the same four stores on the same seat, in the PS3 line
    // order (BrnAirTimeManager.cpp:100 total, :101 previous, :102 time-since, :104 state) =
    // ARTIST 0x822F3F84..0x822F3F9C stores +0xC, +8, +4, then meState (+0).
    void AirTimeManager::Destruct()
    {
        mfTotalAirTime     = 0.0f;
        mfPreviousAirTime  = 0.0f;
        mfTimeSinceLastAir = 0.0f;
        meState            = E_AIR_STATE_NONE;
    }

// @ 0x822F8C88
void AirTimeManager::Update(const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState,
                            f32 lfSimTimerTimeStep,
                            GameEventQueue* lpEventQueue)
{
    CGS_ASSERT_AT(lpEventQueue != 0, "lpEventQueue", CGS_ARTIST_UNITY_BRNAIRTIMEMANAGER_CPP_FILE, 139);
    CGS_ASSERT_AT(lpRaceCarState != 0, "lpRaceCarState", CGS_ARTIST_UNITY_BRNAIRTIMEMANAGER_CPP_FILE, 140);

    // A crashed/reset car forces the machine back to CRASHING and runs the case-0 logic.
    // +0x44A mbCrashing, +0x44E mbResetCarTransform.
    if (lpRaceCarState->mbCrashing || lpRaceCarState->mbResetCarTransform)
        meState = E_AIR_STATE_CRASHING;

    // +0x404 mfTimeInAir is re-read at every use (ARTIST reloads it before each compare / store).
    switch (meState)
    {
        case E_AIR_STATE_CRASHING:   // 0
            // Once the car has settled (no longer crashing and off the air indicator), prime a fresh run.
            if (!lpRaceCarState->mbCrashing && lpRaceCarState->mfTimeInAir == 0.0f)
            {
                mfPreviousAirTime  = 0.0f;                // +0x8
                mfTotalAirTime     = 0.0f;                // +0xC
                mfTimeSinceLastAir = KF_TIME_BETWEEN_AIR; // +0x4
                meState            = E_AIR_STATE_NONE;    // 3
            }
            break;

        case E_AIR_STATE_IN_BETWEEN_AIR:   // 1
            mfTimeSinceLastAir += lfSimTimerTimeStep;   // +0x4 += dt
            if (lpRaceCarState->mfTimeInAir > 0.0f)
            {
                meState = E_AIR_STATE_IN_AIR;   // 2 -> falls through into the IN_AIR body (ARTIST 0x822F8DC4)
            }
            else
            {
                if (mfTimeSinceLastAir >= KF_TIME_BETWEEN_AIR)
                {
                    // Grace window elapsed: end the run.
                    mfTotalAirTime = 0.0f;              // +0xC
                    meState        = E_AIR_STATE_NONE;  // 3
                }
                else
                {
                    // Still within the grace window: keep the run alive, report it (delta 0).
                    InAirEvent lEvent;
                    lEvent.mfTotalAirTime   = mfTotalAirTime;
                    lEvent.mfDeltaThisFrame = 0.0f;
                    lpEventQueue->AddEvent(&lEvent, 69, 8);
                }
                break;
            }
            // fall through

        case E_AIR_STATE_IN_AIR:   // 2
            if (lpRaceCarState->mfTimeInAir == 0.0f)
            {
                // Just landed: bank this run's air time and drop to IN_BETWEEN_AIR.
                mfTotalAirTime     = mfPreviousAirTime + mfTotalAirTime; // +0xC = +0x8 + +0xC
                mfTimeSinceLastAir = 0.0f;                               // +0x4
                meState            = E_AIR_STATE_IN_BETWEEN_AIR;         // 1
            }
            else
            {
                // Still airborne: track the latest airborne value.
                mfPreviousAirTime = lpRaceCarState->mfTimeInAir;   // +0x8 = mfTimeInAir
            }
            {
                // Report the run: total + this frame's airborne contribution.
                InAirEvent lEvent;
                lEvent.mfTotalAirTime   = mfTotalAirTime + lpRaceCarState->mfTimeInAir;
                lEvent.mfDeltaThisFrame = lpRaceCarState->mfTimeInAir;
                lpEventQueue->AddEvent(&lEvent, 69, 8);
            }
            break;

        case E_AIR_STATE_NONE:   // 3
            if (lpRaceCarState->mfTimeInAir > 0.0f)
                meState = E_AIR_STATE_IN_AIR;   // 2
            break;

        default:
            CGS_FAIL_STREAM_AT("Air time manager in unknown state!", CGS_ARTIST_UNITY_BRNAIRTIMEMANAGER_CPP_FILE, 220);
            break;
    }
}
}
