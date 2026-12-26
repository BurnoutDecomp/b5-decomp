#include "GameSource/World/EntityModules/TriggerEntityModule/SharedIO/BrnTriggerEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/GameState/ModeManager/BrnModeManager.h"
#include "GameSource/GameState/TriggerQueryManager/BrnTriggerQueryManager.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TriggerQueryManager/BrnTriggerQueryManager.cpp"
#include <cstddef>   // offsetof (layout asserts)
#include <cstring>   // std::memset (the 24-byte player-trigger action record)
#define CGS_ARTIST_BRNTRIGGERQUERYMANAGER_FILE "..\\..\\..\\GameSource\\GameState/TriggerQueryManager/BrnTriggerQueryManager.h"
#include "rw/math/vpu/vector3_operation.h"  // rw::math::vpu operator-/Dot/MagnitudeSquared (refresh-gate + entry-direction maths)

#include "GameShared/GameClasses/Development/Log/CgsLog.h"            // CgsDev::Log::gpDebugPrint, CgsDev::Message::gxMessageFilterFlags
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // CgsDev::PerfMonCpu (Add/Start/StopMonitor)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"     // CgsModule::VariableEventQueue<13312,16> (game-action queue)

#include "SharedClasses/Trigger/BrnTriggerData.h"        // BrnTrigger::TriggerData (GetKillzone/GetRegion/GetGenericRegion/counts)
#include "SharedClasses/Trigger/BrnTriggerBase.h"        // BrnTrigger::TriggerRegion (GetType/GetRegionIndex/GetId/GetBoxRegion)
#include "SharedClasses/Trigger/BrnGenericRegion.h"      // BrnTrigger::GenericRegion (Type, GetGroupId/GetId, meType @0x36)
#include "SharedClasses/Trigger/BrnKillzone.h"           // BrnTrigger::Killzone (trigger/region-id tables)
#include "SharedClasses/Trigger/BrnRegion.h"             // BrnTrigger::BoxRegion (GetDimensions/GetPosition2D/ComputeDirection)

#include <xtl.h>


#include "GameSource/GameState/RoadRules/BrnRoadRulesManager.h"          // BrnGameState::RoadRulesManager (OnRoadLimit/IsRoadLimitRegionValid)
#include "GameSource/GameState/Offences/BrnDriveThruManager.h"           // BrnGameState::DriveThruManager (HandleDriveThru)
#include "GameSource/GameState/Offences/BrnStuntManager.h"               // BrnGameState::StuntManager (LatchJumpElement)
#include "GameSource/GameState/BrnGameStateModuleIO.h"                   // GameStateModuleIO::OutputBuffer / TriggerManagementInputInterface accessors
#include "GameSource/GameState/TriggerQueryManager/BrnKillzoneAction.h"  // BrnGameState::GameStateModuleIO::KillzoneAction (new dep slice)
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface (complete)

namespace BrnGameState
{

using BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface;

// The performance monitors Construct registers (ARTIST 0x82CDB928..0x82CDB938), class-scope statics in DWARF
// (BrnTriggerQueryManager.h:261..:266).
s32 TriggerQueryManager::miPreWorldUpdatePM  = -1;
s32 TriggerQueryManager::miPostWorldUpdatePM = -1;
s32 TriggerQueryManager::miUpdateTriggersPM  = -1;
s32 TriggerQueryManager::miSpikeTrigger1     = -1;
s32 TriggerQueryManager::miSpikeTrigger2     = -1;

// ----------------------------------------------------------------------------
// The tunables. The class-scope statics (DWARF BrnTriggerQueryManager.h:199..:202, external linkage) come first
// in ARTIST's unity .rdata, then the file-scope pair of this file (DWARF BrnTriggerQueryManager.cpp:39 / :42, no
// `extern`: internal linkage): 0x8202ADFC = 10.0, 0x8202AE00 = 70.0, 0x8202AE04 = 30.0, 0x8202AE08 = 0.25,
// 0x8202AE0C = 15.0. KF_TRIGGER_MIN_CLIP_DISTANCE has no word (declared only). The bodies load the same values
// from the shared pool words, so the consts are what the source names, never what the code loads.
//   refresh gate: squared distance > 900.0 (= KF_TRIGGER_REFRESH_DISTANCE^2, pool 0x8200D5F8)
//   clip radius bias: + 70.0 (pool 0x820051BC)
// ----------------------------------------------------------------------------
const f32 TriggerQueryManager::KF_MAX_LINE_TEST_LENGTH   = 10.0f;
const f32 TriggerQueryManager::KF_TRIGGER_CLIP_DISTANCE  = 70.0f;
const f32 TriggerQueryManager::KF_TRIGGER_REFRESH_DISTANCE = 30.0f;
static const f32 KF_SOUND_TRIGGER_LOOK_AHEAD_TIME        = 0.25f;
static const f32 KF_SOUND_TRIGGER_MAX_LOOK_AHEAD_DIST    = 15.0f;

// High type-bits tag OR-ed into a region index to form a region trigger id (X360 0x38000000,
// applied as `oris r11, r11, 0x3800`).
static const u32 KU_REGION_TRIGGER_ID_TYPE_BITS = 0x38000000u;

// AddTriggerRegion query-flag the X360 passes for every region this manager submits (literal 56,
// `li r4,0x38`). It is arg1 of AddTriggerRegion; the RESOLVED region pointer is arg2.
static const s32 KI_TRIGGER_REGION_QUERY_FLAGS = 56;


// ----------------------------------------------------------------------------------------
// [bugwave 2026-08-23] The PLAYER-TRIGGER game action PreWorldUpdate's fan-out posts:
// event type 109 (0x6D), record size 24 (0x18) -- `li r6,0x18 / li r5,0x6D` @0x8239F804.
// ----------------------------------------------------------------------------------------
static const s32 KI_GAME_ACTION_PLAYER_TRIGGER       = 109;
static const s32 KI_PLAYER_TRIGGER_ACTION_EVENT_SIZE = 24;

// The 24-byte record itself. FLAG: its DWARF name/home is not recovered -- the console builds it
// on the stack inside PreWorldUpdate and no consumer of action 109 is reconstructed in this tree
// yet -- so it is modelled here exactly as the five stores the asm makes, the same treatment
// StuntManager::UpdateJumps gives its own OnJumpStart record. Pointer-free, so the X360 offsets
// hold on the x64 gate. Move to BrnGameActions.h when its consumer lands and names it.
struct PlayerTriggerAction : public CgsModule::Event
{
    static const s32 mseType = KI_GAME_ACTION_PLAYER_TRIGGER;   // BaseGameActionQueue::AddGameAction's tag (GameAction<>::mseType)

