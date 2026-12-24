// ============================================================================
// GameSource/Director/DirectorModule/BrnDirectorGameState.cpp
//
// Compilation home for the BrnDirector::GameState slice this TU owns:
//   - GameState::Clear @0x82218930  (reset the director's per-event game-state snapshot)
//
// Clear is run by BrnDirector::MainDirector::Construct (and re-run by the replay director in
// FillInSharedInfo / PreSceneQueryUpdate) to seed a fresh event snapshot. It is NOT a whole-
// struct memset -- it stamps the three space transforms to identity, zeroes the per-frame
// vector, and seeds each scalar/flag to its specific reset value (the X360 store offsets are
// cross-checked against the reconstructed layout in BrnDirectorGameState.h). The float
// constants are flt_82001C98 = 1.0f and flt_82001CC0 = 0.0f.
//
// This TU also owns the DataJournal<EEventState,2>::GetCurrent() (non-const) instance the X360
// emits out-of-line @0x821FBB80 (linker-attributed to BrnDirector::GameState): it asserts the
// journal is non-empty (miSize > 0, BrnDirectorDataJournal.h) and returns &maEntries[miWriteIndex].
// The body is the generic inline in BrnDirectorDataJournal.h; forced out-of-line via the explicit
// member instantiation at the foot of this file.
// ============================================================================

#include "GameSource/Director/DirectorModule/BrnDirectorGameState.h"

