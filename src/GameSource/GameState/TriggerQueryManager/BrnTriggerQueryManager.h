// ===== Owning header: GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h =====
// BrnGameState::TriggerQueryManager — the GameState-side per-frame trigger dispatcher owned by
// GameStateModule (DWARF BrnGameStateModule.h:772 -> `TriggerQueryManager mTriggerQueryManager`).
// Plain value type (no base, no vtable: none of the reconstructed X360 bodies touch a vptr on `this`).
//
// MINIMAL SLICE (BrnDriveThruManager.h / BrnGameStateModuleIO.h precedent): only the members the
// reconstructed functions touch are declared, in the DecFIGS order. The comments below retain
// their X360 byte offsets; pointer-bearing embedded members grow naturally on the 64-bit host.
// Do not add padding to force those native members back into the console's opaque byte ranges.
//
// X360-attested member offsets (from Construct @0x82364BF0, ProcessPlayerTriggers @0x8239BF80,
// UpdateTriggers @0x82391FD8):
//   maActiveTriggers          : elements this+912 (0x390), live-count word this+1424 (0x590)
//   mpTriggerData             : this+1568 (0x620)  (ResourcePtr<TriggerData>; +0 == main-memory ptr)
//   mLastPlayerPosition       : this+1776 (0x6F0)  (Vector3, 16B SIMD; cached for refresh test)
//   mbTriggersUpdated         : this+1808 (0x710)  (byte dirty flag)
//   mbPlayerInTrafficLightRegion : this+1809 (0x711)
//   mPlayerCurrentTrafficLightId : this+1812 (0x714)
//   mpProgressionManager      : this+1816 (0x718)
//   mpTakedownManager         : this+1820 (0x71C)
//   mpRoadRulesManager        : this+1824 (0x720)
//   mLandmarkIndexArray       : elements this+1832 (0x728), live-count word this+1864 (0x748)
//   mbDoSoundLookAheadThisFrame : this+1868 (0x74C)
//   mbCarHasTeleported        : this+1869 (0x74D)
#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/GameState/BrnGameActions.h"
#include "BrnCommonTypes.h"                                                          // Vector3 (rw::math::vpu::Vector3)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                  // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsArray.h"                             // Array<T,N> (generic, committed)
#include "GameSource/GameState/BrnGameStateTypes.h"                                 // BrnGameState::LandmarkIndex
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"           // BrnGameState::LightTriggerId (committed typedef home)
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManagerDebugComponent.h" // embedded debug component
#include "GameShared/GameClasses/Module/CgsEventQueue.h"                            // CgsModule::EventQueue<T,N>
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"                // CgsModule::EventReceiverQueue<3072,16> (Prepare's reply queue)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"                  // CgsResource::ResourcePtr<T>
#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleInputInterface.h" // BrnWorld::TriggerEntityModuleIO::InRemoveTriggerEvent
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// Foreign types this dispatcher routes hits into. The three target functions only call named
// methods on these / store pointers to them, so forward declarations + the declared-only methods
// in their committed homes (grown additively) suffice; their full layouts are not needed here.
namespace BrnTrigger      { struct TriggerData; struct TriggerRegion; struct GenericRegion; }
namespace BrnTraffic      { struct TrafficData; }
namespace BrnProgression  { struct ProgressionManager; }
namespace BrnGameState    { struct TakedownManager; class RoadRulesManager; class StuntManager; class DriveThruManager; }
namespace BrnResource     { struct VehicleList; }
namespace BrnGameState { namespace GameStateModuleIO { struct OutputBuffer; struct PreWorldInputBuffer; struct PostWorldInputBuffer; } }
namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }

namespace BrnGameState
{
// X360-attested fixed array of the landmark/region indexes currently armed for the active game
// mode. The element home (BrnGameState::LandmarkIndex) and the generic Array<T,N> body are both
// committed; the leaf explicit instantiation lives in Array_LandmarkIndex_16.cpp.
typedef CgsContainers::Array<LandmarkIndex, 16> LandmarkIndexArray;

class ModeManager;

class TriggerQueryManager
{
public:

    // DWARF BrnTriggerQueryManager.h:184. The trigger/traffic resource-load state machine
    // Prepare walks (the X360 stage word is this+0x61C == +1564). Enumerator names + values
    // are DWARF-authoritative; the X360 switch has exactly these seven cases.
    enum ETriggerLoadStage
    {
        E_TRIGGER_LOAD_NOT_STARTED    = 0,
        E_TRIGGER_LOAD_REQUESTED      = 1,
        E_TRIGGER_ACQUIRE_NOT_STARTED = 2,
        E_TRIGGER_ACQUIRE_REQUESTED   = 3,
        E_TRIGGER_LOAD_TRAFFIC        = 4,
        E_TRIGGER_WFLOAD_TRAFFIC      = 5,
        E_TRIGGER_LOAD_DONE           = 6,
    };

    // ---- functions this TU owns (bodies in BrnTriggerQueryManager.cpp) ----

    // ⭐ X360 0x82398218 (body: BrnTriggerQueryManager_Prepare.cpp). THE TRIGGERS.DAT LOADER.
    // Resumable: LoadBundle("Triggers.dat") into pool 5 -> acquire "TriggerData" -> bind
    // mpTriggerData -> LoadTrafficLanes -> bind mpTrafficData -> done. Returns true only at
    // E_TRIGGER_LOAD_DONE, so the caller (GameStateModule::Prepare stage 3) pumps it.
    // DWARF signature (BrnTriggerQueryManager.h:161):
    //   bool Prepare(GameStateModuleIO::OutputBuffer*, CgsModule::EventReceiverQueue<3072,16>*)
    bool Prepare(GameStateModuleIO::OutputBuffer* lpOutput,
                 CgsModule::EventReceiverQueue<3072, 16>* lpReceiverQueue);

    void Destruct();    // DWARF :97

    // X360 0x82364BF0. One-time init: asserts the three injected manager pointers are non-NULL,
    // zeroes the cached trigger state (all the Array<> live-count words, the cached vectors, the
    // dirty/region flags), stores the manager pointers, and registers the five CPU perf monitors.
    void Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                   TakedownManager*                    lpTakedownManager,
                   RoadRulesManager*                   lpRoadRulesManager);

    // X360 0x82391FD8. Refresh the world TriggerEntityModule's set of armed trigger regions for
    // this frame: validate every road-limit region once, (re)submit the armed landmark regions,
    // then — when the player has moved far enough — drop the previously-active region set and
    // re-arm every region whose box is within the clip radius of the player. Marks mbTriggersUpdated.
    void UpdateTriggers(GameStateModuleIO::OutputBuffer*                                       lpOutput,
                        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface);

    // X360 0x8239BF80. Route one player-trigger hit (a generic-region trigger the player is inside)
    // to the right gameplay manager based on the generic-region category: drive-thru categories
    // (junk yard / gas station / body shop / paint shop / car park) -> DriveThruManager; killzone
    // (6) -> a KillzoneAction onto the game-action queue; jump (7) -> StuntManager's pending jump;
    // road-limit (11) -> RoadRulesManager::OnRoadLimit.
    void ProcessPlayerTriggers(bool                                                              lbFirstFrame,
                               const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                               const BrnTrigger::TriggerRegion*                                  lpTriggerRegion,
                               GameStateModuleIO::OutputBuffer*                                  lpOutput,
                               StuntManager*                                                     lpStuntManager,
                               DriveThruManager*                                                 lpDriveThruManager,
                               const BrnResource::VehicleList*                                   lpVehicleList);

    // ARTIST8239F5C8 / DecFIGS h:107. Arm queries, then fan out the previous
    // post-world results and retain that set for first-frame detection.
    void PreWorldUpdate(const GameStateModuleIO::PreWorldInputBuffer*,
        GameStateModuleIO::OutputBuffer*, StuntManager*, DriveThruManager*,
        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*,
        const BrnResource::VehicleList*);
    // ARTIST82386BD8 / DecFIGS h:113. Decode the real swept-query results.
    void PostWorldUpdate(const GameStateModuleIO::PostWorldInputBuffer*, ModeManager*, EActiveRaceCarIndex);

