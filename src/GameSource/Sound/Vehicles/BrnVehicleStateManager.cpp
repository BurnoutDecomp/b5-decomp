#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include "GameSource/Sound/Vehicles/BrnVehicleStateManager.h"
#include "GameSource/Sound/BrnDebugComponent.h"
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
namespace {

// The AI engine-voice assignment table the X360 indexes as byte_82FFB838[index]
// (lbzx r3, r11, r31). It lives in the writable data segment (0x82FFxxxx), i.e. it
// is RUNTIME-POPULATED per-car state that other VehicleStateManager paths fill --
// NOT a static const lookup. Its contents are therefore NOT a fact recoverable
// from this getter, and are modelled as zero-initialised storage (the honest
// default state the read observes before any assignment write). One byte per
// active race-car slot.
static s32 giFallbackChoice = 0;
}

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
    CGS_ASSERT_AT(std::strlen(lpcEngineName) < 13,
               "static_cast<int32_t>(strlen(lpcEngineName)) < KI_CGSID_STRING_LEN", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 428);

    const u64 luName = static_cast<u32>(CgsResource::ID::HashString(
        reinterpret_cast<const u8*>(lpcEngineName)));
    for (u32 luIndex = 0; luIndex < muAddedRegistryCount; ++luIndex)
    {
        if (maAddedRegistryIDs[luIndex] == luName)
            return;
    }

    CGS_ASSERT_AT(muAddedRegistryCount < 128, "muAddedRegistryCount < KU_MAXIMUM_ADDED_REGISTRIES", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 441);
    if (muAddedRegistryCount >= 128)
        return;
    maAddedRegistryIDs[muAddedRegistryCount++] = luName;

    char lacRegistry[64];
    char lacBundle[64];
    CgsCore::SPrintf(lacRegistry, sizeof(lacRegistry), "%sRegistry", lpcEngineName);
    const char* lpcBundle = 0;
    if (lbUseFilePath)
    {
        CgsCore::SPrintf(lacBundle, sizeof(lacBundle), "Engines\\%08x.bundle",
                      static_cast<u32>(luName));
        lpcBundle = lacBundle;
    }

    CgsResource::ResourceHandle* lpHandle =
        GetResourceRegistrar().GetResource(lpcBundle, lacRegistry);
    if (!lpHandle && !lbUseFilePath)
    {
        // ARTIST's resource-only request is resolved against the already-loaded
        // engine bundle.  The native host registrar keeps the bundle hash in its
        // lookup key, so repeat the same lookup with that materialized path.
        CgsCore::SPrintf(lacBundle, sizeof(lacBundle), "Engines\\%08x.bundle",
                      static_cast<u32>(luName));
        lpHandle = GetResourceRegistrar().GetResource(lacBundle, lacRegistry);
    }
    // [DIAG] NOT IN THE X360 BINARY -- BRN_ENGINE_DIAG. A null handle here is an
    // engine/exhaust playback registry that never reached the registrar, i.e. the
    // voices fall back to whatever registry is already loaded.

    CGS_ASSERT(lpHandle != 0, "lpResourceHandle");
    if (!lpHandle)
        return;

    CgsResource::ResourcePtr<CgsSound::Playback::Registry> lRegistry(*lpHandle);
    static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetPlaybackModule().AddRegistry(*lRegistry, 1);
}