namespace BrnDirector
{

// ----------------------------------------------------------------------------
// BrnDirector::GameState::Clear @0x82218930. The statement order is the PS3 line table's (BrnDirectorGameState.h:266..:370,
// each line's store offset); ARTIST adds mbPlayerEliminated / mbModeTimeExpired (0x82218C14) and miPlayerTeam (the last store).
// miActionRequestedCamera is not written.
// ----------------------------------------------------------------------------
void GameState::Clear()
{
    mbCrashActiveWithSlomoSinceStart            = false;                             // +0xFA
    mbGameIntroFlybyActive                      = false;                             // +0xD9
    mbNewProfileIntroActive                     = false;                             // +0xD8
    mbCanUseSlomo                               = true;                              // +0x100
    mbTakedownActive                            = false;                             // +0xDA
    mbIsRevengeTD                               = false;                             // +0xDB
    mbIsShutdown                                = false;                             // +0xDC
    mbIsSignatureTD                             = false;                             // +0xDD
    mbCrashActive                               = false;                             // +0xF9
    mbCrashNavShown                             = false;                             // +0x101
    mbColourCalibrationShown                    = false;                             // +0x102
    meTakedownVictimID                          = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // +0xE0
    mBaseDriveThruTransform.SetIdentity();
    mDriveThruTransform.SetIdentity();
    mbDriveThruActive                           = false;                             // +0xD0
    meDriveThruType                             = E_DRIVETHRU_INVALID;               // +0xD4
    miThisFramesActionFlags                     = 0;                                 // +0xE4
    meEventType                                 = -1;                                // +0x120
    mEventState.Construct();
    mEventState.SetAll(E_EVENT_STATE_ACTIVE);
    miEventSpecificShotGroup                    = -1;                                // +0x134
    muNumberOfCarsInIntro                       = 0;                                 // +0x10C
    meTargetRaceCarIndex                        = E_ACTIVE_RACE_CAR_INDEX_0;         // +0x140
    meTargetVehicleRefType                      = VehicleRef::E_PLAYER_CAR;          // +0x144
    meBeatenRivalRaceCarIndex                   = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // +0x15C
    mfCarAddedPresentationTimeRemaining         = 0.0f;                              // +0x154
    mbNewCarAdded                               = false;                             // +0x152
    meJunkyardState                             = E_JY_INACTIVE;                     // +0x180
    mbNewCarUnlockedThisFrame                   = false;                             // +0x185
    mbIsRivalUnlock                             = false;                             // +0x184
    mJunkyardId                                 = 0;                                 // +0x190
    miJunkyardPosIndex                          = -1;                                // +0x198
    mbJunkyardCarModActive                      = false;                             // +0x1A1
    mbJunkyardPosJustChanged                    = false;                             // +0x19C
    mbJunkyardPosIsLeft                         = true;                              // +0x19D
    mbJunkyardPlayerRespawnedThisFrame          = false;                             // +0x19E
    mbJunkyardSelectionChangedMessageReceivedThisFrame = false;                             // +0x19F
    mbJunkyardSelectionChangedMessageWaiting    = false;                             // +0x1A0
    mbPlayerBeenActive                          = false;                             // +0x150
    mbShouldResetPlayerCameraThisFrame          = false;                             // +0x151
    mfPlayerInactiveTime                        = 0.0f;                              // +0x14C
    mfPadInactiveTime                           = 0.0f;                              // +0x148
    mbPaybackActive                             = false;                             // +0xF0
    meActivePaybackType                         = static_cast<BrnNetwork::EPaybackType>(3); // +0xF4
    mbPlayerAndRivalImpactOccured               = false;                             // +0x1B1
    mbPlayerWonImpactAgainstRival               = false;                             // +0x1B2
    mbPlayerCheckedTraffic                      = false;                             // +0x1B3
    mbPlayerInTunnel                            = false;                             // +0xF8
    mbPlayerHitCheckpointThisFrame              = false;                             // +0x1B4
    mbPlayerPerformedStunt                      = false;                             // +0x1B5
    mbComboWarningActive                        = false;                             // +0x1B6
    mfPlayerBoostPercentage                     = 0.0f;                              // +0x1B8
    mRankUpInfo.mbDoingRankUp                   = false;                             // +0x1D4
    mfHowCloseToTotalled                        = 0.0f;                              // +0x1BC
    mbRoadRageOneMoreCrashToWrecked             = false;                             // +0x1C0
    mbRoadRageTotalled                          = false;                             // +0x1C1
    mbTrainingPause                             = false;                             // +0x1C2
    mbWonLastEvent                              = false;                             // +0x104
    mbShortCutMenuShown                         = false;                             // +0x103
    mbPlayerWasTakenDown                        = false;                             // +0x1C3
    mePlayerKillerIndex                         = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // +0x1C4
    mbRankUpMessageWaiting                      = false;                             // +0x1AA
    mbRankUpMessageReceivedThisFrame            = false;                             // +0x1AB
    miRankUpNewRank                             = 0;                                 // +0x1AC
    mbDoing100PercentSequence                   = false;                             // +0x1B0
    mbStartingFreeburnDueToPlayerJoinThisFrame  = false;                             // +0x1C8
    mbIsOnlineCarSelectActive                   = false;                             // +0x1A5
    mbHasOnlineCarSelectBeenAborted             = false;                             // +0x1A6
    mbOnlineCarSelectCarIsShowable              = true;                              // +0x1A2
    mbOnlineCarSelectCanStartRaceIntro          = false;                             // +0x1A7
    mbOnlineRaceIntroCanUseBars                 = true;                              // +0x1A9
    mbOnlineCarSelectMustClampToCar             = false;                             // +0x1A8
    mbPlayerEliminated                          = false;                             // +0x1D0
    mbModeTimeExpired                           = false;                             // +0x1D1
    mbJunkyardCarUnlockTickedClosedThisFrame    = false;                             // +0x1A3
    mbJunkyardCarUnlockTickedClosedThisFrameMessageWaiting = false;                             // +0x1A4
    mShowTimeInfo.Clear();
    mDirectorProfileData.Construct();
    mFinishLineNorthmostDir.SetZero();
    mFinishLineID                               = 0;                                 // +0x160
    mpEventJLBox                                = 0;                                 // +0x0
    mTrafficLightSpace.SetIdentity();
    miPlayerTeam                                = 0;                                 // +0x1CC
}

// ----------------------------------------------------------------------------
// BrnDirector::GameState::ResetPerFrameData
//
// ⭐ RECOVERED 2026-08-01. There is NO standalone symbol for this in the X360 image -- it is
// INLINED, and its one emission site is the head of MainDirector::ProcessInputQueue
// @0x82237350..0x822373AC, which materialises the GameState base
// (`addis r11, r31, 3; addi r11, r11, 0x37E0`) and then zeroes nineteen fields before it
// touches the event queue at all. Every store below is that list, read literally off the asm;
// each one resolves to a member of this struct with no leftovers.
//
// NAMING: the DecFIGS DWARF declares exactly one member on GameState with this shape --
// `void ResetPerFrameData()` (BrnDirectorGameState.h:258) -- and this header has carried that
// declaration unbodied since the struct landed. De-inlined here rather than open-coded in the
// director so the per-frame contract lives with the type that owns the fields.
// FLAG: the NAME is the DWARF's and the shape matches; if a later attestation shows the block
//   belongs to some other member, only the name changes -- the body is asm.
// ----------------------------------------------------------------------------
void GameState::ResetPerFrameData()
{
    mfPlayerBoostPercentage             = 0.0f;   // stfs 0.0, 0x1B8
    miThisFramesActionFlags             = 0;      // stw  0,   0x0E4

    mbJunkyardPosJustChanged            = false;  // stb 0, 0x19C
    mbNewCarUnlockedThisFrame           = false;  // stb 0, 0x185
    mbShouldResetPlayerCameraThisFrame  = false;  // stb 0, 0x151
    mbPlayerAndRivalImpactOccured       = false;  // stb 0, 0x1B1
    mbPlayerWonImpactAgainstRival       = false;  // stb 0, 0x1B2
    mbPlayerCheckedTraffic              = false;  // stb 0, 0x1B3
    mbPlayerInTunnel                    = false;  // stb 0, 0x0F8
    mbPlayerHitCheckpointThisFrame      = false;  // stb 0, 0x1B4
    mbPlayerPerformedStunt              = false;  // stb 0, 0x1B5
    mbComboWarningActive                = false;  // stb 0, 0x1B6
    mbRankUpMessageReceivedThisFrame    = false;  // stb 0, 0x1AB
    mbJunkyardPlayerRespawnedThisFrame  = false;  // stb 0, 0x19E
    mbJunkyardSelectionChangedMessageReceivedThisFrame = false;   // stb 0, 0x19F
    mbStartingFreeburnDueToPlayerJoinThisFrame         = false;   // stb 0, 0x1C8
    mbJunkyardCarUnlockTickedClosedThisFrame           = false;   // stb 0, 0x1A3

    // stb 0, 0x1D6 -- RankUpInfo::mbNewRivalFocusThisFrame, the byte IsNewRankUpRivalThisFrame()
    // reads.
    mRankUpInfo.mbNewRivalFocusThisFrame = false;

    // stb 0, 0x1E8 .. 0x1EC -- ShowTimeInfo::ResetPerFrameData (DWARF h:227): the five ThisFrame
    // bools. mbInIntro (+0x1ED) is NOT per-frame and is not touched.
    mShowTimeInfo.ResetPerFrameData();
}

} // namespace BrnDirector

// The DataJournal<EEventState,2>::GetCurrent() const instance the X360 emits @0x821FBB80 (its export name is cut
// to `BrnDirector::GameState::`; DWARF BrnDirectorDataJournal.h:101). The body is the generic inline in
// BrnDirectorDataJournal.h; this explicit member instantiation forces it out-of-line here.
template const BrnDirector::GameState::EEventState&
    BrnDirector::DataJournal<BrnDirector::GameState::EEventState, 2>::GetCurrent() const;
