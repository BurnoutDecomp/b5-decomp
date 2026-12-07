#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/BrnDebugComponent.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"   // EngineControl::GenerateEngineRegistryResourceName / GenerateEngineBundlePath
#include "GameSource/Sound/Vehicles/BrnVehicleState.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (index-range tripwire)
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "GameSource/Sound/Module/LogicModule/BrnSoundLogicModule.h"
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"
#include <cstdio>
#include <cstring>
#define CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Vehicles/BrnVehicleStateManager.cpp"
// =============================================================================
// BrnSound::Vehicles::VehicleStateManager -- out-of-line body for the single
// ledger function owned by this TU:
//   GetAIEngineAssignment  @ 0x82682050
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
// DWARF BrnVehicleStateManager.cpp:51 / :62 (file scope, no `extern` in the dump: internal linkage). ARTIST .rdata 0x820AA48C holds
// {4,2}, {3,4}, {2,4}, {1,2}, {0,0}: each primary engine's two fallback picks.
enum eCarIndecies
{
    E_INVALID = 0,
    E_CAR_0 = 1,
    E_CAR_1 = 2,
    E_CAR_2 = 3,
    E_CAR_3 = 4,
    E_CAR_4 = 5,
    E_MAX_CAR_INDECIES = 6
};

static const eCarIndecies KA_CAR_MAPPINGS[5][2] =
{
    { E_CAR_3, E_CAR_1 },
    { E_CAR_2, E_CAR_3 },
    { E_CAR_1, E_CAR_3 },
    { E_CAR_0, E_CAR_1 },
    { E_INVALID, E_INVALID }
};

// DWARF BrnVehicleStateManager.cpp:35..:46.
CgsID VehicleStateManager::maAddedRegistryIDs[VehicleStateManager::KU_MAXIMUM_ADDED_REGISTRIES];
CgsID VehicleStateManager::mDesiredAssetIDs[VehicleStateManager::KI_ACTIVE_RACE_CAR_COUNT];
CgsID VehicleStateManager::maLoadedAssets[VehicleStateManager::KI_ACTIVE_RACE_CAR_COUNT];
const BrnResource::VehicleListEntry*
    VehicleStateManager::mDesiredVehicleEntries[VehicleStateManager::KI_ACTIVE_RACE_CAR_COUNT];
CgsContainers::BitArray<8u> VehicleStateManager::mAddedEntries;
CgsContainers::BitArray<8u> VehicleStateManager::mLoadedEntries;
CgsContainers::BitArray<8u> VehicleStateManager::mLoadedIsPlayer;
CgsContainers::BitArray<8u> VehicleStateManager::mDesiredIsPlayer;
u32 VehicleStateManager::muAddedRegistryCount;

// DWARF BrnVehicleStateManager.cpp:48; ARTIST .bss 0x82FFB838.
u8 VehicleStateManager::msaAIEngineAssignement[VehicleStateManager::KI_ACTIVE_RACE_CAR_COUNT] = { 0 };

// GetAIEngineAssignment (0x82682050) is defined in the header (DWARF h:141).

void VehicleStateManager::AddRegistry(const char* lpcEngineName, bool lbUseFilePath)
{
    char lacPath[64];                                  // DWARF :424
    char lacRegistryResourceName[64];                  // :425
    CGS_ASSERT_AT(static_cast<s32>(std::strlen(lpcEngineName)) < KI_CGSID_STRING_LEN,
               "static_cast<int32_t>(strlen(lpcEngineName)) < KI_CGSID_STRING_LEN", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 428);

    CgsID lRegistryID = CgsIDCompress(lpcEngineName);  // :429
    for (u32 luRegistryIDIndex = 0; luRegistryIDIndex < muAddedRegistryCount; ++luRegistryIDIndex)   // :426
    {
        if (maAddedRegistryIDs[luRegistryIDIndex] == lRegistryID)
            return;
    }

    CGS_ASSERT_AT(muAddedRegistryCount < KU_MAXIMUM_ADDED_REGISTRIES, "muAddedRegistryCount < KU_MAXIMUM_ADDED_REGISTRIES", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 441);
    maAddedRegistryIDs[muAddedRegistryCount++] = lRegistryID;

    BrnSound::Vehicles::Engines::EngineControl::GenerateEngineRegistryResourceName(lpcEngineName, lacRegistryResourceName);
    CgsResource::ResourceHandle lpRegistryResourceHandle;                         // :447
    if (lbUseFilePath)
    {
        BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath(lpcEngineName, lacPath);
        lpRegistryResourceHandle = GetAsset(lacPath, lacRegistryResourceName);
    }
    else
    {
        lpRegistryResourceHandle = GetAsset(0, lacRegistryResourceName);
    }

    CgsResource::ResourcePtr<CgsSound::Playback::Registry> lpRegistry(lpRegistryResourceHandle);   // :463
    GetBrnLogicModule()->GetPlaybackModule().AddRegistry(*lpRegistry, true);
}

