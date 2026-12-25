#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "BrnCommonTypes.h"   // CgsID
#include "GameSource/GameState/BrnGameStateSharedIO.h"   // GameStateModuleIO::EPlayerScoringIndex (committed home)

// Owning header for BrnGameState::CarSelectManager -- the junkyard car-select state machine (the
// player drove into a junkyard; this runs the car-swap / car-unlock-sequence / car-modification
// flow). DWARF: BrnCarSelectManager.h:59 (non-polymorphic struct). GROWN to the full DWARF member
// layout + all methods; bodies land across two .cpp TUs.
//
// On the X360 every raw pointer is 4 bytes and CgsID is 8 bytes, so the console class is ~0x7C
// bytes; _AssertLayout() pins the CgsID spacing and the spawn-array length.
//
// X360 member byte offsets (console, 4-byte ptrs) the bodies bind to, for reference:
//   +0x00 meState (s32)            +0x04 mfStateTimer (f32)
//   +0x08 mpGameStateModule        +0x0C mpTriggerQueryManager   +0x10 mpProgressionManager
//   +0x14 mpVehicleList            +0x18 mpWheelList
//   +0x20 mJunkyardId (CgsID 8B)
//   +0x28..+0x3B maSpawnLocations[5] (5 x 4B ptr)
//   +0x3C meLastSpawnLocationType (s32)
//   +0x40 mStartCarId  +0x48 mDesiredCarId  +0x50 mCacheDuringChangeCarId  (CgsID 8B each)
//   +0x58 mbWaitingForStreaming     +0x5C muUnlockCount (u32)
//   +0x60 mCurrentCarToUnlock (CgsID 8B)
//   +0x68 mbCurrentCarTickerVisible +0x6C mfCarUnlockFadedOutTargetTime (f32)
//   +0x70..+0x78 the nine trailing bool flags (see members below)

namespace BrnGameState     { class GameStateModule; class TriggerQueryManager; }
namespace BrnProgression   { class ProgressionManager; class CarData; }
namespace BrnResource      { struct VehicleList; class WheelList; }
namespace BrnTrigger       { struct SpawnLocation; }

namespace BrnGameState
{
// EnterJunkyardAtStartOfGame's DWARF signature names GameStateModuleIO::EPlayerScoringIndex (its
// committed home is BrnGameStateSharedIO.h, #included above -- do NOT redefine it here) and a
// CarSelectionChangedAction*. The action structs are GameStateModuleIO game-action payloads whose
// field layouts are NOT in this TU's exports; they are posted as opaque sized buffers (the
// DriveThruManager precedent). Forward-declare the two payload/param names so the signature type-checks.
namespace GameStateModuleIO
{
    // CarSelectionChangedAction is TYPED as of 2026-08-01 -- its full 64-byte layout is in
    // BrnGameActions.h (both ends of action 64 agree on every offset). The forward declaration
    // stays so this header does not have to pull the whole action family; the .cpp includes it.
    struct CarSelectionChangedAction;
    struct ControllerInput;                                    // Update() param (passed through; never deref'd here)
}

// The pointer members are the DWARF's raw pointers (BrnCarSelectManager.h:175..:184), 4 bytes
// each on the console. The PC tree's HostPointer<T> wrapper is not ARTIST's type: as a struct it
// kept the XDK from merging Construct's five maSpawnLocations stores into ARTIST's
// `std 0x28; std 0x30; stw 0x38` (0x823564D0).

class CarSelectManager
{
public:
    // DWARF BrnCarSelectManager.h:66.
    enum State
    {
        E_STATE_NONE                           = 0,
        E_STATE_TRANSITION_IN                  = 1,
        E_STATE_DISPLAY_UNLOCKED_CARS          = 2,
        E_STATE_DISPLAY_UNLOCKED_SHUTDOWN_CARS = 3,
        E_STATE_CAR_SELECT                     = 4,
        E_STATE_CAR_MODIFICATION               = 5,
        E_STATE_REQUEST_CAR_CHANGE             = 6,
        E_STATE_STARTING_CHANGING_CAR          = 7,
        E_STATE_CHANGING_CAR                   = 8,
        E_STATE_EXITING                        = 9,
    };

    static const u32 KU_CARSELECT_SPAWNLOCATION_COUNT = 5;   // DWARF :43
    static const u32 KU_CARSELECT_MAX_LIVERIES        = 5;   // DWARF :44
    // BrnTrigger::SpawnLocation::Type::E_TYPE_COUNT (the "no spawn location" sentinel == 4).
    static const s32 KI_SPAWNLOCATIONTYPE_NONE = 4;