    CgsID mId;             // +0x00  std   (lwz  region+0x24, extsw)
    s32   miRegionType;    // +0x08  stw   (lbz  region+0x2A -- TriggerRegion::meType)
    s32   miGenericType;   // +0x0C  stw   (lbz  region+0x36 -- GenericRegion::meType; type 2 only)
    s32   miRegionIndex;   // +0x10  stw   (lhz  maLastPlayerTriggers[i])
    bool  mbFirstFrame;    // +0x14  stb   (FindFirstInstanceOf(maLastFrameTriggers, idx) == -1)
    u8    mauPad[3];       // +0x15..+0x17 (the console never writes these)
};
CGS_STATIC_ASSERT((sizeof(PlayerTriggerAction) == 24), "PlayerTriggerAction is the console's 24 bytes");

// Inlined into GameStateModule::Destruct at ARTIST 0x82375628..0x8237565C.
void TriggerQueryManager::Destruct()
{
    mTriggerQueryManagerDebugComponent.Destruct();
}

// ============================================================================
// X360 0x82364BF0 — BrnGameState::TriggerQueryManager::Construct
// ============================================================================
void TriggerQueryManager::Construct(BrnProgression::ProgressionManager* lpProgressionManager,
                                    TakedownManager*                    lpTakedownManager,
                                    RoadRulesManager*                   lpRoadRulesManager)
{
    const char* const lpcFile = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/TriggerQueryManager/BrnTriggerQueryManager.cpp";
    if (!lpProgressionManager) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpProgressionManager != NULL", CGS_ASSERT_LOCATION(lpcFile, 77)); CgsDev::Assert::EndAssert(); }
    if (!lpTakedownManager) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpTakedownManager != NULL", CGS_ASSERT_LOCATION(lpcFile, 78)); CgsDev::Assert::EndAssert(); }
    if (!lpRoadRulesManager) { CgsDev::Assert::BeginAssert(); CgsDev::Assert::FireAssert("lpRoadRulesManager != NULL", CGS_ASSERT_LOCATION(lpcFile, 79)); CgsDev::Assert::EndAssert(); }

    u32 luIndex;   // DWARF cpp:81

    // PS3 cpp:83..:118; the array counts in ARTIST's order (0x82364D14..0x82364D28).
    meTriggerLoadStage = E_TRIGGER_LOAD_NOT_STARTED;
    mbTriggersUpdated  = false;
    for (luIndex = 0; luIndex < 8; ++luIndex)
    {
        maActiveRaceCarPosLastFrame[luIndex].SetZero();
    }
    maSoundActions.Construct();
    maLastPlayerTriggers.Construct();
    maLastFrameTriggers.Construct();
    maActiveTriggers.Construct();
    mLastPlayerPosition = Vector3(0.0f, 0.0f, 0.0f);
    mbPlayerInTrafficLightRegion = false;
    mPlayerCurrentTrafficLightId.SetInvalid();   // DWARF BrnTriggerQueryManager.cpp:34
    mpProgressionManager = lpProgressionManager;
    mpTakedownManager    = lpTakedownManager;
    mpRoadRulesManager   = lpRoadRulesManager;
    mLandmarkIndexArray.Construct();
    mbDoSoundLookAheadThisFrame = true;
    mbCarHasTeleported          = true;

    miPreWorldUpdatePM  = CgsDev::PerfMonCpu::AddMonitor("TriggerQueryManager PreWorld",  CgsDev::E_PMP_5, false, 1.0f, true);
    miPostWorldUpdatePM = CgsDev::PerfMonCpu::AddMonitor("TriggerQueryManager PostWorld", CgsDev::E_PMP_5, false, 1.0f, true);
    miUpdateTriggersPM  = CgsDev::PerfMonCpu::AddMonitor("Update Triggers",               CgsDev::E_PMP_5, false, 1.0f, true);
    miSpikeTrigger1     = CgsDev::PerfMonCpu::AddMonitor("Spike Trigger 1",               CgsDev::E_PMP_5, false, 1.0f, true);
    miSpikeTrigger2     = CgsDev::PerfMonCpu::AddMonitor("Spike Trigger 2",               CgsDev::E_PMP_5, false, 1.0f, true);
}

// ============================================================================
// X360 0x82391FD8 — BrnGameState::TriggerQueryManager::UpdateTriggers
// ============================================================================
void TriggerQueryManager::UpdateTriggers(
        GameStateModuleIO::OutputBuffer*           lpOutput,
        const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    // DWARF cpp:680, a function static (ARTIST 0x82FAE278): the road-limit regions are checked once.
    static bool lbCheckedTriggers = false;
    if (!lbCheckedTriggers)
    {
        for (s32 lnTriggerIndex = 0; lnTriggerIndex < mpTriggerData->GetGenericRegionCount(); ++lnTriggerIndex)
        {
            const BrnTrigger::GenericRegion* lpTrigger = mpTriggerData->GetGenericRegion(lnTriggerIndex);

            if (lpTrigger->GetType() == BrnTrigger::GenericRegion::E_TYPE_ROAD_LIMIT)
            {
                CGS_ASSERT_STREAM_AT(mpRoadRulesManager->IsRoadLimitRegionValid(lpTrigger->GetId(), lpTrigger->GetGroupId()),
                                     "Road limit region " << lpTrigger->GetId() << "(" << lpTrigger->GetGroupId()
                                     << ") is broken\nDid you build triggers and forget to build RoadRules?",
                                     CGS_ARTIST_FILE, 695);
            }
        }

        lbCheckedTriggers = true;
    }

    CgsDev::PerfMonCpu::StartMonitor(miUpdateTriggersPM);

    GameStateModuleIO::TriggerManagementInputInterface* lpTriggerInterface =
        lpOutput->GetTriggerManagementInputInterface();

    if (!mbTriggersUpdated)
    {
        // The landmarks of the current mode never leave the scene: they go in once.
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "Updating triggers\n";
        }

        for (u8 luiCurrentLandmark = 0; luiCurrentLandmark < mLandmarkIndexArray.GetLength(); ++luiCurrentLandmark)
        {
            const BrnTrigger::TriggerRegion* lpTriggerRegion =
                mpTriggerData->GetRegion(mLandmarkIndexArray[luiCurrentLandmark]);

            lpTriggerInterface->AddTriggerRegion(KI_TRIGGER_REGION_QUERY_FLAGS, lpTriggerRegion);
        }
    }