u8 VehicleStateManager::GenerateAIEngineAssignment(
    const BrnResource::VehicleListEntry* lVehicleEntry, s32 liVehicleIndex)
{
    const int KI_NUMBER_OF_ATTEMPTS = 3;                                   // DWARF :337
    u8 laiAttempts[KI_NUMBER_OF_ATTEMPTS];                                 // :338
    laiAttempts[0] = lVehicleEntry->GetAIExhaustIndex();
    u8 luiBestFind = laiAttempts[0];                                       // :341
    if (laiAttempts[0] == E_INVALID)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "WARNING: Unassigned AI car.\n";
        return 1;
    }

    CGS_ASSERT_AT(laiAttempts[0] > E_INVALID && laiAttempts[0] < E_MAX_CAR_INDECIES,
               "laiAttempts[0] > E_INVALID && laiAttempts[0] < E_MAX_CAR_INDECIES", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 349);
    laiAttempts[1] = KA_CAR_MAPPINGS[laiAttempts[0] - 1][0];
    laiAttempts[2] = KA_CAR_MAPPINGS[laiAttempts[0] - 1][1];

    for (s32 liAttempt = 0; liAttempt < KI_NUMBER_OF_ATTEMPTS; ++liAttempt)   // :357
    {
        if (laiAttempts[liAttempt] == E_INVALID)
            return luiBestFind;

        luiBestFind = laiAttempts[liAttempt];
        bool lbFoundSomethingSimilar = false;                              // :366
        for (s32 lCount = 0; lCount < KI_ACTIVE_RACE_CAR_COUNT && !lbFoundSomethingSimilar; ++lCount)  // :368
        {
            if (lCount != liVehicleIndex && msaAIEngineAssignement[lCount] == luiBestFind)
                lbFoundSomethingSimilar = true;
        }
        if (!lbFoundSomethingSimilar)
            return luiBestFind;
    }

    static s32 siLastAttempt = 0;                                          // :387
    siLastAttempt = (siLastAttempt + 1) % KI_NUMBER_OF_ATTEMPTS;
    for (s32 liAttempt = 0; liAttempt < KI_NUMBER_OF_ATTEMPTS; ++liAttempt)   // :391
    {
        if (laiAttempts[siLastAttempt] != E_INVALID)
            return laiAttempts[siLastAttempt];
        siLastAttempt = (siLastAttempt + 1) % KI_NUMBER_OF_ATTEMPTS;
    }
    return laiAttempts[0];
}