    // ---- public API (DWARF :88-159) ----------------------------------------
    void Construct(const TriggerQueryManager* lpTriggerQueryManager,
                   GameStateModule* lpGameStateModule,
                   BrnProgression::ProgressionManager* lpProgressionManager);   // X360 0x823564D0
    // DWARF h:121, header-inline (no ARTIST copy).
    bool IsInJunkyard() const { return mJunkyardId != 0; }
    // Inlined in ProcessStreamingCompleteEvent @0x82390200: manager +0x58.
    bool IsWaitingForStreaming() const { return mbWaitingForStreaming; }

    // [car-audio] HARNESS-ONLY accessor -- NO console symbol (meState is private and the
    // X360 reads it in-class). True once the junkyard has finished transitioning IN and the
    // carousel is live, which is the only moment a RequestChangeCar behaves like the player
    // moving the selection: firing during E_STATE_TRANSITION_IN overwrites meState and the
    // GUI car-select screen then never enters (measured 2026-09-16 -- four runs whose
    // BRN_DEBUG_JUNKYARD_CAR pick was frame-counted instead of state-gated never printed
    // "Entering Car Select"). Used only by GameStateModule::HarnessInjectJunkyardCarBringUp.
    bool IsAtCarSelect() const { return meState == E_STATE_CAR_SELECT; }
    void Prepare(const BrnResource::VehicleList* lpVehicleList,
                 const BrnResource::WheelList* lpWheelList);
    void Update(GameStateModuleIO::GameActionQueue* lpActionQueue,
                const GameStateModuleIO::ControllerInput* lpControllerInput,
                f32 lfGameTimestep);                                            // X360 0x8239C218
    void EnterJunkyard(GameStateModuleIO::GameActionQueue* lpActionQueue, CgsID lJunkyardId); // X360 0x82398508
    void EnterCarSelect(GameStateModuleIO::GameActionQueue* lpActionQueue) { StartCarSelectState(lpActionQueue); }   // DWARF BrnCarSelectManager.h:136, header-inline (PS3 h:413)
    void EnterModification(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void ExitJunkyard(GameStateModuleIO::GameActionQueue* lpActionQueue);             // X360 0x82387880
    void ForceExitJunkyard(GameStateModuleIO::GameActionQueue* lpActionQueue, bool lbToOnlineEvent); // X360 0x8239C418
    void RequestChangeCar(const CgsID& lCarId);
    void StreamingFinished(CgsID lActiveCarZeroId, GameStateModuleIO::GameActionQueue* lpActionQueue);
    void EnterJunkyardAtStartOfGame(GameStateModuleIO::GameActionQueue* lpActionQueue,
                                    CgsID lJunkyardId, CgsID lCarModelId, CgsID lWheelId,
                                    GameStateModuleIO::EPlayerScoringIndex leScoringIndex,
                                    GameStateModuleIO::CarSelectionChangedAction* lpCarSelectChangedAction); // X360 0x82393080
    void ReallyEnterJunkyardAtStartOfGame(GameStateModuleIO::GameActionQueue* lpActionQueue); // X360 0x823931F8
    void OnCarUnlockTickerComplete();
    void SetCarUnlockEnabled(bool lbEnabled) { mbCarUnlockEnabled = lbEnabled; }   // inlined by ProcessGameEvents case 151

    // MOVED OUT OF THE PRIVATE BLOCK 2026-08-02 (car-select handover wave). The DWARF groups it
    // with the private helpers, but GameStateModule::ProcessGameEvents @0x823A0A18 calls it
    // DIRECTLY from the case-94 junkyard arm (xref in the ARTIST export set, alongside
    // EnterModification and ExitJunkyard which the DWARF already has public). Its three other
    // callers (StartUnlockState / EndTransitionInState / EndUnlockState) are internal.
    void StartCarSelectState(GameStateModuleIO::GameActionQueue* lpActionQueue);         // X360 0x823872D0

private:
    // ---- private helpers (DWARF :166-285) ----------------------------------
    void UpdateCarColour(CgsID lCarId, GameStateModuleIO::GameActionQueue* lpActionQueue) const;
    void SaveChosenLiveryForCar(CgsID lCarId);
    void StartTransitionInState(GameStateModuleIO::GameActionQueue* lpActionQueue);      // X360 0x823929D0
    void EndTransitionInState(GameStateModuleIO::GameActionQueue* lpActionQueue);        // X360 0x82392B30
    void StartCarModificationState(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void StartUnlockState(GameStateModuleIO::GameActionQueue* lpActionQueue);            // X360 0x82387730
    void UpdateRequestCarChangeState(GameStateModuleIO::GameActionQueue* lpActionQueue); // X360 0x82387AB8
    void UpdateChangeCarState(GameStateModuleIO::GameActionQueue* lpActionQueue);        // X360 0x823986D0
    void UpdateUnlockState(GameStateModuleIO::GameActionQueue* lpActionQueue);           // X360 0x82398920
    void EndUnlockState(GameStateModuleIO::GameActionQueue* lpActionQueue);              // X360 0x82392C58
    void UpdateExitState(GameStateModuleIO::GameActionQueue* lpActionQueue);             // X360 0x82398C20
    void SetupSpawnLocations();
    void SetupNormalUnlockList();
    bool IsThisCarInCurrentUnlockSequence(const BrnProgression::CarData* lpProfileCar) const;
    void SetupShutdownUnlockList();
    void SpawnInStartCar(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void GetCurrentPlayerVehicle(CgsID& lrCarID) const;
    const BrnProgression::CarData* GetProfileCarData(CgsID& lrCarID) const;
    void RequestStreamingForUnlock(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void TeleportCurrentVehicle(GameStateModuleIO::GameActionQueue* lpActionQueue);
    CgsID GetNextUnlockCarID(CgsID lCurrentID);

public:
    // [tut-ticker] X360-inlined read of mJunkyardId (+0x20): ModeManager::PreWorldUpdate
    // @0x823537B8 and GameStateModule::ShouldAllowTimedTutorialTips @0x82356DB0 both `ld` the
    // CgsID at gsm+183744 == &mCarSelectManager + 0x20 and test it non-zero ("is a junkyard
    // flow active"). De-inlined to this named accessor; no symbol exists in the image.
    CgsID GetJunkyardId() const { return mJunkyardId; }

    void DEBUG_UnlockCarsForTesting();

    // Never-called layout pin (complete-class, private access). PARITY-BY-NAMED-MEMBER: pins the
    // ABI-stable structural facts (CgsID == 8B spacing, spawn-array length) rather than the X360
    // absolute byte offsets (which shift under the x64 4-byte vs 8-byte pointer delta).
    static void _AssertLayout();

private:
    friend class GameStateDebugComponent; // ARTIST GameStateDebugComponent::OnActivate binds these console fields
    State                                          meState;                       // +0x00  :172
    f32                                            mfStateTimer;                  // +0x04  :173
    GameStateModule*                               mpGameStateModule;             // +0x08  :175
    const TriggerQueryManager*                     mpTriggerQueryManager;         // +0x0C  :176
    BrnProgression::ProgressionManager*            mpProgressionManager;          // +0x10  :177
    const BrnResource::VehicleList*                mpVehicleList;                 // +0x14  :179
    const BrnResource::WheelList*                  mpWheelList;                   // +0x18  :180
    CgsID                                          mJunkyardId;                   // +0x20  :182
    const BrnTrigger::SpawnLocation*               maSpawnLocations[KU_CARSELECT_SPAWNLOCATION_COUNT]; // +0x28 :184
    s32                                            meLastSpawnLocationType;       // +0x3C  :185
    CgsID                                          mStartCarId;                   // +0x40  :187
    CgsID                                          mDesiredCarId;                 // +0x48  :188
    CgsID                                          mCacheDuringChangeCarId;       // +0x50  :189
    bool                                           mbWaitingForStreaming;         // +0x58  :191
    u32                                            muUnlockCount;                 // +0x5C  :193
    CgsID                                          mCurrentCarToUnlock;           // +0x60  :194
    bool                                           mbCurrentCarTickerVisible;     // +0x68  :195
    f32                                            mfCarUnlockFadedOutTargetTime; // +0x6C  :196
    // The nine trailing bool flags (DWARF :198..:208 then :290..:292). NOTE: parity-by-named-member
    // binds each NAME to the X360 byte the bodies touch (offsets below); the residual flag<->slot
    // uncertainty is FLAGGED -- two X360 byte slots (0x72/0x74) are never read, and the DWARF
    // declaration order does not 1:1 fix which gameplay bool owns the remaining slots. The spine
    // flags (mbWaitingForStreaming, mbInCarModScreen, mbTransitionInRequestStreaming,
    // mbShutdownUnlockSequence) ARE unambiguous; the rest are best-effort behavioural bindings.
    bool                                           mbNoNormalUnlockCars;          // :198 (Construct-only; layout)
    bool                                           mbTransitionInRequestStreaming;// +0x71 :200 (Update case 1 streaming kick)
    bool                                           mbNeedToTeleportTrick;         // +0x75 :202 (exit-pending latch -- FLAG)
    bool                                           mbInCarModScreen;              // +0x73 :204 (CarMod vs CarSelect return state)
    bool                                           mbShutdownUnlockSequence;      // +0x70 :206 (SetupShutdownUnlockList gate / state 3)
    bool                                           mbCarUnlockEnabled;            // :208 (Construct=true; public SetCarUnlockEnabled)
    bool                                           mbDEBUG_DisableUnlock;         // +0x76 :290 (zeroes the unlock count when set -- FLAG)
    bool                                           mbDEBUG_UnlockTrophyCarsForTesting;   // +0x77 :291
    bool                                           mbDEBUG_UnlockShutdownCarsForTesting; // +0x78 :292
};
}

#ifndef CGS_ARTIST_BRNCARSELECTMANAGER_H_FILE
#define CGS_ARTIST_BRNCARSELECTMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\CarSelect/BrnCarSelectManager.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState {
// ============================================================================
// Construct (X360 0x823564D0). [committed body -- preserved verbatim]
// Initialise the car-select manager to its idle defaults: store the three owning pointers, clear the
// state/timer, null the list + spawn-location pointers + car ids, and seed the unlock flags.
// mCurrentCarToUnlock / mfCarUnlockFadedOutTargetTime are deliberately left uninitialised (no store
// at those offsets in the X360 code).
// ============================================================================
inline void CarSelectManager::Construct(const TriggerQueryManager* lpTriggerQueryManager,
                                 GameStateModule* lpGameStateModule,
                                 BrnProgression::ProgressionManager* lpProgressionManager)
{
    CGS_ASSERT_AT(lpTriggerQueryManager, "lpTriggerQueryManager", CGS_ARTIST_BRNCARSELECTMANAGER_H_FILE, 319);
    CGS_ASSERT_AT(lpGameStateModule, "lpGameStateModule", CGS_ARTIST_BRNCARSELECTMANAGER_H_FILE, 320);

    mpGameStateModule = lpGameStateModule;
    mpTriggerQueryManager = lpTriggerQueryManager;
    mpProgressionManager = lpProgressionManager;

    mfStateTimer = 0.0f;
    meState      = E_STATE_NONE;

    mpVehicleList = 0;
    mpWheelList = 0;

    mJunkyardId = 0;
    // One block clear (BrnCarSelectManager.h:334): ARTIST stores it as `std 0x28; std 0x30; stw 0x38`
    // (0x82356570), and the PS3 inline copy in GameStateModule::Construct (0x25A5A8) takes the
    // array's address before its five stores.
    std::memset(maSpawnLocations, 0, sizeof(maSpawnLocations));
    meLastSpawnLocationType = KI_SPAWNLOCATIONTYPE_NONE;

    mStartCarId             = 0;
    mDesiredCarId           = 0;
    mCacheDuringChangeCarId = 0;

    mbWaitingForStreaming = false;
    muUnlockCount         = 0;

    mbNoNormalUnlockCars           = false;
    mbTransitionInRequestStreaming = false;
    mbNeedToTeleportTrick          = false;
    mbInCarModScreen               = false;
    mbShutdownUnlockSequence       = false;
    mbCarUnlockEnabled             = true;
    mbDEBUG_DisableUnlock                = false;
    mbDEBUG_UnlockTrophyCarsForTesting   = false;
    mbDEBUG_UnlockShutdownCarsForTesting = false;

    // [car-audio] HARNESS-ONLY, NOT an X360 store: `BRN_DEBUG_UNLOCK_CARS=1` arms the
    // console's OWN two development cheats above, which EnterJunkyard already reads to call
    // DEBUG_UnlockCarsForTesting() (ProgressionManager::AddCar on up to 3 trophy + 3 shutdown
    // cars).  WHY IT EXISTS: the harness creates a FRESH profile every run, a fresh profile
    // owns exactly ONE car (the Cavalry), so the junkyard carousel has a single entry and
    // -CarSelectTaps has nothing to move to -- measured 2026-09-16, three runs with Next:3 /
    // DPadRight:3 / no taps all left the player on VEH_PUSMC01.  The owner's bug is "every car
    // that is not the Cavalry has no sound", so a one-car profile cannot reproduce it at all.
    // Inert unless the variable is set; a default run is byte-identical.
}

// ============================================================================
// EnterModification (X360). [committed body -- preserved verbatim]
// ============================================================================
inline void CarSelectManager::EnterModification(GameStateModuleIO::GameActionQueue* lpActionQueue)
{
    // Header-inline member (ARTIST 0x8238EDF8, assert on the header's line 427, streamed).
    CGS_ASSERT_STREAM_AT(meState == E_STATE_CAR_SELECT || meState == E_STATE_REQUEST_CAR_CHANGE,
        "CarSelectManager: Need to be in E_STATE_CAR_SELECT or E_STATE_REQUEST_CAR_CHANGE state.",
        CGS_ARTIST_BRNCARSELECTMANAGER_H_FILE, 427);

    StartCarModificationState(lpActionQueue);
}
}