    if (lpActiveRaceCarInterface->IsPlayerCarActive() == true)
    {
        Vector3 lPlayerPosition = lpActiveRaceCarInterface->GetPlayerPosition();
        Vector2 lPlayerPosition2D(lPlayerPosition.GetX(), lPlayerPosition.GetZ());

        // The generic regions follow the player: a new set after 30 m (ARTIST 0x8200D5F8, the square).
        if (!mbTriggersUpdated ||
            rw::math::vpu::MagnitudeSquared(lPlayerPosition - mLastPlayerPosition) >
                KF_TRIGGER_REFRESH_DISTANCE * KF_TRIGGER_REFRESH_DISTANCE)
        {
            s32 liTriggerIndex;

            for (liTriggerIndex = 0; liTriggerIndex < static_cast<s32>(maActiveTriggers.GetLength()); ++liTriggerIndex)
            {
                BrnWorld::TriggerId lTriggerId;

                lTriggerId.Set(KI_TRIGGER_REGION_QUERY_FLAGS, maActiveTriggers[liTriggerIndex]);
                lpTriggerInterface->RemoveTrigger(lTriggerId);
            }

            CgsDev::PerfMonCpu::StartMonitor(miSpikeTrigger2);

            maActiveTriggers.Construct();

            for (liTriggerIndex = 0; liTriggerIndex < mpTriggerData->GetRegionCount(); ++liTriggerIndex)
            {
                const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerData->GetRegion(liTriggerIndex);

                if (lpTriggerRegion->GetType() == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
                {
                    const BrnTrigger::BoxRegion* lpBoxRegion = lpTriggerRegion->GetBoxRegion();
                    Vector2 lTriggerPosition2D = lpBoxRegion->GetPosition2D();
                    f32 lfHalfX = lpBoxRegion->GetDimensionX() * 0.5f;
                    f32 lfHalfZ = lpBoxRegion->GetDimensionZ() * 0.5f;
                    f32 lfMaxHalfDimension = (lfHalfX > lfHalfZ) ? lfHalfX : lfHalfZ;
                    f32 lfClipDistance = lfMaxHalfDimension + KF_TRIGGER_CLIP_DISTANCE;

                    if (rw::math::vpu::MagnitudeSquared(lTriggerPosition2D - lPlayerPosition2D) <
                        lfClipDistance * lfClipDistance)
                    {
                        lpTriggerInterface->AddTriggerRegion(KI_TRIGGER_REGION_QUERY_FLAGS, lpTriggerRegion);
                        maActiveTriggers.Append(static_cast<u16>(liTriggerIndex));
                    }
                }
            }

            CgsDev::PerfMonCpu::StopMonitor(miSpikeTrigger2);

            mLastPlayerPosition = lPlayerPosition;
        }
    }

    mbTriggersUpdated = true;
    CgsDev::PerfMonCpu::StopMonitor(miUpdateTriggersPM);
}

// ============================================================================
// X360 0x8239BF80 — BrnGameState::TriggerQueryManager::ProcessPlayerTriggers
// ============================================================================
void TriggerQueryManager::ProcessPlayerTriggers(
        bool                                        lbFirstFrame,
        const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
        const BrnTrigger::TriggerRegion*            lpTriggerRegion,
        GameStateModuleIO::OutputBuffer*            lpOutput,
        StuntManager*                               lpStuntManager,
        DriveThruManager*                           lpDriveThruManager,
        const BrnResource::VehicleList*             lpVehicleList)
{
    // Only a generic region the player has just entered does anything.
    if (lbFirstFrame && lpTriggerRegion->GetType() == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
    {
        const BrnTrigger::GenericRegion* lpGenericRegion = static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion);

        // The arms in ARTIST's order (0x8239C010, 0x8239C108, 0x8239C1D0, 0x8239C1F8).
        switch (lpGenericRegion->GetType())
        {
        case BrnTrigger::GenericRegion::E_TYPE_KILLZONE:
        {
            s32 liKillzoneIndex;

            for (liKillzoneIndex = 0; liKillzoneIndex < mpTriggerData->GetKillzoneCount(); ++liKillzoneIndex)
            {
                s32 liTriggerIndex;
                const BrnTrigger::Killzone* lpKillzone = mpTriggerData->GetKillzone(liKillzoneIndex);

                for (liTriggerIndex = 0; liTriggerIndex < lpKillzone->GetTriggerCount(); ++liTriggerIndex)
                {
                    if (lpKillzone->GetTrigger(liTriggerIndex)->GetRegionIndex() == lpGenericRegion->GetRegionIndex())
                    {
                        GameStateModuleIO::KillzoneAction lAction;
                        s32 liRegionIndex;

                        lAction.maRegionIds.Construct();
                        for (liRegionIndex = 0; liRegionIndex < lpKillzone->GetRegionIdCount(); ++liRegionIndex)
                        {
                            lAction.maRegionIds.Append(lpKillzone->GetRegionId(liRegionIndex));
                        }

                        lpOutput->GetGameActionQueue()->AddGameAction(lAction);
                    }
                }
            }
            break;
        }

        case BrnTrigger::GenericRegion::E_TYPE_ROAD_LIMIT:
            if (lpActiveRaceCarInterface->IsPlayerCarActive())
            {
                // The way the car crosses the limit: with the region's direction or against it.
                Vector3 lVelocity = lpActiveRaceCarInterface->GetPlayerRaceCarState()->mLinearVelocity;
                bool lbEntryDirection =
                    rw::math::vpu::Dot(lVelocity, lpGenericRegion->GetBoxRegion()->ComputeDirection()) > 0.0f;

                mpRoadRulesManager->OnRoadLimit(lpGenericRegion->GetGroupId(), lbEntryDirection, lpOutput,
                                                lpActiveRaceCarInterface->IsPlayerCarCrashing());
            }
            break;

        case BrnTrigger::GenericRegion::E_TYPE_JUNK_YARD:
        case BrnTrigger::GenericRegion::E_TYPE_GAS_STATION:
        case BrnTrigger::GenericRegion::E_TYPE_BODY_SHOP:
        case BrnTrigger::GenericRegion::E_TYPE_PAINT_SHOP:
        case BrnTrigger::GenericRegion::E_TYPE_CAR_PARK:
            lpDriveThruManager->HandleDriveThru(lpGenericRegion, lpActiveRaceCarInterface, lpVehicleList, lpOutput);
            break;

        case BrnTrigger::GenericRegion::E_TYPE_JUMP:
            lpStuntManager->LatchJumpElement(lpGenericRegion);
            break;
        }
    }
}

// ARTIST8239F5C8, DecFIGS h:107. Consume the preceding world query results.
void TriggerQueryManager::PreWorldUpdate(
    const GameStateModuleIO::PreWorldInputBuffer* /*lpInput*/,
    GameStateModuleIO::OutputBuffer* lpOutput,
    StuntManager* lpStuntManager,
    DriveThruManager* lpDriveThruManager,
    const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
    const BrnResource::VehicleList* lpVehicleList)
{
    u32 luTriggerIndex;   // DWARF :320, the fan-out's index, declared ahead of the car loop (:327)

    CgsDev::PerfMonCpu::StartMonitor(miPreWorldUpdatePM);
    UpdateTriggers(lpOutput, lpActiveRaceCarInterface);
    SubmitTriggerQueries(lpOutput, lpActiveRaceCarInterface);

    // The sound look-ahead's per-car position cache, inlined (ARTIST 0x8239F654..0x8239F6EC): EActiveRaceCarIndex stepped
    // by its bounds-checked prefix operator++ (BurnoutConstants.h:39), position read off the race car state (+0x1F0).
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex)
    {
        if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
        {
            maActiveRaceCarPosLastFrame[leActiveRaceCarIndex] = lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mTransform.Pos();
        }
    }

