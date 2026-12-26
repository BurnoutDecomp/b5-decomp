#include "GameSource/World/EntityModules/RaceCarEntityModule/TrafficCheck/BrnTrafficCheckManager.h"

#include <cstddef>   // offsetof

#include "GameSource/World/EntityModules/RaceCarEntityModule/TrafficCheck/BrnTrafficCheckManager.h"

// BrnWorld::TrafficCheckManager::Update, reconstructed from BURNOUT_X360_ARTIST.XEX
// (0x822F8F20). The shared 1536-byte variable event queue generic lives in
// CgsVariableEventQueue.h; the per-instantiation out-of-line emission is forced by
// GameShared/GameClasses/Module/VariableEventQueue_1536_16.cpp.
//
// rodata floats referenced by the X360 body:
//   flt_82014A54 == 6.0f  -- KF_TIME_MAX_TIME_BETWEEN_CHECKS (the dry-spell cap; the
//                            crashing branch pins the timer here, and the publish branch is
//                            taken only while the timer is < this cap).
//   flt_82001CC0 == 0.0f  -- the timer reset value on a passed-check event.
// Both values are X360-attested from the load constants in the asm (lfs from those rodata
// addresses). The two event type ids are X360-attested integer immediates (cmpwi 0x49 on
// the consumed type; li 0x4A on the published type).

namespace BrnWorld
{
    // the rodata constant flt_82014A54 (=6.0f) -- the maximum time allowed between two
    // successful traffic checks before the chain is broken. X360: flt_82014A54 == 6.0f.
    static const f32 KF_TIME_MAX_TIME_BETWEEN_CHECKS = 6.0f;

    // The consumed event id (X360-attested immediate, `cmpwi 0x49`); the published chain is
    // GameStateModuleIO::TrafficCheckingChainEvent (E_EVENT_TRAFFIC_CHECKING_CHAIN == 74).
    static const s32 KI_TRAFFIC_CHECK_PASSED_EVENT = 73;  // 0x49 -- consumed from the input.

    void TrafficCheckManager::_AssertLayout()
    {
        CGS_STATIC_ASSERT((offsetof(TrafficCheckManager, miCurrentCheckChain)  == 0), "miCurrentCheckChain @0");
        CGS_STATIC_ASSERT((offsetof(TrafficCheckManager, mfTimeSinceLastCheck) == 4), "mfTimeSinceLastCheck @4");
        CGS_STATIC_ASSERT((sizeof(TrafficCheckManager) == 8), "TrafficCheckManager sizeof 8");
    }

    // DWARF cpp:41. Inlined by RaceCarEntityModule::Construct at 0x822FDA50/54.
    void TrafficCheckManager::Construct()
    {
        miCurrentCheckChain  = 0;
        mfTimeSinceLastCheck = KF_TIME_MAX_TIME_BETWEEN_CHECKS;
    }

    // DWARF cpp:55. RaceCarEntityModule::Prepare expands it (ARTIST 0x82304040 / 0x82304044).
    bool TrafficCheckManager::Prepare()
    {
        miCurrentCheckChain  = 0;
        mfTimeSinceLastCheck = KF_TIME_MAX_TIME_BETWEEN_CHECKS;
        return true;
    }

    // The two stores RaceCarEntityModule::Release makes on the manager's seat (module +0x180E8):
    // the chain to 0 and the dry-spell timer to the 6.0f cap (the value BrnTrafficCheckManager.cpp
    // names KF_TIME_MAX_TIME_BETWEEN_CHECKS), so a fresh session starts with no chain running.
    bool TrafficCheckManager::Release()
    {
        miCurrentCheckChain  = 0;
        mfTimeSinceLastCheck = KF_TIME_MAX_TIME_BETWEEN_CHECKS;
        return true;
    }

// FOLDED FROM BrnTrafficCheckManager_wS34_00.cpp
// BrnTrafficCheckManager_wS34_00.cpp -- TrafficCheckManager::Release / ::Destruct. Neither has
// an out-of-line console symbol: both are inlined into the race-car module's Release / Destruct.

    // RaceCarEntityModule::Destruct makes the same two stores on the same seat.
    void TrafficCheckManager::Destruct()
    {
        miCurrentCheckChain  = 0;
        mfTimeSinceLastCheck = KF_TIME_MAX_TIME_BETWEEN_CHECKS;
    }

    void TrafficCheckManager::Update(const GameEventQueue* lpInput,
                                     BrnGameState::GameStateModuleIO::GameEventQueue* lpOutput,
                                     bool lbLocalPlayerCrashing,
                                     f32 lfTimeStep)
    {
        mfTimeSinceLastCheck += lfTimeStep;

        if (lbLocalPlayerCrashing)
        {
            // While the local player is crashing, force the timer to the cap and break the
            // chain immediately (no publish this frame).
            mfTimeSinceLastCheck = KF_TIME_MAX_TIME_BETWEEN_CHECKS;
            miCurrentCheckChain  = 0;
            return;
        }

        // Walk every event in the input queue; each "check passed" event bumps the chain and
        // resets the dry-spell timer.
        // DWARF locals (cpp:107..109), no initialisers (ARTIST stores none before
        // GetFirstEvent, 0x822F8F74..0x822F8F80).
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventType = lpInput->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventType == KI_TRAFFIC_CHECK_PASSED_EVENT)
            {
                mfTimeSinceLastCheck = 0.0f;
                ++miCurrentCheckChain;
            }
            liEventType = lpInput->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // ARTIST 0x822F8FDC branches to the chain reset placed last: the publish arm is first.
        if (mfTimeSinceLastCheck < KF_TIME_MAX_TIME_BETWEEN_CHECKS)
        {
            // Still within the cap -- publish the current chain count.
            BrnGameState::GameStateModuleIO::TrafficCheckingChainEvent lEvent;
            lEvent.miChainSize = miCurrentCheckChain;
            lpOutput->AddGameEvent(lEvent);
        }
        else
        {
            // Dry spell exceeded the cap -- the chain is broken.
            miCurrentCheckChain = 0;
        }
    }
}