    void SubmitTriggerQueries(GameStateModuleIO::OutputBuffer*, const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*);
    void CheckSoundActions(const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface*);
    bool IsSoundActionPresent(CgsSceneManager::EntityId, GameStateModuleIO::SoundTriggerAction::eType) const;

    // ---- previously-committed functions of this class (kept) ----

    // X360 0x82326538 (DWARF h:142). Drain every armed landmark index back out as a "remove trigger" request on the
    // trigger-management input interface, then empty the landmark array.
    void ClearLandmarkIndexesForGameMode(BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface* lpTriggerInterface);

    // X360 0x823265E8. Arm one landmark index for the active mode if it is not already present.
    void AddLandmarkIndexForGameMode(LandmarkIndex lLandmarkIndex);


    // X360 0x82355D78. Return the trigger id of the traffic-light region the player is currently in.
    LightTriggerId GetPlayerCurrentTrafficLightId() const;

    // Header-inline (DWARF h:182 declares it with no .cpp definition; ARTIST holds no copy). Reads mbPlayerInTrafficLightRegion;
    // the member is declared below, which an in-class body may use.
    bool IsPlayerInTrafficLightRegion() const { return mbPlayerInTrafficLightRegion; }

    // ---- ADDITIVE GROW (declare-only; bodies in the TriggerQueryManager TU) ----
    // Read accessors the StuntManager TU calls on mpTriggerQueryManager to read the track TriggerData
    // and walk the per-frame active-trigger set. X360-attested (the BrnStuntManager.cpp DWARF hints
    // name TriggerQueryManager::GetTriggerData / GetActiveTriggerCount / GetActiveTrigger).
    //   GetTriggerData()       -> mpTriggerData's main-memory pointer (X360 ResourcePtr<TriggerData>::
    //                             GetMemoryResource on this+1568).
    //   GetActiveTriggerCount()-> maActiveTriggers.GetLength() (X360 reads the live-count word
    //                             this+1424, firing the CgsArray 'Array used before Construct/Clear
    //                             was called' assert via the Array<u16,256> accessor).
    //   GetActiveTrigger(i)    -> maActiveTriggers.GetItem(i) (X360 short_256::GetItem on this+912).
    // DEFINED INLINE: the X360 emits no symbol -- every caller renders as the ResourcePtr's own
    // main-memory-pointer load off this+1568. (CarSelectManager::SetupSpawnLocations reaches the
    // track's spawn-location table through it.)
    const BrnTrigger::TriggerData* GetTriggerData() const { return mpTriggerData.GetMemoryResource(); }
    u32                            GetActiveTriggerCount() const { return maActiveTriggers.GetLength(); }        // PS3 h:335
    u16                            GetActiveTrigger(u32 liIndex) const { return maActiveTriggers.GetItem(liIndex); } // PS3 h:351

    // ⭐ ACCESSOR GROW (stuntrace wave B, agent 9). The loaded traffic-lane resource at this+1600
    // (0x640), the sibling of mpTriggerData above. This is the OTHER half of the old
    // "ModeManager +0x6D60 / +0x640 GetTrafficData mystery holder": the holder is this manager, and
    // ModeManager::GetTrafficData() is a header-inline that does exactly
    // `ResourcePtr<TrafficData>::GetMemoryResource(mpTriggerQueryManager + 0x640)`.
    // PINNED FROM ASM: ModeManager::GetStartDataForTrafficLight @0x82327310 opens with
    //   `lwz r11, 0x6D60(r3); addi r3, r11, 0x640; bl BrnTraffic::TrafficData_::GetMemor`
    // and then fires its own `"lpTrafficData"` assert (BrnModeManager.h:1631) on a null answer --
    // i.e. the console inlines GetTrafficData() there. GetMemoryResource (not operator->) is used
    // so the message the container itself bakes matches the console symbol the call resolves to.
    // The X360 emits no standalone TriggerQueryManager::GetTrafficData symbol -- every caller
    // renders as that same two-instruction adjust -- so this is defined inline, exactly like
    // GetTriggerData above.
    const BrnTraffic::TrafficData* GetTrafficData() const { return mpTrafficData.GetMemoryResource(); }

private:

    // RenderWorld @0x82364E10 reads these attested fields/arrays directly on the console. Keep its
    // typed accesses by name instead of adding non-original engine accessors or raw offsets.
    friend class TriggerQueryManagerDebugComponent;
    friend class GameStateModule;

    // ---- leading preamble (offsets 0..911), grown in place 2026-08-01 -----------------------
    // DWARF BrnTriggerQueryManager.h:211. ARTIST Prepare constructs this component after the
    // TriggerData resource handle is bound, then registers it with DebugComponent::Register.
    // Its typed native size may grow with host pointers; following manager members are accessed
    // by name, so no console-size padding is applied.
    TriggerQueryManagerDebugComponent mTriggerQueryManagerDebugComponent;
    // this+352/360/368 (DWARF h:212/213/214). The three player trigger-GROUP ids.
    // TriggerQueryManager::Prepare zeroes all three with three 8-byte stores
    // (`std r28, 0x160/0x168/0x170(r31)` @0x823983D4/D8/E4) right after it binds the trigger
    // data -- CgsID is a u64, so three consecutive CgsIDs is exactly what those stores are.
    CgsID mPlayerSigTakedownGroupID;                 // this+352 (0x160)
    CgsID mPlayerSuperJumpGroupID;                   // this+360 (0x168)
    CgsID mPlayerRoadLimitGroupID;                   // this+368 (0x170)
    // DWARF h:217. ARTIST array starts at384 after SIMD alignment; count896.
    CgsContainers::Array<GameStateModuleIO::SoundTriggerAction, 16> maSoundActions;

    // this+912. The per-frame active-trigger set (region indexes currently armed in the world
    // TriggerEntityModule). DWARF BrnTriggerQueryManager.h:220 (Array<uint16_t,256u>). Element
    // store this+912..this+1423 (256 * 2B), live-count word this+1424 (== *(this+1424) in X360).
    CgsContainers::Array<u16, 256> maActiveTriggers;                // this+912 (elements), count @ this+1424

    // this+1428 / this+1496 (DWARF h:221/222). The previous-frame trigger sets. RenderWorld reads
    // maLastFrameTriggers by name to tint regions active in the previous frame; the per-frame
    // trigger pump fills both arrays. Array<u16,32> is 32*2 + a 4-byte count == 68 bytes, pointer-
    // free, so each array retains its native size on the 64-bit gate even though its start offset
    // grows with the typed component and ResourcePtr members above.
    CgsContainers::Array<u16, 32> maLastPlayerTriggers;             // this+1428 (elements), count @ this+1492
    CgsContainers::Array<u16, 32> maLastFrameTriggers;              // this+1496 (elements), count @ this+1560

    // this+1564 (0x61C) (DWARF h:225). ⭐ The resource-load stage word Prepare switches on --
    // the X360 reads/writes `*(this + 0x61C)` at every case. Grown from the reserved blob
    // 2026-08-01 with Prepare.
    ETriggerLoadStage meTriggerLoadStage;   // this+1564

    // this+1568. ResourcePtr onto the loaded track TriggerData resource (DWARF h:226). operator->
    // dereferences its leading main-memory pointer (this+1568); a NULL pointer fires the X360
    // "Can not instance resource pointer - it has no main memory resource" assert.
    CgsResource::ResourcePtr<BrnTrigger::TriggerData> mpTriggerData;   // this+1568 (32-byte native resource pointer)

    // this+1600 (0x640) (DWARF h:227). The loaded traffic-lane resource. Prepare's last stage
    // binds it (`addi r3, r31, 0x640; bl BaseResourcePtr::CreateFromHandle` @0x823984A4).
    CgsResource::ResourcePtr<BrnTraffic::TrafficData> mpTrafficData;   // this+1600

