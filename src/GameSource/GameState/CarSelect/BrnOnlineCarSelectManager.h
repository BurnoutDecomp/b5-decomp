#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "BrnCommonTypes.h"   // CgsID, Vector3

#include "GameSource/GameState/BrnGameStateSharedIO.h" // GameStateModuleIO::GameActionQueue (real typedef)
#include "GameSource/GameState/CarSelect/BrnCarSelectManager.h" // GameStateModuleIO::ControllerInput, BrnProgression::CarData

// Recovered source slice for BrnGameState::OnlineCarSelectManager (DWARF: BrnOnlineCarSelectManager.h:61,
// non-polymorphic struct). The declaration shape follows DecFIGS; member order and each named field
// are gated by ARTIST stores and accesses in the owning functions. Pointers are
// the DWARF's raw pointers (BrnOnlineCarSelectManager.h), 4 bytes each on the console.

namespace BrnGameState   { class GameStateModule; }
namespace BrnProgression { class ProgressionManager; }
namespace BrnResource    { struct VehicleList; class WheelList; }

namespace BrnGameState
{
struct OnlineCarSelectManager
{
    // DWARF BrnOnlineCarSelectManager.h:65.
    enum EInternalState
    {
        E_INTERNAL_STATE_NONE                    = 0,
        E_INTERNAL_STATE_CAR_SELECT              = 1,
        E_INTERNAL_STATE_CAR_MODIFICATION        = 2,
        E_INTERNAL_STATE_WAIT_FOR_HOST_TO_CHOOSE = 3,
        E_INTERNAL_STATE_WAIT_FOR_ONLINE         = 4,
        E_INTERNAL_STATE_COUNT                   = 5,
    };

    // DWARF BrnOnlineCarSelectManager.h:77.
    enum ECarChangeState
    {
        E_CAR_CHANGE_NONE    = 0,
        E_CAR_CHANGE_REQUEST = 1,
        E_CAR_CHANGE_BUSY    = 2,
        E_CAR_CHANGE_COUNT   = 3,
    };

    void Construct(GameStateModule* lpGameStateModule,
                   BrnProgression::ProgressionManager* lpProgressionManager);  // X360 0x823565C0
    void EnterModification(GameStateModuleIO::GameActionQueue* lpActionQueue);        // X360 0x8238EEA0
    void EnterWaitForHost(GameStateModuleIO::GameActionQueue* lpActionQueue);         // X360 0x82356650
    void StreamingFinished(CgsID lActiveCarZeroId,
                           GameStateModuleIO::GameActionQueue* lpActionQueue);        // X360 0x82358AC8

    // Reference Prepare(const VehicleList*, const WheelList*), inlined on the console into
    // GameStateModule::Prepare's terminal stage (the two `stw` into +0x0C / +0x10).
    void Prepare(const BrnResource::VehicleList* lpVehicleList, const BrnResource::WheelList* lpWheelList)
    {
        mpVehicleList = lpVehicleList;
        mpWheelList = lpWheelList;
    }

    // Reference inline accessor; ProcessGameEvents' case 123 tests it (`lbzx` of +0x14).
    bool IsInOnlineCarSelect() const { return mbIsInOnlineCarSelect; }

    // Reference inline accessor; case 123 reads it (`ld` of +0x48) to hand the free-burn car back.
    // The car the player drives back into, or the default car when none is held (ARTIST 0x823A3960..0x823A3978).
    CgsID GetFreeburnCarId() const
    {
        if (mFreeburnCarId == 0)
        {
            return CgsIDCompress("PUSMC01");
        }
        return mFreeburnCarId;
    }

    // Reference inline accessors; GameStateModule::GetListOfPlayerSelectableVehicles reads both
    // (`lwzx` of +0x68 and `lbzx` of +0x61).
    s32  GetVehicleClassLimit() const    { return miVehicleClassLimit; }
    bool GetHostChoiceAndNotHost() const { return mbHostChoiceAndNotHost; }