bool VehicleStateManager::AddEntry(CgsID lAssetId,
                                   const BrnResource::VehicleListEntry* lpVehicleEntry,
                                   u64 luUserId, bool lbIsPlayer)
{
    CGS_ASSERT_AT(luUserId < KI_ACTIVE_RACE_CAR_COUNT,
               "luUserId >= 0 && luUserId < static_cast<uint64_t>(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 127);
    // The statement order is the PS3 line table's (BrnVehicleStateManager.cpp:130..:152) and ARTIST's asserts' order:
    // the added-entry bit first (its index assert precedes the stores), the two table stores, then the one
    // desired player (the mask is cleared before its bit is set), the engine assignment, and the unconditional
    // log line (no KI_PRINT_CAR_LOADING_STATES gate here, ARTIST 0x8269855C).
    mAddedEntries.SetBit(static_cast<u32>(luUserId));                                     // :130
    mDesiredAssetIDs[luUserId] = lAssetId;                                                // :131
    mDesiredVehicleEntries[luUserId] = lpVehicleEntry;                                    // :132
    if (lbIsPlayer)                                                                       // :134
    {
        mDesiredIsPlayer.UnSetAll();
        mDesiredIsPlayer.SetBit(static_cast<u32>(luUserId));                              // :137
    }
    msaAIEngineAssignement[luUserId] = GenerateAIEngineAssignment(lpVehicleEntry, static_cast<s32>(luUserId));   // :144
    if (lbIsPlayer)                                                                       // :146
        msaAIEngineAssignement[luUserId] = 0;                                             // :148
    BrnSound::Debug::DebugComponent::mLogCombined << "VehicleStateManager::AddEntry: " << luUserId << "\n";   // :152
    return true;
}

bool VehicleStateManager::RemoveEntry(CgsID lAssetId, u64 luUserId)
{
    CGS_ASSERT_AT(luUserId < KI_ACTIVE_RACE_CAR_COUNT,
               "luUserId >= 0 && luUserId < static_cast<uint64_t>(BrnWorld::KI_MAX_ACTIVE_RACE_CARS)", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 173);
    CGS_ASSERT_STREAM_AT(mDesiredAssetIDs[luUserId] == lAssetId,
               "Removing a different asset from a racecar from the one that was added, racecar=" << luUserId,
               CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 175);
    // ARTIST82698690..6E0 prints the static method's r4 (the user id).
    if (KI_PRINT_CAR_LOADING_STATES)
        BrnSound::Debug::DebugComponent::mLogCombined << "VehicleStateManager::RemoveEntry: "
            << luUserId << "\n";
    mAddedEntries.UnSetBit(static_cast<u32>(luUserId));
    mDesiredAssetIDs[luUserId] = 0;                                                       // :184
    mDesiredVehicleEntries[luUserId] = 0;                                                 // :185
    mDesiredIsPlayer.UnSetBit(static_cast<u32>(luUserId));
    msaAIEngineAssignement[luUserId] = 0;                                                 // :189
    return true;
}

const BrnResource::VehicleListEntry* VehicleStateManager::GetLoadedVehicleEntry(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mDesiredVehicleEntries[luUserId];
}

CgsID VehicleStateManager::GetLoadedAssetId(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mDesiredAssetIDs[luUserId];
}

bool VehicleStateManager::IsAttachedEntryPlayer(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mLoadedIsPlayer.IsBitSet(luUserId);
}

CgsID VehicleStateManager::GetAttachedAssetId(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return maLoadedAssets[luUserId];
}

bool VehicleStateManager::IsLoadedEntryPlayer(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mDesiredIsPlayer.IsBitSet(luUserId);
}

bool VehicleStateManager::IsEntryAdded(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mAddedEntries.IsBitSet(luUserId);
}

bool VehicleStateManager::IsDesiredEntryPlayer(u32 luUserId)
{
    return IsLoadedEntryPlayer(luUserId);
}

bool VehicleStateManager::IsAssetAttached(u32 luUserId)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "luUserId < KI_ACTIVE_RACE_CAR_COUNT");
    return mLoadedEntries.IsBitSet(luUserId);
}