    // ARTIST PreWorldUpdate8239F6B8 and SubmitTriggerQueries82392948.
    Vector3 maActiveRaceCarPosLastFrame[8];
    Vector3 mPlayerLookAheadPos;

    // this+1776. Cached player world position from the last trigger refresh (Vector3, 16B SIMD).
    // UpdateTriggers compares the current player position against this (squared distance >
    // KF_TRIGGER_REFRESH_DISTANCE^2 == 900.0) to decide whether to rebuild the active-trigger set,
    // and overwrites it after a rebuild. (DWARF h:231 mLastPlayerPosition.)
    Vector3 mLastPlayerPosition;                      // this+1776 (16B)

    // DecFIGS h:232; native vpu::Vector2 occupies the full16-byte SIMD slot.
    Vector2 mLastPlayerPosition2D;                  // this+1792

    // this+1808 (byte). "Triggers updated" dirty flag (DWARF h:234). UpdateTriggers gates the
    // active-set rebuild on it (only rebuilds the first frame it is clear) and sets it true at the
    // end; AddLandmarkIndexForGameMode clears it when a new landmark index is armed.
    bool mbTriggersUpdated;                          // this+1808 (DWARF h:234)

    // this+1809 (byte). The flag IsPlayerInTrafficLightRegion() returns.
    bool mbPlayerInTrafficLightRegion;               // this+1809 (DWARF h:236)

    // this+1812. The traffic-light trigger handle handed back by GetPlayerCurrentTrafficLightId.
    // Construct stores -1 (LightTriggerId::SetInvalid). (DWARF h:237.)
    LightTriggerId mPlayerCurrentTrafficLightId;     // this+1812

    // this+1816/1820/1824. The three injected gameplay managers (DWARF h:240/241/242). Construct
    // stores its three ctor args here; UpdateTriggers/ProcessPlayerTriggers read mpRoadRulesManager.
    BrnProgression::ProgressionManager* mpProgressionManager;   // this+1816
    TakedownManager*                    mpTakedownManager;      // this+1820
    RoadRulesManager*                   mpRoadRulesManager;     // this+1824

    ModeManager* mpModeManager;                      // this+1828, DecFIGS h:243

    // this+1832. The landmark/region indexes armed for the active game mode (DWARF h:245). Element
    // store this+1832..this+1863 (16 * 2B), live-count word this+1864. DWARF spells it
    // mLandmarkIndexArray (single leading m).
    LandmarkIndexArray mLandmarkIndexArray;          // this+1832 (elements), count @ this+1864

    // this+1868/1869 (bytes). Construct sets both to 1 (DWARF h:246/247).
    bool mbDoSoundLookAheadThisFrame;                // this+1868
    bool mbCarHasTeleported;                          // this+1869

    // DWARF h:248; ARTIST PostWorldUpdate writes/replays this32-byte action.
    GameStateModuleIO::SoundTriggerAction mCachedLookAheadSoundAction;

    // The retained round-robin state is the final declaration run in DecFIGS h:251..256.
    // ARTIST CheckClassSizes823BF454 independently reports the full class extent780.
    // Construct82364BF0 leaves this state untouched.
    bool mbActivateRoundRobinTriggerUpdate;
    bool mbContinueRoundRobinTriggerUpdate;
    s32 miCurrentRoundRobinChunk;
    s32 miCurrentTriggerIndex;
    s32 miCurrentNoOfRoundRobinPasses;

    // DWARF BrnTriggerQueryManager.h:261..:266: the performance monitors (ARTIST 0x82CDB928..0x82CDB938).
    static s32 miPreWorldUpdatePM;
    static s32 miPostWorldUpdatePM;
    static s32 miUpdateTriggersPM;
    static s32 miSpikeTrigger1;
    static s32 miSpikeTrigger2;

