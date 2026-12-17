#include "GameSource/World/CrashModule/BrnCrashModule.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleIO.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // BrnCrashModule.cpp assert lines
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId (ClearUpRecycledTraffic)
#include <cstdlib>
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/CrashModule/BrnCrashModule.cpp"
namespace BrnWorld
{
    // ARTIST827C6BB0, DWARF const search. First matching record wins.
    u32 CrashModule::FindCrashForTrafficVehicle(u32 luVehicleIndex) const
    {
        for (u32 i = 0; i < mTrafficCrashes.GetLength(); ++i)
            if (mTrafficCrashes.GetItem(i).GetVehicleIndex() == luVehicleIndex)
                return i;
        return KU_INVALID_CRASH;
    }

    // ARTIST827CD098: r4 is a full VolumeInstanceId, r5 the crasher EntityId, r6 the type.
    void CrashModule::AddCrashingTrafficVehicle(CgsSceneManager::VolumeInstanceId lVehicle,
                                                CgsSceneManager::EntityId lCrasher, BrnPhysics::Vehicle::eCrashTrafficType leType)
    {
        const u32 vehicle = lVehicle.GetEntityIDEntityIndex();
        CGS_ASSERT(static_cast<u32>(lVehicle.muId >> 32) != static_cast<u32>(lCrasher),
                   "Traffic vehicle was crashed by itself");
        CGS_ASSERT(vehicle < 600, "Index is out of range (max bits: 600)");
        CGS_ASSERT_AT(!mCrashingTraffic.IsBitSet(vehicle) || mCrashingNetworkTraffic.IsBitSet(vehicle),
                   "!mCrashingTraffic.IsBitSet( luVehicleIndex ) || mCrashingNetworkTraffic.IsBitSet( luVehicleIndex )", CGS_ARTIST_FILE, 1543);
        s32 owner = -1;
        if (maiSlammedTrafficOwners[vehicle] != -1)
        {
            owner = maiSlammedTrafficOwners[vehicle];
            CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers crash owner for traffic changing from slammed to crashed");
            CGS_ASSERT(static_cast<u32>(owner) < 0x4000, "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)");
            lCrasher = 0x01000000u | (static_cast<u32>(owner) << 10);
            maiSlammedTrafficOwners[vehicle] = -1;
        }
        u32 type = static_cast<u32>(lCrasher) >> 24;
        CGS_ASSERT(type == 0 || type == 1 || type == 2, "Traffic vehicle crashed by something weird: entity id");
        if (mCrashingNetworkTraffic.IsBitSet(vehicle))
            return;
        bool trafficCrasher = type == 2;
        if (trafficCrasher)
        {
            const u32 other = (static_cast<u32>(lCrasher) >> 10) & 0x3fffu;
            if (maiSlammedTrafficOwners[other] != -1)
            {
                owner = maiSlammedTrafficOwners[other];
                CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers crash owner for traffic by slammed traffic");
                CGS_ASSERT(static_cast<u32>(owner) < 0x4000, "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)");
                lCrasher = 0x01000000u | (static_cast<u32>(owner) << 10);
                trafficCrasher = false;
            }
        }
        if (trafficCrasher)
        {
            const u32 other = (static_cast<u32>(lCrasher) >> 10) & 0x3fffu;
            CGS_ASSERT(other < 600, "Index is out of range (max bits: 600)");
            if (!mCrashingTraffic.IsBitSet(other))
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) && CgsDev::Log::gpDebugPrint)
                    *CgsDev::Log::gpDebugPrint << "TRAF_WARN: The traffic and crash modules seem to be out of sync - vehicle "
                        << vehicle << " was crashed by vehicle " << other << ", which isn't crashing or slammed\n";
                owner = meLocalActiveRaceCarIndex;
                CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers crash owner for traffic by out-of-sync player");
                CGS_ASSERT(static_cast<u32>(owner) < 0x4000, "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)");
                lCrasher = 0x01000000u | (static_cast<u32>(owner) << 10);
            }
        }
        type = static_cast<u32>(lCrasher) >> 24;
        if (type == 0)
        {
            CGS_ASSERT(static_cast<u32>(meLocalActiveRaceCarIndex) < 0x4000, "luEntityIndex < (1U << KU_NUM_BITS_FOR_ENTITY_NUM)");
            lCrasher = 0x01000000u | (static_cast<u32>(meLocalActiveRaceCarIndex) << 10);
            type = 1;
        }
        if (type == 1)
        {
            owner = (static_cast<u32>(lCrasher) >> 10) & 0x3fff;
            CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers crash owner for traffic by racecar");
        }
        else if (type == 2)
        {
            const u32 index = FindCrashForTrafficVehicle((static_cast<u32>(lCrasher) >> 10) & 0x3fff);
            if (index != KU_INVALID_CRASH)
            {
                owner = mTrafficCrashes.GetItem(index).GetOwner();
                CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers crash owner for traffic by traffic");
            }
        }
        CGS_ASSERT(owner >= 0, "Failed to find owner for crashing traffic vehicle");
        f32 time = -1.0f;
        if (leType == 0) time = 3.5f;
        else if (static_cast<u32>(leType) <= 2) time = 8.0f;
        else CGS_FAIL("Bad crash traffic type");
        CGS_ASSERT(static_cast<u32>(owner) < 8, "Ended up without a crash owner for traffic");
        // 827CDAFC..827CDB1C: remote ownership in an online mode starts unconfirmed.
        const bool network = mbIsOnlineGameMode && owner != meLocalActiveRaceCarIndex;
        mTrafficCrashes.Grow()->Construct(owner, static_cast<u16>(vehicle), time, network);
        mCrashingTraffic.SetBit(vehicle);
        maCrashingTrafficForPlayers[owner].Insert(static_cast<u16>(vehicle));
    }

    // ARTIST827D0F80.
    void CrashModule::HandleNewCrashingTraffic(const CrashIO::InputBuffer_PostPhysics* lpInput)
    {
        // BrnCrashModule.cpp:1027 (li r5,0x403 at 0x827D0FA4).
        CGS_ASSERT_AT(lpInput, "lpInput != NULL", CGS_ARTIST_FILE, 1027);
        const CrashIO::TrafficInputInterface::AddCrashingTrafficEventQueue& events = lpInput->GetTrafficInputInterface()->GetAddCrashingTrafficEventQueue();
        for (s32 i = 0; i < events.GetLength(); ++i)
        {
            const CrashIO::AddCrashingTrafficEvent& event = events.GetEvent(i);
            AddCrashingTrafficVehicle(event.mVolumeInstanceId, event.mCrasherEntityId, event.meCrashTrafficType);
        }
    }

    // ARTIST827CB080: ownership follows a direct race car, a slammed car, or a crash chain.
    void CrashModule::ProcessSlammedTrafficEvents(const CrashIO::InputBuffer_PostPhysics* lpInput)
    {
        CGS_ASSERT(lpInput, "lpInput != NULL");
        const CrashIO::InputBuffer_PostPhysics::VehicleManagerOutputInterface* output = lpInput->GetVehicleManagerOutputInterface();
        CGS_ASSERT(output, "lpVehicleManagerOutputInterface != NULL");
        const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficSlammedEventQueue* events = output->GetSlammedTrafficEventQueue();
        CGS_ASSERT_AT(events, "lpSlammedTrafficEvents", CGS_ARTIST_FILE, 965);
        for (s32 i = 0; i < events->GetLength(); ++i)
        {
            const BrnPhysics::Vehicle::TrafficSlammedEvent& event = events->GetEvent(i);
            CGS_ASSERT((static_cast<u32>(event.mTrafficId) >> 24) == 2, "Slammed traffic event not referring to traffic");
            const u32 vehicle = (static_cast<u32>(event.mTrafficId) >> 10) & 0x3fff;
            CGS_ASSERT(vehicle < 600, "Slammed traffic event referring to invalid traffic vehicle");
            if (mCrashingTraffic.IsBitSet(vehicle)) continue;
            s32 owner = meLocalActiveRaceCarIndex;
            const u32 type = static_cast<u32>(event.mEntityThatSlammedIt) >> 24;
            const u32 other = (static_cast<u32>(event.mEntityThatSlammedIt) >> 10) & 0x3fff;
            if (type == 2)
            {
                if (maiSlammedTrafficOwners[other] != -1)
                {
                    owner = maiSlammedTrafficOwners[other];
                    CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers slam owner by slammed traffic");
                }
                else
                {
                    CGS_ASSERT(other < 600, "Index is out of range (max bits: 600)");
                    if (mCrashingTraffic.IsBitSet(other))
                    {
                        const u32 index = FindCrashForTrafficVehicle(other);
                        if (index != KU_INVALID_CRASH)
                        {
                            owner = mTrafficCrashes.GetItem(index).GetOwner();
                            CGS_ASSERT(static_cast<u32>(owner) < 8, "Got bonkers slam owner by traffic");
                        }
                    }
                }
            }
            else
            {
                owner = other;
                CGS_ASSERT(type == 1, "Traffic vehicle got slammed by weird entity type");
            }
            maiSlammedTrafficOwners[vehicle] = static_cast<s8>(owner);
        }
    }

    // ARTIST827BF3F0.
    void CrashModule::HandleRecoveredSlammedTraffic(const CrashIO::InputBuffer_PostPhysics* lpInput)
    {
        // BrnCrashModule.cpp:1260 / :1270 (li r5,0x4EC at 0x827BF41C, li r5,0x4F6 at 0x827BF478).
        CGS_ASSERT_AT(lpInput, "lpInput != NULL", CGS_ARTIST_FILE, 1260);
        const CrashIO::TrafficInputInterface::RemoveSlammedTrafficEventQueue* events = lpInput->GetTrafficInputInterface()->GetRemoveSlammedTrafficEventQueue();
        for (s32 i = 0; i < events->GetLength(); ++i)
        {
            const u32 vehicle = events->GetEvent(i).muVehicleId;
            CGS_ASSERT_AT(vehicle < 600, "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 1270);
            maiSlammedTrafficOwners[vehicle] = -1;
        }
    }

    // ARTIST827CCB58: explicit removals, then stale records whose physics body has gone.
    void CrashModule::HandleCleanedUpTrafficEvents(const CrashIO::InputBuffer_PostPhysics* lpInput)
    {
        CGS_ASSERT_AT(lpInput, "lpInput != NULL", CGS_ARTIST_FILE, 1291);
        // ARTIST calls GetTrafficInputInterface separately for the queue (0x827CCBA0) and the physical bits (0x827CCC6C).
        const CrashIO::TrafficInputInterface::RemoveCrashedTrafficEventQueue* lpCleanedUpTrafficQueue =
            lpInput->GetTrafficInputInterface()->GetRemoveCrashedTrafficEventQueue();   // DWARF :1294
        s32 liEvent;   // DWARF :1297
        for (liEvent = 0; liEvent < lpCleanedUpTrafficQueue->GetLength(); ++liEvent)
        {
            const u32 luVehicle = lpCleanedUpTrafficQueue->GetEvent(liEvent).muVehicleId;   // DWARF :1300
            CGS_ASSERT_AT(luVehicle < 600, "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 1302);
            const u32 luTrafficCrash = FindCrashForTrafficVehicle(luVehicle);   // DWARF :1305
            if (luTrafficCrash == KU_INVALID_CRASH)
                OnTrafficCarRemovedFromCrash(luVehicle, E_ACTIVE_RACE_CAR_INDEX_INVALID);   // ARTIST 0x827CCC08 li r5, -1
            else
            {
                const EActiveRaceCarIndex leOwner = mTrafficCrashes.GetItem(luTrafficCrash).GetOwner();   // DWARF :1319
                mTrafficCrashes.EraseFast(luTrafficCrash);
                OnTrafficCarRemovedFromCrash(luVehicle, leOwner);
            }
        }
        const CrashIO::TrafficInputInterface::TrafficVehicleBits* lpPhysicalBits =
            lpInput->GetTrafficInputInterface()->GetPhysicalBits();   // DWARF :1326
        CGS_ASSERT_AT(lpPhysicalBits, "lpPhysicalBits", CGS_ARTIST_FILE, 1327);
        u32 luTrafficCrash;   // DWARF :1328
        for (luTrafficCrash = 0; luTrafficCrash < mTrafficCrashes.GetLength();)
        {
            const u32 luVehicle = mTrafficCrashes.GetItem(luTrafficCrash).GetVehicleIndex();   // DWARF :1331
            if (!lpPhysicalBits->IsBitSet(luVehicle))
            {
                const EActiveRaceCarIndex leOwner = mTrafficCrashes.GetItem(luTrafficCrash).GetOwner();   // DWARF :1336
                mTrafficCrashes.EraseFast(luTrafficCrash);
                OnTrafficCarRemovedFromCrash(luVehicle, leOwner);
            }
            else
                ++luTrafficCrash;
        }
    }

    // ARTIST827CE608 ignores the output argument (DWARF retains it).
    void CrashModule::ClearUpRecycledTraffic(CrashIO::OutputBuffer_PreScene* /*lpOutput*/)
    {
        // DWARF (_compile/BrnWorldUnity.cpp) locals: liEvent :1886, luTrafficCrash :1891,
        // luVehicle :1892, lRemovedVehicleEntityId :1893, lTrafficRemovedEvent :1896, leOwner :1918.
        for (s32 liEvent = 0; liEvent < mRecycledTrafficQueue.GetLength(); ++liEvent)
        {
            u32      luTrafficCrash;
            u32      luVehicle;
            // DWARF types this local (and TrafficRemovedEvent::mRemovedVehicleEntityId) as the scene
            // manager's EntityId; its GetOwner/GetEntityIndex give ARTIST's copy + srwi/rlwinm
            // (0x827CE64C..0x827CE658). The tree's event still carries the BrnCommonTypes.h word
            // placeholder, hence the .muValue below.
            CgsSceneManager::EntityId lRemovedVehicleEntityId;

            const BrnPhysics::Vehicle::TrafficRemovedEvent& lTrafficRemovedEvent = mRecycledTrafficQueue.GetEvent(liEvent);
            lRemovedVehicleEntityId = static_cast<u32>(lTrafficRemovedEvent.mRemovedVehicleEntityId);
            luVehicle = lRemovedVehicleEntityId.GetEntityIndex();
            CGS_ASSERT_AT(lRemovedVehicleEntityId.GetOwner() == 2, "lRemovedVehicleEntityId.GetOwner() == BrnWorld::E_ENTITYTYPE_TRAFFIC_VEHICLE", CGS_ARTIST_FILE, 1902);
            luTrafficCrash = FindCrashForTrafficVehicle(luVehicle);
            if (luTrafficCrash != KU_INVALID_CRASH)
            {
                const EActiveRaceCarIndex leOwner = mTrafficCrashes[luTrafficCrash].GetOwner();
                mTrafficCrashes.EraseFast(luTrafficCrash);
                OnTrafficCarRemovedFromCrash(luVehicle, leOwner);
            }
        }
    }
}

#undef CGS_ARTIST_FILE
