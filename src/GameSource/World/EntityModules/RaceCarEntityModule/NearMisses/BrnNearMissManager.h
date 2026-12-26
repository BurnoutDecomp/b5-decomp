// BrnWorld::NearMissManager -- the per-race-car near-miss / crash / takedown chain tracker that
// drives boost rewards for close passes. DWARF home
// GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissManager.h.
//
// Owns two NearMissData bookkeeping sub-objects: mTrafficNearMissData (NearMissData<4,8>) and
// mRaceCarNearMissData (NearMissData<4,7>). Layout, member NAMES/types/order and the method shape
// are X360-authoritative from the DWARF dump (references/DecFIGS/dwarfdump/.../BrnNearMissManager.h);
// byte offsets are pinned by the sub-object sizes and the asm:
//   +0x00  mfSpeed               f32
//   +0x04  mfNearMissTimeout     f32
//   +0x08  miNearMissCount       s32
//   +0x0C  mTrafficNearMissData  NearMissData<4,8>  (size 0x13C: maRecentlyCheckedTraffic@+0xF8 + 8*8+4)
//   +0x148 mRaceCarNearMissData  NearMissData<4,7>  (size 0x124: maRecentlyCheckedTraffic@+0xE8 + 7*8+4)
//   +0x26C mbFailedNearMissChain bool
//   +0x26D mbCrashing            bool
// mTrafficNearMissData@+0x0C is proven by HasThereBeenARecentNearMiss (@0x822CD2E8): it reads that
// sub-object's maRecentTrafficNearMisses count word at this+0x54 (0x0C + 0x28 + 0x20 == 0x54) and then calls
// NearMissData<4,7>::HasThereBeenARecentNearMiss on this+0x148 (0x0C + 0x13C == 0x148).
//
// Only HasThereBeenARecentNearMiss() is reconstructed in this batch; the remaining methods
// (SetSpeed/Update/the Add* loggers/NearMissEvent) are attested by the debug info but are left out of
// this minimal home because their signatures name types (OutputBuffer_PrePhysics::GameEventQueue,
// ENearMissType, BoostManager) whose homes are not yet reconstructed. They are added additively
// when those payload TUs land.
#pragma once

#include "types.hpp"                                                                    // f32 / s32 / u32 / bool
#include "GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissEnum.h" // ENearMissType
#include "GameSource/World/EntityModules/RaceCarEntityModule/NearMisses/BrnNearMissData.h" // NearMissData<A,B>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                         // CgsModule::VariableEventQueue<1536,16>

namespace BrnWorld
{
    // Owning-entity boost manager, forward-declared: NearMissEvent notifies it (its OnNearMiss
    // is inlined at the X360 call site into an owning-entity vtable dispatch -- see BrnBoostManager).
    class BoostManager;

    // Capacities the DWARF attests (BrnNearMissManager.h:45-47).
    const u32 KU_MAX_NEAR_VEHICLES                          = 4;
    const u32 KU_MAX_CRASHING_TRAFFIC_IN_VICINITY_OF_PLAYER = 8;
    const u32 KU_MAX_CRASHING_OTHER_RACE_CARS               = 7;

    struct NearMissManager
    {
    public:
        // The game-event queue Update/NearMissEvent push chain events onto. The X360 dispatches
        // to CgsModule::VariableEventQueue<1536,16>::AddEvent (== GameStateModuleIO::GameEventQueue).
        typedef CgsModule::VariableEventQueue<1536, 16> GameEventQueue;

        // Chain-timeout seconds a fresh near miss re-primes mfNearMissTimeout to (X360 rodata
        // flt_820149B4 == 5.0). DWARF attests it as a class static (BrnNearMissManager.h:65).
        static const f32 KF_NEAR_MISS_CHAIN_TIME;

        // Reset for a new session: both NearMissData sub-objects emptied, the scalars and the
        // two flags zeroed. Declared at ; inlined into RaceCarEntityModule::Prepare.
        bool Prepare();

        // True iff either remembered near-miss list is currently non-empty. @0x822CD2E8.
        bool HasThereBeenARecentNearMiss() const;

        // Step the near-miss chain one frame: age the chain timeout (emitting In-Progress /
        // Complete chain events), then walk each category's previous-frame near list and fire a
        // NearMissEvent for every remembered vehicle that is not still contacted/near/checked.
        // Finally age + snapshot both NearMissData sub-objects. @0x822F8928.
        void Update(f32 lfTimeStep, GameEventQueue* lpEventQueue, BoostManager* lpBoostManager);