    // ------------------------------------------------------------------------------------
    // (1) THE CONSOLE'S FAN-OUT (0x8239F71C..0x8239F83C). Every access is re-evaluated per pass, as the console does:
    // the array length (GetLength's own assert, 0x8239F728), GetItem (twice, 0x8239F754 / 0x8239F7BC), mpTriggerData's
    // operator-> (0x8239F764) and the output buffer's action queue (0x8239F800).
    // ------------------------------------------------------------------------------------
    for (luTriggerIndex = 0; luTriggerIndex < maLastPlayerTriggers.GetLength(); ++luTriggerIndex)
    {
        // GetRegion carries the "liRegionIndex < miRegionCount" range assert (BrnTriggerData.h:624).
        const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerData->GetRegion(maLastPlayerTriggers.GetItem(luTriggerIndex));

        // The 24-byte PLAYER-TRIGGER game action (id 109). Field offsets are the console's own
        // stack record (base == r1 + var_B0): std @+0x00, stw @+0x08, stw @+0x0C, stw @+0x10,
        // stb @+0x14. The console leaves +0x0C stale when the region is not generic and never
        // writes +0x15..+0x17 (no zeroing stores in 0x8239F7A0..0x8239F800).
        PlayerTriggerAction lTriggerAction;
        lTriggerAction.miRegionType = static_cast<s32>(lpTriggerRegion->GetType());              // lbz +0x2A
        if (lTriggerAction.miRegionType == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
        {
            lTriggerAction.miGenericType = static_cast<s32>(
                static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion)->GetType());   // lbz +0x36
        }
        lTriggerAction.miRegionIndex = maLastPlayerTriggers.GetItem(luTriggerIndex);
        lTriggerAction.mId          = lpTriggerRegion->GetId();                 // lwz +0x24 after the second GetItem (0x8239F7C4), extsw
        // `subf r11, r11, r27(-1) ; cntlzw ; extrwi 1,26` == (FindFirstInstanceOf(..) == -1).
        lTriggerAction.mbFirstFrame  = (maLastFrameTriggers.FindFirstInstanceOf(lTriggerAction.miRegionIndex) == maLastFrameTriggers.KU_INVALID);

        lpOutput->GetGameActionQueue()->AddGameAction(lTriggerAction);

        ProcessPlayerTriggers(lTriggerAction.mbFirstFrame, lpActiveRaceCarInterface, lpTriggerRegion,
                              lpOutput, lpStuntManager, lpDriveThruManager, lpVehicleList);
    }

