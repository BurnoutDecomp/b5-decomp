#ifndef BRN_SOUND_VEHICLES_VEHICLE_STATE_MANAGER_H
#define BRN_SOUND_VEHICLES_VEHICLE_STATE_MANAGER_H

#include "types.hpp"
#include "GameSource/Sound/Module/LogicModule/BrnStateManager.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // CgsContainers::BitArray<8u> (the entry masks)

#define BRN_VEHICLESTATEMANAGER_H_FILE "..\\..\\..\\GameSource\\Sound/Vehicles/BrnVehicleStateManager.h"

namespace BrnResource { struct VehicleListEntry; }

// =============================================================================
// BrnSound::Vehicles::VehicleStateManager
//   GameSource/Sound/Vehicles/BrnVehicleStateManager.h (assert-cited home) +
//   GameSource/Sound/Vehicles/BrnVehicleStateManager.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// VehicleStateManager owns the per-active-race-car sound state. AI cars are
// assigned to a fixed bank of engine-sound "voices"; GetAIEngineAssignment maps an
// active-race-car index (0..7) to its engine-voice slot through a static lookup
// table. The result is consumed by the engine effect attach path
// (BrnSound::Vehicles::Engines::DualGinsuEffect::Attach).
//
// This TU bodies exactly ONE ledger function:
//   GetAIEngineAssignment  @ 0x82682050  (BrnVehicleStateManager.h:143 assert site)
// =============================================================================

namespace BrnSound
{
namespace Vehicles
{
class VehicleStateManager : public BrnSound::Logic::BrnStateManager
{
public:

// BrnVehicleStateManager.h (assert-cited region). Number of active race-car slots;
// the asm bounds-checks the index against this (cmpwi r31, 8 ; the assert text is
// "liVehicleIndex >= 0 && liVehicleIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT").
    static const s32 KI_ACTIVE_RACE_CAR_COUNT = 8;

    // DWARF BrnVehicleStateManager.h:62 and the class's file-scope statics (BrnVehicleStateManager.cpp:35..:46,
    // external linkage in the dump): the module-wide tables of the cars' sound state. ARTIST .bss
    // 0x82FFB350 mDesiredVehicleEntries, 0x82FFB370 mAddedEntries, 0x82FFB378 mLoadedIsPlayer, 0x82FFB380
    // mDesiredAssetIDs, 0x82FFB3C0 mDesiredIsPlayer, 0x82FFB3C8 maLoadedAssets, 0x82FFB408 mLoadedEntries.
    static const u32 KU_MAXIMUM_ADDED_REGISTRIES = 128;
    static CgsID maAddedRegistryIDs[KU_MAXIMUM_ADDED_REGISTRIES];            // cpp:35
    static CgsID mDesiredAssetIDs[KI_ACTIVE_RACE_CAR_COUNT];                 // cpp:36
    static CgsID maLoadedAssets[KI_ACTIVE_RACE_CAR_COUNT];                   // cpp:37
    static const BrnResource::VehicleListEntry* mDesiredVehicleEntries[KI_ACTIVE_RACE_CAR_COUNT];   // cpp:38
    static CgsContainers::BitArray<8u> mAddedEntries;                        // cpp:40
    static CgsContainers::BitArray<8u> mLoadedEntries;                       // cpp:41
    static CgsContainers::BitArray<8u> mLoadedIsPlayer;                      // cpp:43
    static CgsContainers::BitArray<8u> mDesiredIsPlayer;                     // cpp:44
    static u32 muAddedRegistryCount;                                         // cpp:46

    // @ 0x82683D50 (console StateManager vtable slot 10, +40):
    //     return a2 == 1 && *(this+20) == 2 || *(this+20) == a2;
    // The AI vehicle manager (meMapState 2) treats the PLAYER registrations (state 1
    // descriptors: PlayerVehicleState, PhysicsControl, DualGinsuExhaustEffect, ...) as
    // aliases of its own, so CreateState / CreateEffectObject / CreateEffectControl
    // fall back to the player family wherever no AI-specific class (0x2xxxx) exists.
    // For the player manager (meMapState 1) this is the base compare.
    virtual bool IsStateAlias(s32 liState) override
    {
        // ARTIST 0x82683D50: the alias arm returns at once (`li r3,1; blr`), then the plain compare (subf/cntlzw).
        if (liState == 1 && meMapState == 2)
            return true;
        return liState == meMapState;   // subf r11,r4,r11 (the argument first, as StateManager::IsStateAlias)
    }

    // DWARF BrnVehicleStateManager.h:141: static, int32_t index, defined in the header
    // (ARTIST's copy 0x82682050 asserts on h:143 with the header's relative path and
    // compares the index signed on both sides).
    static u8 GetAIEngineAssignment(s32 liVehicleIndex)
    {
        CGS_ASSERT_AT(liVehicleIndex >= 0 && liVehicleIndex < KI_ACTIVE_RACE_CAR_COUNT,
                      "liVehicleIndex >= 0 && liVehicleIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT",
                      BRN_VEHICLESTATEMANAGER_H_FILE, 143);
        return msaAIEngineAssignement[liVehicleIndex];
    }
    static bool AddEntry(CgsID lAssetId,
                         const BrnResource::VehicleListEntry* lpVehicleEntry,
                         u64 luUserId, bool lbIsPlayer);
    static bool RemoveEntry(CgsID lAssetId, u64 luUserId);
    static const BrnResource::VehicleListEntry* GetLoadedVehicleEntry(u32 luUserId);
    static CgsID GetLoadedAssetId(u32 luUserId);
    static bool IsLoadedEntryPlayer(u32 luUserId);
    static bool IsEntryAdded(u32 luUserId);
    static bool IsDesiredEntryPlayer(u32 luUserId);
    static bool IsAssetAttached(u32 luUserId);
    // The two remaining module-wide tables AIVehicleStateManager::UpdateVehicleLoading
    // @0x826B1C70 reads by name: the attached-as-player bit array (qword_82FFB378)
    // and the attached asset ids (qword_82FFB3C8), both written by OnAssetLoaded /
    // OnAssetUnloaded below.
    static bool  IsAttachedEntryPlayer(u32 luUserId);
    static CgsID GetAttachedAssetId(u32 luUserId);

    void OnAssetLoaded(CgsID lAssetID, s32 liActiveRaceCar, bool lbIsPlayer);   // DWARF int32_t
    void OnAssetUnloaded(CgsID lAssetID, s32 liActiveRaceCar);
    void AddRegistry(const char* lpcEngineName, bool lbUseFilePath); // @ 0x826CA070

protected:
    // DWARF BrnVehicleStateManager.h:121 / cpp:48 (protected static, spelled as in the
    // original); ARTIST .bss 0x82FFB838.
    static u8 msaAIEngineAssignement[KI_ACTIVE_RACE_CAR_COUNT];

private:
    static u8 GenerateAIEngineAssignment(const BrnResource::VehicleListEntry* lVehicleEntry,
                                         s32 liVehicleIndex);   // DWARF int32_t
};
} // namespace Vehicles
} // namespace BrnSound

#endif // BRN_SOUND_VEHICLES_VEHICLE_STATE_MANAGER_H
