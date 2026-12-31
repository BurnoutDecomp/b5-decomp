#pragma once

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SharedClasses/DataLists/VehicleList.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "types.hpp"
#include "SharedClasses/Progression/BrnRace.h"
#include "SharedClasses/StreetData/BrnChallengeData.h"
#include "SharedClasses/StreetData/BrnStreetData.h"
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h"
#include "BrnCommonTypes.h"                                  // Vector3, CgsID, EntityId
#include "GameSource/BurnoutConstants.h"                     // EActiveRaceCarIndex
#include "GameSource/GameState/BrnGameStateSharedIO.h"       // EPlayerScoringIndex, EPlayerTeam
#include "GameSource/GameState/SharedIO/BrnGameActionData.h" // PlayerInfo (PlayerInfoResponseAction)
#include "GameSource/GameState/Progression/BrnProfile.h"      // BrnProgression::ProfileEvent (EventStateResponseAction)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"  // BrnNetwork::NetworkPlayerID
#include "GameSource/GameState/ModeManager/GameModes/BrnGameModeParams.h"  // BrnGameState::GameModeParams (PrepareForModeAction payload)
#include "GameShared/GameClasses/Containers/CgsArray.h"      // Array<T, N> (SetUpAllDriveThrusAction::maDriveThrus)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::Event
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // BitArray<64u> (RoadRulesNewRulersAction)
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h" // FastBitArray<30> (ImageGalleryDataAction)
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h" // DateAndTime (ImageGalleryImageInfoAction)
#include "GameShared/GameClasses/Gui/CgsImageFileInfo.h"     // CgsGui::ImageFileInfo (SaveImageAndAutoSaveAction / LoadImageFilesAction)
#include "GameSource/GameState/BrnCgsPlayerName.h"          // CgsNetwork::PlayerName (the road-rule score records)
#include "GameSource/GameState/Offences/BrnDriveThruManager.h"  // BrnTrigger::GenericRegion::Type (DriveThruInfo::meType)
#include "SharedClasses/Trigger/BrnRegion.h"                  // BrnTrigger::BoxRegion (BroadcastModeFinishLinesAction::mBoxRegion)
#include "GameShared/GameClasses/System/Timer/CgsTime.h"     // CgsSystem::Time (OnlineGameResults::mSecondsInEvent / maRoundTimes)
#include "GameSource/GameState/BrnGameStateTypes.h"           // BrnGameState::StuntElementType (WorldStuntAction / OnStuntElementCompleteAction)
#include "SharedClasses/World/BrnWorldRegion.h"               // [gateui] BrnWorld::ECounty (OnStuntElementCompleteForCountyAction)
#include "SharedClasses/Progression/BrnTrainingTypes.h"       // [stuntrace] BrnProgression::ETrainingType (RequestGameTrainingAction)
#include "SharedClasses/Progression/BrnTrophyUnlockData.h"    // BrnProgression::TrophyUnlockData (TrophyUnlockAction::meUnlockType) -- see the note below
#include "SharedClasses/Traffic/BrnTrafficVehicleType.h"      // [showtime-score] BrnTraffic::VehicleClass / VehicleScoreCategory (VehicleHitAction)
#include "GameSource/World/BrnWorldSharedConstants.h"         // [takedown] BrnWorld::CarControl (SetPlayerCarDriverAction::meCarControl)
#include "GameSource/GameState/Progression/BrnDerivedCars.h"    // BrnProgression::DerivedCarArray (ShowModeResultsAction)
#include "SharedClasses/Progression/BrnRival.h"                // [takedown P1] BrnProgression::Rival (RivalStateChangeAction::mRival)
#include "GameSource/GameState/Progression/BrnProgressionRivalData.h" // [takedown P1] BrnProgression::RivalData (RivalStateChangeAction::mRivalSavedData)
#include "SharedClasses/Progression/BrnRaceEventData.h"    // [rivals] BrnProgression::EventRacerPersonality (AddRivalCarAction::mPersonality)
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // [network N1] BrnGameState::BurnoutSkillzData (BurnoutSkillzAction)
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

namespace CgsNetwork { class NetworkTexture; }             // DXTDecodeImageAction (held by pointer only)
namespace BrnNetwork { struct LocalEventScoreUploadData; }  // NonUploadedModeScoresAction (held by pointer only)
namespace BrnProgression { class Profile; struct ProgressionData; }
namespace BrnGameState { struct StreetManager; }             // RoadRulesChallengeScoresAction (held by pointer only)

namespace BrnResource
{
enum ECarType ;
}

// [boost-wave2 2026-09-14] Opaque fixed-underlying-type enum declaration, the committed idiom
// this project already uses for this exact enum in BrnBoostStrategy.h. Its home is
// GameSource/Physics/VehicleManager/BrnVehicleConstants.h (`enum EImpactType : s32`); the
// forward declaration avoids dragging the whole physics-constants header into every TU that
// includes the game-action family, and the two rival-impact records below only need the type.
namespace BrnPhysics { namespace Vehicle { enum EImpactType ; } }

// Owning header for the BrnGameState::GameStateModuleIO GameAction<> family slices reconstructed
// by the GameMode/ModeManager leaf batch. Each struct is a minimal slice: only the members the
// reconstructed body touches are declared. The GameAction<T> base is modelled as an empty
// template spine (the real build adds only a static type tag, no instance data/vtable); its real
// Event base + the per-action mseType definitions land with the full BrnGameActions TU.

// ⭐ [drive-thru wave 2026-08-27] THE PLACEHOLDER IS RETIRED. This used to declare a local
// `struct TrophyUnlockData { enum UnlockType { E_UNLOCKTYPE_NONE, E_UNLOCKTYPE_COUNT = 35 }; };`
// -- a HOLLOW SHELL with the enum tag and no members, whose own comment claimed it was "a
// complete 16-byte type". An empty struct is ONE byte, so the bodied
// ProgressionData::GetTrophyUnlock(i) (`&GetTrophyUnlocks()[luIndex]`) was striding the
// serialised table by 1 instead of 16. The real record now has its DWARF home; include it.

// BrnWorld::EPowerParkOutcome (PowerParkResultAction::meOutcome) lives in its DWARF home,
// World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h (:48). Until b5
// fd8d4ce1 / 259fa839 landed that TU, this header carried a PROVISIONAL mirror of the enum whose own
// note said to replace it with this include "when that TU lands; do not let two definitions coexist".
// Both are now true -- any TU seeing both headers failed C2011 -- so the mirror is gone (header
// request H-PP1, crash parity 2026-09-24). No cycle: the PowerParking header reaches GameState only
// through BrnGameStateSharedIO.h (EGameModeType), which does not include this file.
#include "GameSource/World/EntityModules/RaceCarEntityModule/PowerParking/BrnPowerParkingManager.h"  // BrnWorld::EPowerParkOutcome (DWARF :48)

namespace BrnGameState
{
namespace GameStateModuleIO
{
// EGameActionType discriminant. Only the slots this batch instantiates are listed (the full enum
// is its own TU). The two unconfirmed values are placeholders used purely as template tags.
enum EGameActionType
{
    E_ACTION_RESET_PLAYER_CAR           = 0,
    E_ACTION_EMPTY_TRAFFIC_POOL         = 13,    // DWARF BrnGameActions.h:23; size 1 (GuiModule::UpdateCarPoolValidation 0x825142F0)
    // [takedown wave 2026-09-02] the takedown classifier's posts (BrnTakedownManager.cpp). Every id
    // is the live `li r5,<id>` + `li r6,<size>` pair at the named AddEvent site:
    //   3   size 4  TakedownManager::UpdatePlayerResetStatus @0x82388D80/0x82388D7C  DWARF :13  (+0)
    //   6   size 8  StartTakedownCamera @0x82388E24/E14, EndTakedownCamera @0x82388F04/EFC,
    //               ClearAllTakedowns @0x82388FF4/FEC                                DWARF :16  (+0)
    //   111 size 4  StartTakedownCamera @0x82388EA8/EA4                             DWARF 106 (+5)
    //   121 size 4  EndTakedownCamera @0x82388F74/F6C                               DWARF 116 (+5)
    // The +5 pair sits inside the 31..122 band this enum already records; the consumer of 121
    // (RaceCarEntityModule::HandleGameActions @0x8230BE08 case 121: RemoveRaceCar(record word 0) +
    // RequestResetOnTrack on the player) matches the DWARF ShutdownFinishedAction payload, and
    // case 111 stores the record's float into ActiveRaceCar+1828 (the invulnerability timer).
    E_ACTION_RESET_PLAYER_CAR_ON_TRACK  = 3,     // size 4
    E_ACTION_SET_TAKEDOWN_CAMERA_STATE  = 6,     // size 8
    E_ACTION_PLAYER_INVULNERABLE        = 111,   // DWARF 106 (+5 X360); size 4
    E_ACTION_SHUTDOWN_FINISHED          = 121,   // DWARF 116 (+5 X360); size 4
    E_ACTION_REMOTE_PLAYER_DISCONNECTED = 11,
    // ProcessGameEvents' local-player-disconnected arm posts id 12 with size 1 (an empty record).
    E_ACTION_NOTIFY_DIRECTOR_LOCAL_PLAYER_DISCONNECTED = 12, // size 1
    E_ACTION_RESET_CRASHING             = 9,  // ARTIST CrashModule::HandleGameActions
    E_ACTION_RESET_RACE_CAR_CRASHING     = 10,
    E_ACTION_PLAYER_CRASH_ENDING_SOON   = 17, // ARTIST ProcessGameEvents case42
    // [FX-FLOW 2026-09-24, crash-parity NEW-ACTION219] THREE RAW-DWARF VALUES, PRODUCER-PINNED TO
    // THE X360 +8 BAND (DWARF 135..226 -> +8, the band table further down). They were the PS3
    // DWARF's 210 / 211 / 212, which on the X360 are ALL_RIVALS_SHUTDOWN (below) and the payback
    // pair PaybackManager posts (211 = KI_ACTION_PAYBACK_LOST, HandleAwardingPayback @0x82397AD8;
    // 212, HandleHavingPayback @0x82397BE4) -- so each of the three collided with a live id:
    //   218  TriggerQueryManager::PreWorldUpdate @0x8239F894 `li r5, 0xDA ; li r6, 0x20` (one per
    //        maSoundActions entry, sizeof(SoundTriggerAction) 32); SoundLogicModule::
    //        ProcessGameActionQueue's `case 218` consumes it (BrnSoundLogicModule.cpp).   DWARF 210
    //   219  ProcessGameEvents case 127 @0x823A2390 `li r5, 0xDB ; li r6, 0x28` after
    //        OnlinePlayerAddedAction::SetPlayerScoringIndex @0x823A2380; RaceCarEntityModule::
    //        HandleGameActions' `case 219` is its network setup-car arm.                  DWARF 211
    //   220  ProcessGameEvents case 129 @0x823A261C `li r5, 0xDC ; li r6, 8` after
    //        OnlinePlayerRemovedAction::SetActiveRaceCarIndex @0x823A2610.                DWARF 212
    E_ACTION_SOUND_TRIGGER              = 218,   // DWARF 210 (+8 X360); size 32  BAND
    E_ACTION_ONLINE_PLAYER_ADDED        = 219,   // DWARF 211 (+8 X360); size 40  BAND
    E_ACTION_SET_PLAYER_OPPONENTS       = 4,     // DWARF BrnGameActions.h; size 64 (OnPlayerCarChange: li r5,4 ; li r6,0x40 at 0x82396CDC)
    E_ACTION_SETUP_NETWORK_CAR          = 5,     // DWARF BrnGameActions.h (was placeholder 221)
    // The car-select / profile-car answers ProcessGameEvents posts; each value and size is the
    // id/size pair at its post, the names are the debug-info ones at the band's shift.
    E_ACTION_CAR_SELECTION_CHANGED      = 64,    // debug info 59;  size 64, case 78
    E_ACTION_CAR_SELECTION_CHANGED_ONLINE = 67,  // debug info 62;  size 8, OnlineCarSelectManager::SpawnInStartCar
    E_ACTION_PLAYER_CAR_COLOUR_RESPONSE = 81,    // debug info 76;  size 8, case 6
    E_ACTION_PLAYER_INFO_RESPONSE       = 182,   // debug info 174; size 64, case 81
    E_ACTION_UNLOCKED_LIVERY_RESPONSE   = 183,   // debug info 175; size 72, case 82
    E_ACTION_CAR_SELECTION_RESPONSE     = 184,   // debug info 176; size 1072, case 88
    E_ACTION_SET_LOADING_STATE          = 191,   // debug info 183; size 1, ProcessStreamingCompleteEvent / FinishStreaming
    E_ACTION_WAIT_FOR_STREAMING         = 192,   // ARTIST823A58F4; DecFIGS184 (+8), empty size1
    E_ACTION_ONLINE_PLAYER_REMOVED      = 220,   // DWARF 212 (+8 X360); size 8   BAND
    // [!!] VALUE CORRECTION 2026-08-26 (stuntrace waveB CLOSURE round) -- 221 -> 229, and this is
    // the FIFTH id of the same species as the four the closure round was chartered to settle. It
    // was found because THIS FILE ALREADY CONTRADICTED ITSELF: the band table further down (the
    // "DWARF 135..226 -> +8" line) lists "ONLINE_GAME_RESULT 221->229" as one of its witnesses,
    // while the enumerator here still carried the raw PS3-DWARF 221 (dwarfdump
    // .../BrnGameActions.h:231 `E_ACTION_ONLINE_GAME_RESULT = 221`).
    // The X360 value is PRODUCER-PINNED, re-derived this pass rather than inferred from the shift:
    //     BrnGameState::ModeManager::SendGameResultsToNetwork @0x82343E88
    //       0x82343F08  bl  BrnGameState__GameStateModuleIO__OnlineGameResults__...  ; fills var_120
    //       0x82343F0C  li  r6, 0x108      (264)
    //       0x82343F10  li  r5, 0xE5       (229)
    //       0x82343F14  addi r4, r1, 0x170+var_120                                   ; that record
    //       0x82343F1C  bl  CgsModule__VariableEventQueue_13312_16___AddEvent
    // The record handed to AddEvent is the OnlineGameResults buffer the preceding call just wrote,
    // so id and record identity are attested at one site -- the same class of proof that pinned
    // E_ACTION_ONLINE_ROUND_RESULT (230) and E_ACTION_SET_UP_ALL_DRIVE_THRUS (45). DWARF 221 + 8,
    // exactly the shift its neighbour ONLINE_ROUND_RESULT (222 -> 230) carries.
    // The defined fields end at +0x104; the leading eight-byte CgsID gives this
    // record eight-byte alignment and a 264-byte object extent. The producer's
    // 264-byte queue size includes four trailing alignment bytes (asserted below).
    // The game-state bridge forwards this tagged action to the existing network
    // action queue; StateManager::ProcessGameStateActions consumes its typed results.
    E_ACTION_ONLINE_GAME_RESULT         = 229,   // DWARF :231 gives 221 (+8 X360); producer-pinned, size 264
    // ⛔ VALUE CORRECTION 2026-08-26 (stuntrace waveB fix round) -- was the PS3-DWARF 222.
    // X360-attested at BOTH ends: ModeManager::SendModeStopMessages @0x8234BEC0 posts
    // `li r6,0x44` (68) + `li r5,0xE6` (230) @0x8234C3EC/0x8234C3F0, and 68 is exactly
    // sizeof(OnlineRoundResults) below -- the size match is what makes this a proof rather
    // than a shift inference. DWARF 222 + 8, the same shift this enum already records for the
    // freeburn-challenge block and REQUEST_GAME_TRAINING (141 -> 149).
    E_ACTION_ONLINE_ROUND_RESULT        = 230,   // DWARF 222 (+8 X360); size 68
    // ⭐ [road-rage wave, agent C] two more of the same +8 block, both producer-pinned in
    // GameStateModule::ProcessTakedownEvents @0x8238FC50:
    //   `li r5, 0xE4 / li r6, 0x14` @0x8238FF80 -- the network telemetry hook, payload = the
    //   20-byte BrnNetwork::BrnNetworkModuleIO::TelemetryData (DWARF BrnNetworkSharedIO.h:542);
    //   `li r5, 0xEE / li r6, 1`    @0x8238FE28 -- "you caught fever" (a takedown on a fevered
    //   car in an online mode), one uninitialised byte.
    // DWARF BrnGameActions.h: E_ACTION_SEND_TELEMETRY = 220, E_ACTION_NETWORK_CAUGHT_FEVER = 230.
    E_ACTION_SEND_TELEMETRY             = 228,   // DWARF 220 (+8 X360); size 20
    E_ACTION_NETWORK_CAUGHT_FEVER       = 238,   // DWARF 230 (+8 X360); size 1
    // ⛔ VALUE CORRECTION 2026-08-28 (driver-details pause wave) -- was the raw PS3-DWARF value
    // (173), which is not what the X360 posts or consumes. PRODUCER-PINNED AND CONSUMER-PINNED,
    // with the size matching at both ends:
    //   producer  GameStateModule::ProcessGameEvents @0x823A0A18, `jumptable 823A107C case 80`
    //             @0x823A2D54: after SetProgressionRanks + SetProgressionRankEventWins it posts
    //               0x823A2E50  li   r6, 0x24            (36)
    //               0x823A2E54  li   r5, 0xB5            (181)
    //               0x823A2E58  addi r4, r1, var_1A00    (the RankInfoResponseAction it just built)
    //               0x823A2E60  bl   VariableEventQueue<13312,16>::AddEvent
    //   consumer  BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0,
    //             `jumptable 823EA1F0 case 181` @0x823ECC90 -> GuiEventRankProgressResponse::
    //             Construct(&event, action) + AddGuiEvent (GUI event 438, also size 36).
    // 36 == sizeof(RankInfoResponseAction) below (9 s32 words), so the id and the record identity
    // are attested at one site -- the same class of proof that pinned E_ACTION_TROPHY_UNLOCK (204)
    // and E_ACTION_ONLINE_GAME_RESULT (229). DWARF 173 + 8, exactly the shift the whole 135..226
    // band takes. 181 was unoccupied (grep-verified) and nothing in the tree dispatched on 173, so
    // the correction is call-site-free -- but the producer this wave adds would have posted 173 and
    // the consumer it adds would never have heard it.
    E_ACTION_RANK_INFO_RESPONSE         = 181,   // DWARF :183 gives 173 (+8 X360); size 36
    // The rest of the GUI data-request answers, in the same +8 band against the debug-info ids;
    // each value and size is the id/size pair at its ProcessGameEvents (or SendAllRivalryData) post.
    E_ACTION_LANDMARK_VARIABLE_INFO_RESPONSE = 185,   // debug info 177; size 128, case 89
    E_ACTION_REGION_FROM_POSITION_RESPONSE   = 186,   // debug info 178; size 8, case 95
    E_ACTION_UPDATE_GUI_ROUTE                = 187,   // debug info 179; size 1, case 117
    E_ACTION_ALL_RIVALRY_DATA_RESPONSE       = 188,   // debug info 180; size 1288, SendAllRivalryData
    E_ACTION_ONE_RIVALRY_DATA_RESPONSE       = 189,   // debug info 181; size 32, case 102
    E_ACTION_NETWORK_COLLECTABLE             = 237,   // debug info 229; size 16, case 135
    E_ACTION_EVENT_STATE_RESPONSE       = 179,   // DWARF 171 (+8 X360); size 1404 == Array<BrnProgression::ProfileEvent,175>
                                                 //   (the DISCOVERED events; ProcessGameEvents case 77 -> GUI event 556)
    // ⭐⭐ [pause-stats wave 2026-08-29] THE GAME-STATS RESPONSE -- 181's immediate sibling, and
    // pinned the same way, at the same site, with the same size cross-check. TAKEN FROM THE
    // `li r5,<id>` / `li r6,<size>` PAIR AT THE POST SITE, NOT FROM THE DWARF (which gives 172;
    // the previous wave's finding was that the raw DWARF id here is one no X360 consumer hears):
    //   producer  GameStateModule::ProcessGameEvents @0x823A0A18, `jumptable 823A107C case 79`
    //             @0x823A2D18: CountCompletedChallenges -> GetGameStats -> then
    //               0x823A2D3C  li   r6, 0x160           (352)
    //               0x823A2D40  li   r5, 0xB4            (180)
    //               0x823A2D44  addi r4, r1, var_E30     (the GameStats it just filled)
    //               0x823A2D4C  bl   VariableEventQueue<13312,16>::AddEvent
    //   consumer  BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0,
    //             `jumptable 823EA1F0 case 180` @0x823EC8A0 -> the inlined
    //             GuiEventStatsResponse build + AddGuiEvent (GUI event 436, 432 bytes).
    // 352 == sizeof(BrnGameState::GameStateModuleIO::GameStats) (BrnGameActionData.h), so the id
    // and the record identity are attested at one site.
    // ⓘ NO WRAPPER STRUCT BELOW, DELIBERATELY. The DWARF declares
    // `GameStatsResponseAction : GameAction<E_ACTION_GAME_STATS_RESPONSE> { GameStats mGameStats; }`
    // (BrnGameActions.h:2502) -- but GameAction<N> carries no data, so the wrapper is
    // layout-transparent, and the X360 producer never materialises one: case 79 hands
    // GetGameStats a bare stack GameStats (`addi r4, r1, var_E30`) and queues THAT pointer.
    // Adding the wrapper would force BrnGameActionData.h into this header for no byte's
    // difference.
    E_ACTION_GAME_STATS_RESPONSE        = 180,   // DWARF gives 172 (+8 X360); size 352
    // ⛔ VALUE CORRECTION 2026-08-27 (drive-thru link-closure wave) -- was the raw PS3-DWARF
    // value (196), which is not what the X360 posts. PRODUCER-PINNED at both ends:
    // ProgressionManager::SendTrophyUnlockUpdate @0x823892B8 posts `li r5, 0xCC` (204) with
    // `li r6, 0x10` (16) @0x82389384/0x82389388, and 16 is exactly sizeof(TrophyUnlockAction)
    // below -- the size match is what makes this a proof rather than a shift inference. It is
    // also DWARF 196 + 8, the same +8 the whole 200-band takes (UPDATE_PLAYER_MEDALS 192->200,
    // EVENT_AT_JUNCTION_AVAILABLE 193->201, ALL_EVENTS_DISCOVERED 194->202).
    // Nothing in the tree posted or consumed it by this constant, so the correction is
    // call-site-free -- but a future producer would have posted 196 and no consumer would have
    // heard it.
    E_ACTION_TROPHY_UNLOCK              = 204,   // DWARF 196 (+8 X360); size 16
    // ⛔ VALUE CORRECTION 2026-08-26 (stuntrace waveB fix round) -- this carried the raw PS3-DWARF
    // value (31), which matches NEITHER X360 action. The X360 SPLITS the DWARF's single
    // E_ACTION_FINISHED_MODE into two, and both were re-dumped from the exports this pass:
    //   35 (0x23) size 1  -- ModeManager::SendFinishedModeAction @0x82343628
    //                        (`li r6,1` @0x823436A0 + `li r5,0x23` @0x823436A4): a payload-free
    //                        "the mode finished" notification. Its enumerator NAME is UNRECOVERED,
    //                        so it is spelled with a FLAG rather than given a guessed DWARF name.
    //   36 (0x24) size 48 -- ModeManager::SendModeResults @0x82343438
    //                        (`li r6,0x30` + `li r5,0x24`; the IDA pseudocode renders the call as
    //                        `AddEvent(a2, &v19, 36, 48)`): the 48-byte results record.
    // `struct FinishedModeAction` below IS the 48-byte one (its consumer,
    // BrnNetworkStandingsManager.cpp:233, reads mFinishTime / mfDistanceFromFinish /
    // meEliminatorIndex), so E_ACTION_FINISHED_MODE takes 36. Inert today -- the tag is a template
    // parameter and nothing dispatches on 31 -- but at 31 no consumer case could ever match.
    E_ACTION_FINISHED_MODE              = 36,    // DWARF :41 gives 31 (+5 X360); size 48
    E_ACTION_FINISHED_MODE_NOTIFY       = 35,    // FLAG: name unrecovered; X360 size 1
    // The DecFIGS values are 30/65/66.  ARTIST's HandleGameActions jump table
    // pins the merged-X360 ids at 34/70/71 respectively (0x8230C7A0,
    // 0x8230C3D8 and 0x8230C40C).
    E_ACTION_START_PLAYING_MODE         = 34,
    // [stuntrace waveB fix round, 2026-08-26] The mode-INTRO pair. Both re-derived from the
    // exports this pass, not taken from the implementer report:
    //   29 (0x1D) size 604 (0x25C) -- ModeManager::StartModeIntro @0x82343018:
    //      `li r6,0x25C` @0x823432D4 + `li r5,0x1D` @0x823432D8 into
    //      VariableEventQueue<13312,16>::AddEvent @0x823432E4.  DWARF :35 == 25  (+4 X360)
    //   30 (0x1E) size 8        -- ModeManager::StopModeIntro  @0x82343F38:
    //      `li r6,8` @0x82343FC4 + `li r5,0x1E` @0x82343FCC into AddEvent @0x82343FD8.
    //      DWARF :36 == 26  (+4 X360)
    // +4 is the SAME window this enum already records for PREPARE_FOR_MODE (DWARF 19 -> 23) and
    // START_PLAYING_MODE (DWARF 30 -> 34, `li r5,0x22` @0x82343400), which bracket it. Do NOT
    // extrapolate +4 past this window -- the mode-lifecycle names above it are +5.
    E_ACTION_START_MODE_INTRO           = 29,    // DWARF 25  (+4 X360)
    E_ACTION_STOP_MODE_INTRO            = 30,    // DWARF 26  (+4 X360)
    E_ACTION_ALLOW_BOOST_EARNING        = 70,
    E_ACTION_STOP_BOOSTING              = 71,
    // ⭐ [drive-thru wave 2026-08-27] The three shop drive-thru posts, all size 144 (0x90).
    // PINNED at both ends. Producer: DriveThruManager::ProcessDriveThru @0x8239B6E8 --
    // `li r5,0x64`/`li r5,0x61`/`li r5,0x62` with `li r6,0x90` into
    // VariableEventQueue<13312,16>::AddEvent (gas @0x8239B9A0, body @0x8239BB98, paint
    // @0x8239BD9C). Consumers (an exhaustive sweep of xrefs_to GetFirstEvent @0x821FC0A0 --
    // 24 functions, 11 of which react to 97/98/99/100): RaceCarEntityModule::HandleGameActions
    // @0x8230BE08 (100 -> boost strategy slot 46; 97/98 -> per-car state + colour),
    // PhysicsModule::HandleGameActionsPostScene @0x825A70C0 (97 -> the deformation reset),
    // MainDirector::ProcessInputQueue @0x822372F8 (the drive-thru camera),
    // TranslateGameActionsToGuiEvents @0x823E9CE0 (GuiDriveThroughEvent type 1/2/3),
    // BridgeGameStateToNetwork @0x823E2398 (net msg 37/36/41), the sound logic module and the
    // traffic module. The 144-byte payload layout is documented at PostShopAction in
    // BrnDriveThruManager.cpp (transform @+0, identity matrix @+64, per-action scalars @+128).
    E_ACTION_BODY_SHOP_DRIVE_THRU       = 97,   // size 144
    E_ACTION_PAINT_SHOP_DRIVE_THRU      = 98,   // size 144
    E_ACTION_GAS_STATION_DRIVE_THRU     = 100,  // size 144
    // ⭐ [drive-thru wave 2026-08-29] PINNED AT BOTH ENDS, same standard as the three above.
    // Producer: DriveThruManager::ProcessDriveThru @0x8239B6E8's mbIsClosed early-out --
    // `li r5,0x65` (101) + `li r6,1` into the same VariableEventQueue<13312,16>::AddEvent, one
    // zero byte of payload. Consumer: TranslateGameActionsToGuiEvents @0x823E9CE0 case 101
    // @0x823EB628 -- `li r11,5` / `stb r19` (r19 == 0) into a GuiDriveThroughEvent, i.e.
    // {E_DRIVE_THROUGH_TYPE_FAILED, mbEffective = false} on GUI id 366. It is the ONLY producer
    // of the analyzer's FAILED drive-thru message. Named here (rather than only as
    // BrnDriveThruManager.cpp's TU-local KI_ACTION_STOP_DRIVE_THRU_PRES) now that both ends
    // exist in the tree.
    E_ACTION_STOP_DRIVE_THRU_PRESENTATION = 101, // size 1
    // DriveThruManager's own posts (the console number is DWARF's + 5, or + 7 for the HUD messages).
    E_ACTION_DRIVE_THRU_CLOSED            = 101,  // DWARF 96; 0x8239B724 (the enumerator above is this action's older name here)
    E_ACTION_DRIVE_THRU_STOP_PRESENTATION = 102,  // DWARF 97; 0x8239F0E0
    E_ACTION_DRIVE_THRU_DISCOVERED        = 104,  // DWARF 99; 0x8239F2B4, size 12
    E_ACTION_ALL_DRIVE_THRUS_DISCOVERED   = 105,  // DWARF 100; 0x8239F524
    E_ACTION_CLOSE_DRIVE_THRU             = 46,   // DWARF 41; 0x8239F59C, size 8
    E_ACTION_HUD_MESSAGE_CANT_PAINT       = 263,  // DWARF 256; 0x8239F550
    E_ACTION_HUD_MESSAGE_MUST_FIX         = 264,  // DWARF 257; 0x8239F574
    // =============================================================================================
    // ⭐⭐⭐ [boost-ticker wave 2026-09-14] THE EIGHT BOOST-TICKER ACTIONS. Every id below is taken
    // from the `li r5,<id>` / `li r6,<size>` pair at its ONE producer -- the arms of
    // GameStateModule::ProcessGameEvents @0x823A0A18 that forward a world event -- and every one is
    // CONSUMER-pinned at the far end of the same wire by
    // BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0, whose case turns it into the GUI
    // event BrnGui::BoostMessageManager::RecvEvent @0x824204E8 latches:
    //
    //   action  ProcessGameEvents arm   size  translator -> GUI event        BoostMessageManager
    //   107     case 73  @0x823A...        2  (no GUI arm; RaceCarEntityModule::HandleGameActions
    //                                         case 107 -> BoostStrategy slot 12 OnTrafficCheck)
    //   108     case 74                    4  case 108 -> 383 GuiTrafficCheckEvent   mbChecking
    //   171     case 64                    8  case 171 -> 384 GuiNearMissEvent       mbNearMiss
    //   172     case 67                    4  case 172 -> 385 GuiDriftingEvent       mfDriftingDist
    //   173     case 68                    4  case 173 -> 386 GuiSpinningEvent       mfSpinAngle
    //   174     case 69                    8  case 174 -> 387 GuiInAirEvent          mfAirTime
    //   175     case 70                    4  case 175 -> 388 GuiOncomingEvent       mfOncomingDist
    //   176     case 72                    8  case 176 -> 389 GuiTailgatingEvent     mfTailDist
    //
    // THE SHIFTS, both already recorded by neighbours in this enum:
    //   107/108 are DWARF E_ACTION_ON_TRAFFIC_CHECKING (102) / _CHAIN (103) +5 -- the same +5 band
    //           as PLAYER_INVULNERABLE (106 -> 111) and SHUTDOWN_FINISHED (116 -> 121) above.
    //   171..176 are DWARF 163..168 +8 -- the same +8 band as EVENT_STATE_RESPONSE (171 -> 179),
    //           GAME_STATS_RESPONSE (172 -> 180) and RANK_INFO_RESPONSE (173 -> 181).
    // ⚠️ THE SHIFT IS NOT THE PROOF -- the producer arm is. Each id was read out of
    // ProcessGameEvents' own AddEvent call, and each size matches the record below member for
    // member, which is what makes an id + record identity attested at one site.
    // =============================================================================================
    E_ACTION_ON_TRAFFIC_CHECKING          = 107, // DWARF 102 (+5 X360); size 2
    E_ACTION_ON_TRAFFIC_CHECKING_CHAIN    = 108, // DWARF 103 (+5 X360); size 4
    E_ACTION_NEAR_MISS                    = 171, // DWARF 163 (+8 X360); size 8
    E_ACTION_DRIFTING                     = 172, // DWARF 164 (+8 X360); size 4
    E_ACTION_SPINNING                     = 173, // DWARF 165 (+8 X360); size 4
    E_ACTION_IN_AIR                       = 174, // DWARF 166 (+8 X360); size 8
    E_ACTION_ONCOMING                     = 175, // DWARF 167 (+8 X360); size 4
    E_ACTION_TAILGATING                   = 176, // DWARF 168 (+8 X360); size 8
    // ⛔ VALUE CORRECTION 2026-08-20 -- this carried the PS3-DWARF value (19). The X360 ARTIST
    // build posts 23, asm-pinned at BOTH ends:
    //   producer  ModeManager::PrepareForMode @0x82342930 -- `li r5,0x17` (23) + `li r6,0x8E0`
    //             (2272 == this record's size) into VariableEventQueue<13312,16>::AddEvent,
    //             asm 0x82342E80..0x82342E90.
    //   consumers RaceCarEntityModule::HandleGameActions @0x8230BE08 `case 23` ->
    //             HandlePrepareForModeAction @0x823092F0 (the ONLY setter of the module's
    //             mbIsInGameMode, +99140); TrafficEntityModule::HandlePrepareForModeAction
    //             @0x827480D8; MainDirector::HandlePrepareForModeAction @0x8221B0B0;
    //             NetworkRoadRulesManager::ProcessGameActions @0x8255CA48 (`liActionID == 23`);
    //             and WorldBridgeInputToEntityModules' prop arm, which already hardcodes 23.
    // Same species of PS3->X360 shift this enum already records for the stunt block (+5),
    // CAR_SELECT_CHANGE_COLOUR (74 -> 79) and the freeburn-challenge block (+8). Inert today
    // (nothing posts through the tag yet) but it is the id the whole gameplay-arming chain
    // turns on: at a wrong value no consumer's case would ever match.
    E_ACTION_PREPARE_FOR_MODE           = 23,    // DWARF :29 gives 19 -- PS3 value (X360-attested 23)
    // ARTIST SendSetLandmarkRacesAction82381DAC and Translate823EB56C: raw728 bytes.
    E_ACTION_SET_LANDMARK_RACES          = 51,
    // [!!] VALUE CORRECTION 2026-08-26 (stuntrace waveB CLOSURE round) -- 40 -> 45, and THE
    // PRODUCER IS NOW LOCATED, so this is a PIN and no longer the "shift is an inference" park
    // the previous pass left here. Method: an exhaustive sweep of every `AddEvent` call site in
    // the 30,095-export dump, filtered to the GameState queue
    // (CgsModule::VariableEventQueue<13312,16>), reading the live `li r5` / `li r6` immediates.
    // Exactly ONE site in the whole image posts the drive-thru table:
    //   BrnGameState::GameStateModule::SendSetUpAllDriveThrusMessage
    //     `li r6, 0x458` (1112) + `li r5, 0x2D` (45) -> AddEvent @0x82381CC0.
    // The PRODUCER SYMBOL NAME IS THE ENUMERATOR NAME -- the same class of proof that pinned
    // E_ACTION_UPDATE_PLAYER_MEDALS (200) and E_ACTION_ONLINE_ROUND_RESULT (230) -- and 1112 is
    // 46 * sizeof(DriveThruInfo) (24) + the Array<> count word and its tail pad, i.e. exactly
    // SetUpAllDriveThrusAction. DWARF 40 + 5, the same shift the mode-lifecycle block below
    // records (QUIT_MODE_OFFLINE 35 -> 40, QUIT_MODE_ONLINE 36 -> 41, IMPACT_TIME_END 38 -> 43).
    // The seat this vacates at 40 is the ONE-BYTE offline quit ModeManager::SendModeStopMessages
    // @0x8234BEC0 posts (`li r6,1` @0x8234C654 + `li r5,0x28` @0x8234C664, the byte sourced from
    // NetworkRoundManager+0x130) -- enumerated below as E_ACTION_QUIT_MODE_OFFLINE.
    // No consumer anywhere in src/ dispatches on this enumerator (grep-verified this pass: the
    // only references are the record type and its Array<> leaf instantiation), so the move is a
    // pure value correction.
    E_ACTION_SET_UP_ALL_DRIVE_THRUS     = 45,    // DWARF :40 (+5 X360); size 1112, producer-pinned
    // ⛔⛔ [gateui] VALUE CORRECTION 2026-08-20 -- THE WHOLE STUNT BLOCK WAS CARRYING DWARF (PS3)
    // VALUES, and the X360 ARTIST build shifts this range by EXACTLY +5. Both ends measured:
    //   producer StuntManager::ProcessStuntElement @0x8239CDB0 posts, in body order,
    //     `li r5,0x7F` (127) size 16 @0x8239CE30/0x8239CE2C  -- WORLD_STUNT_PERFORMED
    //     `li r5,0x3D` (61)  size 4  @0x8239D1A0             -- STUNT_ELEMENT_BOOST
    //     `li r5,0x3A` (58)  size 24 @0x8239D384             -- ON_STUNT_ELEMENT_COMPLETE
    //     `li r5,0x3B` (59)  size 8  @0x8239D3D0             -- ..._COMPLETE_FOR_COUNTY
    //     `li r5,0x3C` (60)  size 4  @0x8239D430             -- ..._COMPLETE_BY_TYPE
    //   consumer BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0 switches on
    //     case 58 -> GuiEventStuntInfo/BoostBarStuntInfo, 59 -> StuntAreaComplete,
    //     60 -> StuntAllComplete, 127 -> (Showtime only) CrashModeScoring::DealWithShowtimeStunt.
    // The DWARF (DecFIGS, PS3) values are ON_STUNT_ELEMENT_COMPLETE 53 (:63) and
    // WORLD_STUNT_PERFORMED 122 (:132) -- exactly 5 lower. Same +5 shift this enum already records
    // for CAR_SELECT_CHANGE_COLOUR / NEW_CAR_UNLOCKED / CAR_UNLOCK_END below.
    // ⓘ Game EVENT ids are NOT shifted (E_EVENT_RECORD_PROP_HIT == 111 matches the X360
    //   ProcessGameEvents jump table exactly); this shift is the ACTION enum only.
    // The two were inert until this wave (GameAction<T> is an empty tag and nothing posted through
    // the enum); ProcessStuntElement posts through them now, so a wrong value is a live defect.
    // X360 HUDMessageLogic::GenerateCriticalDamageMessage @0x82395BA8 (`li r5, 0x34`, size 1).
    // DecFIGS :57 gives 47 -- the same +5 PS3->X360 shift this enum records for the stunt
    // element ids below. [verify V2 2026-09-02] NO game-action arm consumes 52 (TranslateGameActionsToGuiEvents @0x823E9CE0 has no case 52; GUI 348 is produced by case 205 only) -- consumer unpinned.
    E_ACTION_DAMAGE_CRITICAL            = 52,
    // ⭐⭐⭐ [boost-wave2 2026-09-14] THE RIVAL-IMPACT PAIR -- trading paint / nudge / slam /
    // shunt. BOTH are posted by the ONE console function
    // BrnGameState::GameStateModule::SendVehicleImpactMessages @0x82381A00, whose whole body is
    // "pick one of the two ids and one of the two message tables":
    //     li r5, 0x35 (53)  when the impact's AGGRESSOR is the local player
    //     li r5, 0x36 (54)  otherwise
    //     li r6, 0xC        both, i.e. the 12-byte record below
    // DWARF gives E_ACTION_PLAYER_HIT_RIVAL 48 / E_ACTION_RIVAL_HIT_PLAYER 49 -- the SAME +5
    // PS3->X360 shift this enum already records for DAMAGE_CRITICAL (47 -> 52) and the whole
    // stunt block, and the two `li r5` immediates confirm it directly.
    E_ACTION_PLAYER_HIT_RIVAL           = 53,    // DWARF :58 gives 48 (+5 X360); size 12
    E_ACTION_RIVAL_HIT_PLAYER           = 54,    // DWARF :59 gives 49 (+5 X360); size 12

    // The HUD-message id the same function posts immediately afterwards, with an 8-byte payload
    // (`li r5, 0x30 ; li r6, 8` @0x82381A70..0x82381A80) taken from one of two 9-entry CgsID
    // tables indexed by the impact type. DWARF :53 gives 43 -- the same +5 shift.
    E_ACTION_SHOW_HUD_MESSAGE           = 48,    // DWARF :53 gives 43 (+5 X360); size 8 (CgsID)
    // GameStateImageManagerBase::ProcessAskDeleteRequest posts it with the "LineUpDelete" popup id
    // (`li r5,0x31 ; li r6,8` @0x82385328..0x8238532C). DWARF :54 gives 44 -- the same +5 shift.
    E_ACTION_SHOW_POPUP                 = 49,    // DWARF :54 gives 44 (+5 X360); size 8 (CgsID)
    E_ACTION_ON_JUMP_START              = 56,    // X360 UpdateJumps @0x8239D460 (`li r5,0x38`, size 24)
    E_ACTION_SHOW_JUMP_NAME             = 57,    // X360 UpdateJumps @0x8239D460 (`li r5,0x39`, size 8)
    E_ACTION_ON_STUNT_ELEMENT_COMPLETE  = 58,    // X360 0x8239D384 (DWARF :63 gives 53 -- PS3 value)
    E_ACTION_ON_STUNT_ELEMENT_COMPLETE_FOR_COUNTY = 59,  // X360 0x8239D3D0, size 8
    E_ACTION_ON_STUNT_ELEMENT_COMPLETE_BY_TYPE    = 60,  // X360 0x8239D430, size 4
    E_ACTION_STUNT_ELEMENT_BOOST        = 61,    // X360 0x8239D1A0, size 4
    E_ACTION_WORLD_STUNT_PERFORMED      = 127,   // X360 0x8239CE30 (DWARF :132 gives 122 -- PS3 value)

    // =========================================================================================
    // ⛔⛔ VALUE CORRECTION 2026-08-29 (showtime-score wave): POWER_PARK_RESULT was 139, AND 139
    // IS SOMEBODY ELSE'S SEAT. The committed line said "= 139, // DWARF BrnGameActions.h:149"
    // -- i.e. the raw PS3-DWARF value imported with NO band shift, in the middle of the +8 band
    // this same file documents. It was latent (nothing switches on the enumerator; it is only a
    // GameAction<T> template tag) and would have collided the moment 139's real occupant landed.
    //
    // 139's REAL occupant, PRODUCER-PINNED, not inferred: GameStateModule::ProcessGameEvents'
    // case 47 posts it in the two instructions AFTER the leap scorer runs (@0x823A3D30):
    //     bl BrnGameState__CrashModeScoring__DealWithVehicleLeaping
    //     li r6, 1 ; li r5, 0x8B (139) ; bl VariableEventQueue<13312,16>::AddEvent
    // -> DWARF 131 E_ACTION_VEHICLE_LEAPT, +8. Its GUI twin is GuiLeaptVehicleEvent (id 393),
    // which TranslateShowtimeActionToGuiEvent posts for exactly this action.
    //
    // POWER_PARK_RESULT's real X360 seat is 147, also producer-pinned in the same function
    // (@0x823A3EBC, immediately after ProgressionManager::OnPowerParkResult and
    // AchievementManagerBase::OnPowerParking):
    //     lwz r11, 0(r25) ; li r6, 8 ; li r5, 0x93 (147) ; stw r11, rec+0x00
    //     lwz r11, 4(r25) ;                              ; stw r11, rec+0x04
    // -- an 8-byte record whose two words are exactly PowerParkResultAction's
    // {meOutcome, miOverallRating}. DWARF 139 + 8 == 147, the same band.
    // =========================================================================================
    E_ACTION_POWER_PARK_RESULT          = 147,   // DWARF 139 (+8 X360); size 8  BAND

    // ---- THE SHOWTIME GAME-ACTION FAMILY (showtime-score wave 2026-08-29) --------------------
    // The eight actions TranslateGameActionsToGuiEvents routes to
    // TranslateShowtimeActionToGuiEvent @0x823E1988 (jump table jpt_823EA1F0 "cases 127,128,
    // 139-144" @0x823ED714). Every one of the six added here is DWARF-named AND producer-pinned,
    // and the two sets agree eight-for-eight -- which is the strongest available check that the
    // band shift is read right:
    //   X360 128 = DWARF 123 OVERHEAD_SIGN_HIT (+5)  ProcessGameEvents case 118 @0x823A16D8,
    //              posted right after CrashModeScoring::DealWithHitOverheadSign; GUI twin
    //              GuiHUDMessageSignSmashed (400).
    //   X360 139 = DWARF 131 VEHICLE_LEAPT     (+8)  see the correction banner above; GUI twin
    //              GuiLeaptVehicleEvent (393).
    //   X360 140 = DWARF 132 VEHICLE_HIT       (+8)  UpdateShowtimeMode @0x82381048, posted
    //              right after CrashModeScoring::DealWithScoreForVehicleClass; GUI twin
    //              GuiHitVehicleEvent (394).
    //   X360 141 = DWARF 133 ENTER_NEW_ROAD    (+8)  ProcessGameEvents case 48 @0x823A3D5C,
    //              size 1. NO GUI twin -- and the console's own case 141 in the showtime
    //              translator is EMPTY, which is the corroboration.
    //   X360 142 = DWARF 134 SHOWTIME_UPDATE   (+8)  ProcessGameEvents case 49 @0x823A43E8;
    //              GUI twin GuiShowtimeScoreUpdate (396), same three words in the same order.
    //   X360 144 = DWARF 136 JUST_BOUNCED      (+8)  ProcessGameEvents case 52 @0x823A3DD0;
    //              GUI twin GuiShowtimeJustBounced (402).
    // (143 SHOWTIME_MODE_SWITCH and 146 SHOWTIME_INTRO_START were already pinned above.)
    E_ACTION_OVERHEAD_SIGN_HIT          = 128,   // DWARF 123 (+5 X360); size 8  BAND
    E_ACTION_VEHICLE_LEAPT              = 139,   // DWARF 131 (+8 X360); size 1  BAND
    E_ACTION_VEHICLE_HIT                = 140,   // DWARF 132 (+8 X360); size 36 BAND
    E_ACTION_ENTER_NEW_ROAD             = 141,   // DWARF 133 (+8 X360); size 1  BAND
    E_ACTION_SHOWTIME_UPDATE            = 142,   // DWARF 134 (+8 X360); size 12 BAND
    // ProcessGameEvents' group-5 arms and two of their callees post these. Each value is the
    // producer's AddEvent immediate; the name is the enumerator at the band's shift.
    E_ACTION_STOP_MODE_SPLASH           = 32,    // reference 28  (+4); size 1, case 22
    E_ACTION_PROMPT_DO_INVITE           = 91,    // reference 86  (+5); size 1, case 57
    E_ACTION_PREPARED_FOR_INVITE        = 94,    // reference 89  (+5); size 4, cases 59 / 60
    E_ACTION_INVITE_COMPLETE            = 96,    // reference 91  (+5); size 1, case 62
    E_ACTION_SET_BOOST                  = 170,   // reference 162 (+8); size 20, SwitchBurningHomeRunRunner
    E_ACTION_JUST_BOUNCED               = 144,   // DWARF 136 (+8 X360); size 48 BAND

    // [FX-SHOWTIME2 2026-09-24] THE TWO SHOWTIME ACTIONS GameStateModule::UpdateShowtimeMode
    // @0x82380EF8 POSTS BESIDE 140, each pinned at BOTH ends (`li r5,<id>` + `li r6,<size>` at the
    // producer, the jump-table arm at the consumer, whose table is biased `addi r11, r3, -7`):
    //   X360 116 = DWARF 111 TRAFFIC_TYPE_REQUEST (+5, the band ON_TRAFFIC_CHECKING 102 -> 107 and
    //              SHUTDOWN_FINISHED 116 -> 121 sit in). Producer @0x82381104..0x82381110
    //              `li r6,2 ; li r5,0x74`; consumer PhysicsModule::HandleGameActions case 116
    //              (jump-table 109) @0x825A7844 -> VehicleManagerOutputInterface's request queue.
    //   X360 138 = DWARF 130 TOGGLE_SHOWTIME_BEHAVIOUR (+8). Producer @0x82380F68..0x82380F74
    //              `li r6,4 ; li r5,0x8A`; consumer PhysicsModule::HandleGameActions case 138
    //              (jump-table 131) @0x825A7868 -> VehicleManager::SetShowtimeBehaviour.
    E_ACTION_TRAFFIC_TYPE_REQUEST       = 116,   // DWARF 111 (+5 X360); size 2  PINNED (producer + consumer)
    E_ACTION_TOGGLE_SHOWTIME_BEHAVIOUR  = 138,   // DWARF 130 (+8 X360); size 4  PINNED (producer + consumer)
    // ...and the one ProcessGameEvents posts beside 144:
    //   X360 145 = DWARF 137 JUST_APPLIED_EXTRA_SPIN (+8). Producer ProcessGameEvents case 53
    //              @0x823A3E10..0x823A3E20 `li r6,1 ; li r5,0x91`; consumer MainDirector::
    //              ProcessInputQueue case 145 @0x822386BC (+0x1EC mbExtraSpinThisFrame).
    E_ACTION_JUST_APPLIED_EXTRA_SPIN    = 145,   // DWARF 137 (+8 X360); size 1  PINNED (producer + consumer)

    // X360-ATTESTED value (NOT a DWARF-only import -- both ends agree on 15):
    //   producer  GameStateModule::ProcessGameEvents @0x823A0A18, the E_EVENT_COMPLETED_STUNT
    //             (case 119) arm: `li r5, 0xF` + `li r6, 0x20` @0x823A1964/0x823A195C into
    //             VariableEventQueue<13312,16>::AddEvent @0x823A19A0.
    //   consumer  RaceCarEntityModule::HandleGameActions @0x8230BE08 `case 15`, which asserts
    //             "lpCompletedStuntAction != NULL" (BrnRaceCarEntityModule.cpp:6744) and then
    //             calls vtable +0xC0 (== slot 48, BoostStrategy::UpdateStuntBoost) on the boost
    //             manager, handing it the event payload unchanged.
    // The PS3 DWARF enumerator is also 15 (BrnGameActions.h:25), i.e. no X360 shift here --
    // consistent with every other sub-53 slot in this enum.
    E_ACTION_COMPLETED_STUNT            = 15,    // DWARF BrnGameActions.h:25 (X360-attested)
    // ---- The six actions ProcessGameEvents posts that had no enumerator. Each value is the
    // id the arm posts, with its posted size; the name is the debug-info enumerator the value's band
    // shift lands on, and every record size matches that enumerator's record:
    //   119 size 1   case 37  (+5, the PLAYER_INVULNERABLE / SHUTDOWN_FINISHED band; also the id
    //                          OnlineCarSelectManager posts as KI_ACTION_PLAYER_RESET_ON_TRACK)
    //   124 size 8   case 75  (+5)
    //   135 size 32  case 44  (+8, the VEHICLE_LEAPT / ENTER_NEW_ROAD band)
    //   136 size 4   case 45  (+8)
    //   178 size 12  case 76  (+8, the NEAR_MISS..TAILGATING band)
    //   261 size 1   case 41  (+7, the HUD_MESSAGE_ROAD_RAGE_TIME_EXTENSION seat)
    E_ACTION_PLAYER_RESET_ON_TRACK              = 119,   // debug info 114 (+5); size 1
    E_ACTION_CRASH_COMBO                        = 124,   // debug info 119 (+5); size 8
    E_ACTION_TRIGGER_CRASH_BREAKER              = 135,   // debug info 127 (+8); size 32
    E_ACTION_CANCEL_CRASH_BREAKER               = 136,   // debug info 128 (+8); size 4
    E_ACTION_AFTERTOUCH                         = 178,   // debug info 170 (+8); size 12
    E_ACTION_HUD_MESSAGE_PLAYER_CAN_SKIP_CRASH  = 261,   // debug info 254 (+7); size 1
    E_ACTION_HUD_MESSAGE_JUMP_FAILED            = 265,   // DWARF 258 (+7); StuntManager::Update 0x8239F9A0 li r5 0x109, size 1
    // DWARF BrnGameActions.h:26, same value on the X360: EffectsModule::HandleGameActions
    // @0x82296FD8 handles it as `case 16` -- `(payload & 0x80) == 0x80 && payload[+28] != -1`
    // then the "Cannot find the RaceCarInterface" / "Invalid RaceCarIndex" asserts at
    // EffectsModule.cpp:2381 / :2383. The convoy slipstream in-progress notification.
    // (Sub-53 slot, so no X360 shift -- same as COMPLETED_STUNT above.)
    E_ACTION_INPROGRESS_STUNT           = 16,    // DWARF BrnGameActions.h:26 (X360-attested)
    // DecFIGS value 190 shifted to ARTIST 198. HandleGameActions' high jump
    // table reads the 24-byte SendCarStatsAction below.
    E_ACTION_UPDATE_CAR_STATS           = 198,
    // [takedown P1 wave 2026-09-03] PRODUCER-PINNED: ProgressionManager::OnPursuitWon @0x82389F40
    // posts `li r5, 0xC5` (197) with `li r6, 0x78` (120) @0x8238A15C / 0x8238A158, and 120 is
    // exactly sizeof(RivalStateChangeAction) below (Rival 56 + RivalData 56 + s32 + s8, padded to
    // 8) -- the size match is the proof. DWARF BrnGameActions.h:199 E_ACTION_RIVAL_STATE_CHANGED
    // == 189 (+8 X360), the same +8 UPDATE_CAR_STATS (190 -> 198) takes right above.
    E_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE = 129, // ARTIST SurvivorMode::UpdateOpponents, raw 8-byte payload
    E_ACTION_RIVAL_STATE_CHANGED        = 197,   // DWARF 189 (+8 X360); size 120  PINNED (producer body)

    // [progression wave 2026-09-06, lane rivals] The two rival WORLD actions, pinned at BOTH
    // ends -- which is why they are not extrapolations:
    //   PRODUCER  ProgressionManager::UpdateRivals @0x82396298 posts `li r5,0xC3` (195) with
    //             `li r6,1` @0x823962C4/0x823962C0, and ::AddRivalToWorld @0x8238B0A8 posts
    //             `li r5,0xC4` (196) with `li r6,0xB0` (176) @0x8238B300/0x8238B2FC.
    //   CONSUMER  RaceCarEntityModule::HandleGameActions @0x8230BE08 has `case 195:` ->
    //             RemoveAllRivalsFromWorld and `case 196:` -> AddRivalCar(record, output).
    //   DWARF     BrnGameActions.h:197/:198 E_ACTION_REMOVE_ALL_RIVALS == 187 and
    //             E_ACTION_ADD_RIVAL == 188 -- the SAME +8 the whole 187..202 band takes and the
    //             same +8 their neighbour RIVAL_STATE_CHANGED (189 -> 197) takes right above.
    // The 176-byte AddRivalCar record is documented in BrnProgressionManager_Rivals.cpp's
    // AddRivalToWorld banner (spawn position, spawn heading, Rival, EventRacerPersonality,
    // RivalData, AI-section id, rival index); it is NOT modelled as a struct here because its
    // producer is parked at the spawn-section pick and there is no PC consumer yet
    // (BrnRaceCarEntityModule.cpp records RemoveAllRivalsFromWorld / AddRivalCar as absent).
    E_ACTION_REMOVE_ALL_RIVALS          = 195,   // DWARF 187 (+8 X360); size 1    PINNED (producer + consumer)
    E_ACTION_ADD_RIVAL                  = 196,   // DWARF 188 (+8 X360); size 176  PINNED (producer + consumer)

    // [L4 WORLDVFX 2026-09-27] THE PROP-PROGRESSION HANDSHAKE's two actions, pinned at BOTH ends and
    // carrying the same +8 as the rest of this band:
    //   PRODUCERS GameStateModule::OnProfileLoaded @0x82397310 posts `AddEvent(a3, v14, 194, 1)`, and
    //             ProcessGameEvents @0x823A0A18's tail posts `AddEvent(v30, &v341, 199, 4)` with
    //             v341 = gsm+107224 == the profile's mabHitPropBitArray (profile gsm+48288, +58936).
    //   CONSUMER  WorldModule::BridgeInputToEntityModules @0x827ADF88: case 194 ->
    //             InputBuffer_PreScene::SendingPropProgression, case 199 -> SetHitPropsBitArray
    //             (WorldBridgeInputToEntityModules.cpp's KI_GAME_ACTION_SEND_PROP_PROGRESSION /
    //             KI_GAME_ACTION_PROP_SMASH_REPORT).
    //   DWARF     BrnGameActions.h:196 E_ACTION_LOAD_PROFILE == 186 and :201
    //             E_ACTION_PROP_SMASH_PROGRESSION == 191.
    E_ACTION_PROGRESSION_PROFILE_DATA   = 193,   // ARTIST PreWorldUpdate; DWARF185 (+8), console payload12
    E_ACTION_LOAD_PROFILE               = 194,   // DWARF 186 (+8 X360); size 1    PINNED (producer + consumer)
    E_ACTION_PROP_SMASH_PROGRESSION     = 199,   // DWARF 191 (+8 X360); size 4 (a pointer on the console)

    // X360-ATTESTED value: the DWARF (PS3) enumerator is 74, but every X360 producer posts
    // `li r5, 0x4F` (79) with size 8, and the X360 consumer is HandleGameActions' `case 79`.
    // That is the SAME +5 shift this enum already records for NEW_CAR_UNLOCKED (DWARF 57 ->
    // X360 62) and CAR_UNLOCK_END (DWARF 58 -> X360 63).
    E_ACTION_CAR_SELECTION_REQUEST_STREAMING = 69, // ARTIST; DecFIGS 64
    E_ACTION_CAR_SELECT_CHANGE_COLOUR   = 79,    // DWARF 74 (+5 X360)
    // The rest of the car-select band (DWARF 57..75, +5 on the console, like the ids above), each
    // pinned by its CarSelectManager post: `li r5,<id>` with the DWARF record's size in r6.
    E_ACTION_GUI_CAR_UNLOCK                  = 2,   // DWARF 2;  size 8  (UpdateUnlockState)
    E_ACTION_NEW_CAR_UNLOCKED                = 62,  // DWARF 57; size 16 (UpdateUnlockState)
    E_ACTION_CAR_UNLOCK_END                  = 63,  // DWARF 58; size 1  (EndUnlockState)
    E_ACTION_CAR_SELECTION_CHANGED_DROPIN    = 65,  // DWARF 60; size 16 (SpawnInStartCar 0x82387E50)
    E_ACTION_CAR_SELECTION_DROPIN_COMPLETE   = 66,  // DWARF 61; size 16
    E_ACTION_CAR_SELECT_TRANSITION_IN        = 73,  // DWARF 68; size 2
    E_ACTION_CAR_SELECT_WAITING_FOR_AUDIO    = 74,  // DWARF 69; size 1  (ExitJunkyard 0x82387928)
    E_ACTION_CAR_SELECT_ABORT                = 78,  // DWARF 73; size 1  (ForceExitJunkyard)
    E_ACTION_CAR_SELECT_PAUSED_IN_CAR_SELECT = 80,  // DWARF 75; size 1  (Update)

    // ⭐ [tut-ticker] X360-attested pair (2026-08-24):
    //   77  -- "the player's car settled out of car-select": HandleGameActions case 77 reads the
    //          ACTIVE player car's VehicleListEntry and refreshes the boost strategy + queues the
    //          DRIVES_*_CAR training tip. Producer: CarSelectManager::UpdateExitState (the 32-byte
    //          post its own KI_ enum mislabels ALLOW_BOOST_EARNING -- the console case ignores the
    //          payload entirely).
    //   149 -- "request a training tip": the 4-byte ETrainingType relay into the world's
    //          per-car training ring (HandleGameActions case 149 -> AddTrainingRequest); posted by
    //          CarSelectManager::UpdateExitState (payload 0 == LEAVES_JUNKYARD),
    //          ModeManager::UpdateCurrentMode/StartModeIntro, ScoringSystem, StreetManager et al.
    E_ACTION_CAR_SELECT_FINISHED        = 77,    // size 32 -- payload unread by the consumer
    // The car-select band's +5 neighbour: OnlineCarSelectManager::ExitOnlineCarSelect posts it
    // (size 8), the world and the director read its entering byte at +4.
    E_ACTION_CAR_SELECT_MODIFICATION_SCREEN = 76, // reference 71 (+5 on the console); size 8
    E_ACTION_REQUEST_GAME_TRAINING      = 149,   // size 4  -- the ETrainingType
    // TrainingManager's own posts (DWARF h:140/:142/:143, +8 on the console): the ticker message
    // (SendTrainingTickerMessage 0x82388940, `li r5,0x94`), the pause / unpause pair
    // (TriggerAnyFollowOnTrainingTips 0x823889C8 `li r5,0x96`, ForceUnpause 0x823888F0 `li r5,0x97`)
    // and SHOW_SATNAV (DWARF h:182, +8: TriggerAnyFollowOnTrainingTips `li r5,0xBE`).
    E_ACTION_GAME_TRAINING              = 148,   // DWARF 140 (+8 X360); size 4
    E_ACTION_GAME_TRAINING_PAUSE        = 150,   // DWARF 142 (+8 X360); size 1
    E_ACTION_GAME_TRAINING_UNPAUSE      = 151,   // DWARF 143 (+8 X360); size 1
    E_ACTION_SHOW_SATNAV                = 190,   // DWARF 182 (+8 X360); size 1

    // Freeburn-challenge action block (ChallengeManager keystone). X360-ATTESTED values:
    // the PS3-DWARF block is 145..153, but every ChallengeManager AddEvent callsite posts
    // id == DWARF+8 with the byte size matching the DWARF struct exactly (update action
    // id 155 size 0x94, success-update id 158 size 0x10, success id 159 size 0xC,
    // completion-status id 156 size 0x108, every-player id 157 size 0x838, show-selector
    // id 160 size 8, active-challenge id 161 size 0x30, end-not-active id 154 size 1,
    // challenge id 153 size 0x20).
    E_ACTION_FREEBURN_CHALLENGE                          = 153,  // DWARF 145 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_END_NOT_ACTIVE           = 154,  // DWARF 146 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_UPDATE                   = 155,  // DWARF 147 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_COMPLETION_STATUS        = 156,  // DWARF 148 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_EVERY_PLAYER_COMPLETION_STATUS = 157, // DWARF 149 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_SUCCESS_UPDATE           = 158,  // DWARF 150 (+8 X360)
    E_ACTION_FREEBURN_CHALLENGE_SUCCESS                  = 159,  // DWARF 151 (+8 X360)
    // [!!] VALUE CORRECTION 2026-08-26 (stuntrace waveB CLOSURE round) -- 262 -> 275, PINNED.
    // The previous comment said "the X360 discriminant is owned by the GameStateModule dispatcher
    // that posts the query". That dispatcher has now been read:
    //   BrnGameState::GameStateModule::ProcessGameEvents @0x823A0A18, jumptable case 98 ->
    //     0x823A4970  bl StreetManager::FillInRoadRulesQuery   ; fills the record at r1+var_990
    //     0x823A4974  li r6, 0x308      (776)
    //     0x823A4978  li r5, 0x113      (275)
    //     0x823A4984  bl VariableEventQueue<13312,16>::AddEvent
    // 776 IS sizeof(RoadRulesBatchQueryAction) below (64*8 ids + 4 + 4*64 bools + 1, padded to 8),
    // and the record handed to AddEvent is the very buffer FillInRoadRulesQuery just wrote -- so
    // the id, the size and the record identity are all attested at one site.
    // The +13 shift is not extrapolated either: the WHOLE road-rules band is producer-symbol
    // matched at +13 in the same sweep -- RoadRulesManager::OnEnterRoad 273 (DWARF 260),
    // OnLeaveRoad 274 (261), StreetManager::SendUpcomingRoadMessage 276 (263),
    // RoadRulesManager::OnStartRule 277 (264), OnEndRule 278 (265),
    // OnUpdateActiveRoadScores 279 (266), SendActiveRuleState 282 (269),
    // UpdateTimeRule 283 (270). Nine independent witnesses, this one included.
    // [!] The X360's 262 belongs to something else entirely -- ModeManager::UpdateCurrentMode
    // posts a ONE-BYTE payload there (@0x823515E0); it is enumerated below with a FLAGGED name.
    // No consumer dispatches on this enumerator today (the filler takes the record by pointer),
    // so the move is a pure value correction.
    E_ACTION_ROAD_RULES_BATCH_QUERY                      = 275,  // DWARF 262 (+13 X360); size 776
    // The rest of the road-rules band, same +13 shift, each pinned by its producer's own
    // id / size immediates at the AddEvent site (RoadRulesManager unless noted):
    E_ACTION_ROAD_RULES_ENTER_ROAD                       = 273,  // OnEnterRoad; size 168
    E_ACTION_ROAD_RULES_LEAVE_ROAD                       = 274,  // OnLeaveRoad; size 8
    E_ACTION_UPCOMING_ROAD_CHANGE                        = 276,  // StreetManager::SendUpcomingRoadMessage; size 368
    E_ACTION_ROAD_RULES_START_RULE                       = 277,  // OnStartRule; size 16
    E_ACTION_ROAD_RULES_END_RULE                         = 278,  // OnEndRule; size 24
    E_ACTION_ROAD_RULES_UPDATE                           = 279,  // OnUpdateActiveRoadScores; size 12
    E_ACTION_ROAD_RULES_UPDATE_TARGET_ROAD_SCORE         = 280,  // StreetManager::UpdateFriendHighScores / ProcessNetworkHighScoreEvent / ProcessBuddyRemoved; size 104
    E_ACTION_ROAD_RULES_NEW_HIGH_SCORE                   = 281,  // StreetManager::ProcessNewRoadScore / UpdateBufferedHighScores; size 48
    E_ACTION_ROAD_RULES_ACTIVE_RULE_CHANGE               = 282,  // SendActiveRuleState; size 4
    E_ACTION_ROAD_RULES_TIME_WARNING                     = 283,  // UpdateTimeRule; size 4
    E_ACTION_ROAD_RULES_ROAD_SCORE                       = 284,  // StreetManager::ProcessScoreRequestEvent; size 48
    E_ACTION_ROAD_RULES_NEW_RULERS                       = 285,  // StreetManager::ProcessNewRoadScore / UpdateBufferedHighScores; size 8
    E_ACTION_ROAD_RULES_MODE_SWITCH                      = 286,  // SendActiveRuleState; size 1
    E_ACTION_PLAYER_IN_SHORTCUT                          = 287,  // StreetManager::UpdateUpcomingStreets; size 1
    // ⭐ [stuntrace wave D, D3] "you are in the wrong car for this challenge". Producer
    // GameStateModule::StartModeAtLights @0x82396CF8: when the junction's RaceEventData carries a
    // mSpecialEventCarId (+0x10) that does not match GetOriginalCarId(mCurrentCarId), it posts
    // the 8-byte record and RETURNS WITHOUT STARTING ANYTHING --
    //     0x82396F74  std   r11, 0x430+var_3E0(r1)   ; the event's mSpecialEventCarId
    //     0x82396F80  li    r6, 8                    ; size
    //     0x82396F7C  li    r5, 0x110                ; == 272
    //     0x82396F88  bl    VariableEventQueue<13312,16>::AddEvent
    // VALUE is asm-attested; the NAME is the DWARF's own (BrnGameActions.h:269
    // E_ACTION_WRONG_CAR_FOR_CHALLENGE == 259) carried across the +13 road-rules band this enum
    // already records at nine independent witnesses -- 259 + 13 == 272 exactly, and the semantics
    // of the producer and of the DWARF name are the same event.
    E_ACTION_WRONG_CAR_FOR_CHALLENGE                     = 272,  // DWARF 259 (+13 X360); size 8
    E_ACTION_FREEBURN_CHALLENGE_SHOW_SELECTOR            = 160,  // DWARF 152 (+8 X360)
    E_ACTION_ACTIVE_FREEBURN_CHALLENGE                   = 161,  // DWARF 153 (+8 X360)

    // ⭐⭐ [evt-flow wave E1, 2026-08-26] THE EVENT-FLOW ACTION BLOCK. Every value below is
    // X360-attested at BOTH ends -- a producer that posts the literal id with the literal size,
    // and the TranslateGameActionsToGuiEvents @0x823E9CE0 jump-table case that consumes it
    // (jpt_823EA1F0; the arms live in GameBridgeGameStateToX_EventFlowGuiEvents.cpp).
    //
    // ⓘ THE SHIFT IS NOT ONE CONSTANT ACROSS THE ENUM. This enum already records +5 for the
    // stunt block, +8 for the freeburn-challenge block and +4 for PREPARE_FOR_MODE. Measured
    // again here: the mode-lifecycle names (DWARF 32/33/34/39/42) are at DWARF+5, and the
    // progression names (DWARF 192/193) are at DWARF+8. Do NOT extrapolate a shift -- pin
    // each value from the asm, which is what the per-line citations below do.
    //
    //   37  producer BrnGameState::ModeManager::ShowModeResults      @0x823436D0 (id 37, size 232)
    //       consumer @0x823EA984 -> GuiEventOfflinePostEvent(289) / GuiEventTriggerOnlinePostEvent(320)
    //       name from the producer symbol; DWARF :42 E_ACTION_SHOW_MODE_RESULTS == 32 (+5).
    //   38  producer BrnGameState::ModeManager::PreWorldUpdate       @0x823537B8 (id 38, size 1)
    //       consumer @0x823EAD20 -> GuiEventFinishedModeResults(321). ⭐ THE NAME IS IMAGE-CITED:
    //       the consumer's own debug line is the string literal
    //       "***** GameBridgeGameStateToX found E_ACTION_FINISHED_MODE_RESULTS *****\n"
    //       (loaded into var_33A4 @0x823EA130), i.e. the binary spells this enumerator out.
    //       DWARF :43 E_ACTION_FINISHED_MODE_RESULTS == 33 (+5).
    //   39  producer BrnGameState::ModeManager::SendModeStopMessages @0x8234BEC0 (id 39, size 24)
    //       consumer @0x823EABCC -> GuiEventStopMode(322). DWARF :44 E_ACTION_STOP_MODE == 34 (+5).
    //   44  producer BrnGameState::ModeManager::StartModeIntro       @0x82343018 (id 44, size 4)
    //       (also GameStateModule::ProcessGameEvents @0x823A0A18, same id/size)
    //       consumer @0x823EA948 -> GuiEventEnterEventStartLocation(166).
    //       DWARF :49 E_ACTION_SET_IN_MODE_START_REGION == 39 (+5).
    //   47  producer BrnGameState::ModeManager::CheckCountdownDisplay@0x82342898 (id 47, size 4)
    //       consumer @0x823EAD50 -> GuiEventUpdateEventCountdown(234).
    //       DWARF :52 E_ACTION_SET_COUNTDOWN == 42 (+5).
    //  200  producer BrnProgression::ProgressionManager::UpdatePlayerMedals @0x8239FE50 (id 200, size 8)
    //       consumer @0x823EA784 -> GuiEventMedalUpdate(307).
    //       DWARF :192 E_ACTION_UPDATE_PLAYER_MEDALS == 192 (+8) -- the producer symbol name IS
    //       the enumerator name.
    //  201  producers BrnGameState::GameStateModule::CheckIfPlayerIsAtJunctionWithAnEvent
    //       @0x82390418 and BrnGameState::DriveThruManager::UnlockCarChallengeForCar @0x82386840
    //       (both id 201, size 40); consumer @0x823EA810 -> GuiEventJunctionInfo(311).
    //       DWARF :203 E_ACTION_EVENT_AT_JUNCTION_AVAILABLE == 193 (+8).
    E_ACTION_SHOW_MODE_RESULTS                           = 37,   // DWARF 32  (+5 X360)
    E_ACTION_FINISHED_MODE_RESULTS                       = 38,   // DWARF 33  (+5 X360); name image-cited
    E_ACTION_STOP_MODE                                   = 39,   // DWARF 34  (+5 X360)
    E_ACTION_SET_IN_MODE_START_REGION                    = 44,   // DWARF 39  (+5 X360)
    E_ACTION_SET_COUNTDOWN                               = 47,   // DWARF 42  (+5 X360)
    //   75  ⭐⭐⭐ [returning-player wave 2026-08-28] THE GUI HALF OF THE JUNKYARD CAR SELECT.
    //       producer BrnGameState::CarSelectManager::StartCarSelectState @0x823872D0 (id 75,
    //       size 4, payload word 1 -- BrnCarSelectManager.cpp:560 already posts it);
    //       consumer @0x823EA700 `lwz r11,0(r31); stw r11,var_35D8;
    //       AddGuiEvent<GuiCarSelectStartEvent>` -> GUI event 81 size 4 (the instantiation
    //       @0x823D1690 ends `AddEvent(q, payload, 81, 4)`).
    //       DWARF :80 E_ACTION_CAR_SELECT_READY == 70 (+5) -- the same +5 the whole car-select
    //       band takes (CHANGE_COLOUR 74->79 immediately below is the neighbouring proof).
    //       ⓘ The X360 switch has a SECOND arm onto the same GUI event, case 72
    //       (DWARF :77 E_ACTION_CAR_SELECT_START_GUI_ON_GAME_START == 67, +5) @0x823EA6E8,
    //       which posts literal 1 instead of forwarding an action word. Its bridge arm now uses
    //       the named X360 action id below; the literal payload stays in the translator.
    E_ACTION_CAR_SELECT_START_GUI_ON_GAME_START           = 72,   // DWARF 67 (+5 X360)
    E_ACTION_CAR_SELECT_READY                            = 75,   // DWARF 70  (+5 X360)
    E_ACTION_UPDATE_PLAYER_MEDALS                        = 200,  // DWARF 192 (+8 X360)
    E_ACTION_EVENT_AT_JUNCTION_AVAILABLE                 = 201,  // DWARF 193 (+8 X360)
    //  202  producer BrnGameState::GameStateModule::CheckForAllEventsBeingFound @0x82382460
    //       (`li r5, 0xCA` / `li r6, 1` @0x82382530, size 1). DWARF :204
    //       E_ACTION_ALL_EVENTS_DISCOVERED == 194 (+8) -- the same +8 the whole 200-band takes.
    E_ACTION_ALL_EVENTS_DISCOVERED                       = 202,  // DWARF 194 (+8 X360); size 1
    E_ACTION_ALL_EVENTS_OF_TYPE_DISCOVERED               = 203,  // DWARF 195 (+8 X360); size 4 (0x82382448)
    // [drive-thru wave 2026-08-27] 208, size 8. Producer ProgressionManager::
    // SendGameCompletionResults @0x82395C28 (`li r5, 0xD0` / `li r6, 8` @0x82395CC0/C4). It is
    // posted from the ONE place the game decides it is finished, so the name is the producer's
    // own symbol name (PINNED tier), not a band extrapolation.
    E_ACTION_GAME_COMPLETION_RESULTS                     = 208,  // size 8
    // ---- [progression wave: completion, 2026-09-06] ----------------------------------------
    // 206, size 4. PRODUCER-PINNED: ProgressionManager::CheckForAllModeTypeCompletion
    // @0x82389698 posts `li r5, 0xCE` (206) with `li r6, 4` (@0x82389714/0x82389718), payload =
    // the single word ProgressionManager::GetEvent(leModeType) returns. The name is the DWARF's
    // (E_ACTION_ALL_EVENT_TYPE_WON == 198) at the +8 shift the whole 200-band already carries and
    // that its two immediate neighbours here witness at both ends -- TROPHY_UNLOCK 196->204 and
    // ROAD_RAGE_PLAYER_DAMAGE 197->205 -- and 4 is exactly sizeof(AllEventTypeWonAction) below.
    E_ACTION_ALL_EVENT_TYPE_WON                          = 206,  // DWARF 198 (+8 X360); size 4

    // =========================================================================================
    // [!!] [stuntrace waveB CLOSURE round, 2026-08-26] THE MODE-LIFECYCLE / TRANSMIT BLOCK.
    //
    // Twenty-one ids the wave-B ModeManager + ProgressionManager bodies post that had NO
    // enumerator here, so nine partfiles were each carrying their own `KI_ACTION_*` mirror --
    // three of them already duplicated across two files. Every VALUE below is the live
    // `li r5, <id>` immediate at a named AddEvent call site and every SIZE is the live
    // `li r6, <n>` on the same path; both were re-dumped THIS pass by an exhaustive sweep of
    // all 30,095 exports, filtered to the GameState queue VariableEventQueue<13312,16>
    // (2,547 AddEvent sites image-wide, 402 of them on this queue).
    //
    // NAMES. Three tiers, and each line says which tier it is:
    //   PINNED      the producer's own SYMBOL NAME is the enumerator name (7, 31, 45, 275).
    //   BAND        the DWARF name at the measured X360 shift, AND the producer's branch
    //               condition matches that name's semantics. The shift is not extrapolated: it
    //               is monotone and witnessed at both ends of each band --
    //                 DWARF   0..15  -> +0   (RESET_PLAYER_CAR 0, SETUP_NETWORK_CAR 5,
    //                                         REMOTE_PLAYER_DISCONNECTED 11, COMPLETED_STUNT 15)
    //                 DWARF  18..30  -> +4   (PREPARE_FOR_MODE 19->23, MARKED_MAN_LOADED 27->31
    //                                         [producer-pinned], START_PLAYING_MODE 30->34)
    //                 DWARF  31..122 -> +5   (SHOW_MODE_RESULTS 32->37, STOP_MODE 34->39,
    //                                         SET_COUNTDOWN 42->47, REQUEST_ROUTE_INFO 45->50
    //                                         [producer-pinned SendRouteRequestAction],
    //                                         SET_LANDMARK_RACES 46->51 [producer-pinned
    //                                         SendSetLandmarkRacesAction], WORLD_STUNT 122->127)
    //                 DWARF 135..226 -> +8   (SHOWTIME_MODE_SWITCH 135->143, GAME_TRAINING
    //                                         140->148 [TrainingManager::SendTrainingTickerMessage],
    //                                         GAME_TRAINING_REQUEST 141->149, GAME_TRAINING_PAUSE
    //                                         142->150, GAME_TRAINING_UNPAUSE 143->151
    //                                         [TrainingManager::ForceUnpause], the freeburn block,
    //                                         ONLINE_GAME_RESULT 221->229, ONLINE_ROUND_RESULT
    //                                         222->230, ROAD_RULES_CHALLENGE_SCORES 224->232)
    //                 DWARF 260..    -> +13  (the nine road-rules witnesses listed above)
    //   FLAG        the value is pinned but NO DWARF enumerator fits the payload; the name is
    //               descriptive, taken from what the producer builds, and must not be "tidied".
    //
    // Deleting the TU-local mirrors is part of this change; do not re-add them.
    // =========================================================================================

    // ---- ShowModeResults / SendModeStopMessages tail -----------------------------------------
    // PINNED. BrnGameState::DriveThruManager::SetPlayerCarDriver posts id 7 size 48
    // (`li r5,7` @0x82386824 + `li r6,0x30` @0x8238681C -> AddEvent @0x82386830) -- the producer
    // symbol IS the DWARF name (:7, sub-16 region, unshifted). ModeManager posts the same record
    // from ShowModeResults (@0x82343E4C) and SendModeStopMessages (@0x8234C710), and
    // CarSelectManager posts it on junkyard exit; the leading word selects who is driving.
    E_ACTION_SET_PLAYER_CAR_DRIVER                       = 7,    // DWARF :7 (+0); size 48
    // PINNED. BrnGameState::TakedownManager::ProcessTakedownEvent @0x82393D40 posts id 14 size 4
    // (`li r5,0xE` @0x82393FBC + `li r6,4` @0x82393FB8 -> AddEvent @0x82393FC4) whenever the
    // aggressor is the player's car; the payload is GetGlobalRaceCarIndex(victim). Sub-16 region,
    // unshifted: DWARF :14 E_ACTION_ON_PLAYER_TAKEDOWN, and the producer's DWARF body hint names the
    // record (`OnPlayerTakedownAction lPlayerTakedownAction`, BrnTakedownManager.cpp:766).
    E_ACTION_ON_PLAYER_TAKEDOWN                          = 14,   // DWARF :14 (+0); size 4  PINNED
    // FLAG -- NAME UNRECOVERED. ModeManager::ShowModeResults @0x82343BC8 posts id 18 size 16
    // (`li r5,0x12` @0x82343BBC + `li r6,0x10` @0x82343BB8) with payload
    // {+0x00 CgsID event id, +0x08 s32 EGameModeType, +0x0C s32 score}, and the very next console
    // call is Profile::SetEventScoreToUpload with those same three values -- which is where the
    // descriptive name comes from. NO DWARF enumerator fits: DWARF 18 is
    // E_ACTION_CHECK_FOR_LOADING_SCREEN (whose X360 seat is 22, below) and neither DWARF 13 (+5)
    // nor DWARF 14 (+4) is a score upload. Value pinned, name provisional.
    E_ACTION_EVENT_SCORE_TO_UPLOAD                       = 18,   // FLAG name; X360 size 16
    // BAND (+4). ModeManager::SetupGameMode posts id 22 size 1 at BOTH of its exits
    // (`li r5,0x16` @0x8234B4B8 and @0x8234B86C, `li r6,1` @0x8234B4B4/@0x8234B868) and the
    // payload stack slot is NEVER WRITTEN -- a bare tag action. SetupGameMode is exactly the
    // console function that then waits for ModeManager::HandleLoadingScreenLoaded, so the DWARF
    // name at this band's shift describes this producer. No other site in the image posts 22.
    E_ACTION_CHECK_FOR_LOADING_SCREEN                    = 22,   // DWARF 18 (+4 X360); size 1  BAND
    // BAND (+4). ModeManager::PrepareForMode posts id 24 size 48 (`li r5,0x18` @0x82342F60 +
    // `li r6,0x30` @0x82342F5C): 36 bytes copied verbatim off a Landmark's TriggerRegion base
    // (the `li r9,9` dword loop @0x82342F3C..0x82342F54) then the landmark CgsID sign-extended
    // into +0x28. A per-landmark trigger box + id broadcast is what the DWARF name describes.
    // [FX-FLOW 2026-09-24] NAME NOW CONSUMER-PINNED TOO: MainDirector::ProcessInputQueue case 24
    // @0x82238738 stores record+0x28 into the director GameState's mFinishLineID and the record's
    // BoxRegion direction into mFinishLineNorthmostDir -- exactly the DWARF
    // BroadcastModeFinishLinesAction { BoxRegion mBoxRegion; CgsID mFinishLineID; } (:961), which
    // is now homed below and used by both ends (it replaced the producer's TU-local
    // ModeLandmarkAction).
    E_ACTION_BROADCAST_MODE_FINISH_LINES                 = 24,   // DWARF 20 (+4 X360); size 48 BAND
    // ---- the SendModeStopMessages exit fan-out (all from @0x8234BEC0) ------------------------
    // Five ids share the merged AddEvent call site @0x8234C698; each arm sets its own `li r5`
    // and `li r6` before branching to loc_8234C694, so the pairing below is a HAND-TRACE of the
    // branch structure, not an automated backward scan (an automated scan mis-attributes size 4
    // to id 25 -- the `li r6,4` at 0x8234C67C is on the action-149 path only).
    //   BAND (+4), offline and not timed out: `li r5,0x19` @0x8234C690, size 1 from
    //   `li r6,1` @0x8234C654, payload = the var_130 byte.
    E_ACTION_STOP_MODE_OFFLINE                           = 25,   // DWARF 21 (+4 X360); size 1  BAND
    //   BAND (+4), online, not the last round: `li r5,0x1A` @0x8234C63C + `li r6,8` @0x8234C638.
    E_ACTION_FINISH_MODE_ONLINE                          = 26,   // DWARF 22 (+4 X360); size 8  BAND
    //   BAND (+4), online, last round: `li r5,0x1B` @0x8234C628 + `li r6,4` @0x8234C620.
    E_ACTION_FINISH_MODE_FINAL_ONLINE                    = 27,   // DWARF 23 (+4 X360); size 4  BAND
    //   BAND (+5), offline and timed out: `li r5,0x28` @0x8234C664 + `li r6,1` @0x8234C654,
    //   payload = NetworkRoundManager+0x130. THIS is the seat E_ACTION_SET_UP_ALL_DRIVE_THRUS
    //   used to occupy (see its banner above).
    E_ACTION_QUIT_MODE_OFFLINE                           = 40,   // DWARF 35 (+5 X360); size 1  BAND
    //   BAND (+5), online quit: `li r5,0x29` @0x8234C584 and @0x8234C5CC + `li r6,8`.
    E_ACTION_QUIT_MODE_ONLINE                            = 41,   // DWARF 36 (+5 X360); size 8  BAND
    //   BAND (+5), posted unconditionally last by SendModeStopMessages (`li r5,0x2B`
    //   @0x8234C718 + `li r6,1` @0x8234C714) AND by ModeManager::FinishCurrentMode
    //   (`li r5,0x2B` @0x8234BB5C + `li r6,1` @0x8234BB58, the showtime pair). One
    //   uninitialised byte both times. FinishCurrentMode's very next statement restores the sim
    //   timestep multiplier to 1.0 for OFFLINE_SHOWTIME -- i.e. the end of crash-mode impact
    //   time, which is what the DWARF name says.
    E_ACTION_IMPACT_TIME_END                             = 43,   // DWARF 38 (+5 X360); size 1  BAND
    // ---- ⭐⭐⭐ [bounce wave] THE PARTNER THAT WAS MISSING -------------------------------------
    // BAND (+5), and it is the ONLY producer of impact time in the whole image. Recovered by
    // scanning the ARTIST image for `li r5,<id>` sites that carry a `li r6,<size>` before them
    // and a `bl` after -- i.e. real posts rather than the constant 42 (which occurs 100+ times):
    //   `li r6,8` @0x823814FC + `li r5,0x2A` @0x82381500 + `bl VariableEventQueue<13312,16>::
    //   AddEvent` @0x82381508, inside GameStateModule::UpdateRoadRulesManager @0x82381258.
    // ⭐ THE SAME QUEUE AND THE SAME AddEvent (0x8233FAE8) as BOTH proven action-43 posts above.
    // Every other `li r5,42` in the image resolves to a different callee.
    // Payload (8 bytes, asm 0x823814C4..0x82381504): f32 duration @+0 (IMAGE-CITED
    // flt_82001C98 == 0x3F800000 == 1.0f, loaded from the SAME address on the offline and the
    // online arm -- not a Hex-Rays fold), u8 @+4, u8 @+5, two bytes of stack residue.
    // ⭐⭐ It meets the consumer on the byte: PhysicsModule::HandleGameActions' case-42 arm
    // (BrnPhysicsModuleGameActions.cpp) reads f32 @+0 and u8 @+4 -- and that decode was recovered
    // from the OTHER end, from the consumer's asm, by a different wave.
    E_ACTION_IMPACT_TIME_START                           = 42,   // DWARF 37 (+5 X360); size 8  BAND
    // ---- ProgressionManager::OnEventFinishUpdateProfile @0x823A0040 --------------------------
    // BAND (+4). `li r5,0x1C` @0x823A0608 + `li r6,4` @0x823A0604. Independently corroborated:
    // BrnGameState::GameStateModule::OnProfileLoaded posts the same id at the same size -- a
    // rank-derived traffic scale is exactly what both a profile load and an event finish would
    // republish.
    E_ACTION_SET_TRAFFIC_SCALE_BASED_ON_RANK             = 28,   // DWARF 24 (+4 X360); size 4  BAND
    // BAND (+5). `li r5,0x37` @0x823A05DC + `li r6,1` @0x823A05D8. Corroborated by three more
    // producers posting the same id/size for the same reason: DriveThruManager::ProcessDriveThru
    // (twice), DriveThruManager::UnlockCarChallengeForCar and StreetManager::ProcessNewRoadScore
    // -- every one of them a "the profile just changed, save it" moment. The tree's
    // BrnCarSelectManager.cpp already carries 55 under this name as a TU-local.
    E_ACTION_REQUEST_AUTOSAVE                            = 55,   // DWARF 50 (+5 X360); size 1  BAND
    // ---- the mode-lifecycle latches ----------------------------------------------------------
    // PINNED. BrnGameState::ModeManager::MarkedManLoaded posts id 31 size 8; the producer symbol
    // IS the DWARF name (:27) and it is what proves 31 is NOT E_ACTION_FINISHED_MODE (see that
    // enumerator's correction banner above). Enumerated here so nothing re-claims the seat.
    E_ACTION_MARKED_MAN_LOADED                           = 31,   // DWARF 27 (+4 X360); size 8
    // BAND (+4). ModeManager::UpdateCurrentMode posts it when the mode's
    // countdown-just-finished latch fires (`li r5,0x21` @0x82351134 + `li r6,1` @0x82351130).
    E_ACTION_STOP_MODE_COUNTDOWN                         = 33,   // DWARF 29 (+4 X360); size 1  BAND
    // BAND (+8). The delayed showtime mode-switch broadcast, posted by
    // ModeManager::SendModeStopMessages (`li r5,0x8F` @0x8234C000 + `li r6,0x10` @0x8234BFF8)
    // and by ModeManager::UpdateCurrentMode (@0x82350F70/@0x82350F6C) when
    // miFramesUntilModeSwitchSend hits exactly 0. PrepareForMode arms that counter for modes 2
    // and 16 ONLY -- the offline/online showtime pair -- which is the corroboration.
    E_ACTION_SHOWTIME_MODE_SWITCH                        = 143,  // DWARF 135 (+8 X360); size 16 BAND
    // BAND (+8), DWARF 138. THE SHOWTIME INTRO LATCH BROADCAST. Producer: the DetectModeStarts
    // @0x8239A428 `else` arm, twice -- `li r6,0x20 / li r5,0x92` at 0x8239A684/0x8239A688 (the
    // arm-the-intro post, mbStart == 1) and again at 0x8239A8E0/0x8239A8E4 (the cancel post,
    // mbStart == 0). Consumer: PhysicsModule::HandleGameActions' case-146 arm, already committed
    // and mounted (BrnPhysicsModuleGameActions.cpp), which reads the record's FIRST 16 BYTES as
    // the aim vector and hands it to RaceCarPhysics::SetShowtimeAimDirection.
    E_ACTION_SHOWTIME_INTRO_START                        = 146,  // DWARF 138 (+8 X360); size 32 BAND
    // FLAG -- NAME UNRECOVERED. ModeManager::UpdateCurrentMode @0x82351824 (`li r5,0x98`
    // @0x82351808 + `li r6,8` @0x82351804), mode 13 (E_MODE_ONLINE_BURNING_HOME_RUN) only, and
    // the payload is a live CgsSystem::Time copied straight out of
    // ScoringSystem::GetModeTimeRemaining {+0x00 s32 seconds, +0x04 f32 fraction}. The DWARF
    // entry at this band's shift is E_ACTION_MODE_TIME_TIMEOUT (144), but a running clock is not
    // a timeout notification, so the name is NOT taken. Value pinned, name descriptive.
    E_ACTION_MODE_TIME_REMAINING                         = 152,  // FLAG name; X360 size 8
    // FLAG -- NAME UNRECOVERED, and this is the seat E_ACTION_ROAD_RULES_BATCH_QUERY used to
    // occupy (see its correction banner above). ModeManager::UpdateCurrentMode @0x823515E0
    // (`li r5,0x106` @0x823515D4 + `li r6,1` @0x823515D0) posts ONE BOOL:
    // `(*(this+0x58F0) >= *(this+0x58FC)) ? 1 : 0` @0x823515A0..0x823515CC (r21==1, r22==0 from
    // the prologue @0x82350F2C/0x82350F34). No DWARF enumerator fits -- the nearest by meaning,
    // E_ACTION_HUD_MESSAGE_TIME_UP (255), would need a shift of +7 between the +5 and +8 bands,
    // and the measured shift is monotone. Value pinned, name descriptive.
    E_ACTION_MODE_TIME_UP                                = 262,  // FLAG name; X360 size 1
    // ---- ModeManager's checkpoint/finish transmit trio (all BAND, +5) -------------------------
    // TransmitAndIncrementCheckPointsReached @0x82342098:
    //   `li r5,0x71` @0x823422B0 + `li r6,0x10` @0x823422AC   -> id 113 size 16
    //   `li r5,0x73` @0x823422E4 + `li r6,1`    @0x823422E0   -> id 115 size 1
    // TransmitAndIncrementFinishReached @0x823424D0:
    //   `li r5,0x72` @0x823426AC + `li r6,8`    @0x823426A4   -> id 114 size 8
    // TransmitCheckPointDistancesToFinishLine @0x82341FF8:
    //   `li r5,0x76` @0x82342078 + `li r6,0x44` @0x82342074   -> id 118 size 68
    // The +5 band is pinned on both sides of this run (WORLD_STUNT_PERFORMED 122 -> 127 above,
    // REQUEST_ROUTE_INFO 45 -> 50 below it), and all four DWARF names describe exactly what
    // these three producers do.
    E_ACTION_RACE_CAR_REACHED_CHECKPOINT                 = 113,  // DWARF 108 (+5 X360); size 16 BAND
    E_ACTION_RACE_CAR_REACHED_FINISH                     = 114,  // DWARF 109 (+5 X360); size 8  BAND
    E_ACTION_PLAYER_REACHED_PENULTIMATE_CHECKPOINT       = 115,  // DWARF 110 (+5 X360); size 1  BAND
    E_ACTION_SET_WAYPOINT_DISTANCES_TO_FINISH            = 118,  // DWARF 113 (+5 X360); size 68 BAND
    // BAND (+5). BrnGameState::TakedownManager::ProcessTakedownEvent @0x82393D40 posts id 120 size 24
    // (`li r5,0x78` @0x823940C8 + `li r6,0x18` @0x823940C4 -> AddEvent @0x823940D0) when the player
    // takes down a rival OUTSIDE a game mode (mpCurrentGameMode == NULL -- the free-burn rival
    // shutdown); payload {+0 CgsID victim car id (`ld r11,0x10(event)`), +16 s32 victim active index}
    // == the DWARF ShutdownAction {mVictimCarID, mRivalID, meVictimIndex} exactly, and the producer's
    // DWARF body hint names the record (`ShutdownAction lShutdown`, BrnTakedownManager.cpp:795).
    // DWARF 115 (+5, the band its neighbours 113->118 and 116->121 sit in).
    E_ACTION_SHUTDOWN                                    = 120,  // DWARF 115 (+5 X360); size 24 BAND
    // ---- [road-rage scorer, 2026-09-02] the three ids the offline road-rage scoring posts -------
    // 103: RoadRageModeScoring::IncrementPlayerNumTakedowns @0x823445D0, `li r5,0x67` + `li r6,1`
    //      @0x82344640..0x82344644, posted the frame miNumTakedownsAchieved reaches the target.
    //      DWARF :98 E_ACTION_PLAYER_REACHED_ROAD_RAGE_TARGET (+5, the band both neighbours 98->103
    //      sit in: PAINT_SHOP_DRIVE_THRU is DWARF 93 -> 98 above). The DWARF body hint for the
    //      producer names the record (`PlayerReachedRoadRageTarget`, .cpp:188), so the name is the
    //      producer's own, not a band extrapolation.
    E_ACTION_PLAYER_REACHED_ROAD_RAGE_TARGET             = 103,  // DWARF 98  (+5 X360); size 1  PINNED
    // 205: ScoringSystem::OnRoadRagePlayerCrashed @0x823444B0, `li r5,0xCD` + `li r6,8`
    //      @0x823445BC/0x823445B8. DWARF :197 E_ACTION_ROAD_RAGE_PLAYER_DAMAGE (+8, the same +8 the
    //      whole 200-band takes: UPDATE_PLAYER_MEDALS 192->200, TROPHY_UNLOCK 196->204). The DWARF
    //      record RoadRagePlayerDamageAction {f32, bool, bool} is exactly the 8 bytes the producer
    //      writes at record+0/+4/+5.
    E_ACTION_ROAD_RAGE_PLAYER_DAMAGE                     = 205,  // DWARF 197 (+8 X360); size 8  BAND
    // ---- ProgressionManager::PreWorldUpdate @0x823A4F68 (issue #10 wave, 2026-09-06) -----------
    // BAND (+8, the same band as ROAD_RAGE_PLAYER_DAMAGE above). `li r5, 0xD2` @0x823A5254 +
    // `li r6, 1` @0x823A5250, posted once the 2 s all-rivals-beaten hold elapses; DWARF
    // BrnProgressionManager.cpp:374 names the local `AllRivalsShutDownAction`. Payload is ONE byte
    // the console never initialises (var_70 is only stored on the autosave arm).
    // (E_ACTION_SOUND_TRIGGER, which used to collide here at its raw PS3 DWARF 210, is 218 since
    //  NEW-ACTION219 -- see the first table above.)
    E_ACTION_ALL_RIVALS_SHUTDOWN                         = 210,  // DWARF 202 (+8 X360); size 1  BAND
    // ---- [FX-GS 2026-09-23, crash-parity G11-D1] the race-mode HUD pair HUDMessageLogic posts --
    // BAND (+10). BrnGame::BrnGameModule::TranslateGameActionsToGuiEvents @0x823E9CE0 pins the band
    // case by case against the DWARF names: 242 -> GuiTookLeadEvent (DWARF 232 TOOK_LEAD),
    // 245 -> GuiInEventLeaderSplit (235 LEADING), 246 -> GuiInEventNeckAndNeck (236 NECK_AND_NECK),
    // 247 -> GuiInEventFinisher (237 X_FINISHES), 248 -> GuiInEventRivalProgress
    // (238 X_REACHES_CHECKPOINT), 250 -> GuiNetworkPlayerCrashingEvent (240 X_CRASHES). The band ends
    // at 251 (241 WRONG_WAY): the three DWARF stunt HUD ids 242..244 sit at 132..134 on the X360
    // (HUDMessageLogic's own table), which is why BHR_CHECKPOINT 245 -> 252 and
    // ROAD_RAGE_TIME_EXTENSION 248 -> 255 below run at +7.
    // 249: HUDMessageLogic::GenerateRaceModeMessages @0x82399C78 (its inlined
    //      GeneratePlayerCheckpointMessage), `li r5,0xF9` + `li r6,0x18` @0x82399CC8/0x82399CC4.
    // 250: HUDMessageLogic::DetectCrashes @0x82394418 (`li r5,0xFA` + `li r6,0x10`
    //      @0x823944F8/0x823944F0) and ::DetectOnlineCrashes @0x82394528 (@0x823947F8/0x823947F4).
    // [FX-FLOW 2026-09-24, G11-D1 remainder] the other seven. Every AddEvent into a
    // VariableEventQueue in the image with r5 in 242..248 is one of these five producers (a scan of
    // the ARTIST export); 246 has none (DWARF-only DetectNeckAndNeck), but the translator keeps its arm.
    //   242 GenerateFirstOrLastMessage @0x82395760  `li r5,0xF2 ; li r6,0x10` @0x823958F8/0x823958F0
    //   243                 "                        `li r5,0xF3 ; li r6,0x10` @0x82395A4C/0x82395A44
    //   244 GenerateDistanceToFinishMessage @0x82395A88 `li r5,0xF4 ; li r6,8` @0x82395B78/0x82395B74
    //   245 GenerateLeaderMessages @0x82394110      `li r5,0xF5 ; li r6,0x18` @0x82394234/0x8239422C
    //   247 GenerateFinisherMessage @0x82394258     `li r5,0xF7 ; li r6,8` @0x82394310/0x8239430C
    //   248 GenerateRivalCheckpointMessage @0x82394338 `li r5,0xF8 ; li r6,0x18` @0x823943F4/0x823943F0
    // The translator drops 243, 244 and 249 (default arm of jpt_823EA1F0).
    E_ACTION_HUD_MESSAGE_TOOK_LEAD                       = 242,  // DWARF 232 (+10 X360); size 16 PINNED (producer + translator)
    E_ACTION_HUD_MESSAGE_TOOK_LAST                       = 243,  // DWARF 233 (+10 X360); size 16 PINNED (producer)
    E_ACTION_HUD_MESSAGE_DIST_TO_FINISH                  = 244,  // DWARF 234 (+10 X360); size 8  PINNED (producer)
    E_ACTION_HUD_MESSAGE_LEADING                         = 245,  // DWARF 235 (+10 X360); size 24 PINNED (producer + translator)
    E_ACTION_HUD_MESSAGE_NECK_AND_NECK                   = 246,  // DWARF 236 (+10 X360); no producer; translator arm only
    E_ACTION_HUD_MESSAGE_X_FINISHES                      = 247,  // DWARF 237 (+10 X360); size 8  PINNED (producer + translator)
    E_ACTION_HUD_MESSAGE_X_REACHES_CHECKPOINT            = 248,  // DWARF 238 (+10 X360); size 24 PINNED (producer + translator)
    E_ACTION_HUD_MESSAGE_PLAYER_REACHES_CHECKPOINT       = 249,  // DWARF 239 (+10 X360); size 24 BAND
    E_ACTION_HUD_MESSAGE_X_CRASHES                       = 250,  // DWARF 240 (+10 X360); size 16 PINNED (translator case 250)
    // X360 HUD band from ARTIST translator cases and the corresponding DecFIGS action names.
    // The BHR/team and rival-status ids are the DecFIGS 245..253 records shifted by +7; 255
    // (road-rage extension) is declared below with its producer evidence.
    E_ACTION_HUD_MESSAGE_BHR_CHECKPOINT                  = 252,  // DWARF 245; X360 producer posts 8 bytes
    E_ACTION_HUD_MESSAGE_BHR_RUNNER_CRASHED              = 253,  // DWARF 246; X360 producer posts 8 bytes
    E_ACTION_HUD_MESSAGE_ONLINE_TEAM_CHANGE              = 254,  // DWARF 247; X360 producer posts 4 bytes
    E_ACTION_HUD_MESSAGE_RIVAL_FIRST_HIT                 = 256,  // DWARF 249; ARTIST translator consumes two CgsIDs
    E_ACTION_HUD_MESSAGE_RIVAL_IS_A_RIVAL                = 257,  // DWARF 250; ARTIST translator consumes two CgsIDs
    E_ACTION_HUD_MESSAGE_RIVAL_IS_A_TARGET               = 258,  // DWARF 251; ARTIST translator consumes two CgsIDs
    E_ACTION_HUD_MESSAGE_RIVAL_IS_FLEEING                = 259,  // DWARF 252; ARTIST translator consumes two CgsIDs
    E_ACTION_HUD_MESSAGE_RIVAL_IS_WRECKED                = 260,  // DWARF 253; ARTIST translator consumes two CgsIDs
    // ---- [FX-GS 2026-09-23, crash-parity G11-D4] the online team-takedown trio -----------------
    // BAND (+8, the freeburn-challenge block 153..161 above and NEAR_MISS..TAILGATING 171..176 sit in
    // it). ModeManager::HandleOnlineTeamTakedowns @0x823440B8 posts all three, each with the DWARF
    // record's exact size:
    //   166 `li r5,0xA6` + `li r6,4` @0x8234432C/0x82344324  a same-team takedown in mode 12/14/17
    //   165 `li r5,0xA5` + `li r6,8` @0x823443B8/0x823443B0  mode 11, team 1 takes down team 2
    //   167 `li r5,0xA7` + `li r6,4` @0x82344370/0x8234436C  mode 13, team 1 takes down team 2
    // [Road Rage GUI producer recovery, 2026-10-20] DecFIGS BrnGameActions.h:475/3216/3229/3272
    // gives DWARF ids 154..156. ARTIST's HUDMessageLogic methods post X360 ids 162..164
    // (the +8 shift) with sizes 1, 1 and 12 respectively.
    E_ACTION_BLUE_TEAM_IS_ESCAPING                        = 162,  // DWARF 154 (+8 X360); size 1
    E_ACTION_BLUE_TEAM_IS_BEHIND_YOU                      = 163,  // DWARF 155 (+8 X360); size 1
    E_ACTION_LEADER_REACHED_BOUNDARY                      = 164,  // DWARF 156 (+8 X360); size 12
    E_ACTION_PLAYER_ELIMINATED                           = 165,  // DWARF 157 (+8 X360); size 8  BAND
    E_ACTION_TRAITOROUS_TAKEDOWN                         = 166,  // DWARF 158 (+8 X360); size 4  BAND
    E_ACTION_SWITCH_BURNING_HOME_RUN_RUNNER              = 167,  // DWARF 159 (+8 X360); size 4  BAND
    // 255: RoadRageModeScoring::IncrementPlayerNumTakedowns @0x823445D0, `li r5,0xFF` + `li r6,4`
    //      @0x823446BC/0x823446B8 AND again @0x823446D4/0x823446D0 (the console posts it twice,
    //      back to back). DWARF :248 E_ACTION_HUD_MESSAGE_ROAD_RAGE_TIME_EXTENSION. [!] That is a
    //      +7 shift, which does NOT follow the +8 band at 197 -- the identity is pinned by the DWARF
    //      PRODUCER BODY instead: the DWARF hint for 0x823445D0 lists
    //      AddGameAction<HUDMessageRoadRageTimeExtensionAction> exactly twice, matching the two
    //      AddEvent(255, 4) sites, and that record is one uint32_t muExtensionTime == the 4 bytes
    //      posted (`lhz r11, 0xA(this)` -> `stw` @0x823446C8). Nothing else in the tree claims 255
    //      (E_ACTION_MODE_TIME_UP's banner above considered and rejected DWARF 255 for id 262 on the
    //      same monotone-band argument; the band evidently has a PS3-only entry between 197 and 248).
    E_ACTION_HUD_MESSAGE_ROAD_RAGE_TIME_EXTENSION        = 255,  // DWARF 248 (+7 X360); size 4  PINNED (producer body)

    // ---- ADDITIVE (aiwave lane A7, 2026-09-03) -- the six ids BrnAI::AIModule::HandleGameActions
    //      @0x82791FD0 dispatches on that this enum did not carry yet. The console's jump table is
    //      keyed on `type - 7` (asm 0x82792084 `addi r11, r3, -7`), so IDA's "case N" label is
    //      N + 7; every value below is that sum, and every one lands on a FREE slot in this enum
    //      (checked: no duplicate values). Each is DWARF + 5, the same shift this enum already
    //      records for its 92..126 neighbours (E_ACTION_BODY_SHOP_DRIVE_THRU DWARF 92 -> 97,
    //      PAINT_SHOP 93 -> 98, GAS_STATION 95 -> 100, PLAYER_INVULNERABLE 106 -> 111,
    //      RACE_CAR_REACHED_CHECKPOINT 108 -> 113, RACE_CAR_REACHED_FINISH 109 -> 114,
    //      SHUTDOWN 115 -> 120), and each is corroborated by what the AI arm DOES with it:
    //        50  -> the arm builds a RouteMapModuleIO::RaceRouteRequest and AddEventSafe's it
    //               into the transient "Route" input buffer  (DWARF 45 E_ACTION_REQUEST_ROUTE_INFO)
    //        99  -> AICar::SetIsInJunkyard(record byte) + the BuzzBy junkyard flag
    //               (DWARF 94 E_ACTION_DRIVE_THRU_JUNK_YARD; 99 is the free slot between the
    //                already-committed 98 PAINT_SHOP and 100 GAS_STATION -- exact positional match)
    //        106 -> logs "<AI> Is in startup junkyard" then SetIsInJunkyard(true)
    //               (DWARF 101 E_ACTION_DRIVE_THRU_JUNK_YARD_ON_GAME_START)
    //        122 -> player car behaviour -> E_AI_BEHAVIOUR_STOP     (DWARF 117 AWARD_SEQUENCE_START)
    //        123 -> player car behaviour -> E_AI_BEHAVIOUR_CRUISING (DWARF 118 AWARD_SEQUENCE_END)
    //        131 -> AICar::SetRoadRageMadness(record float) (DWARF 126 UPDATE_ROAD_RAGE_MADNESS)
    E_ACTION_REQUEST_ROUTE_INFO                          = 50,   // DWARF 45  (+5 X360); AI reads +0..+0x2B
    E_ACTION_DRIVE_THRU_JUNK_YARD                        = 99,   // DWARF 94  (+5 X360); AI reads 1 byte
    E_ACTION_DRIVE_THRU_JUNK_YARD_ON_GAME_START          = 106,  // DWARF 101 (+5 X360); payload unread
    E_ACTION_AWARD_SEQUENCE_START                        = 122,  // DWARF 117 (+5 X360); payload unread
    E_ACTION_AWARD_SEQUENCE_END                          = 123,  // DWARF 118 (+5 X360); payload unread
    E_ACTION_UPDATE_ROAD_RAGE_MADNESS                    = 131,  // DWARF 126 (+5 X360); AI reads +0 and +4

    // ---- [network wave N1] the ids BrnGameModule::BridgeGameStateToNetwork forwards or ---------
    //      translates. Each value is the case label of that bridge's jump tables AND a producer's
    //      AddEvent immediate; the name is the enumerator at the band shift noted.
    //   1   GuiUpdatePlayerCarID: unshifted region (0..17); the bridge reads the car id at +0.
    E_ACTION_GUI_UPDATE_PLAYER_CAR_ID                    = 1,
    //   83  band +5 (DWARF 78): OnlineCarSelectManager::StartWaitForOnline posts the empty record
    //       (li r5,0x53 ; li r6,1 at ARTIST 0x82388460).
    E_ACTION_CAR_SELECT_ONLINE_END                       = 83,
    //   The actions only TranslateGameActionsToGuiEvents 0x823E9CE0 reads: DWARF ids +5, +8 and +10.
    E_ACTION_CAR_SELECT_ONLINE_TIME_LEFT                 = 82,   // DWARF 77
    E_ACTION_PAUSE_SIMULATION                            = 86,   // DWARF 81
    E_ACTION_UNPAUSE_SIMULATION                          = 87,   // DWARF 82
    E_ACTION_UNPAUSE_ONLINE                              = 89,   // DWARF 84
    E_ACTION_PROMPT_START_OFFLINE_GAME_MODE              = 90,   // DWARF 85
    E_ACTION_TRIGGER                                     = 109,  // DWARF 104
    E_ACTION_HUD_MESSAGE_STUNT_PERFORMED                 = 132,  // DWARF 242; the X360 moved the three into the stunt group
    E_ACTION_HUD_MESSAGE_COMBO_PERFORMED                 = 133,  // DWARF 243
    E_ACTION_HUD_MESSAGE_STUNT_TIME_UP                   = 134,  // DWARF 244
    E_ACTION_OFFLINE_REMOVE_CAR_FROM_MODE                = 222,  // DWARF 214
    E_ACTION_CAR_ADDITION_PRESENTATION_START             = 223,  // DWARF 215
    E_ACTION_CAR_ADDITION_PRESENTATION_END               = 224,  // DWARF 216
    E_ACTION_HUD_MESSAGE_WRONG_WAY                       = 251,  // DWARF 241
    //   84  band +5: OnlineCarSelectManager::SendOnlineChangeCarAction posts it (car id +0).
    E_ACTION_CAR_SELECT_ONLINE_SELECT_CAR                = 84,
    //   93 / 95  band +5: GameStateModule::ProcessGameEvents posts 93 (size 1) and 95 (the 0x9C-byte
    //   InviteOrJoinParams) from consecutive arms, with 94 (size 4) between them.
    //   92  band +5 (DWARF 87): GameStateInviteManager::Update posts it, the 0x9C-byte InviteOrJoinParams
    //   (li r5,0x5c ; li r6,0x9c at ARTIST 0x8239AE90).
    E_ACTION_START_PREPARE_FOR_INVITE                    = 92,
    E_ACTION_UPDATE_PREPARE_FOR_INVITE                   = 93,
    E_ACTION_PERFORM_INVITE                              = 95,
    //   112 band +5 (between 111 and 113): the bridge copies the 8-byte WorldRegion into event 43.
    E_ACTION_WORLD_REGION_CHANGE                         = 112,
    E_ACTION_BURNOUT_SKILLZ                              = 168,
    //   169 band +8 (DWARF 161 E_ACTION_ROAD_RULES_SKILLZ): ProcessNewRoadScore / ProcessNetworkRoadRulePB
    //   post a 24-byte BurnoutRoadRulesSkillzAction (`li r5,0xA9`, `li r6,0x18`).
    E_ACTION_ROAD_RULES_SKILLZ                           = 169,
    //   209 band +8: the achievement manager's WriteAchievements posts it.
    E_ACTION_ACHIEVEMENTS_EARNED                         = 209,
    //   211..217 band +8 (DWARF 203..209): the PaybackManager posts 211 (HandleAwardingPayback
    //   `li r5,0xD3` 0x82397AD8), 212 (HandleHavingPayback `li r5,0xD4` 0x82397BE4) and 216 (both
    //   victim end arms `li r5,0xD8` 0x82397E80 / 0x82397FA0), one byte each; the MugshotManager
    //   posts 213 (32 bytes) and 214 (16 bytes).
    E_ACTION_PAYBACK_LOST                                = 211,
    E_ACTION_PAYBACK_VICTIM_LEFT_GAME                    = 212,
    E_ACTION_PAYBACK_MUGSHOT                             = 213,
    E_ACTION_ABORT_MUGSHOT_CAPTURE                       = 214,
    E_ACTION_PAYBACK_ACTIVATED                           = 215,
    E_ACTION_PAYBACK_OVER                                = 216,
    E_ACTION_PAYBACK_SUCCEEDED                           = 217,
    //   225 / 226 / 236 band +8: BrnGameModule::TranslateNetworkEventsToWorld posts all three
    //   (225 and 226 as one byte, 236 as the 16-byte hull list).
    E_ACTION_LOCAL_PLAYER_DISCONNECTED                   = 225,
    E_ACTION_LOCAL_PLAYER_LEFT_GAME                      = 226,
    E_ACTION_UPDATE_RICH_PRESENCE                        = 227,
    E_ACTION_ROAD_RULES_CHALLENGE_SCORES                 = 232,
    E_ACTION_ROAD_RULES_PERSONAL_BEST                    = 233,
    E_ACTION_ROAD_RULES_OVERWRITE_SERVER_RECORD          = 234,
    //   235 band +8 (reference 227): ProcessGameEvents' case-17 arm posts it, one uninitialised byte,
    //   when a host restarts the free-burn lobby because a player joined.
    E_ACTION_START_GAME_THROUGH_PLAYER_JOIN              = 235,
    E_ACTION_RESTART_TRAFFIC                             = 236,
    E_ACTION_REQUEST_GAMERCARD                           = 239,
    // Image-gallery records: DecFIGS names them at 275..279; ARTIST producers and this
    // translator attest the X360 action IDs 289..293 (the same 14-seat shift throughout).
    E_ACTION_IMAGE_GALLERY_RENDER_IMAGE                  = 289,
    E_ACTION_IMAGE_GALLERY_IMAGE_INFO                    = 290,
    E_ACTION_IMAGE_GALLERY_COUNT_ACTION                  = 291,
    E_ACTION_IMAGE_GALLERY_DATA_ACTION                   = 292,
    E_ACTION_IMAGE_GALLERY_LOAD_COMPLETE                 = 293,
    E_ACTION_SAVE_IMAGE_AND_AUTOSAVE                     = 294,
    E_ACTION_LOAD_IMAGES                                 = 295,
    //   296 band +14: the bridge copies {texture pointer, player name} into event 48.
    E_ACTION_DXT_DECODE_IMAGE                            = 296,
    //   297 band +14 (DecFIGS 283): LoadingScriptedState::Update posts the empty record (ARTIST 0x823F2660).
    E_ACTION_SOUND_BIND_PROPS                            = 297,
    // X360-only debug flow: PreWorldUpdate posts maCompletedChallenges as one FastBitArray<15>
    // word; TranslateGameActionsToGuiEvents forwards that bitset to GUI event 596.
    E_ACTION_DEVELOPER_CHALLENGES_COMPLETED                = 298,
    //   FLAG -- names unrecovered. Ids 18..21 are the four the console inserted ahead of 18
    //   (CHECK_FOR_LOADING_SCREEN sits at 22), and 299 lies past COUNT; no enumerator exists for
    //   those values. Each is named after its producer and the local name the bridge's assert gives
    //   the record (18 is E_ACTION_EVENT_SCORE_TO_UPLOAD above). 19
    //   GameStateModule::OnProfileLoaded: a pointer to the profile's pending uploads (size 4). 20
    //   the stunt score the network side sends to every remote player (size 4). 21
    //   StuntModeScoring::PreWorldUpdate: the 8-byte stunt-multiplier record. 299
    //   GameStateImageManagerBase::ProcessShowGamerCardRequest: an 8-byte player id.
    E_ACTION_NON_UPLOADED_MODE_SCORES                    = 19,   // FLAG name
    E_ACTION_STUNT_SCORE_UPDATED                         = 20,   // FLAG name
    E_ACTION_STUNT_MULTIPLIER                            = 21,   // FLAG name
    E_ACTION_SHOW_GAMERCARD_FOR_XUID                     = 299,  // FLAG name
};

// DecFIGS BrnGameActions.h:475. The empty Event base lets the queue take the action directly, as in
// the call at ARTIST 0x82399CE8. h:478 mseType is the static type tag
// BaseGameActionQueue::AddGameAction posts (initialised in the class).
template <EGameActionType leActionType>
struct GameAction : public CgsModule::Event
{
    static const EGameActionType mseType = leActionType;
};

// DecFIGS BrnGameActions.h: `typedef GameAction<E_ACTION_SOUND_BIND_PROPS> SoundBindPropsAction`.
typedef GameAction<E_ACTION_SOUND_BIND_PROPS> SoundBindPropsAction;

// DecFIGS BrnGameActions.h:3189. ARTIST 823A58F0..823A5900 copies the
// empty record's one object-representation byte without assigning it a value.
struct WaitForStreamingAction : public GameAction<E_ACTION_WAIT_FOR_STREAMING> {};
CGS_STATIC_ASSERT((sizeof(WaitForStreamingAction) == 1), "empty streaming action is one byte");

// ARTIST PreWorldUpdate @823A5328 publishes pointer/pointer/bool as action193.
// DecFIGS BrnGameActions.h attests these field names and pointee qualifiers.
// The queue must copy sizeof(the host record), rather than the console's12 bytes.
struct ProgressionProfileDataAction : public GameAction<E_ACTION_PROGRESSION_PROFILE_DATA>
{
    BrnProgression::Profile* mpProgressionProfile;
    const BrnProgression::ProgressionData* mpProgressionData;
    bool mbAreRoadRulesAvailable;
};

// DWARF BrnGameActions.h: empty action; ARTIST case42 posts size1.
struct PlayerCrashEndingSoonAction : public GameAction<E_ACTION_PLAYER_CRASH_ENDING_SOON> {};
CGS_STATIC_ASSERT((sizeof(PlayerCrashEndingSoonAction) == 1), "empty crash-ending action");

// DWARF BrnGameActions.h:4758 -- an empty action. StuntManager::Update @0x8239F99C posts it with
// size 1 and no store to the record (the stack byte is never written).
struct HUDMessageJumpFailedAction : public GameAction<E_ACTION_HUD_MESSAGE_JUMP_FAILED> {};
CGS_STATIC_ASSERT((sizeof(HUDMessageJumpFailedAction) == 1), "empty jump-failed action");

// [L4 WORLDVFX 2026-09-27] DWARF BrnGameActions.h:2959 -- an empty action. OnProfileLoaded @0x82397310
// posts it with size 1 (`AddEvent(a3, v14, 194, 1)`, v14 an untouched stack byte): the world's answer is
// InputBuffer_PreScene::SendingPropProgression, i.e. "drop every prop, then ask for the profile's".
struct LoadProfileAction : public GameAction<E_ACTION_LOAD_PROFILE> {};
CGS_STATIC_ASSERT((sizeof(LoadProfileAction) == 1), "empty load-profile action (li r6, 1)");

// [L4 WORLDVFX 2026-09-27] DWARF BrnGameActions.h:683..:694 -- the profile's hit-prop bits, BY POINTER
// (`const Profile::HitPropsBitArray* mpabHitPropBitArray`, :694). ProcessGameEvents @0x823A0A18's tail
// posts it with size 4 == one console pointer; the host record is one host pointer, read back at pointer
// width by WorldBridgeInputToEntityModules.cpp's PROP_SMASH_REPORT case. Profile::HitPropsBitArray is
// BitArray<300000u> (DWARF BrnProfile.h:555).
struct PropSmashReportAction : public GameAction<E_ACTION_PROP_SMASH_PROGRESSION>
{
    typedef CgsContainers::BitArray<300000u> HitPropsBitArray;

    void SetHitProps(const HitPropsBitArray& labHitPropBitArray) { mpabHitPropBitArray = &labHitPropBitArray; }   // :691

    const HitPropsBitArray& GetHitProps() const { return *mpabHitPropBitArray; }   // :687

private:
    const HitPropsBitArray* mpabHitPropBitArray;                                    // :694
};
CGS_STATIC_ASSERT((sizeof(PropSmashReportAction) == sizeof(void*)), "the record is the one pointer (console size 4)");

// =============================================================================================
// ⭐⭐⭐ ShowtimeModeSwitchAction -- action 143, 16 bytes. THE ONLY WRITER, ANYWHERE IN THE IMAGE,
// OF BrnWorld::ActiveRaceCar::mbIsInShowtime (+0x788).
//
// FIELD NAMES ARE NOT INVENTED: this record is bridged 1:1 to the GUI event the DWARF fully
// names -- BrnGui::GuiShowtimeModeSwitch (BrnGuiEventTypeDefs.h, X360 id 397, also 16 bytes,
// DWARF :6393..:6396) -- and the four offsets below are exactly that struct's. The producer and
// both consumers agree on every one:
//   PRODUCER  ModeManager::UpdateCurrentMode @0x82350EC8, when miFramesUntilModeSwitchSend
//             counts down to exactly 0 (asm 0x82350F50..0x82350F8C):
//               stw *(gsm + 0x38B68), +0x00   mLocalPlayerNetworkID
//               stw *(this + 0x8038), +0x04   ModeManager::mePlayerActiveRaceCarIndex
//               stw r22(0),           +0x08   the score, LITERAL ZERO on this producer
//               stb r21(1),           +0x0C   ENTERING showtime
//               AddEvent(queue, &record, 0x8F == 143, 0x10 == 16)
//   PRODUCER  ModeManager::SendModeStopMessages @0x8234BFDC posts the SAME id/size with the
//             real end-of-mode score and +0x0C == 0 (LEAVING showtime).
//   CONSUMER  RaceCarEntityModule::HandleGameActions @0x8230BE08, second jump table case 36
//             (asm 0x8230D714): GetActiveRaceCar(*(u32*)(ev+4))->mbIsInShowtime = *(u8*)(ev+0xC).
//             ⚠️ Its assert string is "lpModeSwitchAction" (the pointer preloaded into var_2C0 at
//             0x8230BE90) -- which is what identifies this arm, because IDA prints the SECOND
//             table's index and NOT the action id, and index 36 there is id 143.
//   CONSUMER  HudMessageAnalyzer::HandleShowtimeModeSwitch @0x8251F240, via the GUI twin.
// =============================================================================================
struct ShowtimeModeSwitchAction : public GameAction<E_ACTION_SHOWTIME_MODE_SWITCH>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;       // +0x00
    ::EActiveRaceCarIndex       meActiveRaceCarIndex;   // +0x04
    s32                         miFinalShowtimeScore;   // +0x08
    bool                        mbEnteringShowtime;     // +0x0C
    u8                          maPad[3];               // +0x0D..0x0F -- the console never writes
                                                        //   these three; posted size is 16.
};

// DecFIGS BrnGameActions.h:1232 / :1243 / :1257 / :1273 / :1302: the mode-end family
// SendModeStopMessages @0x8234BEC0 posts. Every size is the `li r6,<n>` of its AddEvent.
//   StopModeOfflineAction  id 25, size 1: an empty-record typedef (`li r5,0x19` @0x8234C690; the
//                          console posts the stack byte var_130 without writing it).
//   QuitModeOfflineAction  id 40, size 1: `stb NetworkRoundManager+0x130, sp+0x50` @0x8234C670.
//   QuitModeOnlineAction   id 41, size 8: `li r5,0x29` @0x8234C584 / @0x8234C5CC. X360 ORDER: the
//                          game mode word is at +0x00 (`stw r9, 0x58(r1)`) and the two bytes at +4 / +5
//                          (`stb mbShowHUD, 0x5C(r1)` / `stb mbInAJunkyard, 0x5D(r1)`); the DWARF lists
//                          the two bools ahead of the mode.
//   FinishModeOnlineAction id 26, size 8: mode at +0 (`stw r11, 0x58(r1)`), new mode at +4
//                          (`stw r14, 0x5C(r1)`) @0x8234C640 / @0x8234C648.
//   FinishModeFinalOnlineAction id 27, size 4: mode at +0 (`stw r10, 0x58(r1)`) @0x8234C624.
typedef GameAction<E_ACTION_STOP_MODE_OFFLINE> StopModeOfflineAction;                      // :1232

struct QuitModeOfflineAction : public GameAction<E_ACTION_QUIT_MODE_OFFLINE>
{
    bool mbStartingFreeburnLobbyDueToPlayerJoin;   // +0x00 (:1245)
};
CGS_STATIC_ASSERT((sizeof(QuitModeOfflineAction) == 1), "X360 SendModeStopMessages posts action 40 with size 1");

struct QuitModeOnlineAction : public GameAction<E_ACTION_QUIT_MODE_ONLINE>
{
    EGameModeType meGameMode;      // +0x00 (:1261)
    bool          mbShowHUD;       // +0x04 (:1259)
    bool          mbInAJunkyard;   // +0x05 (:1260)
};
CGS_STATIC_ASSERT((sizeof(QuitModeOnlineAction) == 8 &&
              offsetof(QuitModeOnlineAction, mbShowHUD) == 4 &&
              offsetof(QuitModeOnlineAction, mbInAJunkyard) == 5),
              "X360 SendModeStopMessages posts action 41 with size 8; flags at +4 / +5");

struct FinishModeOnlineAction : public GameAction<E_ACTION_FINISH_MODE_ONLINE>
{
    EGameModeType meGameMode;      // +0x00 (:1275)
    EGameModeType meNewGameMode;   // +0x04 (:1276)
};
CGS_STATIC_ASSERT((sizeof(FinishModeOnlineAction) == 8), "X360 SendModeStopMessages posts action 26 with size 8");

struct FinishModeFinalOnlineAction : public GameAction<E_ACTION_FINISH_MODE_FINAL_ONLINE>
{
    EGameModeType meGameMode;      // +0x00 (:1305)
};
CGS_STATIC_ASSERT((sizeof(FinishModeFinalOnlineAction) == 4), "X360 SendModeStopMessages posts action 27 with size 4");

// DecFIGS BrnGameActions.h:2308: an EMPTY record (the id is the message). TransmitAndIncrementCheck-
// PointsReached @0x823422E0 posts it with `li r6,1` from a stack byte it never writes.
struct PlayerReachedPenultimateCheckpointAction : public GameAction<E_ACTION_PLAYER_REACHED_PENULTIMATE_CHECKPOINT> {};
CGS_STATIC_ASSERT((sizeof(PlayerReachedPenultimateCheckpointAction) == 1), "X360 posts action 115 with size 1");

// DecFIGS BrnGameActions.h:3977.  ARTIST case 70 reads the payload with one
// `lbz 0(r27)` before forwarding it to BoostManager.
struct AllowBoostEarningAction : public GameAction<E_ACTION_ALLOW_BOOST_EARNING>
{
    bool mbAllowBoostEarning;
};

// DecFIGS names an empty tag record for case 71; ARTIST consumes no payload.
struct StopBoostingAction : public GameAction<E_ACTION_STOP_BOOSTING>
{
};

// DecFIGS BrnGameActions.h:3717. The road-rage "one more crash totals the car" notification.
// PRODUCER  HUDMessageLogic::GenerateCriticalDamageMessage @0x82395BA8: `li r11, 1` /
//           `stb r11, var_20(r1)` then AddEvent(&record, 0x34, 1) -- a one-byte record holding
//           `true` (GameAction<T> is an empty tag, so sizeof == 1 matches `li r6, 1`).
// CONSUMER  the game-state->GUI bridge (GUI event 348, GuiEventRoadRagePlayerDamage).
struct DamageCriticalMessageAction : public GameAction<E_ACTION_DAMAGE_CRITICAL>
{
    bool mbPlayerCarIsDamageCritical;
};

// =============================================================================================
// [boost-wave2 2026-09-14] The rival-impact pair + the HUD-message carrier they post with.
//
// DWARF BrnGameActions.h:3733-3735 (PlayerHitRivalAction) and :3750-3752 (RivalHitPlayerAction)
// declare the identical three members, and the X360 producer copies exactly three words --
// `lwz r11, 0(r31) / lwz r30, 4(r31) / lwz r9, 8(r31)` straight off the 12-byte
// VehicleImpactEvent -- so the action record IS the event record, field for field.
// =============================================================================================
struct PlayerHitRivalAction : public GameAction<E_ACTION_PLAYER_HIT_RIVAL>
{
    BrnPhysics::Vehicle::EImpactType meImpactType;                  // +0x00  DWARF :3733
    ::EActiveRaceCarIndex            meAggressorActiveRaceCarIndex; // +0x04  DWARF :3734
    ::EActiveRaceCarIndex            meVictimActiveRaceCarIndex;    // +0x08  DWARF :3735
};

struct RivalHitPlayerAction : public GameAction<E_ACTION_RIVAL_HIT_PLAYER>
{
    BrnPhysics::Vehicle::EImpactType meImpactType;                  // +0x00  DWARF :3750
    ::EActiveRaceCarIndex            meAggressorActiveRaceCarIndex; // +0x04  DWARF :3751
    ::EActiveRaceCarIndex            meVictimActiveRaceCarIndex;    // +0x08  DWARF :3752
};

// DWARF BrnGameActions.h:1807 -- a bare CgsID. The X360 posts it as 8 bytes (`li r6, 8`), which
// is sizeof(CgsID) with GameAction<T> an empty tag.
struct ShowHudMessageAction : public GameAction<E_ACTION_SHOW_HUD_MESSAGE>
{
    CgsID mMessageId;
};

// DWARF BrnGameActions.h:1820 -- the popup to raise, a bare CgsID (h:1822; posted as 8 bytes).
struct ShowPopupAction : public GameAction<E_ACTION_SHOW_POPUP>
{
    CgsID mPopupId;
};

// =============================================================================================
// [takedown P1 wave 2026-09-03] RivalStateChangeAction -- action 197, 120 bytes. DWARF
// BrnGameActions.h:3062..3066 names the four members; the ONLY X360 producer is
// ProgressionManager::OnPursuitWon @0x82389F40, which builds it on the stack at var_D0 and posts
// it with `li r5, 0xC5 / li r6, 0x78` @0x8238A15C..0x8238A16C:
//   0x8238A108..0x8238A128  7x ld/std copy of the ProgressionData Rival   -> +0x00 (56 B)
//   0x8238A12C..0x8238A14C  7x ld/std copy of the Profile RivalData        -> +0x38 (56 B)
//   0x8238A150/0x8238A168   `li r11, 2 ; stw r11, var_60` (var_60 - var_D0 == 0x70) -> +0x70 s32
//                           == RivalData::E_STATE_FLEEING, the state the rival is leaving
//   0x8238A154              `stb r25, var_5C`             (var_5C - var_D0 == 0x74) -> +0x74 s8
//                           == the rival's ProgressionData index
// MEMBER ORDER IS THE X360's, NOT THE DWARF's: DecFIGS declares miRivalIndex (:3065) BEFORE
// mePreviousState (:3066), which would seat the byte at +0x70 and the enum at +0x74; the two
// stores above are the other way round. Both orders are 120 bytes, so the size proof does not
// separate them -- the stores do (a merge-window delta of this record). Rival
// (SharedClasses/Progression/BrnRival.h) and RivalData (BrnProgressionRivalData.h) are both
// pointer-free 56-byte records on the host, so the console layout survives verbatim.
// No consumer in this tree yet (the console's is BrnGameModule::TranslateGameActionsToGuiEvents).
// =============================================================================================
// DWARF BrnGameActions.h:5670; ARTIST 0x82345274..0x823452E0.
struct AllowCarToJoinRoadRageAction : public GameAction<E_ACTION_ALLOW_CAR_TO_JOIN_ROAD_RAGE>
{
    ::EActiveRaceCarIndex mActiveRaceCarIndex;
    bool mbAllowedInRoadRage;
};
CGS_STATIC_ASSERT((sizeof(AllowCarToJoinRoadRageAction) == 8), "Allow-car action wire size");

struct RivalStateChangeAction : public GameAction<E_ACTION_RIVAL_STATE_CHANGED>
{
    BrnProgression::Rival             mRival;           // +0x00 (DWARF :3063)
    BrnProgression::RivalData         mRivalSavedData;  // +0x38 (DWARF :3064)
    BrnProgression::RivalData::EState mePreviousState;  // +0x70 (DWARF :3066; X360 order)
    s8                                miRivalIndex;     // +0x74 (DWARF :3065; X360 order)
    u8                                maPad[3];         // +0x75..0x77 -- never written by the console; posted size is 120
};
CGS_STATIC_ASSERT((sizeof(RivalStateChangeAction) == 120), "X360 posts RivalStateChangeAction as 120 bytes (li r6, 0x78 @0x8238A158)");

// =============================================================================================
// The 176-byte E_ACTION_ADD_RIVAL (196) record. PRODUCER: ProgressionManager::AddRivalToWorld
// @0x8238B0A8 (`li r5, 0xC4 ; li r6, 0xB0`, BrnProgressionManager_Rivals.cpp). CONSUMER:
// RaceCarEntityModule::AddRivalCar @0x82301A50 (BrnRaceCarEntityModule_Rivals.cpp), which reads
// +0x00 / +0x10 as the spawn look-at pair, the Rival at +0x20 for its car id (+0x28), district
// (+0x34) and medals-to-unlock (+0x36), and the AI section at +0xA0. REHOMED here (2026-09-10)
// from the producer TU's anonymous namespace the day the consumer landed, exactly as that
// banner asked. The X360 offsets fall out of the host's natural layout (Vector3 is the 16-byte
// SIMD alias; Rival and RivalData are 56 bytes each; EventRacerPersonality is 16) -- the
// static_asserts are the proof, not an assumption.
// =============================================================================================
struct AddRivalCarAction : public GameAction<E_ACTION_ADD_RIVAL>
{
    Vector3                               mSpawnPosition;      // +0x00  stvx AISection::GetMiddle()
    Vector3                               mSpawnHeading;       // +0x10  stvx unk_82181520 == (0, 0, 1, 0)
    BrnProgression::Rival                 mRival;              // +0x20  7x ld/std, 56 B
    BrnProgression::EventRacerPersonality mPersonality;        // +0x58  4x lwz/stw, 16 B
    BrnProgression::RivalData             mRivalSavedData;     // +0x68  7x ld/std, 56 B
    s16                                   mi16AISectionIndex;  // +0xA0  sth r31
    u8                                    mu8RivalIndex;       // +0xA2  stb r26
    u8                                    mau8Pad[13];         // +0xA3  stack residue on the console; the producer zeroes it
};
CGS_STATIC_ASSERT((sizeof(AddRivalCarAction) == 0xB0),
              "the AddRivalCar record is the 176 bytes AddEvent is given (li r6, 0xB0)");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mSpawnPosition)     == 0x00), "record +0x00");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mSpawnHeading)      == 0x10), "record +0x10");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mRival)             == 0x20), "record +0x20");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mPersonality)       == 0x58), "record +0x58");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mRivalSavedData)    == 0x68), "record +0x68");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mi16AISectionIndex) == 0xA0), "record +0xA0");
CGS_STATIC_ASSERT((offsetof(AddRivalCarAction, mu8RivalIndex)      == 0xA2), "record +0xA2");

// =============================================================================================
// ⭐ THE THREE CRASH-PLAY ACTION RECORDS (added 2026-08-29 with BrnCrashPlayManager.cpp).
//
// ⚠️⚠️ THESE ARE PARTIAL SLICES, ON PURPOSE, AND THEY CARRY NO GameAction<id> BASE.
// Each is consumed by exactly one CrashPlayManager handler, and each of those handlers reads
// exactly ONE or TWO fields. What is written below is those fields, at the offsets the ARTIST
// asm loads them from, with the rest of the record as explicit padding. NOTHING here is
// inferred from the DecFIGS member list beyond the NAMES -- see the per-record note.
//
// ⛔ THEY DELIBERATELY DO NOT DERIVE FROM GameAction<E_ACTION_...>: the X360 action id for each
// is UNKNOWN (this enum's DWARF->X360 shift is per-band -- +5, +8, +13 in the three bands
// already mapped above -- so it cannot be extrapolated), and none of the three has a case arm in
// RaceCarEntityModule::HandleGameActions in this tree yet. Minting an id to satisfy the template
// would be a guess with no attestation. DELETE-WHEN each producer's `li r5,<id>` is read out and
// the handler arm is unparked; at that point derive them and add the enumerator.
//
// ⚠️ THE DECFIGS LAYOUTS DO NOT FIT ARTIST, WHICH IS WHY THE HEADS ARE PADDING AND NOT MEMBERS.
// DecFIGS BrnGameActions.h:3438 puts JustBouncedAction::mbFromStationary at +0x04 (behind one
// int32_t miBounceChain); ARTIST reads it at +0x20. Same story for RoadRulesEnterRoadAction
// (DWARF puts three Challenge*Entry structs + a CgsID[2] ahead of mRoadId; ARTIST reads mRoadId
// at +0x10) and SendJunctionPlayerIsAtAction (DWARF leads with a bool mbOnEntry; ARTIST reads
// muJunctionID at +0x00). This is the same merge-window drift the +5/+8/+13 id bands show. The
// ARTIST offset wins -- it is rung 1 -- so the heads stay unnamed rather than being back-filled
// with DWARF members that demonstrably are not there.
// =============================================================================================

// Consumer: CrashPlayManager::OnBounce @0x822A7EF8 -- `lbz r11, 0x21(r28)` then
// `lbz r11, 0x20(r28)`, and nothing else.
//
// ⭐ THE TWO NAMES ARE NOT GUESSES; each is locked by what the handler DOES with it, and the two
// are ADJACENT in the DecFIGS member order exactly as +0x20/+0x21 are adjacent here:
//   +0x21 -> when set, OnBounce zeroes miConsecutiveBouncesOnGround and clears mbAboutToLoseBoost.
//            A bounce that does NOT count as "on ground" is DecFIGS's `mbOnCar` (:3440).
//   +0x20 -> when set, OnBounce adds KF_AFTERTOUCH_FOR_STATIONARY_BOUNCE_BOOST to
//            mfAftertouchPower. DecFIGS BrnCrashPlayManager.cpp:84 names that constant
//            literally, and DecFIGS BrnGameActions.h:3439 names the bool `mbFromStationary`.
//
// ⭐⭐ GROWN 2026-08-29 (showtime-score wave) -- AND THE GROWTH CORROBORATES THE TWO NAMES ABOVE
// FROM A SECOND, INDEPENDENT CONSUMER. The head is no longer wholly unrecovered: the producer,
// GameStateModule::ProcessGameEvents case 52 @0x823A3D74..0x823A3DE4, builds the 48-byte record
// store for store, and the SECOND consumer -- BrnGameModule::TranslateShowtimeActionToGuiEvent
// @0x823E1BBC -- reads +0x21 into GuiShowtimeJustBounced::mbOnCar and +0x22 into its
// mbBoostedBounce. So +0x21 is `mbOnCar` on BOTH sides of the image, derived two different ways
// (CrashPlayManager's behaviour above, and the DWARF-named GUI twin here). +0x22 is new.
// The producer's store map:
//     rec+0x10  lwz r11, 0(event)
//     rec+0x14  lwz r8,  0x20D0(gsm)  == CrashModeScoring +0x2E0 miCurrentComboCount
//     rec+0x18  the 4-word sum from gsm+0x20D8 == maiNumCarsCrashed[0..3]
//     rec+0x1C  lwz r11, 8(event)
//     rec+0x20  lbz r11, 4(event)   rec+0x21  lbz r11, 5(event)
//     rec+0x22  lbz r8,  6(event)   rec+0x23  lbz r8,  7(event)
//     li r6, 0x30 (48) ; li r5, 0x90 (144)
//
// ⭐⭐⭐ [FX-SHOWTIME2 2026-09-24] THE HEAD IS RECOVERED AND THE PRODUCER IS LANDED
// (ProcessGameEvents' case-52 arm, GameStateModule_ProcessGameEvents.cpp). The arm also
// copies the event's contact point whole -- `li r11, 0x10 ; lvx128 v0, r25, r11 ; stvx128 v0, r0, rec`
// @0x823A3DE4..0x823A3DF0 -- so +0x00 is DWARF's `Vector3 mContactPoint` (:3446), and the id is read
// (`li r5, 0x90`), so the record now carries its GameAction<E_ACTION_JUST_BOUNCED> tag like its
// neighbours (an empty base: no byte moves). The event words map onto the DWARF names one for one:
// +0x10 = JustBouncedEvent::miBounceChain (DWARF miBounceChain :3438), +0x1C = midImpactEntityId
// (:3445), +0x23 = mbGoodImpact (:3442). Those three keep the names other lanes' code already reads
// them by; the DWARF name rides in each comment.
struct JustBouncedAction : public GameAction<E_ACTION_JUST_BOUNCED>
{
    Vector3 mContactPoint;   // +0x00 DWARF :3446 -- the event's +0x10 vector, copied whole
    s32  miBounceChain;       // +0x10 DWARF miBounceChain (:3438), the event's word 0
    s32  miCurrentComboCount;// +0x14
    s32  miTotalVehiclesHit; // +0x18 (maiNumCarsCrashed[0..3] summed by the producer)
    CgsSceneManager::EntityId midImpactEntityId;       // +0x1C DWARF midImpactEntityId (:3445), the event's word 2
    bool mbFromStationary;   // +0x20 DWARF BrnGameActions.h:3439
    bool mbOnCar;            // +0x21 DWARF BrnGameActions.h:3440
    bool mbBoostedBounce;    // +0x22 DWARF BrnGuiEventTypeDefs.h:4520 via the GUI twin
    bool mbGoodImpact;       // +0x23 DWARF (:3442); MainDirector case 144 reads it (+0x1E9)
    u8   maPad24[0x30 - 0x24]; // +0x24..+0x2F -- outside the store run; posted size is 48.
};
CGS_STATIC_ASSERT((sizeof(JustBouncedAction) == 0x30),                      "action 144 wire size (li r6, 0x30)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, mContactPoint)          == 0x00), "rec+0x00  stvx128 (the event's +0x10)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, miBounceChain)           == 0x10), "rec+0x10  lwz 0(event)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, miCurrentComboCount)    == 0x14), "rec+0x14  lwz 0x20D0(gsm)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, miTotalVehiclesHit) == 0x18), "rec+0x18  the four-word sum");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, midImpactEntityId)           == 0x1C), "rec+0x1C  lwz 8(event)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, mbFromStationary)       == 0x20), "rec+0x20  lbz 4(event)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, mbOnCar)                == 0x21), "rec+0x21  lbz 5(event)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, mbBoostedBounce)        == 0x22), "rec+0x22  lbz 6(event)");
CGS_STATIC_ASSERT((offsetof(JustBouncedAction, mbGoodImpact)           == 0x23), "rec+0x23  lbz 7(event)");

// Action 145, 1 byte -- "an extra spin was just applied" (DWARF BrnGameActions.h:3457, no members).
// [FX-SHOWTIME2 2026-09-24] Producer ProcessGameEvents case 53 @0x823A3E10..0x823A3E20 (`li r6, 1 ;
// li r5, 0x91`, the byte handed over is an uninitialised stack slot); consumer MainDirector::
// ProcessInputQueue case 145 @0x822386BC.
struct JustAppliedExtraSpinAction : public GameAction<E_ACTION_JUST_APPLIED_EXTRA_SPIN> {};
CGS_STATIC_ASSERT((sizeof(JustAppliedExtraSpinAction) == 1), "action 145 wire size (li r6, 1)");

// Consumer: CrashPlayManager::OnEnterRoad @0x822A7D68 -- `ld r11, 0x10(r30)`, twice, and
// nothing else. The 8-byte load is what types mRoadId as CgsID (== u64); the assert string the
// same function fires is literally "lpRRAction->mRoadId != 0", so the name is attested by the
// binary itself and not only by DWARF BrnGameActions.h:4793.
struct RoadRulesEnterRoadAction
{
    CgsID maParRivalIds[2];
    CgsID mRoadId;
    BrnStreetData::ChallengeParScoresEntry mParScores;
    BrnStreetData::ChallengeHighScoreEntry mFriendScores;
    BrnStreetData::ChallengePlayerScoreEntry mUserScores;
    BrnStreetData::RoadIndex miRoadIndex;
};

// ARTIST StreetManager::SendUpcomingRoadMessage 0x82348798, action 276.
struct UpcomingRoadChangeAction : public GameAction<E_ACTION_UPCOMING_ROAD_CHANGE>
{
    // DWARF BrnGameActions.h:4829.
    enum ESignState
    {
        E_SIGN_STATE_INVALID  = -1,
        E_SIGN_STATE_GREEN    = 0,
        E_SIGN_STATE_RED      = 1,
        E_SIGN_STATE_FLASHING = 2,
        E_SIGN_STATE_COUNT    = 3,
    };

    // DWARF h:4842 (PS3 header lines 4880 .. 4895), inlined in SendUpcomingRoadMessage. ARTIST stores the straight and
    // the left state only (0x82348850 / 0x82348854): the right one keeps what the stack held.
    void Construct()
    {
        mLeftRoadId  = 0;
        mRightRoadId = 0;

        mu8LeftRoadIsInterstate  = false;
        mu8RightRoadIsInterstate = false;

        mJunctionPosition.SetZero();
        mSecondJunctionPosition.SetZero();

        mfLeftSignValue  = 0.0f;
        mfRightSignValue = 0.0f;

        miCurrentRoadHighlightState = E_SIGN_STATE_INVALID;
        miLeftRoadHighlightState    = E_SIGN_STATE_INVALID;
    }

    CgsID mLeftRoadId, mRightRoadId;
    Vector3 mJunctionPosition, mSecondJunctionPosition;
    f32 mfLeftSignValue, mfRightSignValue;
    BrnStreetData::ChallengeParScoresEntry mLeftParScore;
    BrnStreetData::ChallengeHighScoreEntry mLeftFriendHighScore;
    BrnStreetData::ChallengePlayerScoreEntry mLeftUserScore;
    BrnStreetData::ChallengeParScoresEntry mRightParScore;
    BrnStreetData::ChallengeHighScoreEntry mRightFriendHighScore;
    BrnStreetData::ChallengePlayerScoreEntry mRightUserScore;
    ESignState miCurrentRoadHighlightState, miLeftRoadHighlightState, miRightRoadHighlightState;
    BrnStreetData::RoadIndex miCurrentRoadIndex, miLeftRoadIndex, miRightRoadIndex;
    bool mu8LeftRoadIsInterstate, mu8RightRoadIsInterstate;
};
CGS_STATIC_ASSERT((sizeof(RoadRulesEnterRoadAction) == 168), "ARTIST road-enter action");
CGS_STATIC_ASSERT((sizeof(UpcomingRoadChangeAction) == 368), "ARTIST upcoming-road action");

// ---- the RoadRulesManager road-rule records -------------------------------------------------
// Field names from the debug information; offsets and sizes from the stack stores that build
// each record in its producer (all in BrnRoadRulesManager.cpp). None holds a pointer and every
// CgsID is first, so the host layout equals the console layout and the posted size is asserted.

// Action 274, 8 bytes. OnLeaveRoad: `std` of Road::mId at +0x00.
struct RoadRulesLeaveRoadAction : public GameAction<E_ACTION_ROAD_RULES_LEAVE_ROAD>
{
    CgsID mRoadId;                               // +0x00
};
CGS_STATIC_ASSERT((sizeof(RoadRulesLeaveRoadAction) == 8), "action 274 wire size (posted size 8)");

// Action 277, 16 bytes. OnStartRule: road id `std` +0x00, the ScoreType `stw` +0x08, the
// "no online best to beat, par/default target used" byte `stb` +0x0C.
struct RoadRulesStartRuleAction : public GameAction<E_ACTION_ROAD_RULES_START_RULE>
{
    CgsID                    mRoadId;                      // +0x00
    BrnStreetData::ScoreType meScoreType;                  // +0x08
    bool                     mbIdUsingDefaultOnlineScore;  // +0x0C
};
CGS_STATIC_ASSERT((sizeof(RoadRulesStartRuleAction) == 16), "action 277 wire size (posted size 0x10)");
CGS_STATIC_ASSERT((offsetof(RoadRulesStartRuleAction, meScoreType) == 0x08), "action 277 +0x08");
CGS_STATIC_ASSERT((offsetof(RoadRulesStartRuleAction, mbIdUsingDefaultOnlineScore) == 0x0C), "action 277 +0x0C");

// Action 278, 24 bytes. OnEndRule: road id `std` +0x00, ScoreType `stw` +0x08, the score as
// f32 `stfs` +0x0C (mfTime, or (f32)miCrashScore), lbAllowScoring `stb` +0x10.
struct RoadRulesEndRuleAction : public GameAction<E_ACTION_ROAD_RULES_END_RULE>
{
    CgsID                    mRoadId;          // +0x00
    BrnStreetData::ScoreType meScoreType;      // +0x08
    f32                      mfScore;          // +0x0C
    bool                     mbValidAttempt;   // +0x10
};
CGS_STATIC_ASSERT((sizeof(RoadRulesEndRuleAction) == 24), "action 278 wire size (posted size 0x18)");
CGS_STATIC_ASSERT((offsetof(RoadRulesEndRuleAction, meScoreType) == 0x08), "action 278 +0x08");
CGS_STATIC_ASSERT((offsetof(RoadRulesEndRuleAction, mfScore) == 0x0C), "action 278 +0x0C");
CGS_STATIC_ASSERT((offsetof(RoadRulesEndRuleAction, mbValidAttempt) == 0x10), "action 278 +0x10");

// Action 279, 12 bytes. OnUpdateActiveRoadScores builds it through the inlined Construct (both
// scores 0.0f, both flags false) and SetScore (flag byte first, then the score), per ScoreType.
struct RoadRulesUpdateAction : public GameAction<E_ACTION_ROAD_RULES_UPDATE>
{
    void Construct()
    {
        for (s32 liIndex = 0; liIndex < BrnStreetData::E_SCORE_TYPE_COUNT; ++liIndex)
        {
            mafScores[liIndex]        = 0.0f;
            mabScoreIsActive[liIndex] = false;
        }
    }
    void SetScore(BrnStreetData::ScoreType leScoreType, f32 lfScore)
    {
        mabScoreIsActive[leScoreType] = true;
        mafScores[leScoreType]        = lfScore;
    }
    // Consumer-side reads (the GUI translation of action 279).
    bool IsScoreActive(BrnStreetData::ScoreType leScoreType) const { return mabScoreIsActive[leScoreType]; }
    // The range test is the PS3's (its line 6143); ARTIST's only caller passes a constant, which folds it.
    f32  GetScore(BrnStreetData::ScoreType leScoreType) const
    {
        CGS_ASSERT_AT(leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT, "leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameActions.h", 6143);
        return mafScores[leScoreType];
    }

private:
    f32  mafScores[BrnStreetData::E_SCORE_TYPE_COUNT];          // +0x00
    bool mabScoreIsActive[BrnStreetData::E_SCORE_TYPE_COUNT];   // +0x08
};
CGS_STATIC_ASSERT((sizeof(RoadRulesUpdateAction) == 12), "action 279 wire size (posted size 0xC)");

// Action 282, 4 bytes. SendActiveRuleState: `stw` of meActiveRoadRule.
struct RoadRulesActiveRuleChangeAction : public GameAction<E_ACTION_ROAD_RULES_ACTIVE_RULE_CHANGE>
{
    EActiveRoadRule meActiveRoadRule;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RoadRulesActiveRuleChangeAction) == 4), "action 282 wire size (posted size 4)");

// Action 283, 4 bytes. UpdateTimeRule: mfTimeTarget - mfTime `stfs` +0x00.
struct RoadRulesTimeWarningAction : public GameAction<E_ACTION_ROAD_RULES_TIME_WARNING>
{
    f32 mfTimeRemaining;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RoadRulesTimeWarningAction) == 4), "action 283 wire size (posted size 4)");

// Action 286, 1 byte. SendActiveRuleState: `stb` of (rule is online).
struct RoadRulesModeSwitchAction : public GameAction<E_ACTION_ROAD_RULES_MODE_SWITCH>
{
    bool mbIsOnline;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RoadRulesModeSwitchAction) == 1), "action 286 wire size (posted size 1)");

// ---- the StreetManager road-rule records ----------------------------------------------------
// Field names from the debug information. Offsets from the producers' stack stores (the
// StreetManager partfiles) and from the GUI translation that copies each field to the same
// offset of its GUI record. Every CgsID leads its record or sits 8-aligned and no record holds
// a pointer, so the host layout equals the console layout and the posted size is asserted.

// Action 280, 104 bytes: the friend best, the local player's best and the road they belong
// to, posted when either changes for the road the player is on.
struct RoadRulesUpdateTargetScoreAction : public GameAction<E_ACTION_ROAD_RULES_UPDATE_TARGET_ROAD_SCORE>
{
    BrnStreetData::ChallengeHighScoreEntry   mFriendScores;   // +0x00 (56)
    BrnStreetData::ChallengePlayerScoreEntry mUserScores;     // +0x38 (40)
    CgsID                                    mRoadId;         // +0x60
};
CGS_STATIC_ASSERT((sizeof(RoadRulesUpdateTargetScoreAction) == 104), "action 280 wire size (posted size 0x68)");
CGS_STATIC_ASSERT((offsetof(RoadRulesUpdateTargetScoreAction, mUserScores) == 0x38), "action 280 +0x38");
CGS_STATIC_ASSERT((offsetof(RoadRulesUpdateTargetScoreAction, mRoadId) == 0x60), "action 280 +0x60");

// Action 281, 48 bytes. The console record leads with the road id (the debug information lists
// the name first); both producers store it at +0x00 and the name at +0x14.
struct RoadRulesNewHighScoreAction : public GameAction<E_ACTION_ROAD_RULES_NEW_HIGH_SCORE>
{
    CgsID                    mRoadId;                     // +0x00
    BrnStreetData::ScoreType meScoreType;                 // +0x08
    s32                      miNumScoresLost;             // +0x0C
    s32                      miNumRoadsNowRuled;          // +0x10
    CgsNetwork::PlayerName   mPlayerName;                 // +0x14 (16)
    bool                     mbIsLocalPlayer;             // +0x24
    bool                     mbIsWholeRoadOwned;          // +0x25
    bool                     mbWasRulePlayersBefore;      // +0x26
    bool                     mbMultipleScores;            // +0x27
    bool                     mbOnlineLossButOfflineWin;   // +0x28
};
CGS_STATIC_ASSERT((sizeof(RoadRulesNewHighScoreAction) == 48), "action 281 wire size (posted size 0x30)");
CGS_STATIC_ASSERT((offsetof(RoadRulesNewHighScoreAction, mPlayerName) == 0x14), "action 281 +0x14");
CGS_STATIC_ASSERT((offsetof(RoadRulesNewHighScoreAction, mbOnlineLossButOfflineWin) == 0x28), "action 281 +0x28");

// Action 287, 1 byte (DWARF h:5141). UpdateUpcomingStreets: `stb` of the entered / left flag (0x82350D84 / 0x82350DB8).
struct PlayerInShortcutAction : public GameAction<E_ACTION_PLAYER_IN_SHORTCUT>
{
    bool mbIsEnteringShortcut;
};
CGS_STATIC_ASSERT((sizeof(PlayerInShortcutAction) == 1), "action 287 wire size (posted size 1)");

// Action 284, 48 bytes: one road's ticker line. The offline score is the local player's best
// (or par when par still stands), the online score the road's best (or par); the two AI bytes
// say which of the two is par.
struct RoadRulesRoadScoreAction : public GameAction<E_ACTION_ROAD_RULES_ROAD_SCORE>
{
    CgsID                         mRoadID;                  // +0x00
    BrnStreetData::ChallengeIndex mChallengeIndex;          // +0x08
    CgsNetwork::PlayerName        mPlayerName;              // +0x0C (16)
    EActiveRoadRule               meActiveRoadRule;         // +0x1C
    s32                           miOfflineScore;           // +0x20
    s32                           miOnlineScore;            // +0x24
    bool                          mbLocalPlayerRulesRoad;   // +0x28
    bool                          mbAIRulesRoadOffline;     // +0x29
    bool                          mbAIRulesRoadOnline;      // +0x2A
};
CGS_STATIC_ASSERT((sizeof(RoadRulesRoadScoreAction) == 48), "action 284 wire size (posted size 0x30)");
CGS_STATIC_ASSERT((offsetof(RoadRulesRoadScoreAction, meActiveRoadRule) == 0x1C), "action 284 +0x1C");
CGS_STATIC_ASSERT((offsetof(RoadRulesRoadScoreAction, mbLocalPlayerRulesRoad) == 0x28), "action 284 +0x28");

// Action 285, 8 bytes: the roads whose ruler changed for the active score type.
struct RoadRulesNewRulersAction : public GameAction<E_ACTION_ROAD_RULES_NEW_RULERS>
{
    CgsContainers::BitArray<64u> mRoadRulesChangedBitArray;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RoadRulesNewRulersAction) == 8), "action 285 wire size (posted size 8)");

// Consumer: CrashPlayManager::OnEnterJunction @0x822A7E30 -- `lwz r11, 0(r30)`, three times,
// and nothing else. Its assert string is "lpJAction->muJunctionID != 0", so again the member
// name is attested by the binary, matching DWARF BrnGameActions.h:1557.
struct SendJunctionPlayerIsAtAction
{
    u32 muJunctionID;        // +0x00
};

// X360 0x822A0250 (HasToChangeLocation).
//
// ⭐ GROWN to the FULL 80-byte record (reset-player-car wave 2026-08-01). It was a two-member
// slice while SIX producers built the payload as raw `u8 lac[80]` + memcpy at hand-written
// offsets -- which is exactly how five of them ended up building it at the WRONG offsets
// (corrected the previous wave) and the sixth, CarSelectManager::EnterJunkyardAtStartOfGame,
// was STILL wrong when this wave started. The whole record is now typed, so the producers
// assign named members and the class of bug cannot recur.
//
// Every offset below is read (or written) at that offset by BOTH ends:
//   consumer  RaceCarEntityModule::HandleResetPlayerCarAction @0x82304FE8
//             (lvx128 r16+0x00 / r16+0x10; ld 0x20 / 0x28; lwz 0x30 / 0x38 / 0x3C;
//              lfs 0x34; lbz 0x40 / 0x41 / 0x43)
//   producer  CarSelectManager::EnterJunkyardAtStartOfGame @0x82393080 and the five
//             CarSelectManager builders at 0x82387D38 / 0x82392F78 / 0x82398B3C /
//             0x82392D64 / 0x82398DDC.
// Sizeof is pinned at 80 by the AddEvent liSize every producer passes (`li r6, 0x50`).
struct CGS_ALIGN(16) ResetPlayerCarAction : public GameAction<E_ACTION_RESET_PLAYER_CAR>
{
    Vector3 mPosition;                 // +0x00  SpawnLocation::mPosition
    Vector3 mDirection;                // +0x10  SpawnLocation::mDirection
    CgsID   mCarModelId;               // +0x20  0 == "do not re-spawn, just teleport"
    CgsID   mWheelModelId;             // +0x28  0 == "derive from the car's default wheel name"
    EPlayerScoringIndex mePlayerScoringIndex; // +0x30  >= E_PLAYER_SCORING_INDEX_COUNT == none
    f32     mfDeformationAmount;       // +0x34  < 0 == "no unlock deform" (the -1.0 sentinel)
    // +0x38 -- ⭐ RETYPED s32 2026-08-24 (deform-land wave; was the provisional
    // `f32 mfDeformationAmount2`). Every writing producer stores an INTEGER here (the
    // CarChange builders: `stw 1` / memcpy of s32 1), and the consumer
    // (HandleResetPlayerCarAction arm 4, landed this wave) copies the word into
    // ActiveRaceCar::meBaseDeformationType (+0x7C8, an s32 the create chain forwards as
    // BrnPhysics::Deformation::DeformationResetType) -- the same seat
    // AddRaceCarToStartingGridOrFreeburnLobby @0x82300B38 stores its ±1 int into.
    // EnterJunkyardAtStartOfGame leaves this field UNWRITTEN (its -0x50 record is not
    // memset), safe precisely because it posts the -1.0 sentinel at +0x34.
    s32     miBaseDeformationType;     // +0x38  (1 on the car-select path)
    // +0x3C -- DWARF BrnGameActions.h:558/:667 ResetPlayerCarAction::CarSelectType
    // meCarSelectType (was the provisional `miInCarModification`). Copied by
    // HandleResetPlayerCarAction @0x82304FE8 into RaceCarEntityModule::meCarSelectResetType
    // (+0x186CC), which PlaceOnTrackManager::GetValuesForCarSelect @0x822D3470 reads: 1/2 =
    // release the car at the authored anchor with a randomised tilt (the junkyard DROP), 0 =
    // seat it on the ground intersection. TeleportCurrentVehicle posts `!mbInCarModScreen`
    // (1 in the junkyard), UpdateUnlockState posts 2, EnterJunkyardAtStartOfGame 0.
    enum CarSelectType
    {
        E_CAR_SELECT_DONT_DROP     = 0,
        E_CAR_SELECT_DROP_NORMAL   = 1,
        E_CAR_SELECT_DROP_SHUTDOWN = 2,
    };
    CarSelectType meCarSelectType;     // +0x3C  (4 bytes: an int-backed enum)
    bool    mbInCarSelectScreen;       // +0x40  -> RaceCarEntityModule::mbInCarSelectScreen
    bool    mbCarSelectDontStreamAudio;// +0x41  -> RaceCarEntityModule::mbCarSelectDontStreamAudio
    bool    mbResetPlayerCamera;       // +0x42  DWARF h:669 (SetShouldResetPlayerCamera h:649)
    bool    mbKeepResetSection;        // +0x43  -> SpawnRaceCar's 5th arg -> the DWARF-named
                                       //        AttachAIControlEvent::mbKeepResetSection
    u8      maReserved0x44[0x0C];      // +0x44..+0x4F  tail of the 80-byte AddEvent image

    // DWARF BrnGameActions.h:566..656: the record is built through these header-inline members
    // (ARTIST has no out-of-line copy of any of them; every producer stores the fields in line).
    // The X360 field order departs from DWARF's (mbInCarSelect joined the bool block at +0x40),
    // so the members keep this tree's X360-mapped names. Construct's defaults are the values
    // every producer leaves in the fields it does not set: zero location (PS3 0x2B675C stores
    // two vspltisw zeros before the setter overwrites them), no scoring slot (`li 8`), the -1.0
    // no-deform sentinel (ARTIST 0x82393744), cleared flags; meDeformationType is not written
    // (OnlineCarSelectManager::SpawnInStartCar 0x82393690 never stores +0x38).
    void Construct()
    {
        mPosition                  = rw::math::vpu::GetVector3_Zero();
        mDirection                 = rw::math::vpu::GetVector3_Zero();
        mCarModelId                = 0;
        mWheelModelId              = 0;
        mePlayerScoringIndex       = E_PLAYER_SCORING_INDEX_COUNT;
        mbInCarSelectScreen        = false;
        mfDeformationAmount        = -1.0f;
        meCarSelectType            = E_CAR_SELECT_DONT_DROP;
        mbCarSelectDontStreamAudio = false;
        mbResetPlayerCamera        = false;
        mbKeepResetSection         = false;
    }

    void SetLocation(Vector3 lPosition, Vector3 lDirection)
    {
        mPosition  = lPosition;
        mDirection = lDirection;
    }

    void SetCarData(CgsID lCarModelId, CgsID lWheelModelId)
    {
        mCarModelId   = lCarModelId;
        mWheelModelId = lWheelModelId;
    }

    void SetPlayerScoringIndex(EPlayerScoringIndex lePlayerScoringIndex) { mePlayerScoringIndex = lePlayerScoringIndex; }
    void SetInCarSelect(bool lbInCarSelect) { mbInCarSelectScreen = lbInCarSelect; }
    void SetDeformAmount(f32 lfDeformAmount) { mfDeformationAmount = lfDeformAmount; }
    void SetDeformationResetType(s32 leDeformationType) { miBaseDeformationType = leDeformationType; }
    void SetCarSelectType(CarSelectType leCarSelectType) { meCarSelectType = leCarSelectType; }
    void SetCarSelectDontStreamAudio(bool lbDontStreamAudio) { mbCarSelectDontStreamAudio = lbDontStreamAudio; }
    void SetShouldResetPlayerCamera(bool lbResetPlayerCamera) { mbResetPlayerCamera = lbResetPlayerCamera; }
    void SetKeepResetSection(bool lbKeepResetSection) { mbKeepResetSection = lbKeepResetSection; }
    // The setter's counterpart. No build names it; ARTIST reads the byte ahead of GetCarModelId's value, as an accessor (0x82305318).
    bool GetKeepResetSection() const { return mbKeepResetSection; }

    bool HasToChangeLocation() const;
    bool HasToChangeCar() const { return mCarModelId != 0; }                      // PS3 h:5805, header-inline (0x823050BC..0x82305100)
    bool HasToChangePlayerScoringIndex() const                                    // PS3 h:5811, header-inline (0x8230563C..0x82305650)
    {
        return mePlayerScoringIndex < E_PLAYER_SCORING_INDEX_COUNT;
    }
    CgsID GetCarModelId() const { return mCarModelId; }                           // PS3 h:5835
    CgsID GetWheelModelId() const { return mWheelModelId; }                       // PS3 h:5841
};
CGS_STATIC_ASSERT((sizeof(ResetPlayerCarAction) == 80),
              "ResetPlayerCarAction must be the 80-byte image every AddEvent(.., 0, 80) posts");

// Game action 64 -- "the player's car selection changed": which junkyard, and where in it.
// TYPED 2026-08-01 (reset-player-car wave); it was an opaque forward declaration while three
// producers stamped it by hand and MainDirector::ProcessInputQueue read it by hand -- which is
// how the +0x30 "pos is left" bit ended up being written at +0x10 for a whole campaign.
// Both ends agree on every offset below:
//   producer  CarSelectManager::SpawnInStartCar @0x82387D9C..0x82387E18 (AddEvent .., 64, 64)
//             CarSelectManager::EnterJunkyardAtStartOfGame @0x82393178..0x823931E0 (by pointer)
//   consumer  MainDirector::ProcessInputQueue case 64 (BrnMainDirector.cpp:753, X360
//             `lbz r11, 0x30(r30)` @0x82238418 -> maGameState.mbJunkyardPosIsLeft)
struct CGS_ALIGN(16) CarSelectionChangedAction : public GameAction<E_ACTION_CAR_SELECTION_CHANGED>   // DWARF h:3898
{
    CgsID   mJunkyardId;        // +0x00
    u8      maReserved0x08[8];  // +0x08  never written by any producer
    Vector3 mPosition;          // +0x10  SpawnLocation::mPosition
    Vector3 mDirection;         // +0x20  SpawnLocation::mDirection
    bool    mbIsLeft;           // +0x30  DWARF h:3903; == (SpawnLocation::GetType() == E_TYPE_CAR_SELECT_LEFT)
    bool    mbPlayCraneDropAudio;// +0x31 DWARF h:3904; 1 for a model change, 0 on entry
    u8      maReserved0x32[14]; // +0x32..+0x3F  tail of the 64-byte AddEvent image
};
CGS_STATIC_ASSERT((sizeof(CarSelectionChangedAction) == 64),
              "CarSelectionChangedAction must be the 64-byte image AddEvent(.., 64, 64) posts");
CGS_STATIC_ASSERT((offsetof(CarSelectionChangedAction, mbIsLeft) == 0x30),
              "CarSelectionChangedAction::mbIsLeft at +0x30 (the consumer's lbz offset)");

// ARTIST action 69, 88 bytes; DecFIGS BrnGameActions.h:2657.
struct CarSelectionRequestStreamingAction : public GameAction<E_ACTION_CAR_SELECTION_REQUEST_STREAMING>
{
    CgsID maCars[8];
    s32 miCount;
    u8 mauExtraInfoFlags[8];
    s8 maiPriorities[8];
};
CGS_STATIC_ASSERT((sizeof(CarSelectionRequestStreamingAction) == 88), "Car selection streaming action");

// Game action 79 -- "paint the player's car": the palette (paint finish) and colour indices the
// car-select / junkyard flow resolved for the car that is now in the world. It is the ONLY route
// by which a car's AUTHORED default colour reaches BrnWorld::RaceCar: HandleResetPlayerCarAction
// spawns every fresh car at 0/0 (it only carries an OLD car's colour across a same-model
// respawn), and this action is what the console posts immediately afterwards.
//
// ⭐ PALETTE FIRST. Both ends are attested and they agree:
//   producer  CarSelectManager::ReallyEnterJunkyardAtStartOfGame @0x823931F8
//             (`r5 = &sp+0x5C` == the COLOUR out-param, `r6 = &sp+0x58` == the PALETTE
//              out-param, then `AddEvent(sp+0x58, 79, 8)` -- the payload BASE is the palette),
//             CarSelectManager::UpdateUnlockState @0x82398920 and
//             CarSelectManager::TeleportCurrentVehicle @0x82392EF0
//             (both `GetCarColourAndPalette(.., &v + 4, &v); AddEvent(&v, 79, 8)`).
//   consumer  RaceCarEntityModule::ChangePlayerCarColour @0x822D27B0, reached from
//             HandleGameActions' `case 79` as `ChangePlayerCarColour(payload[0], payload[4])`,
//             which stores arg0 to RaceCar+152 (miColourPalette) and arg1 to +148
//             (miColourIndex).
// The member names and widths are the DWARF's (BrnGameActions.h:2811 CarSelectChangeColourAction
// : GameAction<E_ACTION_CAR_SELECT_CHANGE_COLOUR> { uint32_t muPaletteIndex; uint32_t
// muColourIndex; }) -- which independently puts the palette first.
//
// ⚠️ NOT to be confused with the DWARF's CarUnlockAction: that is
// GameAction<E_ACTION_GUI_CAR_UNLOCK> (PS3 id 2) and holds a single `CgsID mCurrentCarToUnlock`
// -- the other 8-byte event UpdateUnlockState posts (`AddEvent(&v17, 2, 8)`).
struct CarSelectChangeColourAction : public GameAction<E_ACTION_CAR_SELECT_CHANGE_COLOUR>
{
    u32 muPaletteIndex;   // +0x00
    u32 muColourIndex;    // +0x04
};
CGS_STATIC_ASSERT((sizeof(CarSelectChangeColourAction) == 8),
              "CarSelectChangeColourAction must be the 8-byte image AddEvent(.., 79, 8) posts");
CGS_STATIC_ASSERT((offsetof(CarSelectChangeColourAction, muPaletteIndex) == 0),
              "the palette index is payload word 0 (ChangePlayerCarColour's first argument)");
CGS_STATIC_ASSERT((offsetof(CarSelectChangeColourAction, muColourIndex) == 4),
              "the colour index is payload word 1 (ChangePlayerCarColour's second argument)");

// X360 0x82355178 (IsEmpty).
struct SoundTriggerAction : public GameAction<E_ACTION_SOUND_TRIGGER>
{
    enum eType { E_TYPE_INVALID = 0, E_TYPE_AT_ENTITY = 1, E_TYPE_AHEAD_OF_ENTITY = 2, E_TYPE_COUNT = 3 };

    Vector3  mQueryPos;
    CgsSceneManager::EntityId mEntityId;
    eType    meResultType;
    u32      muActiveTriggers;

    // DWARF h:3676 / :3681 / :3694, header-inline: ARTIST expands all three in TriggerQueryManager::PostWorldUpdate
    // (0x82386DE4, 0x82386EA0, 0x823871DC) and has no copy.
    void Construct(Vector3 lQueryPos, CgsSceneManager::EntityId lEntityId, eType leResultType)
    {
        mQueryPos        = lQueryPos;
        mEntityId        = lEntityId;
        meResultType     = leResultType;
        muActiveTriggers = 0;
    }

    void SetTriggerActive(BrnTrigger::GenericRegion::Type leType)
    {
        if (leType >= BrnTrigger::KI_FIRST_SOUND_ENCLOSURE && leType <= BrnTrigger::KI_LAST_SOUND_ENCLOSURE)
        {
            muActiveTriggers |= 1u << (leType - BrnTrigger::KI_FIRST_SOUND_ENCLOSURE);
        }
    }

    bool IsEmpty();

    void ClearAction()
    {
        mQueryPos.SetZero();
        mEntityId        = 0;
        meResultType     = E_TYPE_INVALID;
        muActiveTriggers = 0;
    }
};

// X360 0x8230FE98 / 0x8230FF00.
struct RemotePlayerDisconnectedAction : public GameAction<E_ACTION_REMOTE_PLAYER_DISCONNECTED>
{
    EActiveRaceCarIndex         meActiveRaceCarIndex;
    BrnNetwork::NetworkPlayerID mPlayerID;

    void SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex);
    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lPlayerID);
};

// The car-select records CarSelectManager posts (DWARF BrnGameActions.h:539..3935). Members and
// order are the DWARF's except where an ARTIST producer's stores show the console layout.
// DWARF h:539.
struct CarUnlockAction : public GameAction<E_ACTION_GUI_CAR_UNLOCK>
{
    CgsID mCurrentCarToUnlock;
};
// DWARF h:3764.
struct NewCarUnlockedAction : public GameAction<E_ACTION_NEW_CAR_UNLOCKED>
{
    enum Type   // DWARF h:3770
    {
        E_TYPE_UNLOCK         = 0,
        E_TYPE_GIFT           = 1,
        E_TYPE_TROPHY         = 2,
        E_TYPE_SHUTDOWN_RIVAL = 3,
    };
    CgsID mCarModelId;                 // h:3778
    Type  meType;                      // h:3779
    f32   mfMinPresentationDuration;   // h:3780
};
CGS_STATIC_ASSERT((sizeof(NewCarUnlockedAction) == 16), "posted as 16 bytes");
// DWARF h:3793 (no members: posted as its one object byte).
struct CarUnlockEndAction : public GameAction<E_ACTION_CAR_UNLOCK_END> {};
// DWARF h:3916 lists mbIsLeft before mCarId; the console record has the id first: ARTIST
// CarSelectManager::SpawnInStartCar stores the id at +0 and the bool at +8 (0x82387E28 / 0x82387E68).
struct CarSelectionChangedDropInAction : public GameAction<E_ACTION_CAR_SELECTION_CHANGED_DROPIN>
{
    CgsID mCarId;
    bool  mbIsLeft;
};
CGS_STATIC_ASSERT((sizeof(CarSelectionChangedDropInAction) == 16), "posted as 16 bytes");
// DWARF h:3932, same console reordering (UpdateChangeCarState stores the id at +0, the bool at +8:
// 0x8239890C / 0x82398910).
struct CarSelectionDropInCompleteAction : public GameAction<E_ACTION_CAR_SELECTION_DROPIN_COMPLETE>
{
    CgsID mCarId;
    bool  mbIsLeft;
};
CGS_STATIC_ASSERT((sizeof(CarSelectionDropInCompleteAction) == 16), "posted as 16 bytes");
// DWARF h:2061 (id 106, DWARF 101 +5).
struct JunkYardDriveThruOnGameStartAction : public GameAction<E_ACTION_DRIVE_THRU_JUNK_YARD_ON_GAME_START>
{
    bool mbNewProfile;   // h:2063
};
// DWARF h:2682.
struct CarSelectTransitionInAction : public GameAction<E_ACTION_CAR_SELECT_TRANSITION_IN>
{
    bool mbStart;           // h:2684
    bool mbUnlockingCars;   // h:2685
};
// DWARF h:2695.
struct CarSelectWaitingForAudioAction : public GameAction<E_ACTION_CAR_SELECT_WAITING_FOR_AUDIO>
{
    bool mbWaiting;         // h:2697
};
// DWARF h:2797.
struct CarSelectAbortAction : public GameAction<E_ACTION_CAR_SELECT_ABORT>
{
    bool mbToOnlineEvent;   // h:2800
};
// DWARF h:2720: `typedef GameAction<E_ACTION_CAR_SELECT_PAUSED_IN_CAR_SELECT> PausedInCarSelectAction;`
typedef GameAction<E_ACTION_CAR_SELECT_PAUSED_IN_CAR_SELECT> PausedInCarSelectAction;

// Empty record, posted by ProcessGameEvents when the local player is disconnected.
struct NotifyDirectorLocalPlayerDisconnectedAction : public GameAction<E_ACTION_NOTIFY_DIRECTOR_LOCAL_PLAYER_DISCONNECTED> {};

// Action 76: the car-select type word at +0 and the entering byte at +4 (8 bytes).
struct CarSelectModificationScreen : public GameAction<E_ACTION_CAR_SELECT_MODIFICATION_SCREEN>
{
    ECarSelectType meCarSelectType;   // +0x00
    bool           mbEntering;        // +0x04
};
CGS_STATIC_ASSERT((sizeof(CarSelectModificationScreen) == 8), "posted as 8 bytes");

// Action 77, the car-select exit record (32 bytes). The console build keeps the spawn vector
// first and the online-car-select byte at +0x10, which is the byte the director reads.
struct CGS_ALIGN(16) CarSelectExitAction : public GameAction<E_ACTION_CAR_SELECT_FINISHED>
{
    Vector3 mExitSpawnLocation;   // +0x00
    bool    mbOnlineCarSelect;    // +0x10
};
CGS_STATIC_ASSERT((offsetof(CarSelectExitAction, mbOnlineCarSelect) == 0x10 &&
              sizeof(CarSelectExitAction) == 32), "posted as 32 bytes, online byte at +0x10");

// DecFIGS BrnGameActions.h:2243/2246; ARTIST action 9 has no payload reads,
// action 10 reads the active race-car index at record+0 (0x827D0E90).
struct ResetCrashingAction : public GameAction<E_ACTION_RESET_CRASHING> {};
struct ResetRaceCarCrashingAction : public GameAction<E_ACTION_RESET_RACE_CAR_CRASHING>
{
    EActiveRaceCarIndex meActiveRaceCarIndex;
};

// X360 0x82355088 (Construct). DWARF: 6 members / 0x38 bytes; the console record has a 7th.
struct CGS_ALIGN(16) SetupNetworkCarAction : public GameAction<E_ACTION_SETUP_NETWORK_CAR>
{
    Vector3             mWorldSpacePosition;   // 0x00
    Vector3             mAt;                   // 0x10
    CgsID               mModelId;              // 0x20
    CgsID               mWheelModelId;         // 0x28
    EActiveRaceCarIndex meActiveRaceCarIndex;  // 0x30
    EPlayerScoringIndex mePlayerScoringIndex;  // 0x34
    // +0x38: console-only f32 (not in the DWARF record). Construct takes it in f1 and stores it
    // (`stfs f31, 0x38(r31)` @0x82355140); ProcessGameEvents' case-7 arm passes the
    // ChangeNetworkCarEvent's +0x18 float (`lfs f31, 0x18(r25)` @0x823A17D0); the world's action-5
    // arm, HandleSetupNetworkCarAction @0x82305880, stores it as the car's mfBaseDeformAmount (+0x7CC).
    // Named after that use, like OnlinePlayerAddedAction::mfBaseDeformationAmount.
    f32                 mfBaseDeformationAmount; // 0x38

    // The f32 is the last parameter: it rides f1 and eats the integer slot after the four GPR
    // arguments (r4..r7 = scoring index, race-car index, model id, wheel id), as every X360 f32 does.
    void Construct(EPlayerScoringIndex lePlayerScoringIndex,
                   EActiveRaceCarIndex leActiveRaceCarIndex,
                   Vector3             lPos,
                   Vector3             lAt,
                   CgsID               lModelId,
                   CgsID               lWheelModelId,
                   f32                 lfBaseDeformationAmount);
};
CGS_STATIC_ASSERT((offsetof(SetupNetworkCarAction, mfBaseDeformationAmount) == 0x38),
              "Construct @0x82355088 stores the base deformation at +0x38");
CGS_STATIC_ASSERT((sizeof(SetupNetworkCarAction) == 0x40),
              "ProcessGameEvents posts action 5 with size 0x40 (li r6, 0x40 @0x823A1878)");

// Action 81: the colour and paint finish the profile stores for a car (case 6 fills it through
// GetCarColourAndPalette's two out-parameters, palette word first like action 79).
struct PlayerCarColourResponseAction : public GameAction<E_ACTION_PLAYER_CAR_COLOUR_RESPONSE>
{
    u32 muPaletteIndex;   // +0x00
    u32 muColourIndex;    // +0x04
};
CGS_STATIC_ASSERT((sizeof(PlayerCarColourResponseAction) == 8), "posted with size 8");

// Action 182: the player's name, car and car count for the GUI, and whether that car carries
// damage (case 81).
struct PlayerInfoResponseAction : public GameAction<E_ACTION_PLAYER_INFO_RESPONSE>
{
    PlayerInfo mPlayerInfo;      // +0x00
    bool       mbIsCarDamaged;   // +0x38
};
CGS_STATIC_ASSERT((offsetof(PlayerInfoResponseAction, mbIsCarDamaged) == 0x38 &&
              sizeof(PlayerInfoResponseAction) == 64), "posted with size 64, damage byte at +0x38");

// Action 183: the members of a car's colour-livery family the player may pick (case 82).
struct UnlockedLiveryResponseAction : public GameAction<E_ACTION_UNLOCKED_LIVERY_RESPONSE>
{
    CgsContainers::Array<CgsID, 8> maCars;   // +0x00, count word at +0x40
};
CGS_STATIC_ASSERT((sizeof(UnlockedLiveryResponseAction) == 72), "posted with size 72");

// Action 184: the selectable cars with a driven bit and a wrecked bit each, and the profile's
// car maximum (case 88).
struct CarSelectionResponseAction : public GameAction<E_ACTION_CAR_SELECTION_RESPONSE>
{
    static const u32 KU_MAX_CARS_IN_RESPONSE_ACTION = 128;

    CgsContainers::Array<CgsID, KU_MAX_CARS_IN_RESPONSE_ACTION>              maCars;                  // +0x000, count +0x400
    CgsContainers::BitArray<KU_MAX_CARS_IN_RESPONSE_ACTION>  mHasBeenDrivenBitArray;  // +0x408
    CgsContainers::BitArray<KU_MAX_CARS_IN_RESPONSE_ACTION>  mWreckedArray;           // +0x418
    s32                                                      miMaxAvailableCars;      // +0x428
};
CGS_STATIC_ASSERT((offsetof(CarSelectionResponseAction, mHasBeenDrivenBitArray) == 0x408 &&
              offsetof(CarSelectionResponseAction, mWreckedArray) == 0x418 &&
              offsetof(CarSelectionResponseAction, miMaxAvailableCars) == 0x428 &&
              sizeof(CarSelectionResponseAction) == 1072), "posted with size 1072");

// Action 13: DWARF BrnGameActions.h:4004 EmptyTrafficMemoryPool { bool mbEmptyPool; }. GuiModule::
// UpdateCarPoolValidation posts it with true to have the traffic pool emptied for a movie and with
// false to let it refill (ARTIST 0x825142F8 / 0x825145DC: `stb` the flag, then AddEvent type 13 size 1).
struct EmptyTrafficMemoryPool : public GameAction<E_ACTION_EMPTY_TRAFFIC_POOL>
{
    bool mbEmptyPool;   // h:4006
};
CGS_STATIC_ASSERT((sizeof(EmptyTrafficMemoryPool) == 1), "posted with size 1");

// Action 191: loading starts or stops (ProcessStreamingCompleteEvent and FinishStreaming post
// false).
struct SetLoadingStateAction : public GameAction<E_ACTION_SET_LOADING_STATE>
{
    bool mbStartLoading;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(SetLoadingStateAction) == 1), "posted with size 1");

// Action 67: the online car select spawned the player in this car.
struct CarSelectionChangedOnlineAction : public GameAction<E_ACTION_CAR_SELECTION_CHANGED_ONLINE>
{
    CgsID mCarId;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(CarSelectionChangedOnlineAction) == 8), "posted with size 8");

// X360 0x823551F0 (SetPlayerScoringIndex). Layout (this X360 build).
struct OnlinePlayerAddedAction : public GameAction<E_ACTION_ONLINE_PLAYER_ADDED>
{
    CgsID               mModelID;             // 0x00
    CgsID               mWheelID;             // 0x08
    EPlayerScoringIndex mePlayerScoringIndex; // 0x10
    EPlayerTeam         meTeam;               // 0x14
    // The rest of the 0x28-byte record ProcessGameEvents' case-127 arm builds (every field copied
    // from the OnlinePlayerAddedEvent) and the world's action-219 arm reads.
    BrnNetwork::NetworkPlayerID mAddedPlayerNetworkID;   // +0x18
    // +0x1C: console-only f32 (the event's +0x18), the joining car's base deformation -- the
    // world arm stores it as the car's mfBaseDeformAmount. Named after that use.
    f32                 mfBaseDeformationAmount;          // +0x1C
    u16                 mu16CarColourIndex;               // +0x20
    u16                 mu16CarPaintFinishIndex;          // +0x22

    void SetPlayerScoringIndex(EPlayerScoringIndex lePlayerScoringIndex);
    // DWARF BrnGameActions.h:4085 / :4092 / :4099 / :4106 / :4113 / :4120, header-inline.
    void SetModelID(CgsID lModelID) { mModelID = lModelID; }
    void SetWheelID(CgsID lWheelID) { mWheelID = lWheelID; }
    void SetTeam(EPlayerTeam leTeam) { meTeam = leTeam; }
    void SetNetworkID(BrnNetwork::NetworkPlayerID lNetworkID) { mAddedPlayerNetworkID = lNetworkID; }
    // DWARF BrnGameActions.h, header-inline: HandleGameActions reads them in line (0x8230D32C, 0x8230D330, 0x8230D3F4, 0x8230D450).
    CgsID GetModelID() const { return mModelID; }
    CgsID GetWheelID() const { return mWheelID; }
    EPlayerScoringIndex GetPlayerScoringIndex() const { return mePlayerScoringIndex; }
    u16 GetCarColourIndex() const { return mu16CarColourIndex; }
    u16 GetCarPaintFinishIndex() const { return mu16CarPaintFinishIndex; }
    void SetCarColourIndex(u16 lu16CarColourIndex) { mu16CarColourIndex = lu16CarColourIndex; }
    void SetCarPaintFinishIndex(u16 lu16CarPaintFinishIndex) { mu16CarPaintFinishIndex = lu16CarPaintFinishIndex; }
};
CGS_STATIC_ASSERT((sizeof(OnlinePlayerAddedAction) == 0x28),
              "ProcessGameEvents posts action 219 with size 0x28");

// Action 235, no payload: ProcessGameEvents case 17 posts one byte when a lobby start follows a
// player join.
typedef GameAction<E_ACTION_START_GAME_THROUGH_PLAYER_JOIN> StartGameThroughPlayerJoinAction;

// X360 0x82355258 (SetActiveRaceCarIndex). Minimal slice: only the member the body touches.
struct OnlinePlayerRemovedAction : public GameAction<E_ACTION_ONLINE_PLAYER_REMOVED>
{
    EActiveRaceCarIndex meActiveRaceCarIndex;   // 0x00
    bool                mbIsLocalPlayerInGame;  // 0x04 (DWARF BrnGameActions.h:4161; untouched by SetActiveRaceCarIndex)

    void SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex);
    void SetIsLocalPlayerInGame(bool lbIsLocalPlayerInGame) { mbIsLocalPlayerInGame = lbIsLocalPlayerInGame; }   // DWARF BrnGameActions.h:4154
};

// X360 0x823554B0 (SetProgressionRanks) / 0x82355328 (SetProgressionRankEventWins). The rank-info
// response action: the player's overall rank + per-mode ranks (0x00-0x10), then the per-mode
// rank-win counts (0x14-0x20).
struct RankInfoResponseAction : public GameAction<E_ACTION_RANK_INFO_RESPONSE>
{
    static const s32 KI_PLAYER_HAS_FINISHED_LAST_RANK = -1;

    s32 miPlayerRank;            // 0x00
    s32 miOfflineRace;           // 0x04
    s32 miRoadRage;              // 0x08
    s32 miStuntAttack;           // 0x0C
    s32 miMarkedMan;             // 0x10
    s32 miOfflineRaceRankWins;   // 0x14
    s32 miRoadRageRankWins;      // 0x18
    s32 miStuntAttackRankWins;   // 0x1C
    s32 miMarkedManRankWins;     // 0x20

    // DWARF BrnGameActions.h:2519-2549, header-inline: the BrnGuiUnity CU instantiates each one,
    // and GuiEventRankProgressResponse::Construct (ARTIST 0x824F62F8) inlines
    // PlayerHasFinishedLastRank (its `cmpwi r11,-1` against KI_PLAYER_HAS_FINISHED_LAST_RANK).
    bool PlayerHasFinishedLastRank() const { return miPlayerRank == KI_PLAYER_HAS_FINISHED_LAST_RANK; }
    s32  GetPlayerRank() const             { return miPlayerRank; }
    s32  GetOfflineRaceRank() const        { return miOfflineRace; }
    s32  GetRoadRageRank() const           { return miRoadRage; }
    s32  GetStuntAttackRank() const        { return miStuntAttack; }
    s32  GetMarkedManRank() const          { return miMarkedMan; }
    s32  GetOfflineRaceRankWins() const    { return miOfflineRaceRankWins; }
    s32  GetRoadRageRankWins() const       { return miRoadRageRankWins; }
    s32  GetStuntAttackRankWins() const    { return miStuntAttackRankWins; }
    s32  GetMarkedManRankWins() const      { return miMarkedManRankWins; }

    void SetPlayerHasFinishedLastRank()    { miPlayerRank = KI_PLAYER_HAS_FINISHED_LAST_RANK; }

    void SetProgressionRanks(s32 liPlayerRank, s32 liRankCount, s32 liOfflineRace,
                             s32 liRoadRage, s32 liStuntAttack, s32 liMarkedMan);
    void SetProgressionRankEventWins(s32 liOfflineRaceRankWins, s32 liRoadRageRankWins,
                                     s32 liStuntAttackRankWins, s32 liMarkedManRankWins);
};

// ---- the GUI data-request answers ProcessGameEvents and SendAllRivalryData post --------
// Names and member types are the debug info's; each layout is the one its post writes.

// Action 186 (case 95): the region the asked-for position lies in.
struct RegionFromPositionResponseAction : public GameAction<E_ACTION_REGION_FROM_POSITION_RESPONSE>
{
    BrnWorld::WorldRegion mWorldRegion;   // 0x00
};
CGS_STATIC_ASSERT((sizeof(RegionFromPositionResponseAction) == 8), "case 95 posts action 186 with size 8");

// Action 187 (case 117): the player's route changed. No payload; posted as one byte.
struct UpdateGuiRouteAction : public GameAction<E_ACTION_UPDATE_GUI_ROUTE> {};

// Actions 122 / 123 (cases 107 / 108): the award sequence starts / ends. No payload; one byte.
struct AwardSequenceStartAction : public GameAction<E_ACTION_AWARD_SEQUENCE_START> {};
struct AwardSequenceEndAction : public GameAction<E_ACTION_AWARD_SEQUENCE_END> {};

// Action 188 (SendAllRivalryData): every rival of the progression data, its car, and whether the
// player has met it yet. The member order is the post's own: the three arrays lead (+0x000,
// +0x200, +0x400) and the returned count follows at +0x500, where the debug info lists it first.
struct RivalryOverviewAction : public GameAction<E_ACTION_ALL_RIVALRY_DATA_RESPONSE>
{
    enum ERivalryStage
    {
        E_RIVALRY_STAGE_UNKNOWN = 0,
        E_RIVALRY_STAGE_DRIVER  = 1,
        E_RIVALRY_STAGE_RIVAL   = 2,
        E_RIVALRY_STAGE_TARGET  = 3,
        E_RIVALRY_STAGE_WRECKED = 4,
        E_RIVALRY_STAGE_INVALID = 5,
        E_RIVALRY_STAGE_COUNT   = 6
    };

    static const s32 KI_MAX_RIVALS = 64;

    CgsID         mRivalIDs[KI_MAX_RIVALS];        // 0x000
    CgsID         mRivalCarIDs[KI_MAX_RIVALS];     // 0x200
    ERivalryStage mRivalryStatus[KI_MAX_RIVALS];   // 0x400
    s32           miRivalsReturned;                // 0x500
};
CGS_STATIC_ASSERT((sizeof(RivalryOverviewAction) == 1288), "SendAllRivalryData posts action 188 with size 1288");

// Action 189 (case 102): one rival in depth.
struct RivalryOneInDepthAction : public GameAction<E_ACTION_ONE_RIVALRY_DATA_RESPONSE>
{
    CgsID             mId;                // 0x00
    CgsID             mCarId;             // 0x08
    BrnWorld::ECounty meCountyIndex;      // 0x10
    s32               miRaceWins;         // 0x14
    s8                miProgressStatus;   // 0x18
};
CGS_STATIC_ASSERT((sizeof(RivalryOneInDepthAction) == 32), "case 102 posts action 189 with size 32");

// Action 237 (case 135): a remote player collected a stunt element the local player has not.
struct OnlineNetworkPlayerCollectableAction : public GameAction<E_ACTION_NETWORK_COLLECTABLE>
{
    CgsID                       mID;               // 0x00
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;  // 0x08
    StuntElementType            meType;            // 0x0C
};
CGS_STATIC_ASSERT((sizeof(OnlineNetworkPlayerCollectableAction) == 16), "case 135 posts action 237 with size 16");

// Three console-only answers: ids 288, 240 and 241 fill gaps of the debug-info enum and have no
// name anywhere, so each record is named after what it carries and keeps its id beside it.

// Id 288 (case 104): the target score stored for an event, and the name of its holder.
struct TargetEventDataResponse : public GameAction<static_cast<EGameActionType>(288)>
{
    CgsID                  mEventId;      // 0x00
    s32                    miScore;       // 0x08
    CgsNetwork::PlayerName mPlayerName;   // 0x0C
};
CGS_STATIC_ASSERT((sizeof(TargetEventDataResponse) == 32), "case 104 posts action 288 with size 32");

// Id 240 (case 152): the holder of the target score just stored or removed, and which it was.
struct TargetEventScoreChangedResponse : public GameAction<static_cast<EGameActionType>(240)>
{
    CgsNetwork::PlayerName mPlayerName;   // 0x00
    bool                   mbRemoved;     // 0x10
};
CGS_STATIC_ASSERT((sizeof(TargetEventScoreChangedResponse) == 17), "case 152 posts action 240 with size 17");

// Id 241 (case 153): the holder of an event's target score, for a downloaded scoreboard.
struct DldScoreboardResponse : public GameAction<static_cast<EGameActionType>(241)>
{
    CgsNetwork::PlayerName mPlayerName;   // 0x00
};
CGS_STATIC_ASSERT((sizeof(DldScoreboardResponse) == 16), "case 153 posts action 241 with size 16");

// X360 element of Array<TrophyUnlockAction,12> @ 0x8235E1F0 / ::Erase @ 0x8235E318. DWARF
// BrnGameActions.h:2438; 16-byte stride. GameAction<T> base carries only a static type tag (no
// instance data/vtable), so the struct is exactly the two members.
//
// ⚠️⚠️ THE FIELD ORDER IS THE X360's, AND IT IS THE REVERSE OF THE DWARF's DECLARATION ORDER
// (fixed 2026-08-27; it used to be UnlockType@0x00 + CgsID@0x08, taken from DWARF :2440/:2441).
// BOTH ENDS PROVE THE CONSOLE ORDER, and the consumer even carries the field names:
//   * PRODUCER UnlockCarFromTrophy @0x8237B0E8 builds the record in a 16-byte frame slot and
//     hands its base to Append -- `std r30, 0x90+var_40(r1)` (r1+0x50, the CgsID) and
//     `stw r28, 0x90+var_38(r1)` (r1+0x58, the type), with `addi r4, r1, 0x90+var_40`.
//   * CONSUMER SendTrophyUnlockUpdate @0x823892B8 asserts on both fields BY NAME:
//         lwz  r11, 8(r3)  -> "mQueueOfTrophyCarUnLocks[...].meUnlockType != ...E_UNLOCKTYPE_NONE"
//         ld   r11, 0(r3)  -> "mQueueOfTrophyCarUnLocks[...].mCarToUnlock != kCGSID_NULL"
//     -- an `ld` at ZERO for the car id and an `lwz` at EIGHT for the type.
// It then posts the record verbatim as game action 204, size 16, so a swapped pair would have
// handed the GUI the low half of a car id as an unlock type and vice-versa. Rung 1 over rung 2.
struct TrophyUnlockAction : public GameAction<E_ACTION_TROPHY_UNLOCK>
{
    CgsID                                        mCarToUnlock;  // 0x00  (DWARF BrnGameActions.h:2441)
    BrnProgression::TrophyUnlockData::UnlockType meUnlockType;  // 0x08  (DWARF BrnGameActions.h:2440)
};
CGS_STATIC_ASSERT((sizeof(TrophyUnlockAction) == 16),
              "SendTrophyUnlockUpdate posts the record as action 204 with `li r6, 0x10`");
CGS_STATIC_ASSERT((offsetof(TrophyUnlockAction, mCarToUnlock) == 0x00 &&
              offsetof(TrophyUnlockAction, meUnlockType) == 0x08),
              "the producer's std/stw pair and the consumer's ld 0(r3) / lwz 8(r3) asserts");

// ---- [progression wave: completion, 2026-09-06] --------------------------------------------
// The 4-byte record ProgressionManager::CheckForAllModeTypeCompletion @0x82389698 posts as game
// action 206 -- "every event of this mode has now been won", the HUD message the console shows
// once per mode. SHAPE from the DWARF (BrnGameActions.h:1614, one EGameModeType member); the
// producer's own frame confirms the width: `stw r3, 0x90+var_40(r1)` writes ONE word (the value
// ProgressionManager::GetEvent(leModeType) returned) and the post is `li r6, 4`.
// ⚠️ NAMING NOTE, stated rather than smoothed over: the DWARF member is spelled leGameEventType
// and typed EGameModeType, but the word the X360 stores is GetEvent()'s return -- the offline
// mode index mapped through the 0->0 / 1->3 / 2->7 / 3->8 / 4->5 / 5->4 table, i.e. an EVENT
// type id, not an EGameModeType. The member keeps the DWARF name+type (rung 2 owns declaration
// shape); what goes into it is rung 1's, and it is documented here so no consumer reads it as a
// game-mode enum.
struct AllEventTypeWonAction : public GameAction<E_ACTION_ALL_EVENT_TYPE_WON>
{
    EGameModeType leGameEventType;   // 0x00  (DWARF BrnGameActions.h:1614)
};
CGS_STATIC_ASSERT((sizeof(AllEventTypeWonAction) == 4),
              "CheckForAllModeTypeCompletion posts the record as action 206 with `li r6, 4`");

// X360 0x8230FDF0 (Construct), 0x822A0198 (GetPlayerDisconnected), 0x8230FD60 (SetPlayerDisconnected).
// True owning home (DWARF BrnGameActions.h:853); all DWARF members/methods declared, only the three
// reconstructed bodies are defined in BrnGameActions.cpp. Layout follows DWARF source order; exact byte
// offsets are NOT X360-faithful on the x64 gate (GameModeParams / Vector3 strides differ) -- parity is
// by named member, per the BrnGameModeParams.h precedent.
struct PrepareForModeAction : public GameAction<E_ACTION_PREPARE_FOR_MODE>
{
    // DWARF BrnGameActions.h:856 (nested).
    enum EPrepareForModeStage
    {
        E_PFM_STAGE_ALL_IN_ONE    = 0,
        E_PFM_STAGE_FIRST_OF_TWO  = 1,
        E_PFM_STAGE_SECOND_OF_TWO = 2,
        E_PFM_STAGE_COUNT         = 3
    };

    // == BrnWorld::KI_MAX_ACTIVE_RACE_CARS (the disconnect asserts spell that name). Both fixed
    // arrays are [8]. KI_MAX_DISCONNECTED_NETWORK_PLAYERS is the bound the disconnect getters assert.
    static const s32 KI_MAX_PLAYERS                       = 8;
    static const s32 KI_MAX_DISCONNECTED_NETWORK_PLAYERS  = 8;

    void                  Construct(const GameModeParams* lpGameModeParams, s32 liCurrentRound,
                                    bool lbComingFromOnlineLobbyMode);   // X360 0x8230FDF0 (defined)
    // DWARF BrnGameActions.h:874: defined in the header. ARTIST has no out-of-line copy and folds
    // the address into each caller (VehicleManager::OnPrepareGameMode 0x825B57B0 `addic. r11,r30,0x30`,
    // then `lwz 0x178(r30)` for the mode type; WorldModule::BridgeInputToEntityModules 0x827ADF88).
    const GameModeParams* GetGameModeParams() const { return &mGameModeParams; }
    // ⭐ [evt-flow E1] THE FOUR TRIVIAL GETTERS BELOW WERE DECLARED-ONLY AND ARE NOW INLINE.
    // TranslateGameActionsToGuiEvents' case-23 arm (@0x823EAD80, the PrepareForModeStart /
    // RunFsm arm) reads exactly these four fields off the action record, and the X360 compiler
    // inlined every one of them at that call site (the arm loads `0(r31)`, `0x8A0(r31)`,
    // `0x8D0(r31)`, `0x8D1(r31)`, `0x8D2(r31)` directly -- there is no `bl` to any accessor).
    // Leaving them declared-only made the arm an LNK2019 against a body that exists nowhere in
    // b5-decomp/src. Same treatment, same reason, as GameModeParams::GetFlag in
    // BrnGameModeParams.h -- inline body per the console semantics, fold back into the full
    // BrnGameActions TU if it ever defines them out-of-line (it does not today: BrnGameActions.cpp
    // defines only Construct / GetGameModeParams / Get+SetPlayerDisconnected).
    s32                   GetCurrentRound() const { return miCurrentRound; }
    // Both halves are the accessor's (PS3 h:1140; ARTIST 0x82574640..0x82574678).
    bool                  IsMovingBetweenOnlineLobbyModes() const
    {
        return mbComingFromOnlineLobbyMode && IsOnlineFreeBurnLobby(GetGameModeParams()->GetGameModeType());
    }
    // The setters are header-inline (PS3 lines of this header): ARTIST expands every one in ModeManager::PrepareForMode.
    void                  SetPlayerScoringIndex(s32 liIndex, EPlayerScoringIndex leScoringIndex)
    {
        CGS_ASSERT_AT((liIndex>=0) && (liIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(liIndex>=0) && (liIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 1238);
        CGS_ASSERT_AT((leScoringIndex >= E_PLAYER_SCORING_INDEX_0) && (leScoringIndex < E_PLAYER_SCORING_INDEX_COUNT),
                      "(leScoringIndex>=E_PLAYER_SCORING_INDEX_0) && (leScoringIndex<E_PLAYER_SCORING_INDEX_COUNT)",
                      "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 1239);
        maePlayerScoringIndex[liIndex] = leScoringIndex;
    }
    // PS3 h:1157, header-inline: AddRaceCarToStartingGridOrFreeburnLobby expands it (0x82301458..0x8230149C).
    EPlayerScoringIndex   GetPlayerScoringIndex(s32 liIndex) const
    {
        CGS_ASSERT_AT((liIndex>=0) && (liIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(liIndex>=0) && (liIndex<E_ACTIVE_RACE_CAR_INDEX_COUNT)", "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 1247);
        return maePlayerScoringIndex[liIndex];
    }
    bool                  GetPlayerDisconnected(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const; // X360 0x822A0198 (defined)
    void                  SetPlayerDisconnected(BrnNetwork::NetworkPlayerID lPlayerID);   // X360 0x8230FD60 (defined)
    f32                   GetPlayerBoostEarning() const;                 // declared-only
    void                  SetPlayerBoostEarning(f32 lfBoostEarning) { mfPlayerBoostEarning = lfBoostEarning; }
    // Same treatment (and same reason) as the four inline getters above: MainDirector's
    // prepare-for-mode handler reads the shot group straight off the record with a bare word
    // load and no call, so the console emits no out-of-line body for it. Inline here, or the
    // director's arm is an LNK2019 against a body that exists nowhere in the tree.
    s32                   GetShotGroup() const { return miShotGroup; }
    void                  SetShotGroup(s32 liShotGroup) { miShotGroup = liShotGroup; }
    bool                  GetFinishedOnlineEvent() const { return mbFinishedOnlineEvent; }   // [evt-flow E1] inline (see above)
    void                  SetFinishedOnlineEvent(bool lbFinished) { mbFinishedOnlineEvent = lbFinished; }
    // The console tests `stage == E_PFM_STAGE_ALL_IN_ONE || stage == E_PFM_STAGE_FIRST_OF_TWO`
    // inline at the head of the case-23 arm (@0x823EAD80: `lwz r11,0(r31); cmpwi 0; beq; cmpwi 1`),
    // which IS this predicate -- an all-in-one prepare and the first of a split pair are both
    // "first"; the second of two is not.
    bool                  IsFirstPrepareForMode() const
    {
        return mePrepareForModeStage == E_PFM_STAGE_ALL_IN_ONE ||
               mePrepareForModeStage == E_PFM_STAGE_FIRST_OF_TWO;
    }
    void                  SetPrepareStage(EPrepareForModeStage leStage) { mePrepareForModeStage = leStage; }
    void                  SetStartingFreeburnLobbyDueToPlayerJoin(bool lbStarting) { mbStartingFreeburnDueToPlayerJoin = lbStarting; }
    bool                  GetStartingFreeburnLobbyDueToPlayerJoin() const { return mbStartingFreeburnDueToPlayerJoin; }  // [evt-flow E1] inline

private:
    // Data members in DWARF source order (BrnGameActions.h:936-949).
    EPrepareForModeStage        mePrepareForModeStage;                         // X360 +0x0000
    EPlayerScoringIndex         maePlayerScoringIndex[KI_MAX_PLAYERS];         // X360 +0x0004
    GameModeParams              mGameModeParams;                               // X360 +0x0030 (2160 bytes)
    s32                         miCurrentRound;                                // X360 +0x08A0 (2208)
    BrnNetwork::NetworkPlayerID maDisconnectedNetworkPlayerID[KI_MAX_PLAYERS]; // X360 +0x08A4 (2212)
    s32                         miNumPlayersDisconnected;                      // X360 +0x08C4 (2244)
    f32                         mfPlayerBoostEarning;                          // X360 +0x08C8 (2248)
    s32                         miShotGroup;                                   // X360 +0x08CC (2252)
    bool                        mbComingFromOnlineLobbyMode;                   // X360 +0x08D0 (2256)
    bool                        mbFinishedOnlineEvent;                         // X360 +0x08D1 (2257)
    bool                        mbStartingFreeburnDueToPlayerJoin;             // X360 +0x08D2 (2258)
};

// [FX-FLOW 2026-09-24, NEW-FINISHLINE] DWARF BrnGameActions.h:961 -- the event's finish-line broadcast.
// Producer: ModeManager::PrepareForMode @0x82342930 posts it once per prepare (`li r6,0x30`
// @0x82342F5C, `li r5,0x18` @0x82342F60): a 9-dword copy of the finish Landmark's BoxRegion into
// +0x00..+0x23 (`li r9,9` loop @0x82342F3C..0x82342F54), then the landmark id sign-extended into
// +0x28 (`lwz 0x24 / extsw / std var_988` @0x82342F58..0x82342F70; var_988 - var_9B0 == 0x28).
// Consumer: MainDirector::ProcessInputQueue case 24 @0x82238738 -- `ld r11,0x28(r30)` into
// GameState::mFinishLineID and BoxRegion::ComputeDirection(r4 = the record) into
// GameState::mFinishLineNorthmostDir (the only retail writer of either).
// BoxRegion is 9 x f32 (36 B, BrnRegion.h); the CgsID is a u64, so it aligns to +0x28 and the record
// closes at 48 on both builds.
struct BroadcastModeFinishLinesAction : public GameAction<E_ACTION_BROADCAST_MODE_FINISH_LINES>
{
    BrnTrigger::BoxRegion mBoxRegion;      // +0x00  DWARF :963
    CgsID                 mFinishLineID;   // +0x28  DWARF :964
};
CGS_STATIC_ASSERT((sizeof(BroadcastModeFinishLinesAction) == 48),
              "X360 PrepareForMode posts action 24 with size 48 (`li r6,0x30` @0x82342F5C)");
CGS_STATIC_ASSERT((offsetof(BroadcastModeFinishLinesAction, mFinishLineID) == 0x28),
              "X360 ProcessInputQueue case 24 reads the finish-line id with `ld r11,0x28(r30)` @0x8223873C");

// X360 action: Array<DriveThruInfo,46>::Append @ 0x8235C8E8 / ::GetLength @ 0x823AC200. Minimal slice:
// the nested DriveThruInfo element record + the fixed-capacity Array<> member that owns it
// (DWARF BrnGameActions.h:1710-1723).
struct SetUpAllDriveThrusAction : public GameAction<E_ACTION_SET_UP_ALL_DRIVE_THRUS>
{
    // DWARF BrnGameActions.h:1714-1718. 24-byte stride (verified vs the X360 element copy: 3 QWORD
    // stores into &maElements[miCount]); CgsID is u64 (8B aligned at 0x08), the trailing enum at 0x10
    // pads the record to 0x18.
    struct DriveThruInfo
    {
        f32                             mfXCoord;     // 0x00  (BrnGameActions.h:1715)
        f32                             mfZCoord;     // 0x04  (BrnGameActions.h:1716)
        CgsID                           mDriveThruId; // 0x08  (BrnGameActions.h:1717)
        BrnTrigger::GenericRegion::Type meType;       // 0x10  (BrnGameActions.h:1718)
    };

    CgsContainers::Array<DriveThruInfo, 46> maDriveThrus;            // 0x00  (DWARF BrnGameActions.h:1723)
};

// The drive-thru records (DWARF BrnGameActions.h:1990..:2196, :1735). ProcessDriveThru 0x8239B6E8 fills the three shop
// records field by field; the paint record keeps the presentation flag last on the X360 (`stb 0x128(r1)`, 0x8239BCE8).
// DWARF BrnGameActions.h:1994..2000. Producer BrnGameModule::BridgeControllerToWorld: AddEvent(.., 97, 0x90) 0x823CDC50, the car's
// entity id at +0x80 (0x823CDC3C) and the two flags at +0x84 / +0x85 (0x823CDC20 / 0x823CDC28).
struct BodyShopDriveThruAction : public GameAction<E_ACTION_BODY_SHOP_DRIVE_THRU>
{
    Matrix44Affine            mTransform;         // +0x00
    Matrix44Affine            mBaseTransform;     // +0x40
    CgsSceneManager::EntityId mCarEntityID;       // +0x80
    bool                      mbDoPresentation;   // +0x84
    bool                      mbEffective;        // +0x85
};
CGS_STATIC_ASSERT((sizeof(BodyShopDriveThruAction) == 144), "action 97 is posted with size 144");

struct PaintShopDriveThruAction : public GameAction<E_ACTION_PAINT_SHOP_DRIVE_THRU>
{
    Matrix44Affine mTransform;         // +0x00
    Matrix44Affine mBaseTransform;     // +0x40
    uint32_t       muColourIndex;      // +0x80
    uint32_t       muPaletteIndex;     // +0x84
    bool           mbDoPresentation;   // +0x88
};
CGS_STATIC_ASSERT((sizeof(PaintShopDriveThruAction) == 144), "action 98 is posted with size 144");

struct GasStationDriveThruAction : public GameAction<E_ACTION_GAS_STATION_DRIVE_THRU>
{
    Matrix44Affine mTransform;         // +0x00
    Matrix44Affine mBaseTransform;     // +0x40
    bool           mbDoPresentation;   // +0x80
};
CGS_STATIC_ASSERT((sizeof(GasStationDriveThruAction) == 144), "action 100 is posted with size 144");

struct ClosedDriveThruAction : public GameAction<E_ACTION_DRIVE_THRU_CLOSED> {};
struct StopDriveThruPresentationAction : public GameAction<E_ACTION_DRIVE_THRU_STOP_PRESENTATION> {};
struct AllDriveThrusDiscoveredAction : public GameAction<E_ACTION_ALL_DRIVE_THRUS_DISCOVERED> {};
struct HUDMessageCantPaintAction : public GameAction<E_ACTION_HUD_MESSAGE_CANT_PAINT> {};
struct HUDMessageMustFixCarAction : public GameAction<E_ACTION_HUD_MESSAGE_MUST_FIX> {};

struct DriveThruDiscoveredAction : public GameAction<E_ACTION_DRIVE_THRU_DISCOVERED>
{
    BrnTrigger::GenericRegion::Type meDriveThruType;                   // +0x00
    int32_t                         miTotalDriveThrusOfType;           // +0x04
    int32_t                         miNumDiscoveredDriveThrusOfType;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(DriveThruDiscoveredAction) == 12), "action 104 is posted with size 12");

struct CloseDriveThruAction : public GameAction<E_ACTION_CLOSE_DRIVE_THRU>
{
    CgsID mDriveThruId;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(CloseDriveThruAction) == 8), "action 46 is posted with size 8");

// X360 0x8231CA38 (SetPosition) / 0x82558580 (GetPosition). Per-player online-round result action:
// a position-indexed table of finishing slots plus a list of mid-round disconnects. DWARF
// BrnGameActions.h:5227 (true owning home). Minimal slice -- only the members the two reconstructed
// bodies touch are declared; Construct is recovered from the inlined ARTIST producer. GameAction<T>
// is an empty tag base, so instance data starts at +0x00 (matches the X360 a1[0] / (a1+8) access:
// maPlayerPosition[8] at +0x00, maDisconnectedPlayers Array<NetworkPlayerID,8> at +0x20 with its count
// word at +0x40 == a1[16]). NetworkPlayerID == s32 (committed BrnNetwork::NetworkPlayerID).
struct OnlineRoundResults : public GameAction<E_ACTION_ONLINE_ROUND_RESULT>
{
    static const s32 KI_POSITION_DISCONNECTED = -1;   // DWARF :5230 (GetPosition's disconnected sentinel)
    static const s32 KI_MAX_PLAYERS           = 8;    // == BrnWorld::KI_MAX_ACTIVE_RACE_CARS

    // Header-inline: PS3 lines :6503 / :6524..:6533. ARTIST expands both in SendModeStopMessages (0x8234C2F0..0x8234C310,
    // 0x8234C368..0x8234C39C) and keeps one SetPosition copy, 0x8231CA38, in the scoring-and-modes unity.
    void Construct()
    {
        for (s32 liPosition = 0; liPosition < KI_MAX_PLAYERS; ++liPosition)
        {
            maPlayerPosition[liPosition] = CgsNetwork::K_INVALID_PLAYER_ID;
        }
        maDisconnectedPlayers.Clear();
    }

    // KI_POSITION_DISCONNECTED files the id under the disconnected players, any other position is its place.
    void SetPosition(BrnNetwork::NetworkPlayerID lNetworkPlayerID, s32 liPosition)
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 6641);

        if (liPosition == KI_POSITION_DISCONNECTED)
        {
            maDisconnectedPlayers.Append(lNetworkPlayerID);
        }
        else
        {
            CGS_ASSERT_AT(liPosition >= 0, "liPosition >= 0", "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 6649);
            CGS_ASSERT_AT(liPosition < KI_MAX_PLAYERS, "liPosition < KI_MAX_PLAYERS", "..\\..\\..\\GameSource\\GameState/BrnGameActions.h", 6650);
            maPlayerPosition[liPosition] = lNetworkPlayerID;
        }
    }
    s32                         GetPosition(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const;           // 0x82558580
    // The winner is the player in first place (the word at +0x00).
    BrnNetwork::NetworkPlayerID GetWinner() const { return maPlayerPosition[0]; }

private:
    BrnNetwork::NetworkPlayerID                        maPlayerPosition[KI_MAX_PLAYERS];   // +0x00 (DWARF :5248)
    CgsContainers::Array<BrnNetwork::NetworkPlayerID, KI_MAX_PLAYERS> maDisconnectedPlayers;              // +0x20 (DWARF :5249)
};

// X360 online end-of-game results (DWARF home BrnGameActions.h:5153,
// : public GameAction<E_ACTION_ONLINE_GAME_RESULT>). Re-homed here from the provisional
// u32 mauWords[65] blob that used to live in BrnGameStateSharedIO.h (kept it there only because
// GameAction<>/EGameActionType weren't visible -- they are here). Defined data spans260 bytes;
// the eight-byte-aligned object occupies264, matching the ARTIST action229 producer.
// Its operator= copies the defined data and leaves only tail padding. LAYOUT IS X360-AUTHORITATIVE (the PS3
// DecFIGS DWARF lists a different/leaner field set past +0x24); the X360 anchors force round-count
// @0x28 and the EGameModeType discriminant @0x34. Methods Clear/Set*/Get*/operator= are defined in
// BrnGameActions.cpp.
struct OnlineGameResults : public GameAction<E_ACTION_ONLINE_GAME_RESULT>
{
    static const s32 KI_MAX_ROUNDS = 10;   // per-round array capacity (Clear loops 10; bounds use miNumberOfRounds)

    void Clear();                                                                          // 0x8230F178
    // The round time is a CgsSystem::Time copied word + float (ARTIST 0x8230F340..58, 0x82580D88..94).
    void SetRaceResults(s32 liRoundIndex, const CgsSystem::Time& lRoundTime, f32 lfRoundDistance);   // 0x8230F220
    void GetRaceResults(s32 liRoundIndex, CgsSystem::Time* lpRoundTime, f32* lpfRoundDistance) const; // 0x82580C60
    void SetStuntResults(s32 liRoundIndex, s32 liScore, s32 liMultiplier);                  // 0x8230F370
    void GetStuntResults(s32 liRoundIndex, s32* lpiScore, s32* lpiMultiplier) const;        // 0x82580DA8

    // ---- DWARF-confirmed scalar header (0x00..0x24, BrnGameActions.h:5157-5167) ----
    CgsID           mCarUsed;                     // +0x00 (8)  DWARF:5157
    CgsSystem::Time mSecondsInEvent;              // +0x08 (8)  DWARF:5159 ({s32 seconds; f32 fraction})
    f32             mfMetersDriven;               // +0x10      DWARF:5160
    s32             miTakedownsFor;               // +0x14      DWARF:5162
    s32             miTakedownsAgainst;           // +0x18      DWARF:5163
    s32             miTraitorousTakedownsFor;     // +0x1C      DWARF:5164
    s32             miTraitorousTakedownsAgainst; // +0x20      DWARF:5165
    s32             miMarkedManTakedownsFor;      // +0x24      DWARF:5167
    // ---- X360-only / behaviour-anchored scalars (PS3 DWARF order diverges past +0x24) ----
    // +0x28..+0x38 are DWARF's five consecutive members h:5177..5181 (ARTIST keeps them; the
    // eight counters DWARF declares between miMarkedManTakedownsFor and miNumberOfRounds are not in
    // this build). mbIsRanked is a bool: Clear `stb` 0x8230F1E0, operator= `lbz/stb` 0x82311C98.
    s32             miNumberOfRounds;             // +0x28  DWARF:5177 (bounds: "... rounds N")
    s32             miNumberOfRoundsPlayed;       // +0x2C  DWARF:5178
    s32             miNumberOfPlayers;            // +0x30  DWARF:5179
    s32             miEventType;                  // +0x34  DWARF:5180 EGameModeType discriminant (Clear -> -1)
    bool            mbIsRanked;                   // +0x38  DWARF:5181
    // ---- Per-round arrays (X360 layout; 10 rounds each) ----
    CgsSystem::Time maRoundTimes[KI_MAX_ROUNDS];            // +0x3C (80) race round time
    f32             mafRoundDistances[KI_MAX_ROUNDS];       // +0x8C (40) race round distance
    s32             maiRoundStuntScores[KI_MAX_ROUNDS];     // +0xB4 (40) stunt score
    s32             maiRoundStuntMultipliers[KI_MAX_ROUNDS];// +0xDC (40) stunt multiplier
};
CGS_STATIC_ASSERT((sizeof(OnlineGameResults) == 264), "ARTIST action229 payload extent");
CGS_STATIC_ASSERT((sizeof(OnlineRoundResults) == 68), "ARTIST action230 payload extent");

// X360 0x8232CEB0 (StuntModeScoring::DealWithStunt reads it). The "a world stunt element was
// performed" action: the 64-bit element key plus a stunt-element discriminant. DWARF home
// BrnGameActions.h:3469 (true owning home). Minimal slice -- exactly the two members the consumer
// reads. DealWithStunt branches on meStuntElementType (JUMP/SMASH/BILLBOARD, asserts >= COUNT is
// "Unknown world stunt type.") and Find/Inserts mId (the 64-bit CgsID stunt-element key) into the
// scorer's mRecentStuntElementSet to de-dupe repeated elements.
//
// ⛔⛔ [gateui] MEMBER ORDER CORRECTED 2026-08-20 -- THE COMMITTED ORDER WAS REVERSED, and the
// justification it cited was a misattribution. The GameAction<T> base is the empty tag, so member
// 1 sits at +0x00. Measured at BOTH ends of the wire:
//   PRODUCER  StuntManager::ProcessStuntElement @0x8239CDB0 builds the 16-byte record on the stack
//             and posts it as action 127 size 16 (@0x8239CE2C..0x8239CE40):
//               0x8239CE18  stw r24, var_78(r1)   ; var_78 == record +0x08  <- the TYPE
//               0x8239CE3C  std r11, var_80(r1)   ; var_80 == record +0x00  <- the 64-bit ID
//             (r24 is loaded from `lwz r24, 0x600(r31)` == meLastStuntElementType; r11 from
//              `lwz r11, 0x2C(r22)`/`0x24(r22)` == the region's group id / own id.)
//   CONSUMER  CrashModeScoring::DealWithShowtimeStunt @0x82320F38 does `ld r8, 0(r29)` at
//             0x82320FA8 -- a 64-bit load of the ID at +0x00.
// The committed header's cited justification ("StuntModeScoring::DealWithStunt @0x8232CEB0 reads
// it") does NOT arbitrate the layout at all: that function is called with SEPARATE (type in r4,
// id in r5) arguments by ScoringSystem::DealWithStunt @0x823384F0, never with an action pointer.
// Every tree consumer reads this struct BY NAME, so the swap is behaviour-preserving for them and
// FIXES the wire for the new producer.
struct WorldStuntAction : public GameAction<E_ACTION_WORLD_STUNT_PERFORMED>
{
    CgsID            mId;                  // +0x00  (X360 `std r11, +0x00` @0x8239CE3C)
    StuntElementType meStuntElementType;   // +0x08  (X360 `stw r24, +0x08` @0x8239CE18)
    // The X360 posts this record with size 16, i.e. the 4-byte type at +0x08 is followed by 4
    // bytes of tail padding -- which the host's natural 8-byte alignment for the leading CgsID
    // reproduces exactly (sizeof == 16 on both).
};

// [gateui] The three sibling stunt-element actions StuntManager::ProcessStuntElement @0x8239CDB0
// posts alongside 127/58. Each layout is asm-exact off the stack record the producer builds:
//
//   action 61 (size 4)  @0x8239D1A0: `HIDWORD(v51) = type` -- the type alone at +0x00.
//   action 59 (size 8)  @0x8239D3D0: `v51 = v8` where v8's HIGH dword is the type and its LOW
//                                    dword is the county -- on big-endian PPC that lands
//                                    type@+0x00, county@+0x04.
//   action 60 (size 4)  @0x8239D430: `HIDWORD(v51) = type` -- the type alone at +0x00.
//
// Homed here so the GameState producer and the BrnGame TranslateGameActionsToGuiEvents consumer
// (cases 59/60 -> GuiEventStuntAreaComplete(219) / GuiEventStuntAllComplete(220)) agree by name.
struct StuntElementBoostAction : public GameAction<E_ACTION_STUNT_ELEMENT_BOOST>
{
    StuntElementType meStuntElementType;   // +0x00
};

struct OnStuntElementCompleteForCountyAction
    : public GameAction<E_ACTION_ON_STUNT_ELEMENT_COMPLETE_FOR_COUNTY>
{
    StuntElementType  meStuntElementType;  // +0x00
    BrnWorld::ECounty meCounty;            // +0x04
};

struct OnStuntElementCompleteByTypeAction
    : public GameAction<E_ACTION_ON_STUNT_ELEMENT_COMPLETE_BY_TYPE>
{
    StuntElementType meStuntElementType;   // +0x00
};

// X360 0x82321530 (StuntModeScoring::DealWithPowerPark reads it). The power-park-scored result
// action: the park outcome enum plus the overall rating fed into the score multiplier. DWARF home
// BrnGameActions.h:3495 (true owning home). Minimal slice -- exactly the two members the consumer
// reads (meOutcome at +0x00 tested == E_PPO_SUCCESS, miOverallRating at +0x04 multiplied into the
// awarded score). meOutcome's enum type (BrnWorld::EPowerParkOutcome) comes from its DWARF home,
// BrnPowerParkingManager.h (included at the top of this file).
struct PowerParkResultAction : public GameAction<E_ACTION_POWER_PARK_RESULT>
{
    BrnWorld::EPowerParkOutcome meOutcome;        // +0x00  (DWARF BrnGameActions.h:3497)
    s32                         miOverallRating;  // +0x04  (DWARF BrnGameActions.h:3498)
};

// =============================================================================================
// THE SHOWTIME GAME-ACTION RECORDS (showtime-score wave 2026-08-29).
//
// Each is transcribed from BOTH ends of its wire: the producer's stack build (the store map is
// quoted per record) and the reader in BrnGameModule::TranslateShowtimeActionToGuiEvent
// @0x823E1988, which is the only consumer of all six. Where the producer writes a slot the
// translator never reads, the slot is still carved -- named where the producer names it, padded
// and said so where it does not -- so nothing silently shifts a later member.
// =============================================================================================

// Action 128, 8 bytes. Producer: GameStateModule::ProcessGameEvents case 118 @0x823A16D0:
//     addi r3, r31, 0x1DF0 ; bl CrashModeScoring::DealWithHitOverheadSign
//     lbz  r11, 0(r25)         ; the game event's own leading byte
//     li   r11, 0x2710         ; 10000 == KI_SCORE_BONUS_PER_OVERHEAD_SIGN
//     stw  r11, rec+0x00       ; miPointsAwarded
//     stb  <the lbz>, rec+0x04
// The whole case is itself mode-gated 2/16 at 0x823A16A0, i.e. overhead signs only score in
// showtime. The translator reads +0x00 only, into GuiHUDMessageSignSmashed::miPointsAwarded.
struct OverheadSignHitAction : public GameAction<E_ACTION_OVERHEAD_SIGN_HIT>
{
    s32 miPointsAwarded;    // +0x00  (the console stores the literal 10000 here)
    u8  mu8SignFlags;       // +0x04  FLAG name: copied byte-for-byte from the game event's
                            //        leading byte; no consumer in the image reads it, so the
                            //        name describes the wire, not a recovered semantic.
    u8  maPad5[3];          // +0x05..+0x07 -- never written; posted size is 8.
};

// =============================================================================================
// ⭐⭐⭐ [boost-ticker wave 2026-09-14] THE BOOST-TICKER ACTION RECORDS.
//
// Each is the byte image GameStateModule::ProcessGameEvents @0x823A0A18 builds on its stack and
// hands to AddEvent, and each is read back word-for-word by
// TranslateGameActionsToGuiEvents @0x823E9CE0. Member names/types are the DecFIGS DWARF's
// (BrnGameActions.h :2336/:2351/:2365/:2379/:2394/:2408/:2075/:2088); the WIDTHS are the
// console's posted sizes. Every one of these records is a straight copy of its world event's
// payload -- the game-state layer adds nothing but the id change and (for in-air/oncoming) a
// session-maximum latch it keeps for itself.
// =============================================================================================

// Action 171, 8 bytes. ProcessGameEvents case 64 @0x823A...: `v465[0] = *event; v465[1] =
// event[1]; AddEvent(q, v465, 171, 8)` -- a verbatim copy of the world's NearMissScoredEvent.
// Translator case 171 copies both words into GuiNearMissEvent (id 384, size 8).
struct NearMissAction : public GameAction<E_ACTION_NEAR_MISS>
{
    s32 miCount;         // +0x00 (:2338)
    s32 meNearMissType;  // +0x04 (:2339, BrnWorld::ENearMissType; s32 storage -- the same
                         //        decoupling BrnGameEvents.h's NearMissEvent uses, so this
                         //        header does not pull in the World near-miss header)
};

// Action 172, 4 bytes. ProcessGameEvents case 67: `v389 = *event; AddEvent(q, &v389, 172, 4)`
// (and then ModeManager::ProcessEvent(67) on the SAME event, which is the challenge/skill feed).
// Translator case 172 -> GuiDriftingEvent (id 385, size 4).
struct DriftingAction : public GameAction<E_ACTION_DRIFTING>
{
    f32 mfDistance;   // +0x00 (:2353)
};

// Action 173, 4 bytes. ProcessGameEvents case 68. Translator case 173 -> GuiSpinningEvent
// (id 386, size 4). BoostMessageManager::RecvEvent asserts the angle is >= 0.
struct SpinningAction : public GameAction<E_ACTION_SPINNING>
{
    f32 mfSpinAngle;   // +0x00 (:2367)
};

// Action 174, 8 bytes. ProcessGameEvents case 69 asserts the event pointer
// (BrnGameStateModule.cpp:2878), copies both words, and ALSO keeps the running maximum of
// mfCurrentJumpAirTime in the module. Translator case 174 -> GuiInAirEvent (id 387, size 8).
struct InAirAction : public GameAction<E_ACTION_IN_AIR>
{
    f32 mfCumulativeAirTime;    // +0x00 (:2381)
    f32 mfCurrentJumpAirTime;   // +0x04 (:2382)
};

// Action 175, 4 bytes. ProcessGameEvents case 70 copies the distance, keeps the session maximum,
// then runs ModeManager::ProcessEvent(70). Translator case 175 -> GuiOncomingEvent (id 388,
// size 4) -- the "ONCOMING 800m" counter the boost ticker draws.
struct OncomingAction : public GameAction<E_ACTION_ONCOMING>
{
    f32 mfDistance;   // +0x00 (:2396)
};

// Action 176, 8 bytes. ProcessGameEvents case 72 copies BOTH words; the translator's case 176
// forwards only word 0 (`v381 = *v7`), because GuiTailgatingEvent is 4 bytes.
struct TailgatingAction : public GameAction<E_ACTION_TAILGATING>
{
    f32                   mfDistance;           // +0x00 (:2410)
    ::EActiveRaceCarIndex meTailgatedCarIndex;  // +0x04 (:2411)
};

// Action 107, 2 bytes. ProcessGameEvents case 73 asserts the event
// (BrnGameStateModule.cpp:2807), copies the u16 and raises the module's own "a check happened"
// byte. The consumer is NOT the GUI translator: it is
// RaceCarEntityModule::HandleGameActions @0x8230BE08 case 107, which calls the boost strategy's
// vtable slot 12 (OnTrafficCheck, +0x30) and then NearMissData<4,8>::AddChecked with this index
// so the checked vehicle cannot also score a near miss.
struct TrafficCheckingAction : public GameAction<E_ACTION_ON_TRAFFIC_CHECKING>
{
    u16 muVehicleIndex;   // +0x00 (:2077)
};

// Action 108, 4 bytes. ProcessGameEvents case 74 asserts the event
// (BrnGameStateModule.cpp:4083) and forwards TrafficCheckManager's running chain count.
// Translator case 108 -> GuiTrafficCheckEvent (id 383, size 4).
struct TrafficCheckingChainAction : public GameAction<E_ACTION_ON_TRAFFIC_CHECKING_CHAIN>
{
    s32 miChainSize;   // +0x00 (:2090)
};

// Action 140, 36 bytes -- THE SHOWTIME PER-CAR SCORE RECORD. Producer:
// GameStateModule::UpdateShowtimeMode @0x82380FD8..0x82381050. The five out-pointers below are
// literally the last five parameters of the CrashModeScoring::DealWithScoreForVehicleClass call
// two instructions earlier (r7/r8/r9/r10 + the stack slot), so the names are that function's
// own parameter names, not invented ones:
//     r7  = rec+0x04  lpiVehicleTypeCrashed
//     r8  = rec+0x0C  lpiVehicleBaseScore
//     r9  = rec+0x10  lpeVehicleScoreCategory
//     r10 = rec+0x14  lpiScoreMultiplierEarned
//     sp  = rec+0x1C  lpiComboBonusEarned
// and the four slots the producer fills itself:
//     rec+0x00  lwz r9, 4(trafficInfo)          the vehicle class
//     rec+0x08  *(gsm+0x20D8..0x20E4) summed    == maiNumCarsCrashed[0]+[1]+[2]+[3]
//                                               (gsm+0x1DF0 is the scorer, so 0x20D8-0x1DF0
//                                                == +0x2E8 == maiNumCarsCrashed[0])
//     rec+0x18  lwz r9, 0x20D4(gsm)             == scorer +0x2E4 miScoreMultiplier
//     rec+0x20  sth r8, ...  (u16)              the traffic entity index
struct VehicleHitAction : public GameAction<E_ACTION_VEHICLE_HIT>
{
    BrnTraffic::VehicleClass         meVehicleClass;            // +0x00
    s32                              miVehicleTypeCrashed;      // +0x04
    s32                              miTotalVehiclesCrashed;    // +0x08 (the summed per-class tally)
    s32                              miVehicleBaseScore;        // +0x0C
    BrnTraffic::VehicleScoreCategory meVehicleScoreCategory;    // +0x10
    s32                              miScoreMultiplierEarned;   // +0x14
    s32                              miTotalScoreMultiplier;    // +0x18
    s32                              miComboBonusEarned;        // +0x1C
    u16                              muTrafficEntityIndex;      // +0x20
    u16                              mu16Pad22;                 // +0x22 -- never written; size 36.
};
// [FX-SHOWTIME2 2026-09-24] The producer landed (UpdateShowtimeMode, GameStateModule_Showtime.cpp);
// the record is pinned to the console's stores, which also match the DWARF member ORDER
// (BrnGameActions.h:3373-3381: meVehicleClass, miVehicleClassTotalHit, miAllVehiclesTotalHit,
// miVehicleBaseScore, meVehicleScoreCategory, miScoreMultiplierEarned, miMultiplierTotal,
// miChainBonusEarned, muVehicleIndex -- the names above are this tree's for the same nine slots).
// Posted with `li r6, 0x24` @0x82381044.
CGS_STATIC_ASSERT((sizeof(VehicleHitAction) == 36),                            "action 140 wire size (li r6, 0x24)");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, meVehicleClass)          == 0x00), "rec+0x00  stw var_70");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miVehicleTypeCrashed)    == 0x04), "rec+0x04  r7 out");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miTotalVehiclesCrashed)  == 0x08), "rec+0x08  stw var_68");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miVehicleBaseScore)      == 0x0C), "rec+0x0C  r8 out");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, meVehicleScoreCategory)  == 0x10), "rec+0x10  r9 out");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miScoreMultiplierEarned) == 0x14), "rec+0x14  r10 out");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miTotalScoreMultiplier)  == 0x18), "rec+0x18  stw var_58");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, miComboBonusEarned)      == 0x1C), "rec+0x1C  stack out");
CGS_STATIC_ASSERT((offsetof(VehicleHitAction, muTrafficEntityIndex)    == 0x20), "rec+0x20  sth var_50");

// Action 116, 2 bytes -- THE SHOWTIME TRAFFIC-TYPE REQUEST (DWARF BrnGameActions.h:2322-2324).
// [FX-SHOWTIME2 2026-09-24] Producer GameStateModule::UpdateShowtimeMode @0x823810E8..0x82381110:
// `bl Stack<u16,8>::Peek ; lhz r11, 0(r3) ; sth r11, var_80 ; li r6, 2 ; li r5, 0x74 ; AddEvent`.
// Consumer PhysicsModule::HandleGameActions case 116 (@0x825A7844), which AddEvents the u16 onto
// VehicleManagerOutputInterface::mTrafficTypeRequestQueue for TrafficEntityModule::
// ProcessTrafficTypeRequests @0x8272B880 to answer.
struct TrafficTypeRequestAction : public GameAction<E_ACTION_TRAFFIC_TYPE_REQUEST>
{
    u16 muTrafficVehicleIndex;   // +0x00 (:2324)
};
CGS_STATIC_ASSERT((sizeof(TrafficTypeRequestAction) == 2), "action 116 wire size (li r6, 2)");

// Action 138, 4 bytes -- the showtime-behaviour toggle broadcast (DWARF BrnGameActions.h:3346-3348).
// [FX-SHOWTIME2 2026-09-24] Producer UpdateShowtimeMode @0x82380F28..0x82380F74: the new
// `(behaviour + 1) % 3` is stored to the record (`stw r10, var_80`) and to the module, then
// `li r6, 4 ; li r5, 0x8A ; AddEvent`. Consumer PhysicsModule::HandleGameActions case 138
// (@0x825A7868) -> VehicleManager::SetShowtimeBehaviour, which asserts `< 3`.
struct ToggleShowtimeBehaviourAction : public GameAction<E_ACTION_TOGGLE_SHOWTIME_BEHAVIOUR>
{
    EShowtimeBehaviour meShowtimeBehaviour;   // +0x00 (:3348)
};
CGS_STATIC_ASSERT((sizeof(ToggleShowtimeBehaviourAction) == 4), "action 138 wire size (li r6, 4)");

// Action 142, 12 bytes -- THE SHOWTIME SCORE UPDATE. Producer: ProcessGameEvents case 49
// @0x823A43C0 (and again from UpdateRoadRulesManager with the same id/size):
//     lwz r4, 0(event)                       -> rec+0x00
//     bl GameStateModule::GetActiveRaceCarIndex ; stw r3 -> rec+0x04
//     lwz r11, 4(event)                      -> rec+0x08
// The record is field-for-field the GUI twin BrnGui::GuiShowtimeScoreUpdate (id 396, DWARF
// BrnGuiEventTypeDefs.h:6378-6380), which is where these three names come from; the translator
// copies all three words straight across.
struct ShowtimeUpdateAction : public GameAction<E_ACTION_SHOWTIME_UPDATE>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;       // +0x00
    ::EActiveRaceCarIndex       meActiveRaceCarIndex;   // +0x04
    s32                         miShowtimeScore;        // +0x08
};

// ---- the records ProcessGameEvents' group-5 arms (and the Burning Home Run runner switch) post.
//      The empty ones go out as one byte the producer never writes.
typedef GameAction<E_ACTION_STOP_MODE_SPLASH> StopModeSplashAction;   // case 22, size 1

// DWARF BrnGameActions.h:840: the bare tag ModeManager::SetupGameMode posts (X360 id 22, size 1,
// the payload byte never written: 0x8234B4B4 / 0x8234B868).
typedef GameAction<E_ACTION_CHECK_FOR_LOADING_SCREEN> CheckForLoadingScreenAction;

// DWARF BrnGameActions.h:3047: an empty action. ProgressionManager::PreWorldUpdate (DWARF
// BrnProgressionManager.cpp:374) posts it with size 1 and no store to the record (ARTIST
// 0x823A5250..0x823A5260).
struct AllRivalsShutDownAction : public GameAction<E_ACTION_ALL_RIVALS_SHUTDOWN> {};
CGS_STATIC_ASSERT((sizeof(AllRivalsShutDownAction) == 1), "action 210 is posted with size 1");

// Ask the GUI for an autosave; the forced flag bypasses the autosave throttle.
struct RequestAutoSaveAction : public GameAction<E_ACTION_REQUEST_AUTOSAVE>
{
    RequestAutoSaveAction() : mbForceAutosave(false) {}   // DWARF h:5652
    bool mbForceAutosave;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RequestAutoSaveAction) == 1), "action 55 is posted with size 1");

// DWARF BrnGameActions.h:1288: `struct SetTrafficScaleBasedOnRankAction : public GameAction<E_ACTION_SET_TRAFFIC_SCALE_BASED_ON_RANK>`
// with one member, `float32_t mfTrafficScale` (:1290). ARTIST posts it as id 28 / size 4 (OnEventFinishUpdateProfile 0x823A0608..0x823A061C).
struct SetTrafficScaleBasedOnRankAction : public GameAction<E_ACTION_SET_TRAFFIC_SCALE_BASED_ON_RANK>
{
    f32 mfTrafficScale;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(SetTrafficScaleBasedOnRankAction) == 4), "action 28 is posted with size 4");

// An invite arrived while a mode is running (or the user has to change): ask the player first.
struct PromptDoInviteAction : public GameAction<E_ACTION_PROMPT_DO_INVITE> {};
CGS_STATIC_ASSERT((sizeof(PromptDoInviteAction) == 1), "action 91 is posted with size 1");

struct UpdatePrepareForInviteAction : public GameAction<E_ACTION_UPDATE_PREPARE_FOR_INVITE> {};
CGS_STATIC_ASSERT((sizeof(UpdatePrepareForInviteAction) == 1), "action 93 is posted with size 1");

// A module is ready for the invite. The value is EModulePreparedForInvite (0 game state, 1 network),
// held as the word the invite manager reads.
struct PreparedForInviteAction : public GameAction<E_ACTION_PREPARED_FOR_INVITE>
{
    s32 meModulePreparedForInvite;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(PreparedForInviteAction) == 4), "action 94 is posted with size 4");

struct InviteCompleteAction : public GameAction<E_ACTION_INVITE_COMPLETE>
{
    bool mbSuccess;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(InviteCompleteAction) == 1), "action 96 is posted with size 1");

// Set a car's boost. mxFlags says which of the three values apply. The console record carries
// mfBoostAmount at +0x08 and the infinite-boost byte last; the stores of
// OnlineBurningHomeRunMode::SwitchBurningHomeRunRunner pin all five.
struct SetBoostAction : public GameAction<E_ACTION_SET_BOOST>
{
    static const s32 KX_SET_INFINITE_BOOST_FLAG = 1;
    static const s32 KX_SET_BOOST_AMOUNT        = 2;
    static const s32 KX_SET_BOOST_SEGMENTS      = 4;

    ::EActiveRaceCarIndex meRaceCarIndex;    // +0x00
    s32                   mxFlags;           // +0x04
    f32                   mfBoostAmount;     // +0x08
    s32                   miBoostSegments;   // +0x0C
    bool                  mbInfiniteBoost;   // +0x10
};
CGS_STATIC_ASSERT((sizeof(SetBoostAction) == 20), "action 170 is posted with size 20");
CGS_STATIC_ASSERT((offsetof(SetBoostAction, mbInfiniteBoost) == 0x10), "infinite-boost byte at +0x10");

// Action 144 (JustBouncedAction) is NOT re-declared here: it already had a home further up in
// this file -- the CrashPlayManager::OnBounce slice -- and that record was GROWN in place with
// this wave's producer store map instead of being forked. See its banner for the two-consumer
// corroboration of mbOnCar at +0x21.

// "A stunt element has been completed" action. DWARF home BrnGameActions.h:3837 (true owning home);
// modelled here per the DWARF SHAPE -- the five named members the PS3 DecFIGS DWARF lists. The
// GameAction<T> base is the empty tag, so mID is at +0x00.
//
// 56 -- StuntManager::UpdateJumps (0x8239D6F0, 24 bytes). DWARF h:3806.
struct OnJumpStartAction : public GameAction<E_ACTION_ON_JUMP_START>
{
    CgsID                                      mID;                // +0x00
    BrnTrigger::GenericRegion::StuntCameraType meStuntCameraType;  // +0x08
    s32                                        miCameraShot;       // +0x0C
    bool                                       mbFirstTimeJumped;  // +0x10
};

// 57 -- StuntManager::UpdateJumps (0x8239D754, 8 bytes). DWARF h:3824.
struct ShowJumpNameAction : public GameAction<E_ACTION_SHOW_JUMP_NAME>
{
    CgsID mJumpID;                                                 // +0x00
};

// The convoy record that StuntModeScoring::DealWithInProgressStunt walks is event 120's InProgressStuntEvent (BrnGameEvents.h).
struct OnStuntElementCompleteAction : public GameAction<E_ACTION_ON_STUNT_ELEMENT_COMPLETE>
{
    CgsID            mID;                  // +0x00  (DWARF BrnGameActions.h:3839)
    StuntElementType meStuntElementType;   // +0x08  (DWARF BrnGameActions.h:3840)
    s32              miCurrentCount;        // +0x0C  (DWARF BrnGameActions.h:3841)
    s32              miTotalCount;          // +0x10  (DWARF BrnGameActions.h:3842)
    EGameModeType    meCurrentGameMode;     // +0x14  (DWARF BrnGameActions.h:3843; EGameModeType is
                                            //        nested in this GameStateModuleIO namespace)
};

// X360 BrnNetwork::StandingsManager::HandlePlayerFinishedMode (0x82550BB8) reads it; the per-player
// "this player has finished the mode/round" action. DWARF home BrnGameActions.h:1347 (the true owning
// home for the FULL member set + methods; only the SHAPE is modelled here so the StandingsManager TU
// can name the fields it dereferences). The GameAction<T> base is the empty tag, so mFinishTime is at
// +0x00, matching the X360 access pattern (HandlePlayerFinishedMode reads a3+0/+4 == mFinishTime,
// a3+20 == meEliminatorIndex, a3+32 == mfDistanceFromFinish, a3+40 == miEliminations,
// a3+45 == mbTimedOut, a3+46 == mbWonRound). Member order/offsets follow the DWARF source list
// (mFinishTime@0, mFastestLapTime@8, meFinishedGameModeType@16, meEliminatorIndex@20,
// meBeatenRivalIndex@24, miNumberOfTakedowns@28, mfDistanceFromFinish@32, miFinishPosition@36,
// miEliminations@40, mbIsOnlineGameMode@44, mbTimedOut@45), all of which the X360 asm corroborates.
//
// X360-ATTESTED, DWARF-OMITTED member: the binary reads a SEVENTH-from-end byte at +0x2E (a3+46)
// immediately after mbTimedOut and copies it into the per-player StandingsData "won round" byte and
// forwards it to PlayerFinishedRoundMessage::PrepareForSend's last argument. The PS3 DecFIGS DWARF
// models this action with mbTimedOut as its last bool and omits the +46 byte; the X360 build clearly
// carries it. Named mbWonRound here (FLAGGED -- the same round-outcome companion bool seen on
// BrnNetwork::PlayerFinishedRoundMessage; source name not independently attested).
struct FinishedModeAction : public GameAction<E_ACTION_FINISHED_MODE>
{
    CgsSystem::Time     mFinishTime;             // +0x00 (8)  DWARF BrnGameActions.h:1348
    CgsSystem::Time     mFastestLapTime;         // +0x08 (8)  DWARF BrnGameActions.h:1349
    EGameModeType       meFinishedGameModeType;  // +0x10      DWARF BrnGameActions.h:1351
    EActiveRaceCarIndex meEliminatorIndex;       // +0x14      DWARF BrnGameActions.h:1352 (a3+20)
    EGlobalRaceCarIndex meBeatenRivalIndex;      // +0x18      DWARF BrnGameActions.h:1353
    s32                 miNumberOfTakedowns;     // +0x1C      DWARF BrnGameActions.h:1355
    f32                 mfDistanceFromFinish;    // +0x20      DWARF BrnGameActions.h:1356 (a3+32)
    s32                 miFinishPosition;        // +0x24      DWARF BrnGameActions.h:1357
    s32                 miEliminations;          // +0x28      DWARF BrnGameActions.h:1358 (a3+40)
    bool                mbIsOnlineGameMode;      // +0x2C      DWARF BrnGameActions.h:1360
    bool                mbTimedOut;              // +0x2D      DWARF BrnGameActions.h:1361 (a3+45)
    bool                mbWonRound;              // +0x2E      X360-attested, DWARF-omitted (FLAGGED name) (a3+46)
};

CGS_STATIC_ASSERT((sizeof(OnStuntElementCompleteAction) == 24), "action 58 is posted with size 24 (0x8239D384)");

// ===== Freeburn-challenge actions (ChallengeManager keystone) =====

// DWARF BrnGameActions.h:5543 (member set + order). X360 size attested: ChallengeManager::
// WriteDataToOutput posts it with AddEvent(..., 155, 0x94) and 4+4+4+64+8+64 == 0x94 exactly.
// [2][8] == [action][player] (note the transposed order vs the manager's [player][action] grids).
struct FreeburnChallengeUpdateAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_UPDATE>
{
    f32 mfTimeLeftInChallenge;                            // 0x00 (:5546)
    s32 miCurrentActionIndex;                             // 0x04 (:5547)
    s32 miNumTargetsUsed;                                 // 0x08 (:5549)
    f32 maafIndividualTargetContributions[2][8];          // 0x0C (:5550)
    s32 maiOverallTargetRemaining[2];                     // 0x4C (:5551)
    EFreeburnChallengeSuccess maaeCompleted[2][8];        // 0x54 (:5552)
}; // sizeof == 0x94

// DWARF BrnGameActions.h:5590. X360 size attested: UpdateActionSuccess posts AddEvent(..., 158, 0x10).
struct FburnChallengeSuccessUpdateAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_SUCCESS_UPDATE>
{
    // DWARF also spells the LastSecondChallengeSuccess typedef at :3142 inside this struct;
    // the owning definition is BrnGameStateSharedIO.h:313 (FastBitArray<60>).
    LastSecondChallengeSuccess mChallengeSuccessUpdate; // 0x00 (:5592, FastBitArray<60>)
    s32 miActionIndex;                                  // 0x08 (:5593)
}; // sizeof == 0x10

// DWARF BrnGameActions.h:5604. X360 size attested: UpdateChallenge posts AddEvent(..., 159, 0xC).
struct FburnChallengeSuccessAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_SUCCESS>
{
    f32  mafActionScores[2];          // 0x00 (:5606)
    bool mabSuccessfulActions[2];     // 0x08 (:5607)
    bool mabAccumulationThisFrame[2]; // 0x0A (:5608)
}; // sizeof == 0xC

// The plain freeburn-challenge lifecycle action (id 153). DWARF BrnGameActions.h:5514 (member
// set + order). X360 size attested: SEVEN ChallengeManager sites post it with
// AddEvent(..., 153, 0x20) -- BeginChallenge 0x823505B8, TriggerFreeburnChallenge 0x82346DA0,
// EndChallenge 0x8234DE30, UpdateResults 0x82345FD0, UpdateArbitration 0x82351AF8,
// UpdateArbitrationSuccess 0x82350340, UpdateChallenge 0x82347190 -- and every field store below
// is offset-attested at those sites (CgsID @0x00, s32 @0x08/0x0C/0x10/0x14/0x18, byte @0x1C/0x1D,
// 2B tail pad -> 0x20).
// meEventType is BrnNetwork::BrnNetworkModuleIO::EChallengeEventType (DWARF :5517) stored as s32
// (same 4B storage; the StartNetworkGameEvent::meBoostType precedent -- including the heavy
// BrnNetworkModuleIO.h here is not warranted). X360-DRIFT WARNING on its VALUES: the begin(0)/
// trigger(1)/action-success(2)/reset(3) posts match the committed PS3-DWARF enumerators 1:1, but
// EndChallenge stores 5 and UpdateResults stores 6 where the PS3 enum spells ENDED=4/
// RESULTS_FINISHED=5 -- the X360 enum carries one extra (unattested) enumerator before ENDED.
// Store the raw attested value with a drift comment; do NOT "fix" 5/6 back to the PS3 names.
struct FreeburnChallengeAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE>
{
    CgsID mChallengeID;                  // 0x00 (:5516)
    s32   meEventType;                   // 0x08 (:5517, BrnNetworkModuleIO::EChallengeEventType; s32 storage)
    EChallengeStatus meChallengeStatus;  // 0x0C (:5518, BrnGameState::EChallengeStatus)
    s32   miActionIndex;                 // 0x10 (:5519)
    s32   miNumChallengesComplete;       // 0x14 (:5520; -1 == "not supplied" at most sites)
    s32   miTotalNumChallenges;          // 0x18 (:5521; -1 == "not supplied" at most sites)
    bool  mbIsHost;                      // 0x1C (:5522)
    bool  mbAbortingToStartNewChallenge; // 0x1D (:5523)

    void Construct() { mChallengeID = 0; }   // PS3 line table h:5751, expanded in ChallengeManager::UpdateChallenge
}; // sizeof == 0x20

// The empty end-not-active notification action (id 154). DWARF BrnGameActions.h:5531 (an EMPTY
// struct -- no members). X360 size attested: CancelFreeburnChallenge / RemoteEndChallenge /
// UpdateArbitrationSuccess post AddEvent(..., 154, 1) from an uninitialised stack byte.
// (The already-committed partfiles post the bare GameAction<E_ACTION_FREEBURN_CHALLENGE_END_
// NOT_ACTIVE> tag, which is layout-identical; prefer this named struct in new bodies.)
struct FburnChallengeEndNotActiveAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_END_NOT_ACTIVE>
{
}; // sizeof == 1 (empty)

// One player's freeburn-challenge completion-status action (id 156). DWARF BrnGameActions.h:5563.
// X360 size attested: NetworkPlayerFinalised 0x82347E88 posts AddEvent(..., 156, 0x108) after
// memcpy'ing the manager's 256-byte local completion bit store to +0x00 and stamping the player
// id at +0x100 (stw sp+0x180). NOTE the field ORDER differs from CompletedFburnChallengesData
// (the EventQueue element, id first) -- here the bit store leads.
struct FburnChallengeStatusAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_COMPLETION_STATUS>
{
    CompletedFburnChallengesData::CompletedFburnChallenges mCompletedChallenges; // 0x000 (:5565, FastBitArray<2000> == 256B)
    BrnNetwork::NetworkPlayerID                            mPlayerID;            // 0x100 (:5566)
}; // sizeof == 0x108 (4B tail pad)

// The "every player" freeburn completion-status action (id 157). DWARF BrnGameActions.h:5577
// (one member, :5579). X360 size attested: OutputFreeburnChallengeEveryPlayerStatusEvent
// 0x82348080 posts it with AddEvent(..., 157, 0x838) (`li r6,0x838; li r5,0x9D` @0x82348104).
struct FburnChallengeEveryPlayerStatusAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_EVERY_PLAYER_COMPLETION_STATUS>
{
    FburnChallengeEveryPlayerStatusData mStatus; // 0x000 (:5579)
}; // sizeof == 0x838
CGS_STATIC_ASSERT((sizeof(FburnChallengeEveryPlayerStatusAction) == 0x838), "FburnChallengeEveryPlayerStatusAction must be 0x838 bytes (AddEvent size)");

// The "show the challenge selector" GUI action (id 160). DWARF BrnGameActions.h:5619.
// X360 size attested: NetworkPlayerRemoved 0x8234E420 (posts it ZEROED -- std r0 -> mChallengeID
// == 0), Disconnected-family and UpdateArbitration / UpdateArbitrationSuccess post
// AddEvent(..., 160, 8).
struct FburnChallengeShowSelectorAction : public GameAction<E_ACTION_FREEBURN_CHALLENGE_SHOW_SELECTOR>
{
    CgsID mChallengeID;   // 0x00 (:5621)
}; // sizeof == 8

// The "this is the currently active freeburn challenge + its participants" action (id 161).
// DWARF BrnGameActions.h:5632 (member SET; see drift note). X360 size + layout attested:
// NetworkPlayerFinalised 0x82347E88 builds it on the stack (sp+0x50) and posts
// AddEvent(..., 161, 0x30): CgsID @0x00 (std, mpCurrentChallenge id), the ARCI slots filled from
// +0x08 (stwx r30, 4*count + sp+0x58), the destination player id @0x24 (stw sp+0x74) and the
// participant count @0x28 (stw sp+0x78).
// X360-vs-DWARF MEMBER-ORDER DRIFT: the PS3 DWARF lists maePlayersInChallengeARCI FIRST (id at
// +0x20) -- the X360 build stores the id at +0x00 and the ARCI block at +0x08. Member names are
// the DWARF's; the ORDER below is X360-authoritative. (The matching *event* consumed by
// ProcessEvent case 173 KEEPS the PS3 order -- see ActiveFburnChallengeEvent in BrnGameEvents.h.)
struct ActiveFburnChallengeAction : public GameAction<E_ACTION_ACTIVE_FREEBURN_CHALLENGE>
{
    // == the count the NetworkPlayerFinalised bound assert spells:
    // "lActiveChallengeAction.miNumPlayersInChallenge < KI_MAX_NETWORK_PLAYERS"
    static const s32 KI_MAX_NETWORK_PLAYERS = 7;

    CgsID                       mChallengeID;                // 0x00 (:5635; X360 FIRST -- drift)
    EActiveRaceCarIndex         maePlayersInChallengeARCI[KI_MAX_NETWORK_PLAYERS]; // 0x08..0x23 (:5634)
    BrnNetwork::NetworkPlayerID mPlayerToSendToID;           // 0x24 (:5636)
    s32                         miNumPlayersInChallenge;     // 0x28 (:5637)
}; // sizeof == 0x30 (4B tail pad)

// Pin the X360-attested offsets of the freeburn action family (all pointer-free -> absolute on
// the x64 gate too). GameAction<T> is the empty tag base, so struct base == action base.
CGS_STATIC_ASSERT((sizeof(FreeburnChallengeAction) == 0x20), "FreeburnChallengeAction must be 0x20 bytes (AddEvent size)");
CGS_STATIC_ASSERT((offsetof(FreeburnChallengeAction, meEventType) == 0x08), "FreeburnChallengeAction::meEventType at +0x08");
CGS_STATIC_ASSERT((sizeof(FburnChallengeStatusAction) == 0x108), "FburnChallengeStatusAction must be 0x108 bytes (AddEvent size)");
CGS_STATIC_ASSERT((offsetof(FburnChallengeStatusAction, mPlayerID) == 0x100), "FburnChallengeStatusAction::mPlayerID at +0x100");
CGS_STATIC_ASSERT((sizeof(FburnChallengeShowSelectorAction) == 8), "FburnChallengeShowSelectorAction must be 8 bytes (AddEvent size)");
CGS_STATIC_ASSERT((sizeof(ActiveFburnChallengeAction) == 0x30), "ActiveFburnChallengeAction must be 0x30 bytes (AddEvent size)");
CGS_STATIC_ASSERT((offsetof(ActiveFburnChallengeAction, maePlayersInChallengeARCI) == 0x08), "ActiveFburnChallengeAction ARCI block at +0x08");
CGS_STATIC_ASSERT((offsetof(ActiveFburnChallengeAction, mPlayerToSendToID) == 0x24), "ActiveFburnChallengeAction::mPlayerToSendToID at +0x24");
CGS_STATIC_ASSERT((offsetof(ActiveFburnChallengeAction, miNumPlayersInChallenge) == 0x28), "ActiveFburnChallengeAction::miNumPlayersInChallenge at +0x28");

// ===== Road-rules batch query (StreetManager keystone, wave B) =====
// ADDITIVE GROW. DWARF BrnGameActions.h:2833 (members :4808..:4814); the member ORDER
// below is X360-authoritative from StreetManager::FillInRoadRulesQuery @ 0x823365A8,
// which stores miNumRoads at +512 (right after the ids) and the four bool arrays at
// +516/+580/+644/+708 with the owns-all flag at +772 -- the PS3 DWARF lists miNumRoads
// after the bool arrays; the X360 build places it before them.
// The two "beaten" pairs are indexed by BrnStreetData::ScoreType (0 == TIME, 1 == CRASH).
struct RoadRulesBatchQueryAction : public GameAction<E_ACTION_ROAD_RULES_BATCH_QUERY>
{
    ::CgsID maRoadIds[64];                 // +0    (:4808) one CgsID per road
    s32     miNumRoads;                    // +512  (:4813) asserted <= KI_MAX_CHALLENGES
    bool    mabPlayerBeatenParTime[64];    // +516  (:4809) HasPlayerBeatenParScore(i, TIME)  == BEATEN
    bool    mabPlayerBeatenParCrash[64];   // +580  (:4810) HasPlayerBeatenParScore(i, CRASH) == BEATEN
    bool    mabPlayerBestOnlineTime[64];   // +644  (:4811) HasPlayerBeatenFriendScore(i, TIME)  == BEATEN
    bool    mabPlayerBestOnlineCrash[64];  // +708  (:4812) HasPlayerBeatenFriendScore(i, CRASH) == BEATEN
    bool    mbPlayerOwnsAllRoadsOffline;   // +772  (:4814) ProgressionManager complete-roads tally >= 64
};
// WIRE-FORMAT PIN (added with the 262 -> 275 value correction, 2026-08-26). The record is
// pointer-free, so the X360 offsets are absolute on the x64 gate too, and the console hands
// AddEvent the literal `li r6, 0x308` == 776 at 0x823A4974 -- immediately after
// StreetManager::FillInRoadRulesQuery filled this very buffer. Nothing was checking that the host
// layout still matched that size.
CGS_STATIC_ASSERT((sizeof(RoadRulesBatchQueryAction) == 776),
              "X360 ProcessGameEvents posts action 275 with size 0x308 (776)");
CGS_STATIC_ASSERT((offsetof(RoadRulesBatchQueryAction, miNumRoads) == 512),
              "RoadRulesBatchQueryAction::miNumRoads at +512 (FillInRoadRulesQuery @0x823365A8)");
CGS_STATIC_ASSERT((offsetof(RoadRulesBatchQueryAction, mbPlayerOwnsAllRoadsOffline) == 772),
              "RoadRulesBatchQueryAction::mbPlayerOwnsAllRoadsOffline at +772");

// ===== Completed-stunt action (id 15) =====
// The one-shot "the player just finished a stunt" record. DWARF home BrnGameActions.h:782
// (`struct CompletedStuntAction : public GameAction<E_ACTION_COMPLETED_STUNT>`), which is this
// file -- so this is the TRUE owning home, not a re-home.
//
// It is a straight repack of the physics-side CompletedStuntEvent (BrnGameEvents.h) down to the
// eight fields the game-side consumers actually need. Every offset below is attested at BOTH ends.
//
// PRODUCER -- GameStateModule::ProcessGameEvents @0x823A0A18, the `case 119`
// (E_EVENT_COMPLETED_STUNT) arm. r25 == the incoming CompletedStuntEvent*, r1+var_1C60 == the
// 32-byte payload base handed to AddEvent (`addi r4, r1, var_1C60` @0x823A196C):
//     0x823A1950  lwz  r11, 0x00(r25)  -> 0x823A1978  stw  +0x00
//     0x823A1954  lfs  f0,  0x58(r25)  -> 0x823A1958  stfs +0x04
//     0x823A1960  lfs  f0,  0x5C(r25)  -> 0x823A1968  stfs +0x08   (event mfCompletedAirSpinAngle)
//     0x823A1970  lfs  f0,  0x60(r25)  -> 0x823A197C  stfs +0x0C
//     0x823A1984  lfs  f0,  0x64(r25)  -> 0x823A1988  stfs +0x10
//     0x823A198C  lfs  f0,  0x68(r25)  -> 0x823A1990  stfs +0x14   (event mfCompletedDriftDistance)
//     0x823A1998  lwz  r11, 0x50(r25)  -> 0x823A199C  stw  +0x18   (event miCompletedBarrelRolls)
//     0x823A1980  lbz  r11, 0x80(r25)  -> 0x823A1994  stb  +0x1C   (event mbSuccessfulLanding)
//   then `li r5, 0xF` (action id 15) + `li r6, 0x20` (SIZE 32) -> AddEvent @0x823A19A0.
//   Two of those source offsets are already NAMED on the committed CompletedStuntEvent
//   (+0x5C mfCompletedAirSpinAngle, +0x68 mfCompletedDriftDistance, +0x50 miCompletedBarrelRolls,
//   +0x80 mbSuccessfulLanding), and they land on the DWARF members of the same name here -- which
//   is what pins the ORDER of the float run, not just its extent.
//
// CONSUMERS -- the three BoostStrategy::UpdateStuntBoost overrides (vtable slot 48), which are
// byte-identical in shape: BoostBurnout2 @0x822A6478, BoostBurnout3 @0x822A6708,
// BoostBurnout5 @0x822A6F98. Taking BoostBurnout2 (r30 == the action, r31 == this):
//     0x822A64BC  lwz  r11, 0x00(r30)  -- the FIRST member; the empty GameAction<> base adds no
//                                         offset, exactly as for every sibling in this file
//     0x822A64C0  clrlwi r11, r11, 31          bit 0 -> pays mfBarrelRollEarning
//     0x822A64CC  lwz  r11, 0x18(r30) ; 0x822A64DC extsw   -- a SIGN-EXTENDED WORD, i.e. int32
//     0x822A6504  rlwinm r11, r11, 0,30,30     bit 1
//     0x822A6518  lfs  f13, 0x08(r30)          -> pays mfAirSpinEarning
//     0x822A6534  rlwinm r11, r11, 0,29,29     bit 2
//     0x822A6548  lfs  f13, 0x0C(r30)          -> pays mfHandbrake180Earning
//     0x822A6564  rlwinm r11, r11, 0,28,28     bit 3 (flat award, reads no payload)
//   (BoostBurnout3 does the same reads at 0x822A675C / 0x822A67A8 / 0x822A67D8; BoostBurnout5 at
//    0x822A6FEC / 0x822A7038 / 0x822A7068.)
//
// ORDER NOTE -- a real X360-vs-DWARF divergence. The PS3 DWARF lists `bool mbSuccessfulLanding`
// (:791) BEFORE `int32_t miCompletedBarrelRolls` (:793), which would put the bool at +0x18 and the
// int at +0x1C. The X360 build is the other way round and says so twice, independently: the
// producer `stb`s the landing byte to +0x1C and `stw`s the roll count to +0x18 (0x823A1994 /
// 0x823A199C), and all three consumers `lwz`+`extsw` a full word from +0x18. The X360 order below
// is therefore authoritative (rung 1 over rung 2); do not "correct" it back to the DWARF.
//
// muStuntActionComplete is left as the raw u32 the DWARF declares -- it is the physics detector's
// bitfield and its enumerators already have a recovered home in
// GameSource/Physics/VehicleManager/StuntOffences/BrnStuntOffencesManagerShared.h
// (`BrnPhysics::EStuntActionComplete`, DWARF-verbatim), whose BARREL_ROLL/AIR_SPIN/HANDBREAK_TURN/
// CLEANLANDING == 1/2/4/8 are exactly the four bits the consumers above test. Consumers mask with
// that enum (or with the literals) -- no parallel enum is minted here.
struct CompletedStuntAction : public GameAction<E_ACTION_COMPLETED_STUNT>
{
    u32  muStuntActionComplete;         // +0x00 (:784) BrnPhysics::EStuntActionComplete bitfield
    f32  mfCompletedBarrelRollAngle;    // +0x04 (:786)
    f32  mfCompletedAirSpinAngle;       // +0x08 (:787)
    f32  mfCompletedHandbreakTurnAngle; // +0x0C (:788)
    f32  mfCompletedDriftTime;          // +0x10 (:789)
    f32  mfCompletedDriftDistance;      // +0x14 (:790)
    s32  miCompletedBarrelRolls;        // +0x18 (:793) X360 order -- see the ORDER NOTE above
    bool mbSuccessfulLanding;           // +0x1C (:791) X360 order -- see the ORDER NOTE above
                                        // +0x1D..+0x1F tail pad of the 32-byte AddEvent image
};

// Pointer-free -> the X360 offsets are absolute on the x64 gate too.
CGS_STATIC_ASSERT((sizeof(CompletedStuntAction) == 32),
              "CompletedStuntAction must be the 32-byte image AddEvent(.., 15, 32) posts");
CGS_STATIC_ASSERT((offsetof(CompletedStuntAction, muStuntActionComplete) == 0x00),
              "the stunt bitfield is the first member (BoostBurnout2::UpdateStuntBoost lwz 0(r30))");
CGS_STATIC_ASSERT((offsetof(CompletedStuntAction, mfCompletedAirSpinAngle) == 0x08),
              "air-spin angle at +0x08 (UpdateStuntBoost lfs f13, 8(r30))");
CGS_STATIC_ASSERT((offsetof(CompletedStuntAction, mfCompletedHandbreakTurnAngle) == 0x0C),
              "handbrake-turn angle at +0x0C (UpdateStuntBoost lfs f13, 0xC(r30))");
CGS_STATIC_ASSERT((offsetof(CompletedStuntAction, miCompletedBarrelRolls) == 0x18),
              "barrel-roll COUNT at +0x18 (UpdateStuntBoost lwz+extsw 0x18(r30)) -- not the DWARF's bool");
CGS_STATIC_ASSERT((offsetof(CompletedStuntAction, mbSuccessfulLanding) == 0x1C),
              "landing flag at +0x1C (ProcessGameEvents stb @0x823A1994)");

// ===== The records ProcessGameEvents posts =====
// Each is the stack image the arm builds and posts; member names and order are the debug info's
// (BrnGameActions.h line per member), sizes are the posted sizes.

// Action 16, 32 bytes (case 120). The debug info stops after mfInProgressDriftDistance; the posted
// record carries two more words, which the arm fills from the event's convoy block: the leg
// distance of the player's convoy entry (0.0 when the player is not in a convoy) and the active
// race-car index of the car one place ahead of it (-1 when there is none). EffectsModule's
// case 16 reads the pair as the slip-stream blend and the car in front. FLAG: the two tail names
// are taken from the producer's source fields and the consumer's use.
struct InProgressStuntAction : public GameAction<E_ACTION_INPROGRESS_STUNT>
{
    u32 muStuntActionInProgress;          // +0x00
    f32 mfInProgressBarrelRollAngle;      // +0x04
    f32 mfInProgressAirSpinAngle;         // +0x08
    f32 mfInProgressHandbreakTurnAngle;   // +0x0C
    f32 mfInProgressDriftTime;            // +0x10
    f32 mfInProgressDriftDistance;        // +0x14
    f32 mfConvoyLegDistance;              // +0x18 FLAG name (console-only member)
    s32 miCarInFrontIndex;                // +0x1C FLAG name (console-only member)
};
CGS_STATIC_ASSERT((sizeof(InProgressStuntAction) == 32), "action 16 is posted with size 32");
CGS_STATIC_ASSERT((offsetof(InProgressStuntAction, mfConvoyLegDistance) == 0x18), "action 16 leg distance at +0x18");
CGS_STATIC_ASSERT((offsetof(InProgressStuntAction, miCarInFrontIndex)   == 0x1C), "action 16 car in front at +0x1C");

// Action 119, 1 byte (case 37): the player car was reset onto the track. No members.
struct PlayerResetOnTrackAction : public GameAction<E_ACTION_PLAYER_RESET_ON_TRACK> {};

// Action 261, 1 byte (case 41): the HUD may offer the crash skip. No members.
struct HUDMessagePlayerCanSkipCrashAction : public GameAction<E_ACTION_HUD_MESSAGE_PLAYER_CAN_SKIP_CRASH> {};

// Action 135, 32 bytes (case 44): the crash-breaker request, copied word for word from the event.
struct TriggerCrashBreakerAction : public GameAction<E_ACTION_TRIGGER_CRASH_BREAKER>
{
    Vector3             mPosition;          // +0x00
    EActiveRaceCarIndex meRaceCarIndex;     // +0x10
    f32                 mfNormMagnitude;    // +0x14
    f32                 mfTimeUntilStart;   // +0x18
    f32                 mfDurationTime;     // +0x1C
};
CGS_STATIC_ASSERT((sizeof(TriggerCrashBreakerAction) == 32), "action 135 is posted with size 32");

// Action 136, 4 bytes (case 45).
struct CancelCrashBreakerAction : public GameAction<E_ACTION_CANCEL_CRASH_BREAKER>
{
    EActiveRaceCarIndex meRaceCarIndex;   // +0x00
};

// Action 124, 8 bytes (case 75). meEntryType is BrnWorld::EComboEntryType, stored as s32 like the
// event it is copied from.
struct CrashComboAction : public GameAction<E_ACTION_CRASH_COMBO>
{
    s32 meEntryType;   // +0x00
    f32 mfValue;       // +0x04
};

// Action 178, 12 bytes (case 76).
struct AftertouchAction : public GameAction<E_ACTION_AFTERTOUCH>
{
    EActiveRaceCarIndex meRaceCarIndex;         // +0x00
    f32                 mfForwardAftertouch;    // +0x04
    f32                 mfSidewaysAftertouch;   // +0x08
};

// Action 139, 1 byte (case 47). No members.
struct VehicleLeaptAction : public GameAction<E_ACTION_VEHICLE_LEAPT> {};

// Action 141, 1 byte (case 48).
struct EnterNewRoadAction : public GameAction<E_ACTION_ENTER_NEW_ROAD>
{
    bool mbIsJunction;   // +0x00
};

// ARTIST HandleGameActions case 198 reads type/+0x14, boost/+0x0C and
// control/+0x08 before calling HandleCarStatsUpdate @0x822A4700. DecFIGS
// supplies the exact source member names and declaration order.
struct SendCarStatsAction : public GameAction<E_ACTION_UPDATE_CAR_STATS>
{
    s32                   miCarSpeed;     // +0x00
    s32                   miCarStrength;  // +0x04
    s32                   miCarControl;   // +0x08 (boost-loss level at this consumer)
    s32                   miCarBoost;     // +0x0C
    f32                   mfDamageLimit;  // +0x10
    BrnResource::ECarType meCarType;      // +0x14
};

CGS_STATIC_ASSERT((sizeof(SendCarStatsAction) == 24),
              "ARTIST SendCarStatsAction case-198 payload is 24 bytes");
CGS_STATIC_ASSERT((offsetof(SendCarStatsAction, miCarControl) == 0x08),
              "HandleGameActions case 198 loads boost-loss from +0x08");
CGS_STATIC_ASSERT((offsetof(SendCarStatsAction, miCarBoost) == 0x0C),
              "HandleGameActions case 198 loads boost level from +0x0C");
CGS_STATIC_ASSERT((offsetof(SendCarStatsAction, meCarType) == 0x14),
              "HandleGameActions case 198 loads ECarType from +0x14");

// ===========================================================================================
// ⭐⭐ [evt-flow wave E1, 2026-08-26] THE EVENT-FLOW ACTION RECORDS.
//
// The seven payloads TranslateGameActionsToGuiEvents @0x823E9CE0 repacks into the event-flow GUI
// events (arms in GameSource/Game/GameBridgeGameStateToX_EventFlowGuiEvents.cpp). Every offset
// below is a STORE the producer emits or a LOAD the consumer emits -- both cited per field. The
// GameAction<T> base is the empty tag, so member offsets are measured from the action base, and
// each record's sizeof is pinned to the producer's AddEvent size literal.
//
// ⚠️ NAMING HONESTY. Where the producer's own local/symbol names the field, the member carries
// that name. Where the console only proves a width and an offset, the member is `miFieldNN` /
// `mu8FieldNN` and is FLAGGED in its comment. Do not "tidy" a FieldNN name into a guess.
// ===========================================================================================

// ---- 201 ---------------------------------------------------------------------------------
// The junction/event-availability record: what the player is standing at, and whether they may
// start it. Producer CheckIfPlayerIsAtJunctionWithAnEvent @0x82390418
// (`li r6,0x28 / li r5,0xC9` @0x82390DCC -> AddEvent(q, &var_C0, 201, 40)); the store map is the
// var_C0-based frame at 0x82390954..0x823909B8 (the "at a junction with an event" post) and
// 0x82390E6C..0x82390EA8 (the "left the junction" post). Consumer @0x823EA810 copies ten of the
// twelve fields into GuiEventJunctionInfo (id 311) -- the mapping is 1:1 by name, which is what
// pins the SEMANTICS of every field the GUI reads (BrnGuiEventTypeDefs.h GuiEventJunctionInfo).
struct JunctionInfoAction : public GameAction<E_ACTION_EVENT_AT_JUNCTION_AVAILABLE>
{
    u32   muJunctionLogicBoxId;    // +0x00 JunctionLogicBox+0x00, cached at gsm+284364. NOT read
                                   //       by the GUI arm. FLAG: field name from its source, not
                                   //       from an attested member name.
    u32   muEventJunctionID;       // +0x04 JunctionLogicBox+0x38 -> GuiEventJunctionInfo::miEventID
    BrnTraffic::LightTriggerId mTrafficLightTriggerId; // +0x08 the packed traffic-light trigger id (tag 0x39|hull<<8|light);
                                   //       NOT read by the GUI arm. DWARF's member name (BrnGameActions.h:1559).
    u8    maPad0C[4];              // +0x0C never stored (the CgsID below forces 8-alignment)
    CgsID mSpecialEventCarId;      // +0x10 RaceEventData+0x10 -> GuiEventJunctionInfo::mSpecialEventCarId
    EGameModeType meGameModeType;  // +0x18 ProgressionManager::GetEvent(...) -- the RUNTIME mode enum,
                                   //       10 (E_MODE_OFFLINE_COUNT) on the "no event here" post
    s8    mi8Difficulty;           // +0x1C -1 on the "no event here" post
    s8    mi8MedalAchieved;        // +0x1D Profile::GetMedalAchievedForEventWithID, -1 when none
    bool  mbOnEntry;               // +0x1E 1 on the arrival post, 0 on the departure post
    bool  mbCanEnterEvent;         // +0x1F gsm+284369 (the "may start" gate)
    bool  mbEventUnlocked;         // +0x20
    bool  mbSpecificCarEventValid; // +0x21
    bool  mbIsNewlyDiscovered;     // +0x22 gsm+284368
    bool  mbIsAutoUnlockedChallenge;// +0x23
    u8    maPad24[4];              // +0x24 tail padding to the attested 40
};
CGS_STATIC_ASSERT((sizeof(JunctionInfoAction) == 40),
              "X360 CheckIfPlayerIsAtJunctionWithAnEvent posts action 201 with size 40");
// ---- 208 ---------------------------------------------------------------------------------
// [drive-thru wave 2026-08-27] The game-completion results record. Producer
// ProgressionManager::SendGameCompletionResults @0x82395C28; every field is one of its stores
// into the var_30-based frame it hands to AddEvent (`li r6, 8`):
//     stw  r11, var_30   rec+0x00  <- lwz r11, 0xD94(mpModeManager) == meCurrentGameModeType
//     stb  r30, var_2C   rec+0x04  <- 1 on the >= 100% arm, 0 on the other (li r11,0 / stb x2)
//     stb  r10, var_2B   rec+0x05  <- lbzx manager+118400 == Profile+118032,
//                                     mb100PercentCompletionSequenceShown
// The two trailing bytes are never stored; they are the record's tail padding to the attested 8.
// ⚠️ The console does NOT clear the frame -- rec+0x06/0x07 carry stack residue, and on the
// below-100% arm rec+0x00 still holds the mode. Value-initialised here (ours, not the console's).
struct GameCompletionResultsAction : public GameAction<E_ACTION_GAME_COMPLETION_RESULTS>
{
    EGameModeType meGameMode;                  // +0x00 the mode the player was in when it landed
    bool          mbGameComplete;              // +0x04 ComputeCompletionPercentage() >= 100.0f
    bool          mbCompletionAlreadyRecorded;  // +0x05 Profile::GetSeen100PercentCompletionSequence()
    u8            maPad06[2];                   // +0x06 never stored; pads to the producer's `li r6,8`
};
CGS_STATIC_ASSERT((sizeof(GameCompletionResultsAction) == 8),
              "X360 SendGameCompletionResults posts action 208 with size 8");

// ---- 146 ---------------------------------------------------------------------------------
// [showtime S7b-b, 2026-08-27] The showtime-intro latch record. Producer: the DetectModeStarts
// @0x8239A428 `else` arm (both posts); consumer: PhysicsModule::HandleGameActions case 146.
//
// ⚠️ THE FIELD ORDER IS THE X360's, NOT THE DWARF's, AND THE TWO DISAGREE. DecFIGS
// (BrnGameActions.h:4771) declares `struct ShowtimeIntro { bool mbStart; Vector3 mAimDirection; }`
// -- bool first. The X360 frame is the other way round and both ends prove it:
//   * producer @0x8239A674..0x8239A67C stores the 16-byte direction at var_A0 (the record base,
//     displacement ZERO) and the bool at var_90 == record+16 (0x8239A664 / 0x8239A8D8);
//   * consumer @0x825A785C does `lvx128 v1, r0, r29` -- displacement ZERO -- on the payload
//     pointer before calling RaceCarPhysics::SetShowtimeAimDirection.
// Rung 1 (ARTIST asm) arbitrates over rung 2 (DWARF declaration shape), so the vector leads.
// The 32-byte size is the console's own `li r6,0x20` and follows from Vector3's 16-byte
// alignment (16 + 1 -> 32).
struct ShowtimeIntroAction : public GameAction<E_ACTION_SHOWTIME_INTRO_START>
{
    Vector3 mAimDirection;   // +0x00 RCEntityActiveRaceCarOutputInterface::GetPlayerDirection()
    bool    mbStart;         // +0x10 true == the intro is armed, false == it was cancelled
};
CGS_STATIC_ASSERT((sizeof(ShowtimeIntroAction) == 32),
              "X360 DetectModeStarts posts action 146 with size 32");
CGS_STATIC_ASSERT((offsetof(ShowtimeIntroAction, mAimDirection) == 0x00 &&
              offsetof(ShowtimeIntroAction, mbStart) == 0x10),
              "action-146 field offsets are the producer's var_A0/var_90 stores");

// ---- 272 ---------------------------------------------------------------------------------
// [stuntrace wave D, D3] The wrong-car abort. One CgsID: the car the junction's event demands.
// Producer StartModeAtLights @0x82396CF8 (the `std r11, var_3E0` / `li r6,8` pair cited on the
// enumerator). No consumer arm exists in the tree yet -- the console's is inside
// TranslateGameActionsToGuiEvents @0x823E9CE0, which is a partial here; the record is landed
// with the producer so the post is typed rather than a bare stack blob.
struct WrongCarForChallengeAction : public GameAction<E_ACTION_WRONG_CAR_FOR_CHALLENGE>
{
    CgsID mSpecialEventCarId;      // +0x00 RaceEventData+0x10
};
CGS_STATIC_ASSERT((sizeof(WrongCarForChallengeAction) == 8),
              "X360 StartModeAtLights posts action 272 with size 8");

CGS_STATIC_ASSERT((offsetof(JunctionInfoAction, mSpecialEventCarId) == 0x10 &&
              offsetof(JunctionInfoAction, meGameModeType) == 0x18 &&
              offsetof(JunctionInfoAction, mbIsAutoUnlockedChallenge) == 0x23),
              "action-201 field offsets are the @0x823EA810 consumer loads");

// ---- 200 ---------------------------------------------------------------------------------
// Producer ProgressionManager::UpdatePlayerMedals @0x8239FE50 (AddEvent(q, &v29, 200, 8)); the
// consumer @0x823EA784 loads four halfwords at +0/+2/+4/+6 and copies them straight into
// GuiEventMedalUpdate (id 307, size 8), after streaming the first three into the
// "Medals update: " debug line.
struct UpdatePlayerMedalsAction : public GameAction<E_ACTION_UPDATE_PLAYER_MEDALS>
{
    u16 muGoldMedals;         // +0x00 Profile::GetTotalWinCount's first out-param
    u16 muSilverMedals;       // +0x02 FLAG: GetTotalWinCount's per-medal array element [0];
                              //       which medal tier it counts is not attested.
    u16 muBronzeMedals;       // +0x04 FLAG: GetTotalWinCount's third out-param
    u16 muNumMedalsToNextRank;// +0x06 GetTotalWinsForNextRank() - total, clamped at 0;
                              //       -1 when the player is already at the top rank
};
CGS_STATIC_ASSERT((sizeof(UpdatePlayerMedalsAction) == 8),
              "X360 UpdatePlayerMedals posts action 200 with size 8");

// ============================================================================================
// [stuntrace waveB fix round, 2026-08-26] THE FOUR MODE-INTRO / PLAY RECORDS.
// Filed as header_requests R1-R4 by the intro/play partfile and applied here after re-deriving
// every id, every size and every field from the exports + the DecFIGS DWARF:
//   * field NAMES and ORDER are DWARF-exact (dwarfdump .../BrnGameActions.h:1170-1179,
//     :1191-1194, :1330-1333, :3523) -- reproduced member-for-member, nothing invented;
//   * every sizeof is the console's own `li r6,<size>` immediate at the AddEvent site.
// ============================================================================================

// ---- 29 ----------------------------------------------------------------------------------
// Producer ModeManager::StartModeIntro @0x82343018 (`li r6,0x25C` / `li r5,0x1D` @0x823432D4/D8).
// The console builds it on the stack from var_2B0 (the f32 at the record base) through var_56 and
// posts &var_2B0 with size 604. The 592-byte FlybyData sits immediately after the f32, which is
// what makes the record 4 + 592 + 4 + 3 == 603 -> 604 with one byte of tail padding.
// DecFIGS BrnGameActions.h:1773/1774; ARTIST sender82381D7C..DB8.
struct SetLandmarkRacesAction : public GameAction<E_ACTION_SET_LANDMARK_RACES>
{
    BrnProgression::Race maRaces[6];
    u32 muNumRaces;
};
CGS_STATIC_ASSERT((sizeof(SetLandmarkRacesAction) == 728), "ARTIST action51 is 0x2D8 bytes");
CGS_STATIC_ASSERT((offsetof(SetLandmarkRacesAction, muNumRaces) == 720),
              "ARTIST action51 count is +0x2D0");

struct StartModeIntroAction : public GameAction<E_ACTION_START_MODE_INTRO>
{
    f32           mfDurationSeconds;         // +0x000  mode vtbl+32 GetIntroDurationSeconds()
    FlybyData     mFlybyData;                // +0x004  592 B, filled by FlybyData::Prepare/AddCar
    EGameModeType meGameMode;                // +0x254  ModeManager+3476 (0xD94)
    bool          mbFinishedOnlineEvent;     // +0x258  ModeManager+38151 (0x9507)
    bool          mbFinishedOnlineLobbyMode; // +0x259  ModeManager+38152 (0x9508)
    bool          mbDoIntro;                 // +0x25A  mfDurationSeconds > 0.0f
    u8            maPad25B[1];               // +0x25B  tail padding to the attested 604
};
CGS_STATIC_ASSERT((sizeof(StartModeIntroAction) == 604),
              "X360 StartModeIntro posts action 29 with size 0x25C");
CGS_STATIC_ASSERT((offsetof(StartModeIntroAction, meGameMode) == 0x254),
              "action-29 FlybyData must be the console's 592-byte block at +0x004");

// ---- 30 ----------------------------------------------------------------------------------
// Producer ModeManager::StopModeIntro @0x82343F38 (`li r6,8` / `li r5,0x1E` @0x82343FC4/CC).
struct StopModeIntroAction : public GameAction<E_ACTION_STOP_MODE_INTRO>
{
    EGameModeType meGameMode;               // +0x00  ModeManager+3476 (`lwz r11,0xD94` @0x82343F7C)
    bool          mbMovingBetweenLobbyModes;// +0x04  IsOnlineModeWithInstantIntro()
    u8            maPad05[3];               // +0x05  tail padding to the attested 8
};
CGS_STATIC_ASSERT((sizeof(StopModeIntroAction) == 8),
              "X360 StopModeIntro posts action 30 with size 8");

// ---- 34 ----------------------------------------------------------------------------------
// Producer ModeManager::StartPlayingMode @0x82343340 (`li r6,0x10` / `li r5,0x22`
// @0x823433FC/0x82343400). The CgsID is 8-byte aligned, so it lands at +0x08 and the record is 16.
struct StartPlayingModeAction : public GameAction<E_ACTION_START_PLAYING_MODE>
{
    EGameModeType meGameMode;               // +0x00  `lwz r10,0xD94` -> var_40
    u8            maPad04[4];               // +0x04  alignment ahead of the 8-byte id
    CgsID         mDestinationLandmarkID;   // +0x08  zeroed first (`std r27`), then maLandmarkCgsIDs[next]
};
CGS_STATIC_ASSERT((sizeof(StartPlayingModeAction) == 16),
              "X360 StartPlayingMode posts action 34 with size 0x10");
CGS_STATIC_ASSERT((offsetof(StartPlayingModeAction, mDestinationLandmarkID) == 8),
              "action-34 landmark id is the second qword of the 16-byte record");

// ---- 149 ---------------------------------------------------------------------------------
// Producer ModeManager::StartModeIntro @0x82343018's online-stunt training tip (`li r6,4` /
// `li r5,0x95` @0x8234331C/0x82343320); ModeManager::UpdateCurrentMode, CarSelectManager and
// StreetManager post the same 4-byte record. The consumer (BrnRaceCarEntityModule.cpp:2469,
// HandleGameActions case 149 -> AddTrainingRequest) reads the payload as a bare s32, so the wire
// format was already pinned at both ends -- only the producer-side record was missing.
struct RequestGameTrainingAction : public GameAction<E_ACTION_REQUEST_GAME_TRAINING>
{
    BrnProgression::ETrainingType meTrainingType;   // +0x00  DWARF BrnGameActions.h:3525
};
CGS_STATIC_ASSERT((sizeof(RequestGameTrainingAction) == 4),
              "X360 posts action 149 with size 4");

// Three records ModeManager::UpdateCurrentMode posts (DWARF names).
struct StopModeCountdownAction : public GameAction<E_ACTION_STOP_MODE_COUNTDOWN>   // ARTIST 0x82351134, size 1
{
};
struct HUDMessageTimeUpAction : public GameAction<E_ACTION_MODE_TIME_UP>           // ARTIST 0x823515D4, size 1
{
    bool mbIsPositive;                // DWARF h:4718
};
struct ModeTimeOutTimerEvent : public GameAction<E_ACTION_MODE_TIME_REMAINING>     // ARTIST 0x82351808, size 8
{
    CgsSystem::Time mTimeRemaining;   // DWARF h:5503
};
CGS_STATIC_ASSERT((sizeof(HUDMessageTimeUpAction) == 1), "X360 posts action 262 with size 1");
CGS_STATIC_ASSERT((sizeof(ModeTimeOutTimerEvent) == 8), "X360 posts action 152 with size 8");

// ---- 148 / 150 / 151 / 190 -----------------------------------------------------------------
// TrainingManager's four actions, as DWARF declares them: GameTrainingAction (h:3509,
// meTrainingType h:3511; SendTrainingTickerMessage 0x82388940 posts it with `li r6,4`),
// GameTrainingPauseAction (h:3534) and GameTrainingUnpauseAction (h:3543), both empty (the
// producers post one never-written stack byte, `li r6,1`), and ShowSatNavAction (h:2931,
// `bool mbShow` h:2933; TriggerAnyFollowOnTrainingTips 0x823889C8 stores 1, posts `li r6,1`).
struct GameTrainingAction : public GameAction<E_ACTION_GAME_TRAINING>
{
    BrnProgression::ETrainingType meTrainingType;   // +0x00  DWARF h:3511
};
CGS_STATIC_ASSERT((sizeof(GameTrainingAction) == 4), "X360 posts action 148 with size 4");

struct GameTrainingPauseAction : public GameAction<E_ACTION_GAME_TRAINING_PAUSE> {};
CGS_STATIC_ASSERT((sizeof(GameTrainingPauseAction) == 1), "empty training pause action");

struct GameTrainingUnpauseAction : public GameAction<E_ACTION_GAME_TRAINING_UNPAUSE> {};
CGS_STATIC_ASSERT((sizeof(GameTrainingUnpauseAction) == 1), "empty training unpause action");

// DWARF BrnGameActions.h:1665..1667. Consumer PhysicsModule::HandleGameActions reads +0x00 and +0x04 (0x825A76A4 / 0x825A76A8).
struct ImpactTimeStartAction : public GameAction<E_ACTION_IMPACT_TIME_START>
{
    f32  mfTimestepMultiplier;          // +0x00
    bool mbDoForceAdditiveAftertouch;   // +0x04
    bool mbEnteringShowtime;            // +0x05
};
CGS_STATIC_ASSERT((sizeof(ImpactTimeStartAction) == 8), "X360 action 42 has size 8");

// DWARF BrnGameActions.h:1679: an empty action (struct ImpactTimeEndAction : GameAction<E_ACTION_IMPACT_TIME_END>).
// Producer ModeManager::FinishCurrentMode 0x8234B978 posts it with size 1 from an uninitialised local.
struct ImpactTimeEndAction : public GameAction<E_ACTION_IMPACT_TIME_END> {};
CGS_STATIC_ASSERT((sizeof(ImpactTimeEndAction) == 1), "X360 FinishCurrentMode posts action 43 with size 1");

// DWARF BrnGameActions.h:5704: an empty action (struct CaughtFeverAction : GameAction<E_ACTION_NETWORK_CAUGHT_FEVER>).
// Producer AchievementManagerX360::GetAchievementsFromX360Api 0x8238C990 posts it with size 1 (0x8238CE7C).
struct CaughtFeverAction : public GameAction<E_ACTION_NETWORK_CAUGHT_FEVER> {};
CGS_STATIC_ASSERT((sizeof(CaughtFeverAction) == 1), "X360 posts the caught-fever action with size 1");

// DWARF BrnGameActions.h:1582: an empty action. Producer GameStateModule::CheckForAllEventsBeingFound (0x82382530, size 1).
// DWARF h:5568. ARTIST posts 24 bytes (0x18): the id, then the two types, the index and the flag.
struct TriggerAction : public GameAction<E_ACTION_TRIGGER>
{
    CgsID                           mTriggerId;            // +0x00
    BrnTrigger::TriggerRegion::Type meTriggerType;         // +0x08
    BrnTrigger::GenericRegion::Type meGenericRegionType;   // +0x0C (generic regions only)
    s32                             miTriggerIndex;        // +0x10
    bool                            mbFirstFrame;          // +0x14
};
CGS_STATIC_ASSERT((sizeof(TriggerAction) == 24), "action 109 is posted with size 24");

// DWARF h:1289.
struct CarAdditionPresentationStartAction : public GameAction<E_ACTION_CAR_ADDITION_PRESENTATION_START>
{
    CgsID mRivalID;                             // +0x00
    CgsID mCarID;                               // +0x08
    EGlobalRaceCarIndex meAddedCarGlobalIndex;  // +0x10
    f32   mfPresentationDuration;               // +0x14
    bool  mbDoCamera;                           // +0x18
};

// DWARF h:6012.
struct CarSelectOnlineTimeLeftAction : public GameAction<E_ACTION_CAR_SELECT_ONLINE_TIME_LEFT>
{
    f32 mfTimeLeft;
};

// DWARF h:5827.
struct EventStateResponseAction : public GameAction<E_ACTION_EVENT_STATE_RESPONSE>
{
    CgsContainers::Array<BrnProgression::ProfileEvent, 175> maEvents;
};
CGS_STATIC_ASSERT((sizeof(EventStateResponseAction) == 1404), "ARTIST 0x823ED7F8 copies 0x57C bytes");

// DWARF h:2852.
struct LandmarkInfoResponseAction : public GameAction<E_ACTION_LANDMARK_VARIABLE_INFO_RESPONSE>
{
    LandmarkVariableInfo mLandmarkVariableInfo;
};

// DWARF h:5841.
struct GameStatsResponseAction : public GameAction<E_ACTION_GAME_STATS_RESPONSE>
{
    GameStats mGameStats;
};

// X360-only action 298: the PS3 build has no developer challenges.
struct DeveloperChallengesCompletedAction : public GameAction<E_ACTION_DEVELOPER_CHALLENGES_COMPLETED>
{
    CgsContainers::FastBitArray<15> mCompleted;
};

struct AllEventsDiscoveredAction : public GameAction<E_ACTION_ALL_EVENTS_DISCOVERED> {};
CGS_STATIC_ASSERT((sizeof(AllEventsDiscoveredAction) == 1), "X360 posts action 202 with size 1");

// DWARF BrnGameActions.h:1596. Producer GameStateModule::CheckForAllEventsOfATypeFound (0x82382440, size 4).
struct AllEventsDiscoveredOfTypeAction : public GameAction<E_ACTION_ALL_EVENTS_OF_TYPE_DISCOVERED>
{
    EGameModeType leGameEventType;   // DWARF h:1598
};
CGS_STATIC_ASSERT((sizeof(AllEventsDiscoveredOfTypeAction) == 4), "X360 posts action 203 with size 4");

struct ShowSatNavAction : public GameAction<E_ACTION_SHOW_SATNAV>
{
    bool mbShow;   // +0x00  DWARF h:2933
};
CGS_STATIC_ASSERT((sizeof(ShowSatNavAction) == 1), "X360 posts action 190 with size 1");

// ---- 47 ----------------------------------------------------------------------------------
// Producer ModeManager::CheckCountdownDisplay @0x82342898: the single out-param of
// GameMode::HasCountdownDisplayChanged, posted only when that returns true.
// Consumer @0x823EAD50 copies the word into GuiEventUpdateEventCountdown (id 234, size 4).
struct SetCountdownAction : public GameAction<E_ACTION_SET_COUNTDOWN>
{
    s32 miCountdownDisplay;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(SetCountdownAction) == 4),
              "X360 CheckCountdownDisplay posts action 47 with size 4");

// ---- 75 ----------------------------------------------------------------------------------
// Producer CarSelectManager::StartCarSelectState @0x823872D0 (`li r5,0x4B / li r6,4`), whose
// only value is 1 ("the junkyard car-select screen is ready -- bring the GUI up"). The record
// is already posted by this tree (BrnCarSelectManager.cpp:560, `s32 liReady = 1`).
// Consumer @0x823EA700 forwards the word verbatim into GuiCarSelectStartEvent (id 81, size 4);
// BrnGui::InGame::Update's case-81 arm then does SendStateEvent("TO_CSELECT").
struct CarSelectReadyAction : public GameAction<E_ACTION_CAR_SELECT_READY>
{
    s32 miCarSelectFlow;      // +0x00  1 == the offline junkyard flow (the only value posted)
};
CGS_STATIC_ASSERT((sizeof(CarSelectReadyAction) == 4),
              "X360 StartCarSelectState posts action 75 with size 4");

// ---- 44 ----------------------------------------------------------------------------------
// Producer ModeManager::StartModeIntro @0x82343018 (`li r6,4 / li r5,0x2C` @0x82343060): stores
// the halfword at +0x00 from the file-scope word_82CDB7D4 and ZERO into the byte at +0x02.
// Consumer @0x823EA948 branches on +0x02 and emits GuiEventEnterEventStartLocation (id 166, size 8).
struct SetInModeStartRegionAction : public GameAction<E_ACTION_SET_IN_MODE_START_REGION>
{
    LandmarkIndex mCurrentLandmarkIndex;   // +0x00 DWARF BrnGameActions.h:1695
    bool          mbInModeStartRegion;     // +0x02 DWARF BrnGameActions.h:1696 (+0x03 is padding)
};
CGS_STATIC_ASSERT((sizeof(SetInModeStartRegionAction) == 4),
              "X360 StartModeIntro posts action 44 with size 4");

// ---- 38 ----------------------------------------------------------------------------------
// Producer ModeManager::PreWorldUpdate @0x823537B8 posts one byte. The consumer @0x823EAD20 reads
// NOTHING off it -- it logs the (image-cited) banner and posts a payload-free
// GuiEventFinishedModeResults (id 321, size 1).
struct FinishedModeResultsAction : public GameAction<E_ACTION_FINISHED_MODE_RESULTS>
{
    u8 mu8Unused;             // +0x00 posted uninitialised on the console; never read
};
CGS_STATIC_ASSERT((sizeof(FinishedModeResultsAction) == 1),
              "X360 ModeManager::PreWorldUpdate posts action 38 with size 1");

// ---- 39 ----------------------------------------------------------------------------------
// Producer ModeManager::SendModeStopMessages @0x8234BEC0 (AddEvent(q, v80, 39, 24)). Consumer
// @0x823EABCC reads +0x00, +0x0C, +0x11, +0x12, +0x13 into GuiEventStopMode (id 322, size 12).
// [stuntrace waveB fix round, 2026-08-26] FIVE OF THE SIX FLAGs CLEARED. Every identity below was
// re-derived from SendModeStopMessages' own record build this pass (record base == var_110; the post
// is `addi r4, r1, 0x180+var_110 / li r6,0x18 / li r5,0x27` @0x8234C0C4..0x8234C0C0), not taken from
// the implementer report. The FIELD NAMES are left alone on purpose -- renaming them would touch a
// partfile this fix round does not own -- so only the comments change.
struct StopModeAction : public GameAction<E_ACTION_STOP_MODE>
{
    EGameModeType meGameModeType;  // +0x00 ModeManager+3476 (the mode being stopped)
                                   //       `lwz r11, 0xD94(r28) / stw r11, var_110` @0x8234BF0C/24
    s32  miField04;                // +0x04 SendModeStopMessages' `a4` == leNextGameModeType
                                   //       (`stw r14, var_10C` @0x8234BF14; r14 is the 3rd argument,
                                   //       and it is what the +0x14 showtime test below compares)
    s32  miField08;                // +0x08 IDENTITY CLEARED: the 0-based NETWORK ROUND INDEX, or 0
                                   //       when the exiting mode is offline. Console @0x8234BF68-90:
                                   //         if (mpCurrentGameMode && mode->+0xAC)   // IsOnline
                                   //             var_108 = *(nrm+0x12C) - *(nrm+0x128) - 1;
                                   //         else var_108 = 0;
                                   //       i.e. NetworkRoundManager::GetCurrentRound() under the
                                   //       round-accessor ruling (BrnNetworkRoundManager.cpp).
    s32  miField0C;                // +0x0C ModeManager+3496; copied to GuiEventStopMode+0x04
                                   //       (`lwz r9, 0xDA8(r28) / stw r9, var_104` @0x8234BF10/28)
    bool mu8Field10;               // +0x10 IDENTITY CLEARED: mpCurrentGameMode ? mode->IsOnline() : 0
                                   //       (`lwz r11,0xD98 / lbz r11,0xAC(r11)` @0x8234BF3C-4C, then
                                   //       `stb r16(1), var_100` / `stb r20(0), var_100`).
                                   //       [x] SETTLED 2026-08-26 (closure round): that +0xAC byte
                                   //       had been transcribed as mbConstructed; it is mbIsOnline
                                   //       (GameModes/BrnGameMode.h:353, +172), and both derived
                                   //       Construct bodies now write it by that name. The producer
                                   //       (BrnModeManager_Start.cpp:621/:626) posts the real
                                   //       IsOnline() -- this field no longer posts a forced 0.
    bool mu8Field11;               // +0x11 SendModeStopMessages' `a3`; -> GuiEventStopMode+0x08
                                   //       (`stb r15, var_FF` @0x8234BF1C)
    bool mu8Field12;               // +0x12 IDENTITY CLEARED: (NetworkRoundManager::miRoundsRemaining
                                   //       == 0), i.e. "this was the last round".
                                   //       `lwz r11, 0x128(nrm) / subf r11,r20(0),r11 / cntlzw /
                                   //        extrwi 1,26 / stb r11, var_FE` @0x8234C0CC..0x8234C0DC.
                                   //       -> GuiEventStopMode+0x09
    bool mu8Field13;               // +0x13 ModeManager+38144 (forced true for a <2-player mode)
                                   //       -> GuiEventStopMode+0x0A  FLAG (name still unrecovered)
    bool mu8Field14;               // +0x14 IDENTITY CLEARED: (leNextGameModeType == 2 ||
                                   //       leNextGameModeType == 16), the showtime pair, tested on
                                   //       r14 at 0x8234BF90..0x8234BFA4 -> `stb r10, var_FC`.
    bool mu8Field15;               // +0x15 IDENTITY CLEARED: NetworkRoundManager+0x130 ==
                                   //       mbStartingGameDueToPlayerJoin
                                   //       (`lbz r10, 0x130(r10) / stb r10, var_FB` @0x8234BF20/2C).
    u8   maPad16[2];               // +0x16 tail padding to the attested 24

    // DWARF (body h:1477), inlined in AIModule::HandleGameActions 0x8279232C..0x82792364: an online mode that is not
    // stopping for good and has a round left.
    bool IsNextRoundAvailable() const
    {
        return mu8Field10 && !mu8Field12 && !mu8Field11 && !mu8Field13;
    }
};
CGS_STATIC_ASSERT((sizeof(StopModeAction) == 24),
              "X360 SendModeStopMessages posts action 39 with size 24");
CGS_STATIC_ASSERT((offsetof(StopModeAction, miField0C) == 0x0C &&
              offsetof(StopModeAction, mu8Field11) == 0x11),
              "action-39 offsets are the @0x823EABCC consumer loads");

// ---- 37 ----------------------------------------------------------------------------------
// Producer ModeManager::ShowModeResults @0x823436D0 (`memset(v42, 0, 232)` then AddEvent(q, v42,
// 37, 232)). The record is the whole offline post-event results block. ONLY the fields the
// @0x823EA984 consumer arm loads are named here; the rest is explicit padding, so the struct is
// byte-exact at 232 without inventing members. FLAG: this is a SLICE, not the full DWARF record.
class ShowModeResultsAction : public GameAction<E_ACTION_SHOW_MODE_RESULTS>
{
public:   // class key: ARTIST mangles it `V` (AddEvent<Message<ShowModeResultsAction>> 0x826DE6F8)
    EGameModeType meGameModeType; // +0x00 ModeManager+3476 (0xD94): producer stw @0x823437AC into the
                              //       record BASE; the @0x823EA984 consumer gates on +0x00 against the
                              //       showtime pair {2,16}, and the producer itself re-reads +0x00
                              //       (`cmpwi r11,2` @0x823E08). Order verified 2026-08-26 verify wave.
    s32  miFinishPosition;    // +0x04 ModeManager::GetPlayersFinishPosition (`stw r3, base+4`
                              //       @0x823439EC); the consumer copies its LOW BYTE to the GUI record
    // [!!] +0x0C AND +0x18 WERE DESCRIBED THE WRONG WAY ROUND (corrected 2026-08-26, stuntrace
    // waveB CLOSURE round). Both identities below were re-derived from ShowModeResults
    // @0x823436D0 this pass, with the record base pinned first: the AddEvent payload pointer is
    // `addi r4, r1, 0x1E0+var_180` @0x82343DF0, so var_180 IS record+0x00 and every stack name
    // below is (0x180 - var_NNN) bytes into the record.
    s32  miField08;           // +0x08 IDENTITY CLEARED: the SCORE. Showtime arm (mode 2 or 16),
                              //       @0x82343864..0x82343888:
                              //         v = (s32)(*(f32*)(this+0x10D8) * flt_820DB5A8)
                              //             (flt_820DB5A8 == 1.0936133, metres -> yards; image-dumped)
                              //         var_178 = (v * 100 + *(s32*)(this+0x10AC)) * *(s32*)(this+0x10B4)
                              //       Every other mode, @0x823438C0..0x823438D8: the word at +0x10
                              //       of the selected scorer (mScoringSystem + 0x350 offline /
                              //       + 0x2620 online). FLAG: the scorer field's own name is
                              //       unrecovered; the ROLE (the posted score) is not.
    f32  mfField0C;           // +0x0C IDENTITY CLEARED: THE FINISH TIME, not a distance.
                              //       mode 3: `stfs f31, var_174` @0x82343A18 with f31 loaded from
                              //       flt_82001CC0 == 0.0f (image-dumped) -- an AUTHORED ZERO.
                              //       otherwise: ScoringSystem::GetFinishTime @0x82343A2C, then
                              //         f13 = time.mfFraction(+4) + (f32)(s64)time.miSeconds(+0)
                              //         f0  = *(f32*)(this+0x8024)
                              //         fsel f0, f13 - f0, f0, f13      @0x82343A5C..0x82343A60
                              //       i.e. the finish time CLAMPED at that member; and on the
                              //       "did not finish" arm (@0x82343A68) it is the literal
                              //       flt_820282B4 == 1.0e8f sentinel. Read back at 0x82343B70 and
                              //       multiplied by flt_820DB5C8 == 1000.0f for mode 5, which is
                              //       seconds -> milliseconds and is the second, independent proof
                              //       that this word is a TIME.
    s32  miField10;           // +0x10 FLAG: *(s32*)(this+0x10AC) on the showtime arm
                              //       (@0x82343858), 0 on every other arm (@0x823438D0)
    s32  miField14;           // +0x14 FLAG: *(s32*)(this+0x10B4) on the showtime arm
                              //       (@0x82343860), 1 on every other arm (@0x823438D4)
    f32  mfField18;           // +0x18 IDENTITY CLEARED: the SHOWTIME DISTANCE, not a finish-time
                              //       delta. Showtime arm: `lfs f0, 0x10D8(this)` @0x82343840 ->
                              //       `stfs f0, var_168` @0x82343848 -- the raw metres value that
                              //       the +0x08 score above converts to yards. Every other mode:
                              //       `stfs f31, var_168` @0x823438C4 == 0.0f (flt_82001CC0).
    u8   maPad1C[0x1C];       // +0x1C..+0x37
    CgsID mNewlyUnlockedCarID; // +0x38 ARTIST ShowModeResults 0x82343D08..15
    u64  mu64Field40;         // +0x40 FLAG: copied to the GUI record only when mbField DE is set
    s32  miField48;           // +0x48 FLAG
    s32  miField4C;           // +0x4C FLAG
    u8   maPad50[8];          // +0x50..+0x57
    // DWARF BrnGameActions.h:1419. Its constructor's two -1 words are ShowModeResults' first stores (0x823436F0 / 0x823436F4).
    BrnProgression::DerivedCarArray laCarsToUnlockFromSpecialEvent;
                              // +0x58..+0xC7 memcpy'd wholesale into the GUI record when mbFieldDF
                              //       is set (0x70 bytes; ShowModeResults' per-player results table)
    u64  mu64FieldC8;         // +0xC8 FLAG
    f32  mfCurrentGameCompletePercentage; // +0xD0 ProgressionManager::OnEventFinishUpdateProfile
    s32  miNumLossesForGameMode;          // +0xD4 ModeManager::ShowModeResults (Profile loss count)
    u8   maPadD8[0x02];       // +0xD8..+0xD9
    bool mu8FieldDA;          // +0xDA FLAG
    bool mu8FieldDB;          // +0xDB FLAG
    bool mu8FieldDC;          // +0xDC FLAG
    u8   maPadDD[1];          // +0xDD
    bool mbHasField40;        // +0xDE gate for the +0x40 qword copy  FLAG (name from its use)
    bool mbHasBlock58;        // +0xDF gate for the +0x58 block copy  FLAG (name from its use)
    bool mu8FieldE0;          // +0xE0 FLAG
    bool mu8FieldE1;          // +0xE1 also the whole payload of GuiEventTriggerOnlinePostEvent(320)
    bool mu8FieldE2;          // +0xE2 FLAG
    bool mu8FieldE3;          // +0xE3 FLAG
    bool mbIsOnlinePostEvent; // +0xE4 picks the online (320) vs offline (GuiEvent<291>) post-event
                              //       request, and gates the autosave request at the arm's tail
    bool mu8FieldE5;          // +0xE5 IDENTITY: the director's post-event gate. MainDirector's
                              //       game-action arm for this record pushes E_EVENT_STATE_POST_EVENT
                              //       onto GameState::mEventState only when this byte is set, so it
                              //       is what starts the post-event camera. FLAG: the producer-side
                              //       name is unrecovered; the ROLE is not. It was inside the
                              //       "tail padding" run until that arm was read.
    u8   maPadE6[2];          // +0xE6..+0xE7 tail padding to the attested 232
};
CGS_STATIC_ASSERT((sizeof(ShowModeResultsAction) == 232),
              "X360 ModeManager::ShowModeResults posts action 37 with size 232");
CGS_STATIC_ASSERT((offsetof(ShowModeResultsAction, laCarsToUnlockFromSpecialEvent) == 0x58 &&
              offsetof(ShowModeResultsAction, mu64FieldC8) == 0xC8 &&
              offsetof(ShowModeResultsAction, mbIsOnlinePostEvent) == 0xE4),
              "action-37 offsets are the @0x823EA984 consumer loads");

// ---- 103 / 205 / 255 -- the offline road-rage scoring records [2026-09-02] ---------------------
// DecFIGS BrnGameActions.h:3680. Empty record: the producer (RoadRageModeScoring::
// IncrementPlayerNumTakedowns @0x823445D0) posts an uninitialised stack byte with size 1
// (`li r6,1` @0x82344640) -- exactly what an empty struct is on the wire.
struct PlayerReachedRoadRageTarget : public GameAction<E_ACTION_PLAYER_REACHED_ROAD_RAGE_TARGET>
{
};
CGS_STATIC_ASSERT((sizeof(PlayerReachedRoadRageTarget) == 1),
              "X360 posts action 103 with size 1");

// DecFIGS BrnGameActions.h:2455-2457. Producer ScoringSystem::OnRoadRagePlayerCrashed @0x823444B0:
// `stfs f0, record+0` (the clamped crashes/allowance ratio), `stb 1, record+4` when exactly one
// crash remains, `stb 1, record+5` when none remains; posted with size 8 (`li r6,8` @0x823445B8).
struct RoadRagePlayerDamageAction : public GameAction<E_ACTION_ROAD_RAGE_PLAYER_DAMAGE>
{
    f32  mfHowCloseToTotalled;      // +0x00  current/max + 0.1, clamped to [0,1]
    bool mbOneMoreCrashToTotalled;  // +0x04
    bool mbPlayerTotalled;          // +0x05
                                    // +0x06..+0x07 tail padding; the console never writes them
};
CGS_STATIC_ASSERT((sizeof(RoadRagePlayerDamageAction) == 8 &&
              offsetof(RoadRagePlayerDamageAction, mbOneMoreCrashToTotalled) == 4 &&
              offsetof(RoadRagePlayerDamageAction, mbPlayerTotalled) == 5),
              "X360 posts action 205 with size 8; flags at +4/+5 (@0x82344508/0x8234450C)");

// DecFIGS BrnGameActions.h:4616. Producer RoadRageModeScoring::IncrementPlayerNumTakedowns
// @0x823445D0: `lhz r11, 0xA(this)` (muRoadRageExtensionTime) -> `stw r11, record+0`, posted TWICE
// with size 4 (`li r6,4` @0x823446B8 and @0x823446D0).
struct HUDMessageRoadRageTimeExtensionAction : public GameAction<E_ACTION_HUD_MESSAGE_ROAD_RAGE_TIME_EXTENSION>
{
    u32 muExtensionTime;   // +0x00  seconds granted (without the KU_TAKEDOWN_COVER_TIME cover)
};
CGS_STATIC_ASSERT((sizeof(HUDMessageRoadRageTimeExtensionAction) == 4),
              "X360 posts action 255 with size 4");

// [FX-FLOW 2026-09-24, G11-D1 remainder] The race-mode HUD records of HUDMessageLogic's five race
// generators (DecFIGS BrnGameActions.h:4373..4470). Offsets are the X360 producers' stores into the
// stack record handed to VariableEventQueue<256,16>::AddEvent; sizes are their `li r6` literals.
//
// 242 / 243: GenerateFirstOrLastMessage @0x82395760 -- `std GetRivalId(), var+0` / `stw index, var+8`
// (@0x823958EC/0x823958F4 and @0x82395A40/0x82395A48), size 16.
struct HUDMessageTookLeadAction : public GameAction<E_ACTION_HUD_MESSAGE_TOOK_LEAD>
{
    CgsID                 mCarId;                 // +0x00  DWARF :4375
    ::EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x08  DWARF :4376
};
CGS_STATIC_ASSERT((sizeof(HUDMessageTookLeadAction) == 16 &&
              offsetof(HUDMessageTookLeadAction, meActiveRaceCarIndex) == 8),
              "X360 posts action 242 with size 16; the index at +8");

struct HUDMessageTookLastAction : public GameAction<E_ACTION_HUD_MESSAGE_TOOK_LAST>
{
    CgsID                 mCarId;                 // +0x00  DWARF :4391
    ::EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x08  DWARF :4392
};
CGS_STATIC_ASSERT((sizeof(HUDMessageTookLastAction) == 16 &&
              offsetof(HUDMessageTookLastAction, meActiveRaceCarIndex) == 8),
              "X360 posts action 243 with size 16; the index at +8");

// 244: GenerateDistanceToFinishMessage @0x82395A88 -- `stfs next-message distance, var+0`
// @0x82395B64 / `stw GetCarRacePosition(), var+4` @0x82395B70, size 8.
struct HUDMessageDistanceToFinishAction : public GameAction<E_ACTION_HUD_MESSAGE_DIST_TO_FINISH>
{
    f32 mfDistanceToFinish;   // +0x00  DWARF :4408
    s32 miPlayerPosition;     // +0x04  DWARF :4409
};
CGS_STATIC_ASSERT((sizeof(HUDMessageDistanceToFinishAction) == 8),
              "X360 posts action 244 with size 8");

// 245: GenerateLeaderMessages @0x82394110 -- `std GetRivalId(), var+0` @0x82394228, `stfs split,
// var+8` @0x82394230, `stw leader index, var+0xC` @0x82394240, `stb player-leads, var+0x10`
// @0x82394238, size 24. [!] X360 ORDER, NOT THE PS3 DWARF'S: the DWARF (:4423..:4426) lists
// mbLocalPlayerIsLeading before meLeadingCarIndex, but the X360 producer stores the index at +0xC
// and the byte at +0x10, and the translator's case 245 reads them back from there (`lwz 0xC` /
// `lbz 0x10` @0x823EC058/0x823EC050) into GuiInEventLeaderSplit, whose DWARF order is that one.
struct HUDMessageLeadingAction : public GameAction<E_ACTION_HUD_MESSAGE_LEADING>
{
    CgsID                 mLeadingCarID;            // +0x00  DWARF :4423
    f32                   mfLeadTime;               // +0x08  DWARF :4424 (seconds)
    ::EActiveRaceCarIndex meLeadingCarIndex;        // +0x0C  DWARF :4426
    bool                  mbLocalPlayerIsLeading;   // +0x10  DWARF :4425
};
CGS_STATIC_ASSERT((sizeof(HUDMessageLeadingAction) == 24 &&
              offsetof(HUDMessageLeadingAction, mfLeadTime) == 8 &&
              offsetof(HUDMessageLeadingAction, meLeadingCarIndex) == 0xC &&
              offsetof(HUDMessageLeadingAction, mbLocalPlayerIsLeading) == 0x10),
              "X360 posts action 245 with size 24; split +8, index +0xC, flag +0x10");

// 247: GenerateFinisherMessage @0x82394258 -- `stw meFinishedRaceCarIndex, var+0` @0x82394314 /
// `stw miFinishPosition, var+4` @0x82394320, size 8.
struct HUDMessageXFinishesAction : public GameAction<E_ACTION_HUD_MESSAGE_X_FINISHES>
{
    ::EActiveRaceCarIndex meRivalRaceCarIndex;   // +0x00  DWARF :4453
    s32                   miFinishPosition;      // +0x04  DWARF :4454
};
CGS_STATIC_ASSERT((sizeof(HUDMessageXFinishesAction) == 8),
              "X360 posts action 247 with size 8");

// 248: GenerateRivalCheckpointMessage @0x82394338 -- `std GetRivalId(), var+0` @0x823943EC,
// `std mRivalCheckpointID, var+8` @0x823943E4, `stw rival index, var+0x10` @0x823943F8, size 24.
struct HUDMessageXReachesCheckpointAction : public GameAction<E_ACTION_HUD_MESSAGE_X_REACHES_CHECKPOINT>
{
    CgsID                 mRivalID;              // +0x00  DWARF :4468
    CgsID                 mLandmarkID;           // +0x08  DWARF :4469
    ::EActiveRaceCarIndex meRivalRaceCarIndex;   // +0x10  DWARF :4470
};
CGS_STATIC_ASSERT((sizeof(HUDMessageXReachesCheckpointAction) == 24 &&
              offsetof(HUDMessageXReachesCheckpointAction, mLandmarkID) == 8 &&
              offsetof(HUDMessageXReachesCheckpointAction, meRivalRaceCarIndex) == 0x10),
              "X360 posts action 248 with size 24; landmark id +8, index +0x10");

// [FX-GS 2026-09-23, crash-parity G11-D1] DecFIGS BrnGameActions.h:4482-4487. Producer
// HUDMessageLogic::GenerateRaceModeMessages @0x82399C78 (the inlined GeneratePlayerCheckpointMessage):
// `ld 0x1F0 -> std var+0`, `ld 0x1F8 -> std var+8`, `lbz 0x200 -> stb var+0x10`, posted with size 24
// (`li r6,0x18` @0x82399CC4). The seven tail bytes are never written.
struct HUDMessagePlayerReachesCheckpointAction : public GameAction<E_ACTION_HUD_MESSAGE_PLAYER_REACHES_CHECKPOINT>
{
    CgsID mThisLandmarkID;           // +0x00  HUDMessageLogic::mCurrentPlayerCheckpointID
    CgsID mNextLandmarkID;           // +0x08  HUDMessageLogic::mNextPlayerCheckpointID
    bool  mbIsPenultimatedLandmark;  // +0x10  HUDMessageLogic::mbIsLastCheckpoint
};
CGS_STATIC_ASSERT((sizeof(HUDMessagePlayerReachesCheckpointAction) == 24 &&
              offsetof(HUDMessagePlayerReachesCheckpointAction, mNextLandmarkID) == 8 &&
              offsetof(HUDMessagePlayerReachesCheckpointAction, mbIsPenultimatedLandmark) == 16),
              "X360 posts action 249 with size 24; next id at +8, flag at +0x10");

// [FX-GS 2026-09-23, crash-parity G11-D1/D2] DecFIGS BrnGameActions.h:4499-4503. Producers
// HUDMessageLogic::DetectCrashes @0x82394418 (`ldx maRivalIds[idx] -> std var+0`, `stw idx, var+8`)
// and ::DetectOnlineCrashes @0x82394528 (the buffered car's +0 id and +0xC index), size 16. Consumer
// TranslateGameActionsToGuiEvents case 250 @0x823EC0CC (`ld 0` / `lwz 8` -> GuiNetworkPlayerCrashingEvent).
struct HUDMessageXCrashesAction : public GameAction<E_ACTION_HUD_MESSAGE_X_CRASHES>
{
    CgsID               mRivalID;             // +0x00
    ::EActiveRaceCarIndex meRivalRaceCarIndex; // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageXCrashesAction) == 16 &&
              offsetof(HUDMessageXCrashesAction, meRivalRaceCarIndex) == 8),
              "X360 posts action 250 with size 16; the index at +8");

// [CP25] ARTIST-consumed payload shapes and DecFIGS field names for actions 252-260.
struct HUDMessageBHRCheckpointAction : public GameAction<E_ACTION_HUD_MESSAGE_BHR_CHECKPOINT>
{
    ::EActiveRaceCarIndex meActiveRaceCarIndex; // +0x00
    s32                   miNumCheckpointsToGo; // +0x04
};
CGS_STATIC_ASSERT((sizeof(HUDMessageBHRCheckpointAction) == 8 &&
              offsetof(HUDMessageBHRCheckpointAction, miNumCheckpointsToGo) == 4),
              "ARTIST action 252 is two words");

struct HUDMessageBHRRunnerCrashedAction : public GameAction<E_ACTION_HUD_MESSAGE_BHR_RUNNER_CRASHED>
{
    ::EActiveRaceCarIndex meActiveRaceCarIndex; // +0x00
    s32                   miNumCrashesToGo;     // +0x04
};
CGS_STATIC_ASSERT((sizeof(HUDMessageBHRRunnerCrashedAction) == 8 &&
              offsetof(HUDMessageBHRRunnerCrashedAction, miNumCrashesToGo) == 4),
              "ARTIST action 253 is two words");

struct HUDMessageOnlineTeamChangeAction : public GameAction<E_ACTION_HUD_MESSAGE_ONLINE_TEAM_CHANGE>
{
    ::EActiveRaceCarIndex meActiveRaceCarIndex; // +0x00
};
CGS_STATIC_ASSERT((sizeof(HUDMessageOnlineTeamChangeAction) == 4),
              "ARTIST action 254 is one active-race-car index");

struct HUDMessageFirstHitOnRivalAction : public GameAction<E_ACTION_HUD_MESSAGE_RIVAL_FIRST_HIT>
{
    CgsID mRivalID; // +0x00
    CgsID mCarID;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageFirstHitOnRivalAction) == 16 &&
              offsetof(HUDMessageFirstHitOnRivalAction, mCarID) == 8),
              "DecFIGS rivalry action carries two CgsIDs");

struct HUDMessageRivalIsARivalAction : public GameAction<E_ACTION_HUD_MESSAGE_RIVAL_IS_A_RIVAL>
{
    CgsID mRivalID; // +0x00
    CgsID mCarID;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageRivalIsARivalAction) == 16 &&
              offsetof(HUDMessageRivalIsARivalAction, mCarID) == 8),
              "DecFIGS rivalry action carries two CgsIDs");

struct HUDMessageRivalIsATargetAction : public GameAction<E_ACTION_HUD_MESSAGE_RIVAL_IS_A_TARGET>
{
    CgsID mRivalID; // +0x00
    CgsID mCarID;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageRivalIsATargetAction) == 16 &&
              offsetof(HUDMessageRivalIsATargetAction, mCarID) == 8),
              "DecFIGS rivalry action carries two CgsIDs");

struct HUDMessageRivalIsFleeingAction : public GameAction<E_ACTION_HUD_MESSAGE_RIVAL_IS_FLEEING>
{
    CgsID mRivalID; // +0x00
    CgsID mCarID;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageRivalIsFleeingAction) == 16 &&
              offsetof(HUDMessageRivalIsFleeingAction, mCarID) == 8),
              "DecFIGS rivalry action carries two CgsIDs");

struct HUDMessageRivalIsWreckedAction : public GameAction<E_ACTION_HUD_MESSAGE_RIVAL_IS_WRECKED>
{
    CgsID mRivalID; // +0x00
    CgsID mCarID;   // +0x08
};
CGS_STATIC_ASSERT((sizeof(HUDMessageRivalIsWreckedAction) == 16 &&
              offsetof(HUDMessageRivalIsWreckedAction, mCarID) == 8),
              "DecFIGS rivalry action carries two CgsIDs");

// [FX-GS 2026-09-23, crash-parity G11-D4] DecFIGS BrnGameActions.h:3256-3260. Producer
// ModeManager::HandleOnlineTeamTakedowns @0x823440B8: `stw victim, var+0` @0x8234439C,
// `stb (blue players left == 1), var+4` @0x823443A4, `stb (victim == player), var+5` @0x823443C4,
// size 8.
struct PlayerEliminatedAction : public GameAction<E_ACTION_PLAYER_ELIMINATED>
{
    ::EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00  the eliminated (taken down) car
    bool                  mbLastBlueTeamMember;   // +0x04
    bool                  mbLocalPlayerEliminated;// +0x05
};
CGS_STATIC_ASSERT((sizeof(PlayerEliminatedAction) == 8 &&
              offsetof(PlayerEliminatedAction, mbLastBlueTeamMember) == 4 &&
              offsetof(PlayerEliminatedAction, mbLocalPlayerEliminated) == 5),
              "X360 posts action 165 with size 8; flags at +4/+5");

// DecFIGS BrnGameActions.h:2758: the empty online car-select end record. ARTIST
// StartWaitForOnline 0x82388464 posts its one uninitialised byte from the stack.
struct CarSelectOnlineEndAction : public GameAction<E_ACTION_CAR_SELECT_ONLINE_END> {};

// The player picked a car in online car select. OnlineCarSelectManager::SendOnlineChangeCarAction
// fills the car id, the profile car's deformation amount, the colour and paint finish from the
// progression manager and the final-selection flag, and posts 24 bytes; the network state
// manager reads the same five fields.
struct CarSelectOnlineSelectCarAction : public GameAction<E_ACTION_CAR_SELECT_ONLINE_SELECT_CAR>
{
    CgsID mCarID;                  // +0x00
    f32   mfDeformationAmount;     // +0x08; FLAG name
    u16   mu16ColourIndex;         // +0x0C
    u16   mu16PaintFinishIndex;    // +0x0E
    bool  mbFinalSelection;        // +0x10
};
CGS_STATIC_ASSERT((sizeof(CarSelectOnlineSelectCarAction) == 24 &&
              offsetof(CarSelectOnlineSelectCarAction, mfDeformationAmount) == 0x08 &&
              offsetof(CarSelectOnlineSelectCarAction, mu16ColourIndex) == 0x0C &&
              offsetof(CarSelectOnlineSelectCarAction, mu16PaintFinishIndex) == 0x0E &&
              offsetof(CarSelectOnlineSelectCarAction, mbFinalSelection) == 0x10),
              "action 84 is posted with size 24");

// Carry out an invite or join: GameStateModule::ProcessGameEvents copies the whole 0x9C-byte
// parameter block into the action.
struct PerformInviteAction : public GameAction<E_ACTION_PERFORM_INVITE>
{
    ::BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams mInviteParams;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(PerformInviteAction) == 0x9C), "action 95 is posted with size 0x9C");

// Hand the invite to the other modules to prepare for it: GameStateInviteManager::Update posts the manager's
// whole 0x9C-byte parameter block (DWARF BrnGameActions.h:1922, member mInviteParams :1924).
struct StartPrepareForInviteAction : public GameAction<E_ACTION_START_PREPARE_FOR_INVITE>
{
    ::BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams mInviteParams;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(StartPrepareForInviteAction) == 0x9C), "action 92 is posted with size 0x9C");

// The achievement count after a write. The console record is the count alone (4 bytes): the
// reference's earned-bit array is not carried; the achievement manager's WriteAchievements posts
// the population count of its earned bits.
struct AchievementsEarnedAction : public GameAction<E_ACTION_ACHIEVEMENTS_EARNED>
{
    s32 miAchivementCount;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(AchievementsEarnedAction) == 4), "action 209 is posted with size 4");

// [FX-GS 2026-09-23, crash-parity G11-D4] DecFIGS BrnGameActions.h:3242-3244. Producer
// HandleOnlineTeamTakedowns: `stw aggressor, var+0` @0x82344328, size 4.
struct TraitorousTakedownAction : public GameAction<E_ACTION_TRAITOROUS_TAKEDOWN>
{
    ::EActiveRaceCarIndex meAggrActiveRaceCarIndex;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(TraitorousTakedownAction) == 4), "X360 posts action 166 with size 4");

// ARTIST HUDMessageLogic::GenerateOnlineBlueTeamEscapingMessage / ::GenerateOnlineBlueTeamAreBehindYouMessage
// post only an unwritten byte (AddEvent ids 162/163, size 1). The action type itself carries the meaning.
struct BlueTeamIsEscapingAction : public GameAction<E_ACTION_BLUE_TEAM_IS_ESCAPING>
{
};
CGS_STATIC_ASSERT((sizeof(BlueTeamIsEscapingAction) == 1), "X360 posts action 162 with size 1");

struct BlueTeamIsBehindYouAction : public GameAction<E_ACTION_BLUE_TEAM_IS_BEHIND_YOU>
{
};
CGS_STATIC_ASSERT((sizeof(BlueTeamIsBehindYouAction) == 1), "X360 posts action 163 with size 1");

// DecFIGS BrnGameActions.h:3272-3276 names the fields. ARTIST
// GenerateOnlineLeaderMilestoneMessage @0x82395548 writes the X360 order
// {metres f32 @+0, active-car index @+4, miles bool @+8}, then posts 164/12 bytes.
struct LeaderReachedBoundaryAction : public GameAction<E_ACTION_LEADER_REACHED_BOUNDARY>
{
    f32                   mfDistanceInMetres;   // +0x00 (ARTIST)
    ::EActiveRaceCarIndex meRaceCarIndex;       // +0x04 (ARTIST)
    bool                  mbIsBoundaryInMiles;  // +0x08 (ARTIST)
};
CGS_STATIC_ASSERT((sizeof(LeaderReachedBoundaryAction) == 12 &&
              offsetof(LeaderReachedBoundaryAction, mfDistanceInMetres) == 0 &&
              offsetof(LeaderReachedBoundaryAction, meRaceCarIndex) == 4 &&
              offsetof(LeaderReachedBoundaryAction, mbIsBoundaryInMiles) == 8),
              "ARTIST action 164 producer record: f32, race-car index, bool");

// [FX-GS 2026-09-23, crash-parity G11-D4] DecFIGS BrnGameActions.h:5417-5419. Producer
// HandleOnlineTeamTakedowns: `stw GetNetworkPlayerID(aggressor), var+0` @0x82344368, size 4.
struct SwitchBurningHomeRunRunnerAction : public GameAction<E_ACTION_SWITCH_BURNING_HOME_RUN_RUNNER>
{
    BrnNetwork::NetworkPlayerID mNewRunnerPlayerID;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(SwitchBurningHomeRunRunnerAction) == 4), "X360 posts action 167 with size 4");

// =============================================================================================
// [takedown wave 2026-09-02] The five records BrnGameState::TakedownManager posts
// (BrnTakedownManager.cpp). Names from the DecFIGS DWARF; LAYOUTS from the X360 producers'
// stack stores (which differ from the DWARF declaration order in two places, noted inline).
// =============================================================================================

// DWARF BrnGameActions.h:707-709. Producer TakedownManager::UpdatePlayerResetStatus @0x82388D9C
// `stfs f0, var_B0` (the clamped takedown speed) -> AddEvent(.., 3, 4). Consumer
// RaceCarEntityModule::HandleGameActions @0x8230BE08 case 3: RequestResetOnTrack(player, 1,
// record float, 0.0).
struct ResetPlayerCarOnTrackAction : public GameAction<E_ACTION_RESET_PLAYER_CAR_ON_TRACK>
{
    f32 mfSpeed;   // +0x00  m/s, clamped to [KF_MIN_SPEED_FOR_PLAYER_RESET, KF_MAX_SPEED_FOR_PLAYER_RESET]
};
CGS_STATIC_ASSERT((sizeof(ResetPlayerCarOnTrackAction) == 4), "X360 posts action 3 with size 4");


// DWARF BrnGameActions.h:1627-1633 names the four members; the X360 producer puts the INDEX FIRST
// (the DWARF lists the three bools before it): StartTakedownCamera @0x82388E30 `stw victim, +0x00`,
// @0x82388E20 `stb 1, +0x04`, @0x82388E28 `stb 0, +0x05`, @0x82388E38 `stb (type == E_TAKEDOWN_REVENGE),
// +0x06` -> AddEvent(.., 6, 8). EndTakedownCamera / ClearAllTakedowns post the same record with
// {-1, 0, 0, 0} (camera off).
struct SetTakedownCameraAction : public GameAction<E_ACTION_SET_TAKEDOWN_CAMERA_STATE>
{
    EActiveRaceCarIndex meFocusOnRaceCarIndex;   // +0x00  the victim; E_ACTIVE_RACE_CAR_INDEX_INVALID == none
    bool                mbActive;                // +0x04
    bool                mbIsSignature;           // +0x05  always 0 on this build's producers
    bool                mbIsRevengeTakedown;     // +0x06
    u8                  muPad07;                 // +0x07  tail pad; the console never writes it
};
CGS_STATIC_ASSERT((sizeof(SetTakedownCameraAction) == 8 &&
              offsetof(SetTakedownCameraAction, mbActive) == 4 &&
              offsetof(SetTakedownCameraAction, mbIsRevengeTakedown) == 6),
              "X360 posts action 6 with size 8; index at +0, flags at +4/+5/+6 (@0x82388E20..E38)");

// DWARF BrnGameActions.h:1645-1650 {meCarControl, mDriveThruBoxRegion, mbIsDriveThru, mfMaxResetSpeed};
// the X360 record is 48 bytes with the FLOAT BEFORE THE BOOL. Layout from the one producer that
// writes every field, DriveThruManager::SetPlayerCarDriver @0x823867A0: `stw selector, +0x00`, the
// 9-dword BoxRegion copy loop into +0x04..+0x27 (@0x823867F8), `stfs f1, +0x28` (max speed),
// `stb 1, +0x2C` (is drive-thru). The takedown-camera producers (StartTakedownCamera @0x82388E58,
// EndTakedownCamera @0x82388F58, ClearAllTakedowns @0x82389024) write only +0x00 and +0x2C.
// The box region is kept as the console's 36-byte wire span: the host BrnTrigger::BoxRegion is
// 16-aligned and larger, so it cannot be embedded here at +0x04 (BrnRegion.h is deliberately not
// included by this header; DriveThruManager memcpy's its 36 bytes in).
struct SetPlayerCarDriverAction : public GameAction<E_ACTION_SET_PLAYER_CAR_DRIVER>
{
    BrnWorld::CarControl meCarControl;             // +0x00  1 == entity module (player), 2 == AI module
    u8                   maDriveThruBoxRegion[36]; // +0x04  the 9-dword BoxRegion image (drive-thru producer only)
    f32                  mfMaxResetSpeed;          // +0x28
    bool                 mbIsDriveThru;            // +0x2C
    u8                   maPad2D[3];               // +0x2D  tail pad to 48
};
CGS_STATIC_ASSERT((sizeof(SetPlayerCarDriverAction) == 48 &&
              offsetof(SetPlayerCarDriverAction, mfMaxResetSpeed) == 0x28 &&
              offsetof(SetPlayerCarDriverAction, mbIsDriveThru) == 0x2C),
              "X360 posts action 7 with size 48; max speed at +0x28, drive-thru flag at +0x2C");

// DWARF BrnGameActions.h:2136-2138. Producer TakedownManager::StartTakedownCamera @0x82388EBC
// `stfs (camera time + KF_POST_TAKEDOWN_INVULNERABLE_TIME), +0x00` -> AddEvent(.., 111, 4).
// Consumer RaceCarEntityModule::HandleGameActions case 111: ActiveRaceCar+1828 = record float.
struct PlayerInvulnerableAction : public GameAction<E_ACTION_PLAYER_INVULNERABLE>
{
    f32 mfInvulnerableTime;   // +0x00  seconds
};
CGS_STATIC_ASSERT((sizeof(PlayerInvulnerableAction) == 4), "X360 posts action 111 with size 4");

// DWARF BrnGameActions.h:3586-3589. Producer TakedownManager::EndTakedownCamera @0x82388F80
// `stw meCurrentVictimActiveRaceCarIndex, +0x00` -> AddEvent(.., 121, 4). Consumer
// RaceCarEntityModule::HandleGameActions case 121: RemoveRaceCar(that car) then reset the player.
struct ShutdownFinishedAction : public GameAction<E_ACTION_SHUTDOWN_FINISHED>
{
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00  the rival that was shut down
};
CGS_STATIC_ASSERT((sizeof(ShutdownFinishedAction) == 4), "X360 posts action 121 with size 4");

// ---- [takedown wave 2026-09-02, agent T2] the two records the detect chain itself posts ----------

// DWARF BrnGameActions.h:4020 (OnPlayerTakedownAction). Producer TakedownManager::ProcessTakedownEvent
// @0x82393FAC: `stw r3(GetGlobalRaceCarIndex(victim)), record+0`, posted with size 4.
struct OnPlayerTakedownAction : public GameAction<E_ACTION_ON_PLAYER_TAKEDOWN>
{
    EGlobalRaceCarIndex meVictimGlobalRaceCarIndex;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(OnPlayerTakedownAction) == 4), "X360 posts action 14 with size 4");

// DWARF BrnGameActions.h:3568-3574 (ShutdownAction). Producer TakedownManager::ProcessTakedownEvent
// @0x823940AC..0x823940D0: `ld r11,0x10(event)` (the takedown event's mVictimCarID) -> `std record+0`,
// `stw victimIndex, record+0x10`, posted with size 24 (`li r6,0x18`). The console never writes mRivalID
// (+8): the slot is stack residue on the wire (the MarkedManInterface table the same frame reused).
struct ShutdownAction : public GameAction<E_ACTION_SHUTDOWN>
{
    CgsID               mVictimCarID;    // +0x00
    CgsID               mRivalID;        // +0x08  (unwritten by the X360 producer)
    EActiveRaceCarIndex meVictimIndex;   // +0x10
                                         // +0x14..+0x17 tail padding
};
CGS_STATIC_ASSERT((sizeof(ShutdownAction) == 24 &&
              offsetof(ShutdownAction, mRivalID) == 8 &&
              offsetof(ShutdownAction, meVictimIndex) == 0x10),
              "X360 posts action 120 with size 24; victim car id @+0, victim index @+0x10");

// =============================================================================================
// ADDITIVE (aiwave lane A7, 2026-09-03) -- the four records BrnAI::AIModule::HandleGameActions
// @0x82791FD0 reads and this header did not carry. Every field below is a load the AI arm
// actually performs; each record's declared extent stops at the last byte that consumer reads,
// which is stated per struct. Nothing beyond that is guessed at.
// =============================================================================================

// ---- 35 -------------------------------------------------------------------------------------
// The action-35 NOTIFY record (E_ACTION_FINISHED_MODE_NOTIFY, X360 size 1 -- see this enum's own
// banner above; it is NOT the 48-byte FinishedModeAction of action 36). Its ONE byte is read by
// AIModule::OnModeFinished @0x8277B970 (`lbz r11, 0(r30)` @0x8277B9DC) and picks the player car's
// post-race behaviour: E_AI_BEHAVIOUR_POST_RACE_WIN (9) when set, E_AI_BEHAVIOUR_POST_RACE_LOSE
// (10) when clear.
// [FLAG name] the DWARF spells AIModule::OnModeFinished's parameter `const FinishedModeAction*`,
// which is the 48-byte record's name; action 35's posted size is 1 and the consumer reads only
// byte 0, so the two are not the same record on this build. The member name below is this tree's,
// taken from what the consumer does with it. DELETE-WHEN a producer of action 35 is reconstructed
// and names the byte.
struct FinishedModeNotifyAction : public GameAction<E_ACTION_FINISHED_MODE_NOTIFY>
{
    bool mbPlayerWon;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(FinishedModeNotifyAction) == 1), "X360 posts action 35 with size 1");

// ---- 114 ------------------------------------------------------------------------------------
// DWARF BrnAIModule.h:251 names AIModule::OnRaceCarReachedFinish's parameter
// `const RaceCarReachedFinishAction*`; this is that record. The AI consumer @0x8277B8D0 reads ONE
// field -- `lwz r4, 0(r30)` @0x8277B8F0, straight into AIModule::GetAICar, i.e. a global race-car
// index. The X360 posts action 114 with size 8 (this enum's own band note above), so the record
// carries four more bytes this consumer never touches.
struct RaceCarReachedFinishAction : public GameAction<E_ACTION_RACE_CAR_REACHED_FINISH>
{
    ::EGlobalRaceCarIndex meGlobalRaceCarIndex;   // +0x00
    s32                   miFinishPosition;       // +0x04  DWARF BrnGameActions.h:2296; TransmitAndIncrementFinishReached
                                                  //        stores it (`stw r?, 0x64(r1)` @0x82342628); unread by the AI consumer
};
CGS_STATIC_ASSERT((sizeof(RaceCarReachedFinishAction) == 8), "X360 posts action 114 with size 8");

// ---- 99 -------------------------------------------------------------------------------------
// AIModule::HandleGameActions jump-table case 92 (== type 99), asm 0x82792504..0x82792534:
// `lbz r11, 0(r27)` twice -- once to pick the BuzzBy junkyard flag, once as AICar::
// SetIsInJunkyard's argument. Only byte 0 is read.
struct DriveThruJunkYardAction : public GameAction<E_ACTION_DRIVE_THRU_JUNK_YARD>
{
    bool mbIsInJunkYard;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(DriveThruJunkYardAction) == 1),
              "the AI consumer of action 99 reads one byte at +0");

// ---- 131 ------------------------------------------------------------------------------------
// AIModule::HandleGameActions jump-table case 124 (== type 131), asm 0x8279237C..0x8279239C:
// `lwz r4, 0(r27)` -> AIModule::GetAIDriver, `lfs f1, 4(r27)` -> AICar::SetRoadRageMadness.
// DWARF h:3550 (members h:3552/:3553, the DWARF's own spellings).
struct UpdateRoadRageMadnessAction : public GameAction<E_ACTION_UPDATE_ROAD_RAGE_MADNESS>
{
    ::EActiveRaceCarIndex mActiveRaceCarID;       // +0x00
    f32                   mRoadRageMadnesss;      // +0x04
};
CGS_STATIC_ASSERT((sizeof(UpdateRoadRageMadnessAction) == 8),
              "the AI consumer of action 131 reads +0 (s32) and +4 (f32)");

// ---- 50 -------------------------------------------------------------------------------------
// AIModule::HandleGameActions jump-table case 43 (== type 50), asm 0x827923E4..0x82792440. The arm
// copies the record straight into a RouteMapModuleIO::RaceRouteRequest and AddEventSafe's it:
//   lvx  v0, r0, r27           -> request.mStartPosition      (record +0x00, 16B)
//   lvx  v0, r27, 0x10         -> request.mEndPosition        (record +0x10, 16B)
//   lhz  r10, 0x20(r27)        -> request.muStartSectionIndex (record +0x20)
//   lhz  r10, 0x22(r27)        -> request.muEndSectionIndex   (record +0x22)
//   lhz  r11, 0x24(r27)        -> request.muEventId           (record +0x24)
//   lwz  r11, 0x28(r27) (sth)  -> request.muOwnerId           (record +0x28: WORD load, HALFWORD store)
// and zeroes the request's block-section count / quality / distance function / shortcut flag.
// The last byte the consumer touches is +0x2B; whatever follows it is not read here.
// DWARF BrnGameActions.h:1749..1759 (members verbatim). Producer GameStateModule::SendRouteRequestAction 0x82381DC8
// fills maPositions[i] / maSectionIndices[i] by the point index (0x82381FC8 / 0x82381FCC).
// meRequestOwner: DWARF types it BrnAI::RouteMapModuleIO::RequestOwner; held as its s32 width here so this header
// does not pull the route-map IO header into every includer (the consumer 0x827923EC reads the word).
struct RequestRouteInfoAction : public GameAction<E_ACTION_REQUEST_ROUTE_INFO>
{
    static const s32 KI_MAX_POINTS = 2;   // :1752

    Vector3 maPositions[KI_MAX_POINTS];        // +0x00  :1754
    u16     maSectionIndices[KI_MAX_POINTS];   // +0x20  :1755
    u16     mu16EventID;                       // +0x24  :1757
                                               // +0x26 .. +0x27 alignment
    s32     meRequestOwner;                    // +0x28  :1759
};
CGS_STATIC_ASSERT((offsetof(RequestRouteInfoAction, maSectionIndices) == 0x20 &&
              offsetof(RequestRouteInfoAction, mu16EventID)      == 0x24 &&
              offsetof(RequestRouteInfoAction, meRequestOwner)   == 0x28),
              "action-50 offsets are the @0x827923E4 consumer loads");


// =============================================================================================
// [network wave N1] the action records BrnGameModule::BridgeGameStateToNetwork reads, plus the
// three the network-to-world translation posts. Offsets are the console's: the bridge's own loads
// (each arm copies the record member by member into a network IN-event) and the producers'
// stores. Records holding a pointer are wider on the host; they are queued with sizeof().
// =============================================================================================

// 1 -- the car the player now drives (telemetry "car model").
struct GuiUpdatePlayerCarIDAction : public GameAction<E_ACTION_GUI_UPDATE_PLAYER_CAR_ID>
{
    CgsID mPlayerCarID;                                        // +0x00
};
CGS_STATIC_ASSERT((sizeof(GuiUpdatePlayerCarIDAction) == 8), "GuiUpdatePlayerCarIDAction is 8 bytes");

// 4 -- the AI opponent car ids for the car the player now drives. DWARF BrnGameActions.h:726 declares
// `Array<CgsID,7u> maOpponents`; GameStateModule::OnPlayerCarChange posts 64 bytes (0x82396CDC: li r6,0x40),
// seven 8-byte ids plus the count word. The array is spelled with the signed 64-bit element ARTIST's own
// symbol names (`Array<__int64,7>::Append` 0x8235C7C8).
struct SetPlayerOpponentsAction : public GameAction<E_ACTION_SET_PLAYER_OPPONENTS>
{
    CgsContainers::Array<s64, 7> maOpponents;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(SetPlayerOpponentsAction) == 64), "SetPlayerOpponentsAction is 64 bytes");

// 112 -- the district/county the player has just entered.
struct WorldRegionChangeAction : public GameAction<E_ACTION_WORLD_REGION_CHANGE>
{
    BrnWorld::WorldRegion mNewWorldRegion;                     // +0x00 (8)
};
CGS_STATIC_ASSERT((sizeof(WorldRegionChangeAction) == 8), "WorldRegionChangeAction is 8 bytes");

// 113 -- posted by ModeManager::TransmitAndIncrementCheckPointsReached (size 16). The bridge
// forwards the checkpoint index (+0x08) when the local-player flag (+0x0E) is set.
struct RaceCarReachedCheckpointAction : public GameAction<E_ACTION_RACE_CAR_REACHED_CHECKPOINT>
{
    EActiveRaceCarIndex meActiveRaceCarIndex;                  // +0x00
    EGlobalRaceCarIndex meGlobalRaceCarIndex;                  // +0x04
    s32                 miCheckPointIndex;                     // +0x08
    u16                 muNextCheckpointAISectionIndex;        // +0x0C
    bool                mbIsLocalPlayer;                       // +0x0E
};
CGS_STATIC_ASSERT((sizeof(RaceCarReachedCheckpointAction) == 16), "RaceCarReachedCheckpointAction is 16 bytes");

// 118 -- DWARF BrnGameActions.h:3288: the per-checkpoint distance-to-finish table
// ModeManager::TransmitCheckPointDistancesToFinishLine posts once per mode (li r6,0x44 at
// 0x82342074: 16 floats + the Array count word).
struct SetWayPointDistancesToFinishAction : public GameAction<E_ACTION_SET_WAYPOINT_DISTANCES_TO_FINISH>
{
    CgsContainers::Array<f32, 16> maDistances;                 // :3291
};
CGS_STATIC_ASSERT((sizeof(SetWayPointDistancesToFinishAction) == 68), "SetWayPointDistancesToFinishAction is 68 bytes");

// 168 -- a burnout-skillz update. The bridge copies the 56-byte skillz block, the player id at
// +0x3C, and turns the flags word at +0x38 into the network event's send type.
struct BurnoutSkillzAction : public GameAction<E_ACTION_BURNOUT_SKILLZ>
{
    static const s32 KI_ACTION_TYPE_SEND_TO_SINGLE_PLAYER = 1;
    static const s32 KI_ACTION_TYPE_SEND_TO_ALL_PLAYERS   = 2;
    static const s32 KI_ACTION_TYPE_UPDATED_VALUE         = 4;
    static const s32 KI_ACTION_TYPE_SHOW_HUD_MESSAGE      = 8;

    BurnoutSkillzData           mBurnoutSkillzData;            // +0x00 (56)
    s32                         miActionFlags;                 // +0x38
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;              // +0x3C
    EActiveRaceCarIndex         meActiveRaceCarIndex;          // +0x40
};
CGS_STATIC_ASSERT((offsetof(BurnoutSkillzAction, miActionFlags) == 0x38 &&
              offsetof(BurnoutSkillzAction, mNetworkPlayerID) == 0x3C),
              "BurnoutSkillzAction flag / player-id offsets");

// 169 -- DWARF BrnGameActions.h:5460 (members :5472..:5475; the update-type enum :5463). X360 size and
// offsets attested by the producers BurnoutSkillzManager::ProcessNewRoadScore (823454BC..82345554)
// and ProcessNetworkRoadRulePB (823458EC..82345968): road id +0, update type +8, skill +12, new
// owner +16, posted with size 24.
struct BurnoutRoadRulesSkillzAction : public GameAction<E_ACTION_ROAD_RULES_SKILLZ>
{
    enum EBurnoutSkillzUpdateType
    {
        E_BURNOUT_SKILLZ_UPDATE_TYPE_X_BEAT_YOUR = 0,
        E_BURNOUT_SKILLZ_UPDATE_TYPE_X_GOT       = 1,
        E_BURNOUT_SKILLZ_UPDATE_TYPE_YOU_GOT     = 2,
        E_BURNOUT_SKILLZ_UPDATE_TYPE_COUNT       = 3
    };

    CgsID                               mRoadID;        // +0x00 (:5472)
    EBurnoutSkillzUpdateType            meUpdateType;   // +0x08 (:5473)
    BurnoutSkillzData::EBurnoutSkillType meSkill;       // +0x0C (:5474)
    ::EActiveRaceCarIndex               meNewOwner;     // +0x10 (:5475)
};
CGS_STATIC_ASSERT((sizeof(BurnoutRoadRulesSkillzAction) == 24 &&
              offsetof(BurnoutRoadRulesSkillzAction, meUpdateType) == 8 &&
              offsetof(BurnoutRoadRulesSkillzAction, meSkill) == 12 &&
              offsetof(BurnoutRoadRulesSkillzAction, meNewOwner) == 16),
              "X360 posts action 169 with size 24");

// 213 -- the payback-mugshot step (32 bytes). The console puts the road id FIRST; the
// MugshotManager's producers and the bridge's loads agree on this order.
struct PaybackMugshotAction : public GameAction<E_ACTION_PAYBACK_MUGSHOT>
{
    CgsID               mRoadRuleBeatenRoadID;                 // +0x00
    EActiveRaceCarIndex meTakedownAggressorIndex;              // +0x08
    EActiveRaceCarIndex meTakedownVictimIndex;                 // +0x0C
    EMugshotResponse    meMugshotResponse;                     // +0x10
    EImageType          meImageType;                           // +0x14
    bool                mbIsTakedownAggressorLocalPlayer;      // +0x18
    bool                mbMugshotRequiresBroadcast;            // +0x19
};
CGS_STATIC_ASSERT((sizeof(PaybackMugshotAction) == 32), "PaybackMugshotAction is posted as 32 bytes");
CGS_STATIC_ASSERT((offsetof(PaybackMugshotAction, meMugshotResponse) == 0x10 &&
              offsetof(PaybackMugshotAction, mbIsTakedownAggressorLocalPlayer) == 0x18),
              "PaybackMugshotAction console offsets");

// 214 -- abort an in-flight mugshot capture (16 bytes, the MugshotManager's post). The bridge
// forwards only the event tag.
struct AbortMugshotCaptureAction : public GameAction<E_ACTION_ABORT_MUGSHOT_CAPTURE>
{
    EActiveRaceCarIndex meTakedownAggressorIndex;              // +0x00
    EActiveRaceCarIndex meTakedownVictimIndex;                 // +0x04
    EImageType          meImageType;                           // +0x08
    bool                mbIsTakedownAggressorLocalPlayer;      // +0x0C
};
CGS_STATIC_ASSERT((sizeof(AbortMugshotCaptureAction) == 16), "AbortMugshotCaptureAction is posted as 16 bytes");

// 215 -- a payback has started (the bridge forwards +0x04 / +0x08).
struct PaybackActivatedAction : public GameAction<E_ACTION_PAYBACK_ACTIVATED>
{
    BrnNetwork::EPaybackType mePaybackType;                    // +0x00
    EActiveRaceCarIndex      mePaybackAggressorIndex;          // +0x04
    EActiveRaceCarIndex      mePaybackVictimIndex;             // +0x08
};

// 211 / 212 -- empty signals, posted as one byte (DWARF typedefs).
typedef GameAction<E_ACTION_PAYBACK_LOST>             PaybackLostAction;
typedef GameAction<E_ACTION_PAYBACK_VICTIM_LEFT_GAME> PaybackVictimLeftGameAction;

// 216 -- a payback on the local player is over (DWARF h:3147, no members).
struct PaybackOverAction : public GameAction<E_ACTION_PAYBACK_OVER>
{
};

// 217 -- a payback succeeded.
struct PaybackSucceededAction : public GameAction<E_ACTION_PAYBACK_SUCCEEDED>
{
    EActiveRaceCarIndex mePaybackAggressorIndex;               // +0x00
    EActiveRaceCarIndex mePaybackVictimIndex;                  // +0x04
};

// 225 / 226 -- empty signals, posted as one byte.
typedef GameAction<E_ACTION_LOCAL_PLAYER_DISCONNECTED> LocalPlayerDisconnectedAction;
typedef GameAction<E_ACTION_LOCAL_PLAYER_LEFT_GAME>    LocalPlayerLeftGameAction;

// 227 -- the new rich-presence string (the bridge copies at most 100 bytes).
struct UpdateRichPresence : public GameAction<E_ACTION_UPDATE_RICH_PRESENCE>
{
    char macNewPresenceData[100];                              // +0x00
};

// 228 -- one telemetry record, forwarded whole.
struct TelemetryAction : public GameAction<E_ACTION_SEND_TELEMETRY>
{
    BrnNetwork::BrnNetworkModuleIO::TelemetryData mEventData;  // +0x00 (20)
};
CGS_STATIC_ASSERT((sizeof(TelemetryAction) == 20), "TelemetryAction is 20 bytes");

// 232 -- road-rules scores to fetch. Console 16 bytes; the street-manager pointer at +0x0C is
// 8 bytes on the host (+0x10).
struct RoadRulesChallengeScoresAction : public GameAction<E_ACTION_ROAD_RULES_CHALLENGE_SCORES>
{
    void Construct(u64 lu64RoadRulesID, u32 luTimeStamp, StreetManager* lpStreetManager)
    {
        mu64RoadRulesID                    = lu64RoadRulesID;
        muTimeStampOfLastRoadRulesDownload = luTimeStamp;
        mpStreetManager                    = lpStreetManager;
    }
    StreetManager* GetStreetManager() const                   { return mpStreetManager; }
    u32            GetTimeStampOfLastRoadRulesDownload() const { return muTimeStampOfLastRoadRulesDownload; }
    u64            GetRoadRulesID() const                     { return mu64RoadRulesID; }

private:
    u64            mu64RoadRulesID;                            // +0x00
    u32            muTimeStampOfLastRoadRulesDownload;         // +0x08
    StreetManager* mpStreetManager;                            // +0x0C (console 4 bytes)
};

// 234 -- the server holds another profile's record: overwrite it. DWARF h:4303 (ARTIST 0x823493A4 posts size 1).
typedef GameAction<E_ACTION_ROAD_RULES_OVERWRITE_SERVER_RECORD> OverwriteServerRoadRulesRecordAction;

// 233 -- a new road-rules personal best.
struct RoadRulesPersonalBestAction : public GameAction<E_ACTION_ROAD_RULES_PERSONAL_BEST>
{
    BrnStreetData::ChallengePlayerScoreEntry mPersonalBestScore;  // +0x00 (40)
    BrnNetwork::Road::ChallengeIndex         mChallengeIndex;     // +0x28
    bool                                     mbLobbyPersonalBest; // +0x2C
};
CGS_STATIC_ASSERT((sizeof(RoadRulesPersonalBestAction) == 48), "RoadRulesPersonalBestAction is 48 bytes");

// 236 -- the traffic hulls to restart with (TranslateNetworkEventsToWorld copies 16 bytes).
struct RestartTrafficAction : public GameAction<E_ACTION_RESTART_TRAFFIC>
{
    u16 mau16ActveHulls[8];                                    // +0x00
};
CGS_STATIC_ASSERT((sizeof(RestartTrafficAction) == 16), "RestartTrafficAction is posted as 16 bytes");

// 239 -- show a player's gamer card, by name.
struct RequestGamerCardAction : public GameAction<E_ACTION_REQUEST_GAMERCARD>
{
    BrnNetwork::PlayerName mPlayerName;                        // +0x00 (16)
};

// Image-gallery actions 289..293. DecFIGS BrnGameActions.h:5295..5350 names the records;
// the GameStateImageManagerBase producers and ARTIST bridge pin the X360 values and record
// offsets. The producer TU still builds its byte-for-byte stack records; these shared types
// give the bridge the same fields and widths without changing those producer stores.
struct ImageGalleryRenderImageAction : public GameAction<E_ACTION_IMAGE_GALLERY_RENDER_IMAGE>
{
    const CgsNetwork::NetworkTexture* mpTexture;                // +0x00 (4B on X360)
    s32                               miTextureIndex;           // +0x04 (X360; native pointer width on PC)
};
CGS_STATIC_ASSERT((offsetof(ImageGalleryRenderImageAction, miTextureIndex) == sizeof(void*)),
              "render-image slot follows the native-width texture pointer");

struct ImageGalleryImageInfoAction : public GameAction<E_ACTION_IMAGE_GALLERY_IMAGE_INFO>
{
    CgsSystem::DateAndTime mCaptureDate;                        // +0x00 (12)
    BrnWorld::WorldRegion  mWorldRegion;                        // +0x0C (8)
    s32                    miNumCaptures;                       // +0x14
    s32                    miSlotIndex;                         // +0x18
    CgsNetwork::PlayerName mPlayerName;                         // +0x1C (16)
    bool                   mbLocked;                            // +0x2C
    bool                   mbHasDeleted;                        // +0x2D
};
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, mCaptureDate) == 0x00), "capture date@0x00");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, mWorldRegion) == 0x0C), "world region@0x0C");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, miNumCaptures) == 0x14), "capture count@0x14");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, miSlotIndex) == 0x18), "slot@0x18");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, mPlayerName) == 0x1C), "player name@0x1C");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, mbLocked) == 0x2C), "locked@0x2C");
CGS_STATIC_ASSERT((offsetof(ImageGalleryImageInfoAction, mbHasDeleted) == 0x2D), "deleted@0x2D");
CGS_STATIC_ASSERT((sizeof(ImageGalleryImageInfoAction) == 0x30), "image-info action is 48 bytes");

struct ImageGalleryCountAction : public GameAction<E_ACTION_IMAGE_GALLERY_COUNT_ACTION>
{
    EImageGalleryType meImageType;                              // +0x00
    s32               miUsedCount;                              // +0x04
};
CGS_STATIC_ASSERT((sizeof(ImageGalleryCountAction) == 8), "gallery-count action is 8 bytes");

struct ImageGalleryDataAction : public GameAction<E_ACTION_IMAGE_GALLERY_DATA_ACTION>
{
    EImageGalleryType      meImageType;                         // +0x00
    // DWARF declares FastBitArray<30> (PS3); the X360 gallery holds 20 images (ImageGalleryState::KI_MAX_IMAGES) and
    // its inlined IsBitSet streams "max bits: 20" (ARTIST 0x8248B8F8, count 0x14), so the record the GUI event copies
    // this field into is FastBitArray<20> (still one u64 field).
    CgsContainers::FastBitArray<20> mActiveBitArray;             // +0x08 (one u64 field)
};
CGS_STATIC_ASSERT((offsetof(ImageGalleryDataAction, mActiveBitArray) == 8),
              "gallery-data bit array follows the four-byte enum and four-byte alignment gap");
CGS_STATIC_ASSERT((sizeof(ImageGalleryDataAction) == 16), "gallery-data action is 16 bytes");

struct ImageGalleryLoadCompleteAction : public GameAction<E_ACTION_IMAGE_GALLERY_LOAD_COMPLETE> {};
CGS_STATIC_ASSERT((sizeof(ImageGalleryLoadCompleteAction) == 1), "gallery-load-complete action is one byte");

// ARTIST action294 is posted by GameStateImageManagerBase::RequestImageSave. The original
// {file id, size, 32-bit buffer pointer, trailing word} record is 16 bytes; the pointer widens
// on the PC host, moving the untouched trailing word from X360 +0x0C to host +0x10.
struct ImageSaveRequestAction
{
    s32   miFileID;        // X360 +0x00
    s32   miTextureSize;   // X360 +0x04
    char* mpTextureBuffer; // X360 +0x08 (host-native pointer)
    s32   miPad0C;         // X360 +0x0C; producer leaves it unwritten
};
CGS_STATIC_ASSERT((offsetof(ImageSaveRequestAction, mpTextureBuffer) == 0x08),
              "action294 image pointer follows id and size");

// 294 -- GameStateImageManagerBase::RequestImageSave (0x82384A44, 16 bytes). DWARF h:5370.
struct SaveImageAndAutoSaveAction : public GameAction<E_ACTION_SAVE_IMAGE_AND_AUTOSAVE>
{
    CgsGui::ImageFileInfo mImageFileInfo;                      // +0x00
};

// 295 -- the image files to read (0x82384304, 48 bytes). DWARF h:5384.
struct LoadImageFilesAction : public GameAction<E_ACTION_LOAD_IMAGES>
{
    CgsGui::ImageFileInfo maImageFileInfo[3];                  // +0x00
};

// 296 -- decode a received DXT image. Console 20 bytes; the texture pointer is 8 bytes on the
// host, so the name lands at +0x08 here.
struct DXTDecodeImageAction : public GameAction<E_ACTION_DXT_DECODE_IMAGE>
{
    CgsNetwork::NetworkTexture* mpTextureToDecode;             // +0x00 (console 4 bytes)
    BrnNetwork::PlayerName      mPlayerName;                   // +0x04 on the console
};

// 31 -- ModeManager::MarkedManLoaded (size 8). Reference record; the bridge forwards it verbatim.
struct MarkedManLoadedAction : public GameAction<E_ACTION_MARKED_MAN_LOADED>
{
    EGameModeType meGameMode;                                  // +0x00
    bool          mbMovingBetweenLobbyModes;                   // +0x04
};
CGS_STATIC_ASSERT((sizeof(MarkedManLoadedAction) == 8), "MarkedManLoadedAction is posted as 8 bytes");

// ---- FLAG: the four console-only records (no reference names; see the enumerators) -----------
// 18 -- ModeManager::ShowModeResults' score for the leaderboard upload (16 bytes). Named after
// the bridge's assert local.
struct ModeScoreLeaderboardAction : public GameAction<E_ACTION_EVENT_SCORE_TO_UPLOAD>
{
    CgsID         mEventID;                                    // +0x00
    EGameModeType meGameModeType;                              // +0x08
    s32           miScore;                                     // +0x0C
};
CGS_STATIC_ASSERT((sizeof(ModeScoreLeaderboardAction) == 16), "ModeScoreLeaderboardAction is posted as 16 bytes");

// 19 -- the profile's scores still waiting for upload, by pointer (console 4 bytes).
struct NonUploadedModeScoresAction : public GameAction<E_ACTION_NON_UPLOADED_MODE_SCORES>
{
    const CgsContainers::Array<BrnNetwork::LocalEventScoreUploadData, 49>* mpNonUploadedScores;   // +0x00
};

// 20 -- the local player's current stunt score (4 bytes).
struct StuntScoreUpdatedAction : public GameAction<E_ACTION_STUNT_SCORE_UPDATED>
{
    s32 miStuntScore;                                          // +0x00
};
CGS_STATIC_ASSERT((sizeof(StuntScoreUpdatedAction) == 4), "StuntScoreUpdatedAction is 4 bytes");

// 21 -- the 8-byte stunt-multiplier record StuntModeScoring::PreWorldUpdate copies out of its
// scorer (+0x6C word, +0x78 / +0x7A halves). The network side sends it whole as the stunt
// multiplier message's multiplier-info blob: it IS that message's MultiplierInfo (the pack ranges
// are the field meanings), the same type CarScoreData and the network event carry.
struct StuntMultiplierAction : public GameAction<E_ACTION_STUNT_MULTIPLIER>
{
    BrnNetwork::StuntMultiplierMessage::MultiplierInfo mMultiplierInfo;   // +0x00 (8)
};
CGS_STATIC_ASSERT((sizeof(StuntMultiplierAction) == 8), "StuntMultiplierAction is posted as 8 bytes");

// 299 -- show a player's gamer card, by 64-bit player id (8 bytes).
struct ShowGamerCardForXuidAction : public GameAction<E_ACTION_SHOW_GAMERCARD_FOR_XUID>
{
    u64 mu64Xuid;                                              // +0x00
};
CGS_STATIC_ASSERT((sizeof(ShowGamerCardForXuidAction) == 8), "ShowGamerCardForXuidAction is 8 bytes");
}
}

#ifndef CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE
#define CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h"   // the header-inline accessors' assert path
#endif
#ifndef CGS_ARTIST_BRNGAMEACTIONS_H_FILE
#define CGS_ARTIST_BRNGAMEACTIONS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameActions.h"   // the header-inline accessors' assert path
#endif
#ifndef CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE
#define CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE "..\\..\\..\\GameSource\\GameState/BrnGameActions.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x8230FE98. Range-checked setter for the disconnected player's active-race-car slot.
inline void RemotePlayerDisconnectedAction::SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
        "( leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 ) && ( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )",
            CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6360 /* ARTIST 0x8230FECC */);


    meActiveRaceCarIndex = leActiveRaceCarIndex;
}

// X360 0x8230FF00. Store the disconnected player's network id (must not be the invalid sentinel).
inline void RemotePlayerDisconnectedAction::SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lPlayerID)
{
    CGS_ASSERT_AT(lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
        "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6374 /* ARTIST 0x8230FF2C */);


    mPlayerID = lPlayerID;
}

// X360 0x823551F0. Bounds-checked setter for the added player's scoring slot.
inline void OnlinePlayerAddedAction::SetPlayerScoringIndex(EPlayerScoringIndex lePlayerScoringIndex)
{
    CGS_ASSERT_AT(
        (lePlayerScoringIndex >= E_PLAYER_SCORING_INDEX_0) &&
        (lePlayerScoringIndex <  E_PLAYER_SCORING_INDEX_COUNT),
        "(lePlayerScoringIndex >= E_PLAYER_SCORING_INDEX_0) && (lePlayerScoringIndex < E_PLAYER_SCORING_INDEX_COUNT)",
            CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6390 /* ARTIST 0x82355224 */);


    mePlayerScoringIndex = lePlayerScoringIndex;
}

// X360 0x82355258. Range-checked setter for the removed online player's active-race-car slot.
// The assert streams "We have an invalid race car index here: <index>\n" (BrnGameActions.h:6497).
inline void OnlinePlayerRemovedAction::SetActiveRaceCarIndex(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_STREAM_AT((leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
               "We have an invalid race car index here: " << leActiveRaceCarIndex << "\n",
               CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6497);

    meActiveRaceCarIndex = leActiveRaceCarIndex;
}

// X360 0x823554B0. Store the player's overall progression rank + the four per-mode ranks. The two
// asserts bound the rank below the rank count and reject the "finished last rank" sentinel
// (verbatim file/line). liRankCount is assert-only (not stored). Void; return-result dropped.
inline void RankInfoResponseAction::SetProgressionRanks(s32 liPlayerRank, s32 liRankCount, s32 liOfflineRace,
                                                 s32 liRoadRage, s32 liStuntAttack, s32 liMarkedMan)
{
    CGS_ASSERT_AT(liPlayerRank < liRankCount,
        "liPlayerRank < liRankCount", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6879 /* ARTIST 0x823554EC */);

    CGS_ASSERT_AT(liPlayerRank != KI_PLAYER_HAS_FINISHED_LAST_RANK,
        "liPlayerRank != KI_PLAYER_HAS_FINISHED_LAST_RANK", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 6880 /* ARTIST 0x82355510 */);


    miPlayerRank  = liPlayerRank;
    miOfflineRace = liOfflineRace;
    miRoadRage    = liRoadRage;
    miStuntAttack = liStuntAttack;
    miMarkedMan   = liMarkedMan;
}

// X360 0x8230FDF0. Initialise a prepare-for-mode action payload: stamp the stage to "all in one",
// copy in the per-event GameModeParams, store the current round + "coming from online lobby" flag,
// and reset the per-player scoring slots + the disconnected-player table to their empty markers.
inline void PrepareForModeAction::Construct(const GameModeParams* lpGameModeParams,
                                     s32                    liCurrentRound,
                                     bool                   lbComingFromOnlineLobbyMode)
{
    CGS_ASSERT_AT(lpGameModeParams,
        "lpGameModeParams", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 1183 /* ARTIST 0x8230FE1C */);

    mePrepareForModeStage             = E_PFM_STAGE_ALL_IN_ONE;
    mGameModeParams                   = *lpGameModeParams;
    miCurrentRound                    = liCurrentRound;
    mbComingFromOnlineLobbyMode       = lbComingFromOnlineLobbyMode;
    mbFinishedOnlineEvent             = false;
    mbStartingFreeburnDueToPlayerJoin = false;
    miShotGroup                       = -1;

    for (s32 liIndex = 0; liIndex < KI_MAX_PLAYERS; ++liIndex)
    {
        maePlayerScoringIndex[liIndex]         = E_PLAYER_SCORING_INDEX_COUNT;
        maDisconnectedNetworkPlayerID[liIndex] = CgsNetwork::K_INVALID_PLAYER_ID;
    }

    miNumPlayersDisconnected = 0;
}

// X360 0x822A0198. Linear search of the disconnected-player table: true iff lNetworkPlayerID is one
// of the miNumPlayersDisconnected recorded ids. The two asserts bound the count to [0, 8).
inline bool PrepareForModeAction::GetPlayerDisconnected(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const
{
    CGS_ASSERT_AT(miNumPlayersDisconnected >= 0,
        "miNumPlayersDisconnected >= 0", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 1136 /* ARTIST 0x822A01C8 */);
    CGS_ASSERT_AT(miNumPlayersDisconnected < KI_MAX_DISCONNECTED_NETWORK_PLAYERS,
        "miNumPlayersDisconnected < BrnWorld::KI_MAX_ACTIVE_RACE_CARS", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 1137 /* ARTIST 0x822A01F0 */);

    for (s32 liIndex = 0; liIndex < miNumPlayersDisconnected; ++liIndex)
    {
        if (lNetworkPlayerID == maDisconnectedNetworkPlayerID[liIndex])
        {
            return true;
        }
    }
    return false;
}

// X360 0x8230FD60. Append a disconnected player's network id to the fixed-capacity disconnected-player
// list, then bump the count. The two asserts bound the count (>= 0 and < KI_MAX_ACTIVE_RACE_CARS - 1).
inline void PrepareForModeAction::SetPlayerDisconnected(BrnNetwork::NetworkPlayerID lPlayerID)
{
    CGS_ASSERT_AT(miNumPlayersDisconnected >= 0,
        "miNumPlayersDisconnected >= 0", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 1160 /* ARTIST 0x8230FD90 */);

    CGS_ASSERT_AT(miNumPlayersDisconnected < 7,
        "miNumPlayersDisconnected < (BrnWorld::KI_MAX_ACTIVE_RACE_CARS - 1)", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 1161 /* ARTIST 0x8230FDB8 */);


    maDisconnectedNetworkPlayerID[miNumPlayersDisconnected] = lPlayerID;
    ++miNumPlayersDisconnected;
}

// X360 0x82558580 (header-inline, DWARF BrnGameActions.h:6551 `int32_t liIndex`, the failing
// stream block on :6571 there). Look up a player's finishing position. Disconnected players report
// KI_POSITION_DISCONNECTED; otherwise linear-scan the position table for the id and return its slot.
// Reaching the end without a match streams "Player <id> has no result position.\n" (ARTIST line 6688)
// and returns the -1 sentinel.
inline s32 OnlineRoundResults::GetPosition(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const
{
    CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
               "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNGAMEACTIONS_H_FILE, 6670);

    // The loop test is a signed compare of the s32 index against the array length in both builds
    // (ARTIST 0x82558604 cmpw; the PS3 inline copy in LiveRevengeManager::HandleRoundResults 0x60D3C0,
    // BrnGameActions.h:6555, also cmpw where an s32 against the u32 GetLength would be cmplw).
    for (s32 liIndex = 0; liIndex < static_cast<s32>(maDisconnectedPlayers.GetLength()); ++liIndex)
    {
        if (maDisconnectedPlayers[liIndex] == lNetworkPlayerID)
        {
            return KI_POSITION_DISCONNECTED;
        }
    }

    for (s32 liPosition = 0; liPosition < KI_MAX_PLAYERS; ++liPosition)
    {
        if (maPlayerPosition[liPosition] == lNetworkPlayerID)
        {
            return liPosition;
        }
    }

    CGS_FAIL_STREAM_AT("Player " << lNetworkPlayerID << " has no result position.\n", CGS_ARTIST_BRNGAMEACTIONS_H_FILE, 6688);
    return KI_POSITION_DISCONNECTED;
}

// X360 0x8230F220. Store one online-race round (time {seconds,fraction} + distance). Guards: result
// must be an online-race, and liRoundIndex in range (the out-of-range guard streams a runtime
// "index: N rounds M" message through CgsStrStream, matching the X360).
inline void OnlineGameResults::SetRaceResults(s32 liRoundIndex, const CgsSystem::Time& lRoundTime, f32 lfRoundDistance)
{
    CGS_ASSERT_AT(E_MODE_ONLINE_RACE == miEventType, "E_MODE_ONLINE_RACE == meEventType", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2131);

    CGS_ASSERT_STREAM_AT(liRoundIndex < miNumberOfRounds,
                         "index: " << liRoundIndex << " rounds " << miNumberOfRounds << "\n",
                         CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2132);

    maRoundTimes[liRoundIndex]      = lRoundTime;
    mafRoundDistances[liRoundIndex] = lfRoundDistance;
}

// X360 0x82580C60. Read back an online-race round result (same guards as SetRaceResults).
inline void OnlineGameResults::GetRaceResults(s32 liRoundIndex, CgsSystem::Time* lpRoundTime, f32* lpfRoundDistance) const
{
    CGS_ASSERT_AT(E_MODE_ONLINE_RACE == miEventType, "E_MODE_ONLINE_RACE == meEventType", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2159);

    CGS_ASSERT_STREAM_AT(liRoundIndex < miNumberOfRounds,
                         "index: " << liRoundIndex << " rounds " << miNumberOfRounds << "\n",
                         CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2160);

    *lpRoundTime      = maRoundTimes[liRoundIndex];
    *lpfRoundDistance = mafRoundDistances[liRoundIndex];
}

// X360 0x8230F370. Store one online-stunt round (score + multiplier). Guards: result must be an
// online-stunt run (the inlined IsOnlineStuntRun predicate: FUGITIVE/FREE_BURN/MODE_END), and
// liRoundIndex in range.
inline void OnlineGameResults::SetStuntResults(s32 liRoundIndex, s32 liScore, s32 liMultiplier)
{
    CGS_ASSERT_AT(IsOnlineStuntRun(static_cast<EGameModeType>(miEventType)),
               "IsOnlineStuntRun( meEventType )", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2145);

    CGS_ASSERT_STREAM_AT(liRoundIndex < miNumberOfRounds,
                         "index: " << liRoundIndex << " rounds " << miNumberOfRounds << "\n",
                         CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2146);

    maiRoundStuntScores[liRoundIndex]      = liScore;
    maiRoundStuntMultipliers[liRoundIndex] = liMultiplier;
}

// X360 0x82580DA8. Read back an online-stunt round result (same guards as SetStuntResults).
inline void OnlineGameResults::GetStuntResults(s32 liRoundIndex, s32* lpiScore, s32* lpiMultiplier) const
{
    CGS_ASSERT_AT(IsOnlineStuntRun(static_cast<EGameModeType>(miEventType)),
               "IsOnlineStuntRun( meEventType )", CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2173);

    CGS_ASSERT_STREAM_AT(liRoundIndex < miNumberOfRounds,
                         "index: " << liRoundIndex << " rounds " << miNumberOfRounds << "\n",
                         CGS_ARTIST_BRNGAMESTATESHAREDIO_H_FILE, 2174);

    *lpiScore      = maiRoundStuntScores[liRoundIndex];
    *lpiMultiplier = maiRoundStuntMultipliers[liRoundIndex];
}
}}


namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x82355178. Empty iff the query position is (within tolerance) zero AND there is no
// entity, no result type, and no active-trigger bits.
inline bool SoundTriggerAction::IsEmpty()
{
    return rw::math::vpu::IsZero(mQueryPos)
        && mEntityId == 0u
        && meResultType == E_TYPE_INVALID
        && muActiveTriggers == 0;
}

// X360 0x82355328. Store the four per-mode rank-win counts, after optionally echoing each through
// the global debug stream when the message filter's bit 0 is set. Void; return-result dropped.
inline void RankInfoResponseAction::SetProgressionRankEventWins(s32 liOfflineRaceRankWins, s32 liRoadRageRankWins,
                                                         s32 liStuntAttackRankWins, s32 liMarkedManRankWins)
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        *CgsDev::Log::gpDebugPrint << "liOfflineRaceRankWins : " << liOfflineRaceRankWins << "\n";
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        *CgsDev::Log::gpDebugPrint << "liRoadRageRankWins : " << liRoadRageRankWins << "\n";
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        *CgsDev::Log::gpDebugPrint << "liStuntAttackRankWins : " << liStuntAttackRankWins << "\n";
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        *CgsDev::Log::gpDebugPrint << "liMarkedManRankWins : " << liMarkedManRankWins << "\n";

    miOfflineRaceRankWins = liOfflineRaceRankWins;
    miRoadRageRankWins    = liRoadRageRankWins;
    miStuntAttackRankWins = liStuntAttackRankWins;
    miMarkedManRankWins   = liMarkedManRankWins;
}

// X360 0x8230F178. Reset the whole results record; miEventType -> -1 (invalid). (The X360 zeroes
// only the low word of mCarUsed -- an unused-half micro-quirk -- reconstructed as a full typed
// reset.) X360 `return result` on a void fn dropped.
inline void OnlineGameResults::Clear()
{
    mCarUsed                     = 0;
    mSecondsInEvent.SetFloatVal(0.0f);
    mfMetersDriven               = 0.0f;
    miTakedownsFor               = 0;
    miTakedownsAgainst           = 0;
    miTraitorousTakedownsFor     = 0;
    miTraitorousTakedownsAgainst = 0;
    miMarkedManTakedownsFor      = 0;
    miNumberOfRounds             = 0;
    miNumberOfRoundsPlayed       = 0;
    miNumberOfPlayers            = 0;
    miEventType                  = -1;
    mbIsRanked                   = false;

    for (s32 liRound = 0; liRound < KI_MAX_ROUNDS; ++liRound)
    {
        maRoundTimes[liRound].SetFloatVal(0.0f);
        mafRoundDistances[liRound]        = 0.0f;
        maiRoundStuntScores[liRound]      = 0;
        maiRoundStuntMultipliers[liRound] = 0;
    }
}
}}


namespace BrnGameState { namespace GameStateModuleIO {
// X360 0x82355088. Initialise a setup-network-car action payload (7 members). The three asserts
// bound the race-car index and reject the null model id (expression/file/line byte-exact).
inline void SetupNetworkCarAction::Construct(EPlayerScoringIndex lePlayerScoringIndex,
                                      EActiveRaceCarIndex leActiveRaceCarIndex,
                                      Vector3             lPos,
                                      Vector3             lAt,
                                      CgsID               lModelId,
                                      CgsID               lWheelModelId,
                                      f32                 lfBaseDeformationAmount)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0, "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 783);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 784);
    CGS_ASSERT_AT(lModelId != 0, "lModelId != kCGSID_NULL", CGS_ARTIST_BRNGAMEACTIONS_H_FILE_RELATIVE, 785);

    mfBaseDeformationAmount = lfBaseDeformationAmount;   // stfs f31, 0x38(r31) @0x82355140
    mWorldSpacePosition  = lPos;
    // ARTIST 0x82355148-0x82355158 stores the indices before the model IDs and orientation.
    mePlayerScoringIndex = lePlayerScoringIndex;
    meActiveRaceCarIndex = leActiveRaceCarIndex;
    mModelId             = lModelId;
    mWheelModelId        = lWheelModelId;
    mAt                  = lAt;
}
}}