    // ------------------------------------------------------------------------------------
    // (2) THE CONSOLE'S TAIL (0x8239F8AC..0x8239F8BC): this frame's set becomes last frame's.
    // ------------------------------------------------------------------------------------
    // The queued sound actions are posted (action 218, 32 bytes) and cleared, inlined (ARTIST 0x8239F840..0x8239F8A4).
    for (u32 luActionIndex = 0; luActionIndex < maSoundActions.GetLength(); ++luActionIndex)
    {
        lpOutput->GetGameActionQueue()->AddGameAction(maSoundActions[luActionIndex]);
    }
    maSoundActions.Clear();
    maLastFrameTriggers.Clear();                          // stw 0, 0x618(r29)
    maLastFrameTriggers.AppendArray(maLastPlayerTriggers);
    maLastPlayerTriggers.Clear();                         // stw 0, 0x5D4(r29)

    CgsDev::PerfMonCpu::StopMonitor(miPreWorldUpdatePM);
}

// ============================================================================
// Previously-committed functions of this class (kept; mLandmarkIndexes renamed to the DWARF
// member spelling mLandmarkIndexArray -- BrnTriggerQueryManager.h:245).
// ============================================================================

// X360 0x82326538. DWARF's locals: luiCurrentLandmark (uint8_t, BrnTriggerQueryManager.h:358) and, inside the loop, lTriggerId
// (:361); ARTIST re-reads the array length through GetLength's assert on every iteration (0x8232656C..0x8232659C).
void TriggerQueryManager::ClearLandmarkIndexesForGameMode(BrnWorld::TriggerEntityModuleIO::TriggerManagementInputInterface* lpTriggerInterface)
{
    for (u8 luiCurrentLandmark = 0; luiCurrentLandmark < mLandmarkIndexArray.GetLength(); ++luiCurrentLandmark)
    {
        BrnWorld::TriggerId lTriggerId;
        lTriggerId.SetID(static_cast<u32>(static_cast<s32>(mLandmarkIndexArray.GetItem(luiCurrentLandmark)))
                         | KU_REGION_TRIGGER_ID_TYPE_BITS);
        lpTriggerInterface->RemoveTrigger(lTriggerId);
    }

    mLandmarkIndexArray.Clear();
}



// IsPlayerInTrafficLightRegion is header-inline (BrnTriggerQueryManager.h; DWARF's _compile entry has an empty body for
// it): the X360 emits no symbol and reads the single byte at this+1809 at every call site, including inside
// GetPlayerCurrentTrafficLightId's own assert just above.

// ----------------------------------------------------------------------------
// [gateui] The two active-trigger-set read accessors -- BODIED 2026-08-20.
//
// The X360 emits NO symbol for either: every call site (StuntManager::OnPropHit @0x8236EE18 is
// the one this wave needs) renders as an inlined read of the Array<u16,256> at this+912 -- the
// live-count word at this+1424 for the count, and `*(this + 912 + 2*i)` for the item, each behind
// the CgsArray "Array used before Construct/Clear was called" sentinel check. De-inlined to these
// two named accessors so no reconstructed body has to poke a byte offset (they were declared for
// exactly that in the StuntManager grow, and left bodiless -- the round-1 verify pass measured
// them as UNDEF externals blocking the whole GameState mount).
//
// maActiveTriggers is written ONLY by UpdateTriggers above (Clear + Append), so a caller that
// reads a count of 0 is reading "the trigger pump has not run this frame", which is exactly what
// the `[UI-gate] armed` / `[UI-gate] OnPropHit ... armed=` rungs report.
// ----------------------------------------------------------------------------
// ----------------------------------------------------------------------------
// Compile-time offset guards (integer/pointer members only; Vector3 omitted to keep the class
// standard-layout-agnostic). Never called.
// ----------------------------------------------------------------------------
void TriggerQueryManager::_AssertLayout()
{
    // The first member is the embedded TriggerQueryManagerDebugComponent, which contains host
    // pointers and grows on x64. All absolute X360 offsets are therefore meaningful only on the
    // 32-bit layout; production code accesses these members by name and needs no console padding.
#if defined(_M_IX86) || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 4)
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, maActiveTriggers)              == 912),  "maActiveTriggers @ +912");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mpTriggerData)                == 1568), "mpTriggerData @ +1568");

    // These later offsets also include the X360-width ResourcePtr<TriggerData> (28B versus 56B
    // on the 64-bit gate); preserve the console layout pins only in the 32-bit build.
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mbTriggersUpdated)            == 1808), "mbTriggersUpdated @ +1808");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mbPlayerInTrafficLightRegion) == 1809), "mbPlayerInTrafficLightRegion @ +1809");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mPlayerCurrentTrafficLightId) == 1812), "mPlayerCurrentTrafficLightId @ +1812");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mpProgressionManager)         == 1816), "mpProgressionManager @ +1816");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mpTakedownManager)            == 1820), "mpTakedownManager @ +1820");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mpRoadRulesManager)           == 1824), "mpRoadRulesManager @ +1824");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mLandmarkIndexArray)          == 1832), "mLandmarkIndexArray @ +1832");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mbDoSoundLookAheadThisFrame)  == 1868), "mbDoSoundLookAheadThisFrame @ +1868");
    CGS_STATIC_ASSERT((offsetof(TriggerQueryManager, mbCarHasTeleported)           == 1869), "mbCarHasTeleported @ +1869");