// DWARF BrnVehicleStateManager.cpp:261..:320 (_compile/BrnSoundUnity.cpp:42715): the parameters are `CgsID lAssetID,
// int32_t liActiveRaceCar, bool lbIsPlayer` and the one local is `AudioCarDataLoadedEvent lAudioCarDataLoadedEvent`
// (:295). ARTIST has no index tripwire of its own here: the only asserts are the streamed "Loading a vehicle asset
// twice" (:264) and the inlined BitArray accessors'. Statement order from the PS3 line table (0x8D65F4).
void VehicleStateManager::OnAssetLoaded(CgsID lAssetID, s32 liActiveRaceCar, bool lbIsPlayer)
{
    CGS_ASSERT_STREAM_AT(!mLoadedEntries.IsBitSet(liActiveRaceCar),
                         "Loading a vehicle asset twice, racecar=" << liActiveRaceCar,
                         CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 264);

    mLoadedEntries.SetBit(liActiveRaceCar);
    maLoadedAssets[liActiveRaceCar] = lAssetID;
    if (lbIsPlayer)
        mLoadedIsPlayer.SetBit(liActiveRaceCar);

    // DWARF's call list for the body runs the two "(RaceCarAudioStreamer) Completed load" logs before the event is
    // built, so the early outs come first and the event path is the last arm.
    if (!mAddedEntries.IsBitSet(liActiveRaceCar))
    {
        if (KI_PRINT_CAR_LOADING_STATES)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "(RaceCarAudioStreamer) Completed load of asset for racecar: " << liActiveRaceCar
                << ", but racecar is no longer added\n";
        }
    }
    else if (mDesiredAssetIDs[liActiveRaceCar] != maLoadedAssets[liActiveRaceCar])
    {
        if (KI_PRINT_CAR_LOADING_STATES)
        {
            BrnSound::Debug::DebugComponent::mLogCombined
                << "(RaceCarAudioStreamer) Completed load of asset for racecar: " << liActiveRaceCar
                << ", but desired resource has changed\n";
        }
    }
    else
    {
        BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent lAudioCarDataLoadedEvent;
        lAudioCarDataLoadedEvent.Construct(
            static_cast<u8>(liActiveRaceCar), lAssetID,
            BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent::E_DATA_IS_LOADED,
            mLoadedIsPlayer.IsBitSet(liActiveRaceCar));
        GetBrnLogicModule()->GetPreUpdateOutput().GetCarDataLoadedQueue().AddEvent(lAudioCarDataLoadedEvent);
        if (KI_PRINT_CAR_LOADING_STATES)
        {
            // The 64-bit value after the car index is the asset id (PS3 0x8D65F4 prints lAssetID through the u64
            // formatter; ARTIST's `mr r4,r17` at 0x826B1ABC reads r17 after it was reloaded with lAssetID).
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: OnAssetLoaded  Car idx:" << liActiveRaceCar
                << " " << lAssetID << "\n";
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: Player Car index is :"
                << static_cast<s32>(GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface()
                                        .GetPlayerActiveRaceCarIndex())
                << "\n";
        }
    }
}

// DWARF :208..:246 (_compile/BrnSoundUnity.cpp:42660): `CgsID lAssetID, int32_t liActiveRaceCar`, local
// `AudioCarDataLoadedEvent lAudioCarDataLoadedEvent` (:232). The debug block comes first in the source (:210..:220)
// and ARTIST has no index tripwire; each log line takes its own GetBrnInputStructure() lookup (PS3 lines :214 / :216).
void VehicleStateManager::OnAssetUnloaded(CgsID lAssetID, s32 liActiveRaceCar)
{
    if (KI_PRINT_CAR_LOADING_STATES)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
            << "] AUDIO LOAD: OnAssetUnloaded Car idx" << liActiveRaceCar << "\n";
        // DWARF's call list for the body runs the inactive print first, then the index lookup: the else arm is the
        // active one (ARTIST 0x826B1318 branches over the inactive print).
        if (!GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface().IsPlayerCarActive())
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: Player is Inactive \n";
        else
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: Player Car index is :"
                << static_cast<s32>(GetBrnLogicModule()->GetBrnInputStructure()->GetVehicleInterface()
                                        .GetPlayerActiveRaceCarIndex())
                << "\n";
    }
    BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent lAudioCarDataLoadedEvent;
    lAudioCarDataLoadedEvent.Construct(
        static_cast<u8>(liActiveRaceCar), lAssetID,
        BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent::E_DATA_IS_UNLOADED,
        mLoadedIsPlayer.IsBitSet(liActiveRaceCar));

    mLoadedEntries.UnSetBit(liActiveRaceCar);
    maLoadedAssets[liActiveRaceCar] = 0;
    mLoadedIsPlayer.UnSetBit(liActiveRaceCar);

    GetBrnLogicModule()->GetPreUpdateOutput().GetCarDataLoadedQueue().AddEvent(lAudioCarDataLoadedEvent);
}
} // namespace Vehicles
} // namespace BrnSound