u8 VehicleStateManager::GenerateAIEngineAssignment(
    const BrnResource::VehicleListEntry* lpVehicleEntry, u32 luVehicleIndex)
{
    // ARTIST rodata @ 0x820AA48C: the two fallback choices for each authored
    // primary exhaust index (1..5).  Index zero is invalid/unassigned.
    static const u8 KAAU8_FALLBACKS[5][2] = {
        { 4, 2 }, { 3, 4 }, { 2, 4 }, { 1, 2 }, { 0, 0 }
    };
    const u8 luPrimary = lpVehicleEntry->GetAIExhaustIndex();
    if (luPrimary == 0)
        return 1;

    CGS_ASSERT_AT(luPrimary < 6,
               "laiAttempts[0] > E_INVALID && laiAttempts[0] < E_MAX_CAR_INDECIES", CGS_ARTIST_BRNVEHICLESTATEMANAGER_FILE, 349);
    if (luPrimary >= 6)
        return 1;

    const u8 lauAttempts[3] = {
        luPrimary,
        KAAU8_FALLBACKS[luPrimary - 1][0],
        KAAU8_FALLBACKS[luPrimary - 1][1]
    };

    for (s32 liAttempt = 0; liAttempt < 3; ++liAttempt)
    {
        const u8 luCandidate = lauAttempts[liAttempt];
        if (luCandidate == 0)
            return lauAttempts[0];

        bool lbInUse = false;
        for (u32 luCar = 0; luCar < KI_ACTIVE_RACE_CAR_COUNT; ++luCar)
        {
            if (luCar != luVehicleIndex && msaAIEngineAssignement[luCar] == luCandidate)
            {
                lbInUse = true;
                break;
            }
        }
        if (!lbInUse)
            return luCandidate;
    }

    for (s32 liAttempt = 0; liAttempt < 3; ++liAttempt)
    {
        giFallbackChoice = (giFallbackChoice + 1) % 3;
        if (lauAttempts[giFallbackChoice] != 0)
            return lauAttempts[giFallbackChoice];
    }
    return lauAttempts[0];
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
    msaAIEngineAssignement[luUserId] = GenerateAIEngineAssignment(lpVehicleEntry, static_cast<u32>(luUserId));   // :144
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

void VehicleStateManager::OnAssetLoaded(CgsID lAssetId, u32 luUserId, bool lbIsPlayer)
{
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "invalid index");
    CGS_ASSERT(!mLoadedEntries.IsBitSet(luUserId),
               "Loading a vehicle asset twice");

    mLoadedEntries.SetBit(luUserId);
    maLoadedAssets[luUserId] = lAssetId;
    if (lbIsPlayer)
        mLoadedIsPlayer.SetBit(luUserId);

    if (mAddedEntries.IsBitSet(luUserId) && mDesiredAssetIDs[luUserId] == lAssetId)
    {
        BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent lEvent;
        lEvent.meMessageType = BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent::E_DATA_IS_LOADED;
        lEvent.mpVehicleListEntry = 0;
        lEvent.mAssetID = lAssetId;
        lEvent.miActiveRaceCarIndex = static_cast<u8>(luUserId);
        lEvent.mbIsPlayer = mLoadedIsPlayer.IsBitSet(luUserId);
        static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
            ->GetPreUpdateOutput().GetCarDataLoadedQueue().AddEvent(lEvent);
        if (KI_PRINT_CAR_LOADING_STATES)
        {
            // ARTIST826B1ABC prints r6 (the player flag), despite its u64 formatter.
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: OnAssetLoaded  Car idx:" << static_cast<s32>(luUserId)
                << " " << static_cast<u64>(lbIsPlayer) << "\n";
            const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrVehicles = static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
                ->GetBrnInputStructure()->GetVehicleInterface();
            BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
                << "] AUDIO LOAD: Player Car index is :"
                << static_cast<s32>(lrVehicles.GetPlayerActiveRaceCarIndex()) << "\n";
        }
    }
    else if (KI_PRINT_CAR_LOADING_STATES)
    {
        BrnSound::Debug::DebugComponent::mLogCombined
            << "(RaceCarAudioStreamer) Completed load of asset for racecar: "
            << static_cast<s32>(luUserId)
            << (!mAddedEntries.IsBitSet(luUserId) ? ", but racecar is no longer added\n"
                                          : ", but desired resource has changed\n");
    }
}

void VehicleStateManager::OnAssetUnloaded(CgsID lAssetId, u32 luUserId)
{
    // ARTIST826B1250..1388 runs these messages before clearing the attached entry.
    if (KI_PRINT_CAR_LOADING_STATES)
    {
        BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime()
            << "] AUDIO LOAD: OnAssetUnloaded Car idx" << static_cast<s32>(luUserId) << "\n";
        const BrnSound::Module::Io::RootInputBuffer::VehicleInterface& lrVehicles = static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
            ->GetBrnInputStructure()->GetVehicleInterface();
        BrnSound::Debug::DebugComponent::mLogCombined << "***[" << GetCurTime();
        if (lrVehicles.IsPlayerCarActive())
            BrnSound::Debug::DebugComponent::mLogCombined << "] AUDIO LOAD: Player Car index is :"
                << static_cast<s32>(lrVehicles.GetPlayerActiveRaceCarIndex()) << "\n";
        else
            BrnSound::Debug::DebugComponent::mLogCombined << "] AUDIO LOAD: Player is Inactive \n";
    }
    CGS_ASSERT(luUserId < KI_ACTIVE_RACE_CAR_COUNT, "invalid index");
    BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent lEvent;
    lEvent.meMessageType = BrnWorld::RaceCarEntityModuleIO::AudioCarDataLoadedEvent::E_DATA_IS_UNLOADED;
    lEvent.mpVehicleListEntry = 0;
    lEvent.mAssetID = lAssetId;
    lEvent.miActiveRaceCarIndex = static_cast<u8>(luUserId);
    lEvent.mbIsPlayer = mLoadedIsPlayer.IsBitSet(luUserId);

    maLoadedAssets[luUserId] = 0;
    mLoadedEntries.UnSetBit(luUserId);
    mLoadedIsPlayer.UnSetBit(luUserId);

    static_cast<BrnSound::Module::SoundLogicModule*>(GetLogicModule())
        ->GetPreUpdateOutput().GetCarDataLoadedQueue().AddEvent(lEvent);
}
} // namespace Vehicles
} // namespace BrnSound