    // DWARF BrnTriggerQueryManager.h:199..:202, class-scope statics with external linkage (the dump prints
    // `extern`), defined in BrnTriggerQueryManager.cpp. KF_TRIGGER_MIN_CLIP_DISTANCE (:201) is declared only:
    // ARTIST's unity .rdata holds no word for it.
    static const f32 KF_MAX_LINE_TEST_LENGTH;
    static const f32 KF_TRIGGER_CLIP_DISTANCE;
    static const f32 KF_TRIGGER_MIN_CLIP_DISTANCE;
    static const f32 KF_TRIGGER_REFRESH_DISTANCE;

    // Compile-time offset guards (private members -> assert from a member-fn context).
    static void _AssertLayout();
};
}

#include "GameSource/BurnoutConstants.h"  // global ::EGlobalRaceCarIndex / ::EActiveRaceCarIndex
#include <cstddef>                        // offsetof (PackedIndex layout pins)

// PackedIndex - the small value type that packs a global-race-car slot (+0) and an active-race-car
// slot (+4) into two 32-bit enum words. DWARF: BrnTriggerQueryManager.h:395 (struct PackedIndex),
// members meGlobalRaceCarIndex @+0 (h:418), meActiveRaceCarIndex @+4 (h:419). DWARF declares this
// struct + its methods at GLOBAL scope (bare 'struct PackedIndex', bare 'void PackedIndex::Set...'
// in BrnGameStateUnity.cpp:10350/10359) -- NOT inside namespace BrnGameState. It is found by
// unqualified lookup from within BrnGameState::TriggerQueryManager::SubmitTriggerQueries. Only the
// two Set* accessors of this batch have reconstructed X360 bodies (0x82355DE8 / 0x82355EC8); the
// remaining DWARF-declared members (SetPackedData / GetPackedRaceCarIndex / GetGlobalRaceCarIndex /
// GetActiveRaceCarIndex) are declare-only here and grow additively when their bodies land.
struct PackedIndex
{
public:
    // X360 0x82355DE8. Bounds-check + byte-fit assert, then store (value & 0xff) to meGlobalRaceCarIndex.
    void SetGlobalRaceCarIndex(EGlobalRaceCarIndex leGlobalRaceCarIndex);

    // X360 0x82355EC8. Bounds-check + byte-fit assert, then store (value & 0xff) to meActiveRaceCarIndex.
    void SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex);

    // ---- declare-only (DWARF BrnTriggerQueryManager.h:399/408/411/414; bodies land later) ----
    // DWARF h:399 / :411 / :414 (bodies h:426, :427 on PS3), expanded in TriggerQueryManager::PostWorldUpdate 0x82386D90..0x82386DA4.
    void                SetPackedData(s32 liPackedData)
    {
        meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>((liPackedData >> 8) & 0xff);
        meGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(liPackedData & 0xff);
    }
    s32                 GetPackedRaceCarIndex() const
    { // Inlined at82392820..8239282C, global byte then active byte.
        return (static_cast<s32>(meActiveRaceCarIndex) << 8) + static_cast<s32>(meGlobalRaceCarIndex);
    }
    EGlobalRaceCarIndex GetGlobalRaceCarIndex() const { return meGlobalRaceCarIndex; }
    EActiveRaceCarIndex GetActiveRaceCarIndex() const { return meActiveRaceCarIndex; }

private:
    // this+0 (DWARF h:418). Global race-car slot (0..34 / INVALID); SetGlobalRaceCarIndex stores here.
    EGlobalRaceCarIndex meGlobalRaceCarIndex;   // this+0
    // this+4 (DWARF h:419). Active race-car slot (0..7 / INVALID); SetActiveRaceCarIndex stores here.
    EActiveRaceCarIndex meActiveRaceCarIndex;   // this+4

    // Never-called layout pin so any drift in a member offset is a compile error.
    friend void _PackedIndex_AssertLayout();
};

// Pointer-free sub-struct: X360 32-bit offsets hold on the 64-bit gate (both members are 4-byte enums).
inline void _PackedIndex_AssertLayout()
{
    CGS_STATIC_ASSERT((offsetof(PackedIndex, meGlobalRaceCarIndex) == 0), "meGlobalRaceCarIndex @ +0");
    CGS_STATIC_ASSERT((offsetof(PackedIndex, meActiveRaceCarIndex) == 4), "meActiveRaceCarIndex @ +4");
    CGS_STATIC_ASSERT((sizeof(PackedIndex) == 8), "PackedIndex is two 4-byte enum words");
}

