#include "GameSource/GameState/TakedownManager/BrnTakedownManager.h"
#include <cfloat>

namespace BrnGameState
{
// X360 0x82355CE8. Reset one active race car's takedown bookkeeping to "no takedown pending":
// clear the 8 per-rival revenge flags, clear the waiting/chain/multiple state, and seed the timers
// (mfTimeSinceLastTakenDown = FLT_MAX, mfTimeSinceVictimCrashed = 0, mfTimeSinceLastTakedown = -1
// "never"). The X360 build clears the revenge flags in an EActiveRaceCarIndex walk (the inlined
// operator++ with its BurnoutConstants.h:39 tripwire, ARTIST 0x82355D10..0x82355D3C).
// The trailing `return result` on this void function is a register artifact and is dropped.
void TakedownManager::RaceCarData::Clear()
{
    for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0;
         leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT; leCar++)
    {
        mabRevengeRelationships[leCar] = false;
    }

    mbWaitingOnTakedown      = false;
    miTakedownChainLength    = 0;
    miMultipleTakedownLength = 0;

    mfTimeSinceLastTakenDown = FLT_MAX;   // ARTIST flt_82029B70: 0x7F7FFFFF
    mfTimeSinceVictimCrashed = 0.0f;
    mfTimeSinceLastTakedown  = -1.0f;
}
}