    // Leave online car select: reset the state words, post actions 76 / 77 / 7
    // and lift the car-select pause. Body in BrnOnlineCarSelectManager_wN3_01.cpp.
    void ExitOnlineCarSelect(GameStateModuleIO::GameActionQueue* lpActionQueue);

    // Called by EnterModification, which forwards its action queue.
    void StartCarModificationState(GameStateModuleIO::GameActionQueue* lpActionQueue);

    // Online car-select entry, car change and final submission. Bodies in the .cpp.
    void EnterOnlineCarSelect(GameStateModuleIO::GameActionQueue* lpActionQueue,
                              const Vector3 lPlayerPosition, const Vector3 lPlayerDirection,
                              s32 liVehicleClassLimit, bool lbHostChoiceAndNotHost);
    void StartWaitForOnline(GameStateModuleIO::GameActionQueue* lpActionQueue);

    // X360 ARTIST 0x8239C480; DecFIGS declares void Update(GameActionQueue*,
    // const ControllerInput*, float32_t). The online timer event, timeout handoff,
    // state-specific car-change step and showability byte are all emitted here.
    void Update(GameStateModuleIO::GameActionQueue* lpActionQueue,
                const GameStateModuleIO::ControllerInput* lpControllerInput,
                f32 lfFrameDelta);
    void RequestChangeCar(GameStateModuleIO::GameActionQueue* lpActionQueue, const CgsID& lCardId);
    void SubmitFinalCarSelection(GameStateModuleIO::GameActionQueue* lpActionQueue);

    // Reference inline accessor; ProcessStreamingCompleteEvent and ProcessGameEvents' case 94
    // read the byte.
    bool IsWaitingForStreaming() const { return mbWaitingForStreaming; }