        // Log a race-car / traffic section-entity id into the matching current-frame near list.
        // Both guard with a manager-level not-already-contained debug assert, then defer to the
        // NearMissData<A,B>::AddNear length<cap append (inlined by the X360). @0x822ED198/@0x822ED250.
        void AddNearRaceCar(u32 luRaceCarId);
        void AddNearTraffic(u32 luEntityId);

        // DWARF cpp:165 / :114: log a contact and fail the running near-miss chain.
        void AddContactedTraffic(u32 luEntityId);
        void AddContactedRaceCar(u32 luRaceCarId);

        // Named typedefs.
        typedef NearMissData<4, 8> TrafficNearMissData;
        typedef NearMissData<4, 7> RaceCarNearMissData;

        // ADDITIVE 2026-09-11, same rule as the ActiveRaceCar accessor blocks: the per-frame
        // driver, RaceCarEntityModule::UpdateNearMisses, reaches these six seats DIRECTLY off
        // the manager -- the four scalars at +0x00 / +0x04 / +0x26C / +0x26D, and the two
        // sub-object bases it hands to NearMissData<A,B>::AddCrashed as bare displacements of
        // the manager's own seat inside the module. Only SetSpeed is a console symbol (the
        // compiler inlined the rest at the call site), so these exist purely so that producer
        // names each seat instead of re-deriving an offset.
        void SetSpeed(f32 lfSpeed)                     { mfSpeed = lfSpeed; }
        // DecFIGS :57. ARTIST 0x822FF43C–0x822FF454 updates all three seats for a crash.
        void SetPlayerCrashing(bool lbCrashing)
        {
            mbCrashing = lbCrashing;
            if (lbCrashing)
            {
                mfNearMissTimeout = 0.0f;
                mbFailedNearMissChain = true;
            }
        }
        void SetNearMissTimeout(f32 lfTimeout)         { mfNearMissTimeout = lfTimeout; }
        void SetFailedNearMissChain(bool lbFailed)     { mbFailedNearMissChain = lbFailed; }
        TrafficNearMissData& GetTrafficNearMissData()  { return mTrafficNearMissData; }
        RaceCarNearMissData& GetRaceCarNearMissData()  { return mRaceCarNearMissData; }
        // DWARF :75, bodied in the .cpp beside its siblings.
        void AddCheckedTraffic(u32 luEntityId);
        // Inlined at ARTIST 822F6D68: manager+0x148 is the race-car tracker.
        void AddTakenDownRaceCar(u32 luEntityId) { mRaceCarNearMissData.AddTakenDown(luEntityId); }

    private:
        // Re-prime the chain timeout, bump the chain count, notify the boost manager and push a
        // single NearMiss chain event of the given category. @0x822F88B8. (luEntityId is carried
        // for the caller's symmetry but is not read by the X360 body.)
        void NearMissEvent(ENearMissType leNearMissType, u32 luEntityId,
                           GameEventQueue* lpEventQueue, BoostManager* lpBoostManager);

        f32                 mfSpeed;               // +0x00
        f32                 mfNearMissTimeout;     // +0x04
        s32                 miNearMissCount;       // +0x08
        TrafficNearMissData mTrafficNearMissData;  // +0x0C  (NearMissData<4,8>, size 0x13C)
        RaceCarNearMissData mRaceCarNearMissData;  // +0x148 (NearMissData<4,7>, size 0x124)
        bool                mbFailedNearMissChain; // +0x26C
        bool                mbCrashing;            // +0x26D
    };

// BrnWorld::NearMissManager::HasThereBeenARecentNearMiss @ 0x822CD2E8. Reconstructed from
// BURNOUT_X360_ARTIST.XEX. True iff either the traffic-vehicle near-miss list or the race-car
// near-miss list currently holds a remembered vehicle.
//
// The X360 body inlines the traffic side's query (reads mTrafficNearMissData.maRecentTrafficNearMisses' count
// word @ this+0x54, firing the CgsArray Construct/Clear assert, then tests count>0) and issues a
// real call to the race-car side (mRaceCarNearMissData @ this+0x148). Both collapse to the same
// public NearMissData<A,B>::HasThereBeenARecentNearMiss() query at source level; the compiler's
// choice to inline one and call the other is a codegen detail with no observable difference.
inline bool BrnWorld::NearMissManager::HasThereBeenARecentNearMiss() const
{
    // One `||` expression: ARTIST jumps straight to the `li 1` on the traffic side and
    // re-normalises the race-car call's bool (clrlwi/cmplwi/li/beq/li, 0x822CD344..58).
    return mTrafficNearMissData.HasThereBeenARecentNearMiss() ||
           mRaceCarNearMissData.HasThereBeenARecentNearMiss();
}
}