#ifndef CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE
#define CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE "..\\..\\..\\GameSource\\GameState/TriggerQueryManager/BrnTriggerQueryManager.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState {
// X360 0x82355D78.
inline LightTriggerId TriggerQueryManager::GetPlayerCurrentTrafficLightId() const
{
    CGS_ASSERT_AT(IsPlayerInTrafficLightRegion(), "IsPlayerInTrafficLightRegion()", CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE, 318);
    return mPlayerCurrentTrafficLightId;
}
}


// ============================================================================
// X360 0x82355DE8 - PackedIndex::SetGlobalRaceCarIndex
// ============================================================================
// Store the global-race-car slot into the packed index's +0 word. Asserts the value is a valid
// in-range global slot (0..34, not INVALID) and that it fits in one byte, then stores the low byte
// (X360 clrlwi r31,r28,24 -> stw r31,0(r26)). The bounds assert streams
// "Bad Global Race Car Index Set : " << value (BrnTriggerQueryManager.h:433).
inline void PackedIndex::SetGlobalRaceCarIndex(EGlobalRaceCarIndex leGlobalRaceCarIndex)
{
    CGS_ASSERT_STREAM_AT((leGlobalRaceCarIndex < E_GLOBAL_RACE_CAR_INDEX_COUNT) &&
               (leGlobalRaceCarIndex != E_GLOBAL_RACE_CAR_INDEX_INVALID),
               "Bad Global Race Car Index Set : " << leGlobalRaceCarIndex,
               CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE, 433);
    CGS_ASSERT_AT((static_cast<s32>(leGlobalRaceCarIndex) & 0xff) == static_cast<s32>(leGlobalRaceCarIndex),
               "(leGlobalRaceCarIndex & 0xff) == leGlobalRaceCarIndex", CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE, 434);

    // X360: stw (a2 & 0xff) @ this+0 (meGlobalRaceCarIndex).
    meGlobalRaceCarIndex = static_cast<EGlobalRaceCarIndex>(static_cast<s32>(leGlobalRaceCarIndex) & 0xff);
}

// ============================================================================
// X360 0x82355EC8 - PackedIndex::SetActiveRaceCarIndex
// ============================================================================
// Store the active-race-car slot into the packed index's +4 word. Asserts the value is a valid
// in-range active slot (0..7, not INVALID) and that it fits in one byte, then stores the low byte
// (X360 clrlwi r31,r28,24 -> stw r31,4(r26)). The bounds assert streams
// "Bad Active Race Car Index Set : " << value (BrnTriggerQueryManager.h:442).
inline void PackedIndex::SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_STREAM_AT((leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT) &&
               (leActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID),
               "Bad Active Race Car Index Set : " << leActiveRaceCarIndex,
               CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE, 442);
    CGS_ASSERT_AT((static_cast<s32>(leActiveRaceCarIndex) & 0xff) == static_cast<s32>(leActiveRaceCarIndex),
               "(leActiveRaceCarIndex & 0xff) == leActiveRaceCarIndex", CGS_ARTIST_BRNTRIGGERQUERYMANAGER_H_FILE, 443);

    // X360: stw (a2 & 0xff) @ this+4 (meActiveRaceCarIndex).
    meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(static_cast<s32>(leActiveRaceCarIndex) & 0xff);
}


namespace BrnGameState {
// X360 0x823265E8.
inline void TriggerQueryManager::AddLandmarkIndexForGameMode(LandmarkIndex lLandmarkIndex)
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "luLandmarkIndex: " << static_cast<s32>(lLandmarkIndex) << "\n";
    }

    if (mLandmarkIndexArray.Contains(lLandmarkIndex))
    {
        return;
    }

    mbTriggersUpdated = false;                  // X360: byte store 0 at this+1808
    mLandmarkIndexArray.Append(lLandmarkIndex);
}
}