#endif
}

}

// ============================================================================
// PackedIndex -- GLOBAL scope per DWARF (bare struct, bare method definitions), NOT inside
// namespace BrnGameState. Declared in BrnTriggerQueryManager.h.
// ============================================================================



namespace BrnGameState
{
// ARTIST 82392680. The line query follows the cached race-car motion. Sound's
// look-ahead is submitted on alternate eligible records, not alternate frames.
void TriggerQueryManager::SubmitTriggerQueries(
    GameStateModuleIO::OutputBuffer* lpOutput,
    const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    CGS_ASSERT_AT(lpOutput != NULL, "lpOutput != NULL", CGS_ARTIST_FILE, 795);
    CGS_ASSERT_AT(lpActiveRaceCarInterface != NULL, "lpActiveRaceCarInterface != NULL", CGS_ARTIST_FILE, 796);
    GameStateModuleIO::TriggerQueryInputInterface* lpTriggerInterface = lpOutput->GetTriggerQueryInputInterface();
    CGS_ASSERT_AT(lpTriggerInterface != NULL, "lpTriggerInterface != NULL", CGS_ARTIST_FILE, 800);
    // ARTIST 0x82392754..0x823929B4: the count is tested against zero and the loop runs while the pre-decremented
    // index is non-zero. The query owner 56 lives in lis r28,0x3800 across the whole loop (0x82392728).
    BrnWorld::TriggerQueryId lTriggerQueryID;
    lTriggerQueryID.Set(56, 0);
    int32_t liCarInRaceIndex;
    for (liCarInRaceIndex = static_cast<int32_t>(lpActiveRaceCarInterface->maCarsInTheRace.GetLength()); liCarInRaceIndex != 0; )
    {
        --liCarInRaceIndex;
        const BrnWorld::RaceCarEntityModuleIO::CarsInTheRaceData* lpCar = &lpActiveRaceCarInterface->maCarsInTheRace[liCarInRaceIndex];
        mbCarHasTeleported = true;

        // 0x823927C0..0x823927E8: vsubfp(previous, position), vmsum3fp, then vcmpgtfp(100.0f, distance) with
        // 100.0f from 0x820049E0 (0x82392784); unordered also skips the whole arm.
        if (rw::math::vpu::MagnitudeSquared(lpCar->mPreviousPosition - lpCar->mPosition) < 100.0f)
        {
            PackedIndex lPackedCarIndexes;
            lPackedCarIndexes.SetGlobalRaceCarIndex(lpCar->meGlobalRaceCarIndex);
            lPackedCarIndexes.SetActiveRaceCarIndex(lpCar->meActiveRaceCarIndex);
            lTriggerQueryID.SetIndex(lPackedCarIndexes.GetPackedRaceCarIndex());
            BrnWorld::TriggerEntityModuleIO::InLineTestEvent lEvent;
            lEvent.mQueryID = lTriggerQueryID;
            lEvent.mTriggerTypeFlags = 4;
            lEvent.mLineStart = lpCar->mPreviousPosition;
            lEvent.mLineEnd = lpCar->mPosition;
            lpTriggerInterface->AddEvent(lEvent, 3);

            if (lpCar->mbIsPlayer)
            {
                // 0x8239286C: 0.25f @0x82003F40; 0x82392914: 15.0f @0x8202AEC4 (15.0f squared is the 225.0f @0x82018E3C
                // compared at 0x823928CC); 0x82392954: 4.0f @0x8202AEAC.
                Vector3 lfLookAheadDist = lpCar->mDirection * KF_SOUND_TRIGGER_LOOK_AHEAD_TIME;
                lTriggerQueryID.SetIndex(999);
                Vector3 lfForward = rw::math::vpu::Normalize(lfLookAheadDist);
                if (rw::math::vpu::MagnitudeSquared(lfLookAheadDist) > KF_SOUND_TRIGGER_MAX_LOOK_AHEAD_DIST * KF_SOUND_TRIGGER_MAX_LOOK_AHEAD_DIST)
                {
                    lfLookAheadDist = lfForward * KF_SOUND_TRIGGER_MAX_LOOK_AHEAD_DIST;
                }
                mPlayerLookAheadPos = lpCar->mPosition + lfLookAheadDist;
                if (mbDoSoundLookAheadThisFrame)
                {
                    lEvent.mQueryID = lTriggerQueryID;
                    lEvent.mTriggerTypeFlags = 4;
                    lEvent.mLineStart = mPlayerLookAheadPos;
                    lEvent.mLineEnd = mPlayerLookAheadPos + lfForward * 4.0f;   // 4.0f @0x8202AEAC (ARTIST 0x82392954)
                    lpTriggerInterface->AddEvent(lEvent, 3);
                }
            }
            mbDoSoundLookAheadThisFrame = !mbDoSoundLookAheadThisFrame;
            mbCarHasTeleported = false;
        }
    }
}

// ARTIST8236E858. Matching is on both the entity word and query kind.
bool TriggerQueryManager::IsSoundActionPresent(CgsSceneManager::EntityId lEntityId,
    GameStateModuleIO::SoundTriggerAction::eType leResultType) const
{
    // ARTIST keeps the result in a bool that ends the walk (`clrlwi r11,r29,24` after the increment) and
    // indexes the array twice (two GetItem calls), once per compared member.
    bool lbFound = false;
    for (u32 luAction = 0; !lbFound && luAction < maSoundActions.GetLength(); ++luAction)
    {
        if (static_cast<u32>(maSoundActions[luAction].mEntityId) == static_cast<u32>(lEntityId) &&
            maSoundActions[luAction].meResultType == leResultType)
            lbFound = true;
    }
    return lbFound;
}

// ARTIST82379710. No-overlap results must explicitly clear the prior frame's bits.
void TriggerQueryManager::CheckSoundActions(const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface)
{
    using GameStateModuleIO::SoundTriggerAction;
    // EActiveRaceCarIndex stepped by its bounds-checked prefix operator++ (BurnoutConstants.h:39; ARTIST 0x82379818..2C).
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0; leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++leActiveRaceCarIndex)
    {
        if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
        {
            const CgsSceneManager::EntityId lEntityId = lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mEntityId;
            if (!IsSoundActionPresent(lEntityId, SoundTriggerAction::E_TYPE_AT_ENTITY))
            {
                SoundTriggerAction lAction;
                lAction.mQueryPos = maActiveRaceCarPosLastFrame[leActiveRaceCarIndex];
                lAction.mEntityId = lEntityId;
                lAction.meResultType = SoundTriggerAction::E_TYPE_AT_ENTITY;
                lAction.muActiveTriggers = 0;
                maSoundActions.Append(lAction);
            }
        }
    }
    if (lpActiveRaceCarInterface->IsPlayerCarActive())
    {
        // ARTIST 0x82379880..0x823798AC: the inlined GetPlayerActiveRaceCarIndex() (h:980 assert, `lwz r4,0x2858`)
        // feeds GetRaceCarState; GetPlayerRaceCarState (0x82310240) is not called.
        const CgsSceneManager::EntityId lEntityId = lpActiveRaceCarInterface->GetRaceCarState(lpActiveRaceCarInterface->GetPlayerActiveRaceCarIndex())->mEntityId;
        if (!IsSoundActionPresent(lEntityId, SoundTriggerAction::E_TYPE_AHEAD_OF_ENTITY))
        {
            SoundTriggerAction lAction;
            lAction.mQueryPos = mPlayerLookAheadPos;
            lAction.mEntityId = lEntityId;
            lAction.meResultType = SoundTriggerAction::E_TYPE_AHEAD_OF_ENTITY;
            lAction.muActiveTriggers = 0;
            maSoundActions.Append(lAction);
        }
    }
}

