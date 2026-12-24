#include "GameSource/World/CrashModule/BrnCrashModule.h"
#include "GameSource/World/CrashModule/SharedIO/BrnCrashModuleIO.h"
#include "GameSource/World/BrnEntityTypes.h"   // E_ENTITYTYPE_*
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // BrnCrashModule.cpp assert lines
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId (ClearUpRecycledTraffic)
#include <cstdlib>
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/CrashModule/BrnCrashModule.cpp"
namespace BrnWorld
{
    // DWARF BrnCrashModule.cpp:30..:32.
    const f32 KF_STANDARD_CRASH_REMAIN_SECONDS    = 3.5f;     // 0x820CA59C
    const f32 KF_CHECK_CRASH_REMAIN_SECONDS       = 8.0f;     // 0x820CA5A0
    const f32 KF_SPONTANEOUS_CRASH_REMAIN_SECONDS = 8.0f;     // 0x820CA5A4

    // ARTIST827C6BB0, DWARF const search. First matching record wins.
    u32 CrashModule::FindCrashForTrafficVehicle(u32 luVehicleIndex) const
    {
        for (u32 i = 0; i < mTrafficCrashes.GetLength(); ++i)
            if (mTrafficCrashes.GetItem(i).GetVehicleIndex() == luVehicleIndex)
                return i;
        return KU_INVALID_CRASH;
    }

    // ARTIST827CD098: r4 is a full VolumeInstanceId, r5 the crasher EntityId, r6 the type.
    void CrashModule::AddCrashingTrafficVehicle(CgsSceneManager::VolumeInstanceId lVictimVolumeID,
                                                CgsSceneManager::EntityId lCauserEntityID,
                                                BrnPhysics::Vehicle::eCrashTrafficType leCrashTrafficType)
    {
        bool lbCauserIsTraffic = false;
        s32  liOwner           = -1;
        u32  luVehicleIndex    = lVictimVolumeID.GetEntityIDEntityIndex();

        CGS_ASSERT_STREAM_AT(lVictimVolumeID.GetEntityId() != lCauserEntityID,
            "Traffic vehicle " << luVehicleIndex << " was crashed by itself: vic=" << CgsDev::E_PRINTMODE_HEX
                               << static_cast<u64>(lVictimVolumeID) << ", perp=" << static_cast<u32>(lCauserEntityID), CGS_ARTIST_FILE, 1540);
        CGS_ASSERT_AT(!mCrashingTraffic.IsBitSet(luVehicleIndex) || mCrashingNetworkTraffic.IsBitSet(luVehicleIndex),
            "!mCrashingTraffic.IsBitSet( luVehicleIndex ) || mCrashingNetworkTraffic.IsBitSet( luVehicleIndex )", CGS_ARTIST_FILE, 1543);

        if (maiSlammedTrafficOwners[luVehicleIndex] != -1)
        {
            liOwner = maiSlammedTrafficOwners[luVehicleIndex];
            CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "Got bonkers crash owner for traffic " << luVehicleIndex << " changing from slammed to crashed: " << liOwner, CGS_ARTIST_FILE, 1549);
            lCauserEntityID.Set(E_ENTITYTYPE_RACECAR, liOwner, 0);
            maiSlammedTrafficOwners[luVehicleIndex] = -1;
        }

        CGS_ASSERT_STREAM_AT(lCauserEntityID.GetOwner() == E_ENTITYTYPE_RACECAR || lCauserEntityID.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE ||
                             lCauserEntityID.GetOwner() == E_ENTITYTYPE_WORLD,
            "Traffic vehicle " << luVehicleIndex << " crashed by something weird: entity id: " << CgsDev::E_PRINTMODE_HEXONCE
                               << static_cast<u32>(lCauserEntityID) << "\n", CGS_ARTIST_FILE, 1563);

        if (mCrashingNetworkTraffic.IsBitSet(luVehicleIndex))
        {
            return;
        }

        if (lCauserEntityID.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE)
        {
            lbCauserIsTraffic = true;
        }