    // ProcessGameEvents' case-94 MODEL step reaches it through EnterCarSelect.
    // Body in BrnOnlineCarSelectManager_wBT_01.cpp.
    void EnterCarSelect(GameStateModuleIO::GameActionQueue* lpActionQueue) { StartCarSelectState(lpActionQueue); }   // DWARF BrnOnlineCarSelectManager.h:119, header-inline
    void StartCarSelectState(GameStateModuleIO::GameActionQueue* lpActionQueue);

private:
    void SaveChosenLiveryForCar(CgsID lCarId);
    void SpawnInStartCar(GameStateModuleIO::GameActionQueue* lpActionQueue);           // BrnOnlineCarSelectManager_wBT_01.cpp
    const BrnProgression::CarData* GetProfileCarData(CgsID& lrCarID) const;           // BrnOnlineCarSelectManager_wBT_01.cpp
    void UpdateRequestCarChangeState(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void UpdateChangeCarState(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void TeleportCurrentVehicle(GameStateModuleIO::GameActionQueue* lpActionQueue);
    void GetCurrentPlayerVehicle(CgsID& lrCarID) const;
    void SendOnlineChangeCarAction(GameStateModuleIO::GameActionQueue* lpActionQueue, bool lbFinalSelection);
    void UpdateCarColour(CgsID lCarId, GameStateModuleIO::GameActionQueue* lpActionQueue);   // DWARF h:186

    EInternalState                                meInternalState;          // X360 this+0
    GameStateModule*                              mpGameStateModule;        // console +0x04
    BrnProgression::ProgressionManager*           mpProgressionManager;     // console +0x08
    const BrnResource::VehicleList*               mpVehicleList;            // console +0x0C
    const BrnResource::WheelList*                 mpWheelList;              // console +0x10
    bool                                          mbIsInOnlineCarSelect;    // X360 this+20
    f32                                           mfTimeLeftInCarSelect;    // X360 this+24 (NOT zeroed by Construct)
    Vector3                                       mSpawnPosition;           // X360 this+32 (stvx128 zero)
    Vector3                                       mSpawnDirection;          // X360 this+48 (stvx128 zero)
    CgsID                                         mStartCarId;              // X360 this+64
    CgsID                                         mFreeburnCarId;           // X360 this+72
    CgsID                                         mDesiredCarId;            // X360 this+80
    CgsID                                         mCacheDuringChangeCarId;  // X360 this+88
    bool                                          mbWaitingForStreaming;    // X360 this+96 (StreamingFinished clears)
    bool                                          mbHostChoiceAndNotHost;   // X360 this+97
    ECarChangeState                               meStateOfChangingCars;    // X360 this+100
    s32                                           miVehicleClassLimit;      // DWARF :193 (NOT zeroed by Construct)
};
}

#ifndef CGS_ARTIST_BRNONLINECARSELECTMANAGER_H_FILE
#define CGS_ARTIST_BRNONLINECARSELECTMANAGER_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\CarSelect/BrnOnlineCarSelectManager.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState {
// X360 0x823565C0. Initialise the online car-select manager to its idle defaults: store the two
// owning pointers, clear the internal state, null the list pointers, clear the online flag, zero both
// spawn vectors (the X360 emits two stvx128 register stores at +32 / +48), zero the four car-id slots
// (the asm `li r11,0; std r11,0x40/0x48/0x50/0x58` proves 0), and clear the streaming flag + change-car
// state. The assert uses the literal file/line the build baked in (raw Begin/Fire/End rather than
// CGS_ASSERT, which would inject __FILE__/__LINE__). mfTimeLeftInCarSelect (+24) and miVehicleClassLimit
// are deliberately left uninitialised -- no store at those offsets in the X360 code.
inline void OnlineCarSelectManager::Construct(GameStateModule* lpGameStateModule,
                                       BrnProgression::ProgressionManager* lpProgressionManager)
{
    CGS_ASSERT_AT(lpGameStateModule, "lpGameStateModule", CGS_ARTIST_BRNONLINECARSELECTMANAGER_H_FILE, 252);

    meInternalState = E_INTERNAL_STATE_NONE;
    mpGameStateModule = lpGameStateModule;
    mpProgressionManager = lpProgressionManager;
    mpVehicleList = 0;
    mpWheelList = 0;
    mbIsInOnlineCarSelect = false;

    mSpawnPosition.SetZero();
    mSpawnDirection.SetZero();

    mStartCarId             = 0;
    mFreeburnCarId          = 0;
    mDesiredCarId           = 0;
    mCacheDuringChangeCarId = 0;

    mbWaitingForStreaming = false;
    meStateOfChangingCars = E_CAR_CHANGE_NONE;
}

// X360 0x8238EEA0. Enter the car-modification flow; only valid from the internal car-select state
// (asserts otherwise), then delegates to the modification state set-up helper. The X360 builds the
// assert message into a StrStream buffer; since the text is a plain string literal it is passed
// directly as the CGS_ASSERT message.
inline void OnlineCarSelectManager::EnterModification(GameStateModuleIO::GameActionQueue* lpActionQueue)
{
    CGS_ASSERT_STREAM_AT(meInternalState == E_INTERNAL_STATE_CAR_SELECT, "OnlineCarSelectManager: Need to be in E_INTERNAL_STATE_CAR_SELECT state.", CGS_ARTIST_BRNONLINECARSELECTMANAGER_H_FILE, 340);

    StartCarModificationState(lpActionQueue);
}

// X360 0x82356650. Transition into the wait-for-host-to-choose state; only valid from the internal
// car-select state (asserts otherwise, verbatim baked file/line BrnOnlineCarSelectManager.h:354).
// The action-queue parameter is part of the DWARF shape but unused by the body (the X360 Hex-Rays
// elided it), so it is left unnamed-but-present.
inline void OnlineCarSelectManager::EnterWaitForHost(GameStateModuleIO::GameActionQueue* /*lpActionQueue*/)
{
    CGS_ASSERT_STREAM_AT(meInternalState == E_INTERNAL_STATE_CAR_SELECT, "OnlineCarSelectManager: Need to be in E_INTERNAL_STATE_CAR_SELECT state.", CGS_ARTIST_BRNONLINECARSELECTMANAGER_H_FILE, 354);

    meInternalState = E_INTERNAL_STATE_WAIT_FOR_HOST_TO_CHOOSE;
}
}