// ARTIST82386BD8. Gameplay and sound consume the same swept-volume results.
// The query's global slot is bits0..7, active slot bits8..15; its owner is56.
// A player hit is selected by active slot, not by the query-owner byte.
void TriggerQueryManager::PostWorldUpdate(
    const GameStateModuleIO::PostWorldInputBuffer* lpInput,
    ModeManager* lpModeManager, EActiveRaceCarIndex lePlayerCarIndex)
{
    using GameStateModuleIO::SoundTriggerAction;
    using BrnWorld::TriggerEntityModuleIO::OutLineTestResultEvent;

    CgsDev::PerfMonCpu::StartMonitor(miPostWorldUpdatePM);

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;
    const BrnWorld::TriggerEntityModuleIO::TriggerEntityModuleOutputInterface* lpTriggerResults;
    const RCEntityActiveRaceCarOutputInterface* lpActiveRaceCarInterface;
    const BrnWorld::TriggerEntityModuleIO::TriggerEntityModuleOutputInterface* lpTriggerResultQueue;   // the queue is the interface's only member

    CGS_ASSERT_AT(lpInput != NULL, "lpInput != NULL", CGS_ARTIST_FILE, 408);

    lpTriggerResults = lpInput->GetTriggerEntityOutputInterface();
    CGS_ASSERT_AT(lpTriggerResults != NULL, "lpTriggerResults != NULL", CGS_ARTIST_FILE, 412);

    lpTriggerResultQueue = lpTriggerResults;
    CGS_ASSERT_AT(lpTriggerResultQueue != NULL, "lpTriggerResultQueue != NULL", CGS_ARTIST_FILE, 416);

    lpActiveRaceCarInterface = lpInput->GetActiveRaceCarOutputInterface();
    CGS_ASSERT_AT(lpActiveRaceCarInterface != NULL, "lpActiveRaceCarInterface != NULL", CGS_ARTIST_FILE, 419);

    lpModeManager->SetPlayerIsInStartRegion(false);
    mbPlayerInTrafficLightRegion = false;
    mPlayerCurrentTrafficLightId.SetInvalid();
    mPlayerSigTakedownGroupID = 0;
    mPlayerSuperJumpGroupID   = 0;
    mPlayerRoadLimitGroupID   = 0;

    liEventId = lpTriggerResultQueue->GetFirstEvent(&lpEvent, &liEventSize);

    while (lpEvent != NULL)
    {
        switch (liEventId)
        {
        case 1:
        {
            SoundTriggerAction lSoundAction;
            const OutLineTestResultEvent* lpResult = static_cast<const OutLineTestResultEvent*>(lpEvent);
            const BrnWorld::TriggerId* lpTriggerIDs = lpResult->GetTriggerIds();
            BrnWorld::TriggerQueryId lQueryID = lpResult->mQueryID;
            s32 liTriggerCount = lpResult->miNumTriggers;
            PackedIndex lPackedCarIndexes;
            s32 liPackedData = lQueryID.GetIndex();

            lPackedCarIndexes.SetPackedData(liPackedData);

            EGlobalRaceCarIndex leGlobalRaceCarIndex = lPackedCarIndexes.GetGlobalRaceCarIndex();
            EActiveRaceCarIndex leActiveRaceCarIndex = lPackedCarIndexes.GetActiveRaceCarIndex();
            s32 liIndex;
            bool lbIsPlayer = (leActiveRaceCarIndex == lePlayerCarIndex);
            bool lbAddSoundAction = false;

            if (lQueryID.GetOwner() == 56)
            {
                // 999 marks the player's look-ahead query of SubmitTriggerQueries.
                if (liPackedData != 999)
                {
                    if (lpActiveRaceCarInterface->IsRaceCarActive(leActiveRaceCarIndex))
                    {
                        lSoundAction.Construct(maActiveRaceCarPosLastFrame[leActiveRaceCarIndex],
                                               lpActiveRaceCarInterface->GetRaceCarState(leActiveRaceCarIndex)->mEntityId,
                                               SoundTriggerAction::E_TYPE_AT_ENTITY);
                        lbAddSoundAction = true;
                    }

                    for (liIndex = 0; liIndex < liTriggerCount; ++liIndex)
                    {
                        BrnWorld::TriggerId lTriggerID = lpTriggerIDs[liIndex];

                        if (lTriggerID.GetOwner() == 56)
                        {
                            u32 luTriggerIndex = lTriggerID.GetIndex();
                            const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerData->GetRegion(luTriggerIndex);

                            if (lbIsPlayer)
                            {
                                maLastPlayerTriggers.Append(static_cast<u16>(luTriggerIndex));
                            }

                            switch (lpTriggerRegion->GetType())
                            {
                            case BrnTrigger::TriggerRegion::E_TYPE_LANDMARK:
                                // Offline every car reports its landmarks, online each machine reports its own.
                                if (!lpModeManager->IsOnlineGameMode() || lbIsPlayer)
                                {
                                    lpModeManager->RaceCarTriggersLandmark(lpActiveRaceCarInterface, leGlobalRaceCarIndex,
                                                                           leActiveRaceCarIndex, LandmarkIndex(luTriggerIndex),
                                                                           lbIsPlayer);
                                }
                                break;

                            case BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION:
                            {
                                const BrnTrigger::GenericRegion* lpGenericRegion =
                                    static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion);
                                BrnTrigger::GenericRegion::Type leTriggerType = lpGenericRegion->GetType();

                                lSoundAction.SetTriggerActive(leTriggerType);

                                if (lbIsPlayer || leTriggerType == BrnTrigger::GenericRegion::E_TYPE_SIGNATURE_TAKEDOWN)
                                {
                                    switch (leTriggerType)
                                    {
                                    case BrnTrigger::GenericRegion::E_TYPE_JUMP:
                                        mPlayerSuperJumpGroupID = lpGenericRegion->GetGroupId();
                                        break;

                                    case BrnTrigger::GenericRegion::E_TYPE_ROAD_LIMIT:
                                        mPlayerRoadLimitGroupID = lpGenericRegion->GetGroupId();
                                        break;
                                    }
                                }
                                break;
                            }
                            }
                        }
                        else if (lTriggerID.GetOwner() == 57)
                        {
                            if (lbIsPlayer)
                            {
                                mbPlayerInTrafficLightRegion = true;
                                mPlayerCurrentTrafficLightId.SetOwner(lTriggerID.GetOwner());
                                mPlayerCurrentTrafficLightId.SetIndex(lTriggerID.GetIndex());
                            }
                        }
                        else
                        {
                            CGS_FAIL_STREAM_AT("Unknown trigger owner in line test result: " << lTriggerID.GetOwner()
                                               << ", with id " << CgsDev::E_PRINTMODE_HEX << static_cast<u32>(lTriggerID),
                                               CGS_ARTIST_FILE, 586);
                        }
                    }

                    if (lbAddSoundAction)
                    {
                        maSoundActions.Append(lSoundAction);
                    }
                }
                else
                {
                    if (lpActiveRaceCarInterface->IsRaceCarActive(lePlayerCarIndex))
                    {
                        lSoundAction.Construct(mPlayerLookAheadPos,
                                               lpActiveRaceCarInterface->GetRaceCarState(lePlayerCarIndex)->mEntityId,
                                               SoundTriggerAction::E_TYPE_AHEAD_OF_ENTITY);

                        for (liIndex = 0; liIndex < liTriggerCount; ++liIndex)
                        {
                            BrnWorld::TriggerId lTriggerID = lpTriggerIDs[liIndex];

                            if (lTriggerID.GetOwner() == 56)
                            {
                                u32 luTriggerIndex = lTriggerID.GetIndex();
                                const BrnTrigger::TriggerRegion* lpTriggerRegion = mpTriggerData->GetRegion(luTriggerIndex);

                                if (lpTriggerRegion->GetType() == BrnTrigger::TriggerRegion::E_TYPE_GENERIC_REGION)
                                {
                                    const BrnTrigger::GenericRegion* lpGenericRegion =
                                        static_cast<const BrnTrigger::GenericRegion*>(lpTriggerRegion);

                                    lSoundAction.SetTriggerActive(lpGenericRegion->GetType());
                                }
                            }
                        }

                        mCachedLookAheadSoundAction = lSoundAction;
                        maSoundActions.Append(lSoundAction);
                    }
                }
            }
            break;
        }

        default:
            CGS_FAIL_AT("Unexpected trigger result", CGS_ARTIST_FILE, 637);
            break;
        }

        liEventId = lpTriggerResultQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    // Between two look-ahead queries the last answer counts, at the new position.
    if (!mbCarHasTeleported && mbDoSoundLookAheadThisFrame && !mCachedLookAheadSoundAction.IsEmpty())
    {
        mCachedLookAheadSoundAction.mQueryPos = mPlayerLookAheadPos;
        maSoundActions.Append(mCachedLookAheadSoundAction);
        mCachedLookAheadSoundAction.ClearAction();
    }

    CheckSoundActions(lpActiveRaceCarInterface);

    CgsDev::PerfMonCpu::StopMonitor(miPostWorldUpdatePM);
}

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNTRIGGERQUERYMANAGER_FILE