        if (lbCauserIsTraffic && maiSlammedTrafficOwners[lCauserEntityID.GetEntityIndex()] != -1)
        {
            liOwner = maiSlammedTrafficOwners[lCauserEntityID.GetEntityIndex()];
            CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "Got bonkers crash owner for traffic " << luVehicleIndex << " by slammed traffic " << lCauserEntityID.GetEntityIndex()
                                                       << ": " << liOwner, CGS_ARTIST_FILE, 1585);
            lCauserEntityID.Set(E_ENTITYTYPE_RACECAR, liOwner, 0);
            lbCauserIsTraffic = false;
        }

        if (lbCauserIsTraffic && !mCrashingTraffic.IsBitSet(lCauserEntityID.GetEntityIndex()))
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "TRAF_WARN: The traffic and crash modules seem to be out of sync - vehicle " << luVehicleIndex
                                           << " was crashed by vehicle " << lCauserEntityID.GetEntityIndex() << ", which isn't crashing or slammed\n";
            }
            liOwner = meLocalActiveRaceCarIndex;
            CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "Got bonkers crash owner for traffic " << luVehicleIndex << " by out-of-sync player " << lCauserEntityID.GetEntityIndex()
                                                       << ": " << liOwner, CGS_ARTIST_FILE, 1599);
            lCauserEntityID.Set(E_ENTITYTYPE_RACECAR, liOwner, 0);
        }

        if (lCauserEntityID.GetOwner() == E_ENTITYTYPE_WORLD)
        {
            lCauserEntityID.Set(E_ENTITYTYPE_RACECAR, meLocalActiveRaceCarIndex, 0);
        }

        if (lCauserEntityID.GetOwner() == E_ENTITYTYPE_RACECAR)
        {
            liOwner = lCauserEntityID.GetEntityIndex();
            CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "Got bonkers crash owner for traffic " << luVehicleIndex << " by racecar " << lCauserEntityID.GetEntityIndex()
                                                       << ": " << liOwner, CGS_ARTIST_FILE, 1620);
        }
        else if (lCauserEntityID.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE)
        {
            u32 luCauserCrash = FindCrashForTrafficVehicle(lCauserEntityID.GetEntityIndex());
            if (luCauserCrash != KU_INVALID_CRASH)
            {
                liOwner = mTrafficCrashes[luCauserCrash].GetOwner();
                CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                    "Got bonkers crash owner for traffic " << luVehicleIndex << " by traffic " << lCauserEntityID.GetEntityIndex()
                                                           << ": " << liOwner, CGS_ARTIST_FILE, 1631);
            }
        }

        CGS_ASSERT_STREAM_AT(liOwner >= 0, "Failed to find owner for crashing traffic vehicle " << luVehicleIndex, CGS_ARTIST_FILE, 1635);

        bool lbUnconfirmedNetwork = false;
        if (mbIsOnlineGameMode && liOwner != meLocalActiveRaceCarIndex)
        {
            lbUnconfirmedNetwork = true;
        }

        f32 lfDurationForNewCrash;
        switch (leCrashTrafficType)
        {
        case BrnPhysics::Vehicle::eCrashTrafficType_Standard:
            lfDurationForNewCrash = KF_STANDARD_CRASH_REMAIN_SECONDS;
            break;
        case BrnPhysics::Vehicle::eCrashTrafficType_Checked:
            lfDurationForNewCrash = KF_CHECK_CRASH_REMAIN_SECONDS;
            break;
        case BrnPhysics::Vehicle::eCrashTrafficType_Spontaneous:
            lfDurationForNewCrash = KF_SPONTANEOUS_CRASH_REMAIN_SECONDS;
            break;
        default:
            CGS_FAIL_STREAM_AT("Bad crash traffic type: " << leCrashTrafficType, CGS_ARTIST_FILE, 1660);
            lfDurationForNewCrash = -1.0f;
        }

        CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "Ended up without a crash owner for traffic " << luVehicleIndex, CGS_ARTIST_FILE, 1665);

        TrafficCrash* lpTrafficCrash = mTrafficCrashes.Grow();
        lpTrafficCrash->Construct(liOwner, luVehicleIndex, lfDurationForNewCrash, lbUnconfirmedNetwork);
        mCrashingTraffic.SetBit(luVehicleIndex);
        maCrashingTrafficForPlayers[liOwner].Insert(luVehicleIndex);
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
        const CrashIO::InputBuffer_PostPhysics::VehicleManagerOutputInterface*              lpVehicleManagerOutputInterface;
        const BrnPhysics::Vehicle::VehicleManagerOutputInterface::TrafficSlammedEventQueue* lpSlammedTrafficEvents;
        s32                                                                                 liEvent;

        CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 959);
        lpVehicleManagerOutputInterface = lpInput->GetVehicleManagerOutputInterface();
        CGS_ASSERT_AT(lpVehicleManagerOutputInterface, "lpVehicleManagerOutputInterface", CGS_ARTIST_FILE, 962);
        lpSlammedTrafficEvents = lpInput->GetVehicleManagerOutputInterface()->GetSlammedTrafficEventQueue();
        CGS_ASSERT_AT(lpSlammedTrafficEvents, "lpSlammedTrafficEvents", CGS_ARTIST_FILE, 965);

        for (liEvent = 0; liEvent < lpSlammedTrafficEvents->GetLength(); ++liEvent)
        {
            CgsSceneManager::EntityId lTrafficId           = lpSlammedTrafficEvents->GetEvent(liEvent).mTrafficId;
            CgsSceneManager::EntityId lEntityThatSlammedIt = lpSlammedTrafficEvents->GetEvent(liEvent).mEntityThatSlammedIt;
            CGS_ASSERT_STREAM_AT(lTrafficId.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE,
                "Slammed traffic event not referring to traffic - entity id was " << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTrafficId), CGS_ARTIST_FILE, 973);

            u32 luVehicle = lTrafficId.GetEntityIndex();
            CGS_ASSERT_STREAM_AT(luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC,
                "Slammed traffic event referring to invalid traffic vehicle - entity id was " << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTrafficId), CGS_ARTIST_FILE, 976);

            if (!mCrashingTraffic.IsBitSet(luVehicle))
            {
                s32 liOwner = meLocalActiveRaceCarIndex;
                if (lEntityThatSlammedIt.GetOwner() == E_ENTITYTYPE_TRAFFIC_VEHICLE)
                {
                    if (maiSlammedTrafficOwners[lEntityThatSlammedIt.GetEntityIndex()] != -1)
                    {
                        liOwner = maiSlammedTrafficOwners[lEntityThatSlammedIt.GetEntityIndex()];
                        CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                            "Got bonkers slam owner for traffic " << luVehicle << " by slammed traffic " << lEntityThatSlammedIt.GetEntityIndex()
                                                                  << ": " << liOwner, CGS_ARTIST_FILE, 993);
                    }
                    else if (mCrashingTraffic.IsBitSet(lEntityThatSlammedIt.GetEntityIndex()))
                    {
                        u32 luCauserCrash = FindCrashForTrafficVehicle(lEntityThatSlammedIt.GetEntityIndex());
                        if (luCauserCrash != KU_INVALID_CRASH)
                        {
                            liOwner = mTrafficCrashes[luCauserCrash].GetOwner();
                            CGS_ASSERT_STREAM_AT(liOwner >= 0 && liOwner < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                                "Got bonkers slam owner for traffic " << luVehicle << " by traffic " << lEntityThatSlammedIt.GetEntityIndex()
                                                                      << ": " << liOwner, CGS_ARTIST_FILE, 1002);
                        }
                    }
                }
                else
                {
                    liOwner = lEntityThatSlammedIt.GetEntityIndex();
                    CGS_ASSERT_STREAM_AT(lEntityThatSlammedIt.GetOwner() == E_ENTITYTYPE_RACECAR,
                        "Traffic vehicle got slammed by weird entity type " << lEntityThatSlammedIt.GetOwner(), CGS_ARTIST_FILE, 1009);
                }

                maiSlammedTrafficOwners[luVehicle] = liOwner;
            }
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

        const CrashIO::TrafficInputInterface::RemoveCrashedTrafficEventQueue* lpCleanedUpTrafficQueue =
            lpInput->GetTrafficInputInterface()->GetRemoveCrashedTrafficEventQueue();
        s32 liEvent;
        for (liEvent = 0; liEvent < lpCleanedUpTrafficQueue->GetLength(); ++liEvent)
        {
            u32 luVehicle = lpCleanedUpTrafficQueue->GetEvent(liEvent).muVehicleId;
            CGS_ASSERT_AT(luVehicle < 600, "luVehicle < BrnTraffic::KU_MAX_TOTAL_TRAFFIC", CGS_ARTIST_FILE, 1302);

            u32 luTrafficCrash = FindCrashForTrafficVehicle(luVehicle);
            if (luTrafficCrash == KU_INVALID_CRASH)
            {
                OnTrafficCarRemovedFromCrash(luVehicle, E_ACTIVE_RACE_CAR_INDEX_INVALID);
            }
            else
            {
                EActiveRaceCarIndex leOwner = mTrafficCrashes[luTrafficCrash].GetOwner();
                mTrafficCrashes.EraseFast(luTrafficCrash);
                OnTrafficCarRemovedFromCrash(luVehicle, leOwner);
            }
        }

        const CrashIO::TrafficInputInterface::TrafficVehicleBits* lpPhysicalBits =
            lpInput->GetTrafficInputInterface()->GetPhysicalBits();
        CGS_ASSERT_AT(lpPhysicalBits, "lpPhysicalBits", CGS_ARTIST_FILE, 1327);

        u32 luTrafficCrash;
        for (luTrafficCrash = 0; luTrafficCrash < mTrafficCrashes.GetLength(); ++luTrafficCrash)
        {
            u32 luVehicle = mTrafficCrashes[luTrafficCrash].GetVehicleIndex();
            if (!lpPhysicalBits->IsBitSet(luVehicle))
            {
                EActiveRaceCarIndex leOwner = mTrafficCrashes[luTrafficCrash].GetOwner();
                mTrafficCrashes.EraseFast(luTrafficCrash);
                --luTrafficCrash;
                OnTrafficCarRemovedFromCrash(luVehicle, leOwner);
            }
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
