#pragma once

#include "types.hpp"
#include "SharedClasses/World/BrnWorldRegion.h"
#include "BrnCommonTypes.h"                                  // CgsID
#include "GameSource/GameState/BrnGameStateSharedIO.h"       // EPlayerTeam
#include "GameSource/GameState/BrnGameStateTypes.h"          // BrnGameState::LandmarkIndex (StartNetworkRoundEvent)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"  // BrnNetwork::NetworkPlayerID
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h" // CgsContainers::FastBitArray<60> (LastSecondChallengeSuccess)
#include "GameSource/GameState/BrnCgsPlayerName.h"           // CgsNetwork::PlayerName (BuddyRemovedEvent)
#include "SharedClasses/StreetData/BrnStreetData.h"          // BrnStreetData::ChallengeIndex (road-rules events)
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h" // BrnStreetData::ChallengeHighScoreEntry (PB-recv event)
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h" // BrnGameState::BurnoutSkillzData (NewRemoteBurnoutSkillzEvent)
#include "GameSource/GameState/SharedIO/BrnTargetEventScore.h" // GameStateModuleIO::TargetEventScore (TargetEventScoreEvent)
#include "GameShared/GameClasses/Containers/CgsArray.h"      // Array<s64,15> (UploadedModeScoresEvent)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::Event, VariableEventQueue<1536,16> (GameEventQueue)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"     // CGS_ASSERT_AT (StartNetworkGameEvent::SetLocalNetworkPlayerID)
#ifndef CGS_ARTIST_FILE_BRNGAMEEVENTS_H
#define CGS_ARTIST_FILE_BRNGAMEEVENTS_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameEvents.h"
#endif
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"   // CgsNetwork::K_INVALID_PLAYER_ID
#include "SharedClasses/Progression/BrnRace.h"   // BrnProgression::Race (AddCustomRaceEvent)

// Enums whose homes this header does not include (the records below only hold them).
namespace BrnPhysics { namespace Vehicle { enum EImpactType ; } }
namespace BrnWorld { enum EComboEntryType ; enum ENearMissType ; enum EPowerParkOutcome ; }
namespace BrnProgression { enum ETrainingType ; }

namespace BrnProgression { class Profile; }

// Owning header for the BrnGameState::GameStateModuleIO GameEvent<> family slices reconstructed
// by the GameMode/ModeManager leaf batch. Minimal slices: only members the reconstructed bodies
// touch. GameEvent<T> derives from CgsModule::Event and carries the static type tag mseType (DWARF
// BrnGameEvents.h:298/301); GameEventQueue (h:314) posts a typed event with AddGameEvent (h:3463).

namespace BrnGameState
{
namespace GameStateModuleIO
{
// Max players in a network game (== BrnWorld::KI_MAX_ACTIVE_RACE_CARS on this build).
const s32 KI_MAX_RACE_CARS = 8;

// EGameEventType discriminant. Only the slots this batch instantiates are listed; the unconfirmed
// values are placeholders used purely as template tags.
enum EGameEventType
{
    E_EVENT_TELEPORT_PLAYER_CAR     = 1,
    E_EVENT_CHANGE_PLAYER_CAR       = 2,
    E_EVENT_SELECT_PLAYER_CAR       = 4,
    E_EVENT_CHANGE_PLAYER_CAR_COLOUR = 5,
    E_EVENT_PLAYER_CAR_COLOUR_REQUEST = 6,
    E_EVENT_UNLOCKED_LIVERY_REQUEST = 82, // ARTIST; DecFIGS has 83
    E_EVENT_STREAMING_COMPLETE      = 9,   // DWARF BrnGameEvents.h:19 (full contiguous EGameEventType)
    E_EVENT_CHANGE_NETWORK_CAR      = 7,
    E_EVENT_ONLINE_PLAYER_ADDED     = 127,
    E_EVENT_ONLINE_PLAYER_FINALISED = 128,
    E_EVENT_ONLINE_PLAYER_REMOVED   = 129,   // posted as 129 by TranslateNetworkEventsToGameEvents
    E_EVENT_START_NETWORK_GAME      = 17,    // DWARF BrnGameEvents.h (full contiguous EGameEventType)
    E_EVENT_START_NETWORK_ROUND     = 18,    // DWARF BrnGameEvents.h
    // Network state manager signals. 16 and 22 stand as they are; 27 and 60 sit one below 28 and
    // 61, the same drift the ids 31..36 above carry. Each value is the producer's AddEvent
    // immediate and a GameStateModule::ProcessGameEvents case.
    E_EVENT_ONLINE_CAR_SELECT          = 16,    // StateManager::UpdateLaunching, 1 byte
    E_EVENT_FINISHED_SYNCING_PLAYERS   = 22,    // StateManager::UpdateSyncTime, 1 byte
    E_EVENT_PLAYER_EXITED_MODE         = 27,    // StateManager::ProcessGuiEvents, 1 byte; case 27 cancels the mode
    E_EVENT_PREPARED_FOR_INVITE        = 60,    // StateManager::PrepareForInvite, 4 bytes
    E_EVENT_LOCAL_PLAYER_DISCONNECTED  = 123,   // BrnNetworkManager::ProcessHLUpdateFlags and
                                                // ::TriggerEventFromServerInterface, 1 byte
    // Posted as 121 by TranslateNetworkEventsToGameEvents; ProcessGameEvents' case 121 is the
    // arm that turns it into the remote-player-disconnected action.
    E_EVENT_REMOTE_PLAYER_DISCONNECTED = 121,
    // The online lobby / host family, unshifted. Each is a GameStateModule::ProcessGameEvents case;
    // the producers are the network bridge (124 from network event 24, 139 from 62, 140 from 45)
    // and the network state manager (122, 125).
    E_EVENT_LOCAL_PLAYER_CONNECTED     = 122,
    E_EVENT_LOCAL_PLAYER_LEFT_LOBBY    = 124,   // 1 byte, no payload
    E_EVENT_ONLINE_GAME_PARAMS_CHANGED = 125,
    E_EVENT_ONLINE_NEW_BURNOUT_SKILLZ  = 139,   // 64 bytes
    E_EVENT_ONLINE_NEW_HOST            = 140,   // 2 bytes
    E_EVENT_RECORD_PROP_HIT         = 111,   // DWARF BrnGameEvents.h:121
    E_EVENT_CHANGE_WORLD_REGION     = 115,   // X360-attested: RaceCarEntityModule::
                                             // UpdateCurrentWorldRegion @0x822F5824 posts it
                                             // (8B {county,district}); GameStateModule::
                                             // ProcessGameEvents case 115 consumes it (H1 wave)
    // [gateui] DWARF BrnGameEvents.h:122 -- the immediate neighbour of RECORD_PROP_HIT, and the
    // one the world->GameState bridge's prop leg needs as its second event type. Game EVENT ids
    // are NOT subject to the +5 shift the ACTION ids carry in this range (see the long note in
    // BrnGameActions.h): 111 matches the X360 ProcessGameEvents @0x823A0A18 jump table's case 111
    // exactly, so its DWARF-contiguous neighbour 112 is trustworthy as-is.
    E_EVENT_REQUEST_PROP_PROGRESSION = 112,  // DWARF BrnGameEvents.h:122
    // [L4 WORLDVFX 2026-09-27] DWARF BrnGameEvents.h:119, X360-attested at both ends: the GUI
    // bridge BrnGameModule::BridgeGuiToGameState @0x823DDB78 turns GUI event 352 into it
    // (`v10 = 109`), and ProcessGameEvents @0x823A0A18 case 109 calls OnProfileLoaded @0x82397310.
    E_EVENT_PROGRESSION_PROFILE_LOADED = 109,
    E_EVENT_PLAYER_ROUTE_UPDATED    = 117,   // DWARF BrnGameEvents.h:127; posted by AIModule::UpdateCarRoutes @0x827955F0 (1-byte payload)
    E_EVENT_OVERHEAD_SIGN_HIT       = 118,   // DWARF BrnGameEvents.h:76
    // [P1 sim-pause] the four pause-family events the ProcessGameEvents pause arm consumes.
    // ⚠️ X360 VALUES, not the PS3 DWARF's: in this region the PS3 ids sit ONE HIGHER
    // (PS3 34/36/37/94 for these four names) -- the X360 jump table @0x823A0A18 is the
    // authority (case 33 reads the 3-byte pause payload and calls RequestPause(2,...);
    // cases 35/36 are the replay pause pair (reason 16); case 93 is the crash-nav pair
    // (reason 4), fed by BridgeGuiToGameState's GUI-191 translation).
    // [!!] [stuntrace waveB CLOSURE round, 2026-08-26] X360-PINNED, not inferred. The PS3 DWARF
    // says 33, which is already taken here by E_EVENT_PLAYER_PAUSE_STATE_CHANGED (the pause
    // family sits one LOWER on X360, see the note below), so the wave-B partfile that needed
    // this record refused to write a value at all. It is now read straight off the dispatcher:
    // BrnGameState::GameStateModule::ProcessGameEvents @0x823A0A18, `jumptable 823A107C case 32`
    // @0x823A27F4 -> `mr r4, r25` (the event) / `addi r3, r31, 0x1020` (&mModeManager) /
    // `bl BrnGameState::ModeManager::PlayerFinishedMode` @0x823A27FC. The one function that
    // consumes a PlayerFinishedModeEvent is reached from case 32, so 32 is the discriminant.
    // ⭐⭐⭐ [boost-wave2 2026-09-14] THE RIVAL-IMPACT EVENT -- the source of trading paint /
    // nudge / slam / shunt. PINNED THE SAME WAY ITS NEIGHBOUR BELOW IS, off the dispatcher:
    // GameStateModule::ProcessGameEvents @0x823A0A18 `jumptable 823A107C case 31` @0x823A278C
    // is the arm that calls GameStateModule::SendVehicleImpactMessages, and that function is the
    // only consumer of a VehicleImpactEvent in the image -- so 31 IS the discriminant.
    // The PS3 DWARF says 32 (BrnGameEvents.h enum) -- exactly the one-higher offset the pause
    // family below already records for this region, and 32 is taken here by
    // E_EVENT_PLAYER_FINISHED_MODE, which is itself jump-table-attested.
    // PRODUCER (live, and reconstructed): BrnPhysics::Vehicle::VehicleManager::
    // HandleRaceCarRaceCarContact @0x82642F78 posts it twice -- `AddEventSafe(..., 31, 12)`
    // @0x82643808 (the grind arm) and `AddEvent(..., 31, 12)` @0x82643B58 (the impact arm) --
    // onto VehicleOutputInterface::mGameEventQueue. Both are in the tree at
    // BrnVehicleManager.cpp:378 / :438.
    E_EVENT_VEHICLE_IMPACT          = 31,    // X360 case 31 @0x823A278C (PS3 DWARF 32)
    E_EVENT_PLAYER_FINISHED_MODE    = 32,    // X360 case 32 @0x823A27F4 (PS3 DWARF 33)
    E_EVENT_PLAYER_PAUSE_STATE_CHANGED = 33, // X360 (PS3 DWARF 34)
    E_EVENT_ENTER_REPLAY            = 35,    // X360 (PS3 DWARF 36)
    E_EVENT_PLAYER_CRASH_ENDING     = 42,    // ARTIST PostPhysicsUpdate 827D3CDC; DWARF 43
    E_EVENT_LEAVE_REPLAY            = 36,    // X360 (PS3 DWARF 37)
    E_EVENT_CRASHNAV_STATE_CHANGED  = 93,    // X360 (PS3 DWARF 94)
    // ⭐⭐⭐ [returning-player wave 2026-08-28] THE JUNKYARD-ENTRY COMPLETION EVENT.
    // X360 VALUE IS JUMP-TABLE-ATTESTED, not derived: GameStateModule::ProcessGameEvents
    // @0x823A0A18 `jumptable 823A107C case 78` @0x823A4590 is the arm that tests
    // mbWaitingToPutPlayerInJunkyard and calls CarSelectManager::
    // ReallyEnterJunkyardAtStartOfGame -- i.e. 78 IS the discriminant of "the GUI has entered
    // the in-game screen, finish the start-of-game junkyard entry".
    // ⚠️ THE NAME IS THE PS3 DWARF'S NEIGHBOUR, flagged as such: PS3 BrnGameEvents.h numbers
    // E_EVENT_EVENT_STATE_REQUEST = 78 and E_GUI_HAS_STARTED_GAME = 79, and this region of the
    // enum carries the same NON-uniform -1 drift the pause family above documents. Only
    // E_GUI_HAS_STARTED_GAME matches what the X360 arm does, and it is the PS3 id one higher --
    // exactly the drift direction already attested for cases 32/33/35/36/93. The VALUE below is
    // the X360's; the spelling is the DWARF's.
    // PRODUCER: BrnGui::InGame::OnEnter @0x824D0498 posts GUI command 145 on channel 40
    // (`v19 = 0x100000091LL; AddEvent(queue, &v19, 40, 16)`), and BridgeGuiToGameState
    // @0x823DDB78 case 145 emits this 1-byte signal event.
    // ⭐ [event-state wave 2026-09-10] THE EVENT-STATE QUERY -- how the GUI learns which events the
    // profile has DISCOVERED / WON. X360 ProcessGameEvents case 77 @0x823A0A18: walk
    // Profile::maEvents[0 .. miEventCount), Append every record with flags & 1 (E_FLAG_DISCOVERED)
    // to a local Array<ProfileEvent,175>, post it as action 179 (1404 bytes). PRODUCER: GUI command
    // 555 on channel 40 (FBurnMainHudState::UpdateSetupState @0x82480EA0, CrashNavMap::OnEnter
    // @0x824CB158) -> BridgeGuiToGameState @0x823DDB78 case 555 -> this 1-byte signal. The PS3
    // DWARF numbers it 78 (the same -1 drift as its neighbours). Without this hop the minimap and
    // crash-nav drew NO discovered-event blips and no completed ticks, whatever the save held.
    E_EVENT_EVENT_STATE_REQUEST     = 77,    // X360 case 77 (PS3 DWARF 78)
    E_GUI_HAS_STARTED_GAME          = 78,    // X360 case 78 @0x823A4590 (PS3 DWARF 79)
    // ⭐⭐ [pause-stats wave 2026-08-29] THE GAME-STATS QUERY -- the sibling of the rank query
    // documented immediately below, one id lower, and the three-consecutive-arm attestation in
    // that block is what pins it: X360 case 79 @0x823A2D18 is
    // `ChallengeManager::CountCompletedChallenges` + `ProgressionManager::GetGameStats` posting
    // game action 180 (`li r5, 0xB4 / li r6, 0x160`), == PS3 E_EVENT_GAME_STATS_REQUEST (80).
    // The VALUE below is the X360's; the spelling is the DWARF's.
    // PRODUCER: BrnGui::CrashNavDriverDetails::UpdateInitSetup @0x824CF038 posts
    // GuiEventStatsRequest (GUI event 435) in the same latch that posts 437, and
    // BridgeGuiToGameState's case 435 emits this 1-byte signal event.
    // CONSUMER: GameStateModule::ProcessGameEvents case 79, which answers with game action
    // 180 -> GUI event 436.
    E_EVENT_GAME_STATS_REQUEST      = 79,    // X360 case 79 @0x823A2D18 (PS3 DWARF 80)
    // ⭐⭐ [driver-details pause wave 2026-08-28] THE RANK-PROGRESS QUERY. Same region, same
    // NON-uniform -1 drift the block above documents, and here the drift is pinned by THREE
    // CONSECUTIVE X360 arms rather than inferred:
    //   X360 case 79 @0x823A2D18  ChallengeManager::CountCompletedChallenges +
    //                             ProgressionManager::GetGameStats -> action 180
    //                             == PS3 E_EVENT_GAME_STATS_REQUEST (80)
    //   X360 case 80 @0x823A2D54  the four GetProgressionRankForGameMode reads -> action 181
    //                             == PS3 E_EVENT_RANK_INFO_REQUEST (81)   <-- this one
    //   X360 case 81 @0x823A2E74  PlayerInfo::Construct -> action 182
    //                             == PS3 E_EVENT_PLAYER_INFO_REQUEST (82)
    // The PS3 enum's extra E_GUI_HAS_STARTED_GAME = 79 is the enumerator the X360 build lacks,
    // which is what makes every id above 78 sit one lower here. The VALUE below is the X360's;
    // the spelling is the DWARF's (BrnGameEvents.h:91).
    // PRODUCER: BrnGui::CrashNavDriverDetails::UpdateInitSetup @0x824CF038 posts
    // GuiEventRankProgressRequest (GUI event 437) when it latches the cache, and
    // BridgeGuiToGameState's case 437 emits this 1-byte signal event.
    // CONSUMER: GameStateModule::ProcessGameEvents case 80, which answers with game action
    // 181 -> GUI event 438.
    E_EVENT_RANK_INFO_REQUEST       = 80,    // X360 case 80 @0x823A2D54 (PS3 DWARF 81)
    // Freeburn-challenge events (PS3-DWARF values; used as template tags -- the X360
    // discriminants ChallengeManager::ProcessEvent actually switches on are the raw
    // jump-table case values in that body, which drift from these).
    // The network bridge posts these two as 171 and 172 (TranslateNetworkEventsToGameEvents),
    // and ProcessGameEvents' case 172 hands the record to ModeManager::HandleChallengeSuccessEvent.
    E_EVENT_FREEBURN_CHALLENGE_SUCCESS_UPDATE = 171,
    E_EVENT_FREEBURN_CHALLENGE_SUCCESS        = 172,
    // ---- X360-ATTESTED discriminants (ChallengeManager::ProcessEvent 0x8233D6A8 jump
    // table: r11 = type - 54, 120 slots; the assert strings name each case's event).
    // PS3-DWARF values drift NON-uniformly (noted per enumerator) -- keep the X360 values.
    E_EVENT_POWER_PARK_RESULT                 = 54,  // X360 (PS3 DWARF 55)
    E_EVENT_BOOST_TIME_COMPLETE               = 55,  // X360 (PS3 DWARF 56; "lpBoostTimeComplete")
    // [FX-SHOWTIME2 2026-09-24] The two showtime bounce events -- the same -1 drift as the pair
    // above, and pinned at BOTH ends (`li r5,<id>` + `li r6,<size>` at the producer, the arm at
    // the consumer):
    //   52  VehicleManager::ProcessAftertouchEvents @0x82633EB0..0x82633EC0 `li r6,0x20 ; li r5,0x34`
    //       (the recent-bounce report); ProcessGameEvents case 52 @0x823A3D74 -> action 144.
    //   53  ProcessAftertouchEvents @0x82633EE0..0x82633EF0 `li r6,1 ; li r5,0x35` (the one-shot
    //       extra-spin latch); ProcessGameEvents case 53 @0x823A3E10 -> action 145.
    E_EVENT_JUST_BOUNCED                      = 52,  // X360 (PS3 DWARF 53)
    E_EVENT_JUST_APPLIED_EXTRA_SPIN           = 53,  // X360 (PS3 DWARF 54)
    E_EVENT_NEAR_MISS                         = 65,  // X360 == PS3 ("lpNearMissEvent")
    E_EVENT_NEAR_MISS_CHAIN_COMPLETED         = 66,  // X360 (PS3 67; "lpNearMissCompleteEvent")
    E_EVENT_DRIFTING                          = 67,  // X360 (PS3 68; "lpDriftEvent")
    E_EVENT_ONCOMING                          = 70,  // X360 (PS3 71)
    E_EVENT_ONCOMING_COMPLETED                = 71,  // X360 (PS3 72)
    // ================================================================================
    // ⭐⭐⭐ [boost-ticker wave 2026-09-14] THE SIX WORLD EVENTS THE BOOST TICKER IS MADE OF.
    // Every one of them is PRODUCER-PINNED in the world (the `li r5,<id>` / `li r6,<size>`
    // pair at the AddEvent site) AND CONSUMER-PINNED in GameStateModule::ProcessGameEvents
    // @0x823A0A18, whose arm turns each into the game action the GUI translator forwards:
    //
    //   id  producer                                          size  ProcessGameEvents -> action
    //   64  NearMissManager::NearMissEvent   @0x822F88B8         8   case 64 -> 171 (near miss)
    //   68  BoostStrategy::Update            @0x822F8130         4   case 68 -> 173 (spin)
    //   69  AirTimeManager::Update           @0x822F8C88         8   case 69 -> 174 (in air)
    //   72  BoostStrategy::Update            @0x822F8130         8   case 72 -> 176 (tailgating)
    //   73  (traffic-check detector)                             2   case 73 -> 107 (checked)
    //   74  TrafficCheckManager::Update      @0x822F8F20         4   case 74 -> 108 (check chain)
    //
    // ⚠️ THE NEAR-MISS SPELLING. The PS3 DWARF names ids 65/66/67 NearMissEvent /
    // NearMissChainInProgressEvent / NearMissChainCompleteEvent; the X360 block is those
    // MINUS ONE (64/65/66), which is proved by the payload SIZES the console's own producer
    // posts -- NearMissManager posts {miCount, meNearMissType} (8) as 64, {miCount} (4) as
    // 65 and {miCount, mbCompletedSuccessfully} (8) as 66. So the enumerator already spelled
    // `E_EVENT_NEAR_MISS = 65` above is in fact the CHAIN-IN-PROGRESS event; it is left at
    // its value because ChallengeManager::ProcessEvent's committed arm dispatches on it and
    // the console's own case-65 assert string ("lpNearMissEvent") is the loose local name the
    // original source used there. The SCORED event -- the one the ticker needs -- is 64 and
    // is spelled with a distinct name below rather than stealing the taken one.
    E_EVENT_NEAR_MISS_SCORED                  = 64,  // FLAG spelling; DWARF calls this E_EVENT_NEAR_MISS (PS3 65)
    E_EVENT_SPINNING                          = 68,  // X360 (PS3 69)
    E_EVENT_IN_AIR                            = 69,  // X360 (PS3 70)
    E_EVENT_TAILGATING                        = 72,  // X360 (PS3 73)
    E_EVENT_TRAFFIC_CHECKING                  = 73,  // X360 (PS3 74)
    E_EVENT_TRAFFIC_CHECKING_CHAIN            = 74,  // X360 (PS3 75)
    E_EVENT_COMPLETED_STUNT                   = 119, // X360 == PS3 ("lpCompletedStuntEvent")
    E_EVENT_INPROGRESS_STUNT                  = 120, // X360 == PS3 ("lpInProgressStuntEvent")
    E_EVENT_FREEBURN_CHALLENGE_ACTION_SUCCESS = 165, // X360 (PS3 160; "lpActionSuccessEvent")
    E_EVENT_FREEBURN_CHALLENGE_RESET          = 166, // X360 (PS3 161; "lpResetEvent" -- reset ONE action slot)
    // X360-only discriminant: same "lpResetEvent" payload, but resets ALL action slots
    // (loop ResetActionData). No PS3 enumerator exists at this position; the NAME is
    // reconstructed from the case body (FLAG).
    E_EVENT_FREEBURN_CHALLENGE_RESET_ALL_ACTIONS = 167, // X360-attested value; FLAGGED name
    E_EVENT_ACTIVE_FREEBURN_CHALLENGE         = 173, // X360 (PS3 167; "lpActiveChallengeEvent")
    // [FX-BRIDGES CC-11, 2026-09-24] the checkpoint-distance route pair. The PS3 DWARF puts
    // E_EVENT_LANDMARK_ROUTE_REQUEST at 85 and E_EVENT_MODE_MANAGER_ROUTE_INFO at 168 (its last
    // enumerator before E_EVENT_COUNT 169); the X360 ids are the ProcessGameEvents @0x823A0A18
    // jump-table cases whose arms name the records: case 84 hands its payload to
    // SendRouteRequestAction (@0x823A18A4), case 174 asserts "lpRouteInfoEvent" (@0x823A4B20, line
    // 0x1148) and calls ModeManager::HandleCheckpointDistanceResponse. 174 is also the id
    // BridgeWorldToGameState posts (`li r5, 0xAE` @0x823E5538) -- same +6 as ACTIVE_FREEBURN above.
    E_EVENT_PLAYER_ENTERS_RACE_MAP            = 15,  // ARTIST ProcessGameEvents823A1894
    E_EVENT_LANDMARK_RACES_REQUEST            = 85,  // ARTIST; DecFIGS86
    E_EVENT_LANDMARK_ROUTE_REQUEST            = 84,  // X360 (PS3 85; ProcessGameEvents case 84)
    E_EVENT_MODE_MANAGER_ROUTE_INFO           = 174, // X360 (PS3 168; "lpRouteInfoEvent")
    // The rest of the freeburn-challenge block, at the same +5 shift (the ENDED..REQUEST run
    // sits one further on, past the extra 167). Values are the ProcessGameEvents case labels.
    E_EVENT_FREEBURN_CHALLENGE_SELECTED            = 162, // reference 157; 16 bytes, GUI 573 bridge
    E_EVENT_FREEBURN_CHALLENGE_SELECTED_REMOTELY   = 163, // reference 158; 8 bytes
    E_EVENT_FREEBURN_CHALLENGE_TRIGGERED_REMOTELY  = 164, // reference 159; 8 bytes
    E_EVENT_FREEBURN_CHALLENGE_ENDED               = 168, // reference 162; 16 bytes
    E_EVENT_TRIGGER_FREEBURN_CHALLENGE             = 169, // reference 163
    E_EVENT_REQUEST_EVERY_PLAYER_COMPLETION_STATUS = 170, // reference 164; 1 byte, GUI 580 bridge
    // Road-rules events (StreetManager keystone, wave B). The network bridge posts the buddy and
    // the four online road-rules events under these ids, and ProcessGameEvents' cases 150 /
    // 130 / 131 / 132 / 133 call StreetManager::ProcessBuddyRemoved / ProcessNetworkHighScoreEvent
    // / ProcessUploadEvent / ProcessDownloadEvent / ProcessConnectedOnlineEvent.
    E_EVENT_BUDDY_REMOVED                    = 150,
    // The road-rule request band, read off ProcessGameEvents' jump table (reference value - 1).
    E_EVENT_ROAD_RULE_DATA_REQUEST           = 96,
    E_EVENT_ROAD_RULE_ROAD_SCORE_REQUEST     = 97,
    E_EVENT_ROAD_RULE_BATCH_DATA_REQUEST     = 98,
    E_EVENT_ROAD_RULE_INTERACTION_CHANGE     = 99,
    E_EVENT_ROAD_RULE_MODE_SWITCH            = 100,
    E_EVENT_GUI_SWITCHES_ROAD_RULE_STATE     = 103,
    E_EVENT_ONLINE_ROAD_RULES_PB_RECV        = 130,
    E_EVENT_ONLINE_ROAD_RULES_UPLOADED       = 131,
    E_EVENT_ONLINE_ROAD_RULES_DOWNLOADED     = 132,
    E_EVENT_ONLINE_ROAD_RULES_CONNECT_INFO   = 133,
    // The remaining ids of the console's 176-entry ProcessGameEvents jump table. Names are the
    // debug-info enumerators; values are the console's. The two enums align with a fixed shift per
    // band, pinned by the attested ids on either side of each band: 0..26 equal, 27..63 and 66..103
    // one below, 105..141 equal, 144..151 two above, 155..166 five above, 168..174 six above (64/65
    // are the near-miss pair above). Ids 104, 142, 143, 152, 153, 154 and 175 have no reference
    // enumerator and stay unnamed here.
    E_EVENT_SETUP_PLAYER_CAR                       = 0,
    E_EVENT_CHANGE_RANK_NUMBER                     = 3,
    E_EVENT_GAME_START                             = 8,
    E_EVENT_CONTROLLER_DISCONNECTED                = 10,
    E_EVENT_CONFIG_CONTROLLER                      = 11,
    E_EVENT_RIVAL_UPDATE_REQUESTED                 = 12,
    E_EVENT_PLAYER_CAR_PLACED_ON_TRACK             = 13,
    E_EVENT_LOADING_SCREEN_LOADED                  = 14,
    E_EVENT_FINISH_NETWORK_ROUND                   = 19,
    E_EVENT_PLAYER_ACCEPTED_MODE                   = 20,
    E_EVENT_MARKED_MAN_LOADED                      = 21,
    E_EVENT_FINISHED_SPLASH                        = 23,
    E_EVENT_FINISHED_MAP_PAN                       = 24,
    E_EVENT_GUI_FINISHED_OFFLINE_PRE_EVENT         = 25,
    E_EVENT_RESULTS_FINISHED                       = 26,
    E_EVENT_REQUEST_SPECIFIC_PRESET_RACES          = 28,
    E_EVENT_PREPARE_FOR_ONLINE                     = 29,
    E_EVENT_LAP_COMPLETE                           = 30,
    E_EVENT_PAYBACK_TRIGGERABLE                    = 34,
    E_EVENT_PLAYER_RESET_ON_TRACK                  = 37,
    E_EVENT_RACE_CAR_DRIVING_IN_CRASH              = 38,
    E_EVENT_PLAYER_IN_SHORT_CUT                    = 39,
    E_EVENT_RACE_CAR_NEEDS_HIDING                  = 40,
    E_EVENT_PLAYER_CAN_SKIP_CRASH                  = 41,
    E_EVENT_TRAINING_PAUSE_STATE_CHANGED           = 43,
    E_EVENT_TRIGGER_CRASH_BREAKER                  = 44,
    E_EVENT_CANCEL_CRASH_BREAKER                   = 45,
    E_EVENT_PICKUP                                 = 46,
    E_EVENT_VEHICLE_LEAPT                          = 47,
    E_EVENT_ENTER_NEW_ROAD                         = 48,
    E_EVENT_SHOWTIME_UPDATE                        = 49,
    E_EVENT_SHOWTIME_MODE_SWITCH                   = 50,
    E_EVENT_SHOWTIME_BOUNCE_PROMPT                 = 51,
    E_EVENT_START_OFFLINE_GAME_MODE                = 56,
    E_EVENT_REQUEST_INVITE                         = 57,
    E_EVENT_PREPARE_FOR_INVITE                     = 58,
    E_EVENT_UPDATE_PREPARE_FOR_INVITE              = 59,
    E_EVENT_PERFORM_INVITE                         = 61,
    E_EVENT_INVITE_COMPLETE                        = 62,
    E_EVENT_VEHICLE_CRASHED                        = 63,
    E_EVENT_CRASH_COMBO_ITEM                       = 75,
    E_EVENT_AFTERTOUCH                             = 76,
    E_EVENT_PLAYER_INFO_REQUEST                    = 81,
    E_EVENT_CAR_UNLOCK_TICKER_CLOSED               = 83,
    E_EVENT_CAR_PERSISTENT_INFO_REQUEST            = 86,
    E_EVENT_CAR_VARIABLE_INFO_REQUEST              = 87,
    E_EVENT_CAR_SELECTION_REQUEST                  = 88,
    E_EVENT_LANDMARK_VARIABLE_INFO_REQUEST         = 89,
    E_EVENT_ADD_CUSTOM_RACE                        = 90,
    E_EVENT_UPDATE_CUSTOM_RACE                     = 91,
    E_EVENT_REMOVE_CUSTOM_RACE                     = 92,
    E_EVENT_CARSELECT_STATE_CHANGED                = 94,
    E_EVENT_REGION_FROM_POSITION_REQUEST           = 95,
    E_EVENT_ALL_RIVALRY_DATA_REQUEST               = 101,
    E_EVENT_ONE_RIVALRY_DATA_REQUEST               = 102,
    E_EVENT_REQUEST_CAR_UNLOCK_EVENT               = 105,
    E_CAR_CONTROL_CHANGE_REQUEST                   = 106,
    E_EVENT_GUI_AWARD_SEQUENCE_START               = 107,
    E_EVENT_GUI_AWARD_SEQUENCE_END                 = 108,
    E_EVENT_RESET_PROFILE_REQUEST                  = 110,
    E_EVENT_GAME_TRAINING_REQUEST                  = 113,
    E_EVENT_CHECK_FOR_COMPLETION                   = 114,
    E_EVENT_REQUEST_FREE_ROAM_TRACKER              = 116,
    E_EVENT_ONLINE_GAME_LAUNCHED                   = 126,
    E_EVENT_ONLINE_PLAYER_CHANGED_CAR              = 134,
    E_EVENT_ONLINE_COLLECTABLE                     = 135,
    E_EVENT_ONLINE_IMAGE_RECEIVED                  = 136,
    E_EVENT_ONLINE_CAPTURE_WINNER_PHOTO_FINISH     = 137,
    E_EVENT_ONLINE_IMAGE_SEND_ABORTED              = 138,
    E_EVENT_REMOTE_PLAYER_TRIGGERED_CHECKPOINT     = 141,
    E_EVENT_ONLINE_RIVAL_COUNT                     = 144,
    E_EVENT_LEFT_ONLINE_POST_EVENT                 = 145,
    E_EVENT_ONLINE_CAUGHT_FEVER                    = 146,
    E_EVENT_ONLINE_MUGSHOT_SENT                    = 147,
    E_EVENT_ONLINE_CREATED_CUSTOM_ROUTE            = 148,
    E_EVENT_RIVAL_SHUTDOWN_DISPLAY_FINSHED         = 149,
    E_EVENT_INSTANT_FREEBURN                       = 151,
    E_EVENT_BURNING_HOME_RUN_SWITCHED_RUNNER       = 155,
    E_EVENT_IMAGE_TO_SAVE                          = 156,
    E_EVENT_IMAGE_FILES_SAVED                      = 157,
    E_EVENT_IMAGE_GALLERY_REQUEST                  = 158,
    E_EVENT_IMAGE_GALLERY_COUNT_REQUEST            = 159,
    E_EVENT_IMAGE_GALLERY_DATA_REQUEST             = 160,
    E_EVENT_IMAGE_FILES_LOADED                     = 161,
};

// DWARF BrnGameEvents.h:298 `struct GameEvent<T> : public Event`, h:301 `mseType`; the tag is
// initialised in the class.
template <EGameEventType leEventType>
struct GameEvent : public CgsModule::Event
{
    static const EGameEventType mseType = leEventType;
};

// DWARF BrnGameEvents.h:314 `struct GameEventQueue : public VariableEventQueue<1536,16>` (the
// tree's forward declarations spell it `class`). AddGameEvent posts a typed event with its own tag
// and size (h:3463, defined at the end of this header). ARTIST inlines it everywhere: the caller
// calls VariableEventQueue<1536,16>::AddEvent (0x822E5548) itself with li r6,sizeof / li r5,mseType
// / addi r4,&event after fetching the queue (e.g. CrashPlayManager::UpdateCarLeaping
// 0x822F91F8..0x822F9208; the PS3 build calls GameEventQueue::AddGameEvent<VehicleLeaptEvent> out
// of line there, 0x14E590).
class GameEventQueue : public CgsModule::VariableEventQueue<1536, 16>
{
public:
    template <class DerivedGameEvent>
    bool AddGameEvent(const DerivedGameEvent& lEvent);
};

// DecFIGS BrnGameEvents.h:1934. ARTIST event 115 carries the two words
// copied by HandleWorldRegionChangeEvent at 0x82357CAC-0x82357CBC.
struct WorldRegionChangeEvent : public GameEvent<E_EVENT_CHANGE_WORLD_REGION>
{
    BrnWorld::WorldRegion mNewWorldRegion;
};
CGS_STATIC_ASSERT((sizeof(WorldRegionChangeEvent) == 8), "ARTIST world-region event size");

// DWARF BrnGameEvents.h:400; ARTIST posts a one-byte empty signal.
// DWARF BrnGameEvents.h:812. Posted by PlaceOnTrackManager::PrePhysicsUpdate (0x822F77E4..0x822F780C, one byte).
struct PlayerCarPlacedOnTrackEvent : public GameEvent<E_EVENT_PLAYER_CAR_PLACED_ON_TRACK>
{
    bool mbIsInCarSelect;
};
struct PlayerCrashEndingEvent : public GameEvent<E_EVENT_PLAYER_CRASH_ENDING> {};
CGS_STATIC_ASSERT((sizeof(PlayerCrashEndingEvent) == 1), "empty crash-ending signal");

// DWARF BrnGameEvents.h:1962; no members. AIModule::UpdateCarRoutes posts it as a one-byte
// signal with nothing stored (0x827957D4..0x827957E0: li r6,1 / li r5,117 / addi r4,r1,0x50).
struct PlayerRouteUpdatedEvent : public GameEvent<E_EVENT_PLAYER_ROUTE_UPDATED> {};
CGS_STATIC_ASSERT((sizeof(PlayerRouteUpdatedEvent) == 1), "empty player-route signal");

// ARTIST debug callbacks and ProcessGameEvents cases 1/2; DWARF member names.
struct TeleportPlayerCarEvent : public GameEvent<E_EVENT_TELEPORT_PLAYER_CAR>
{
    Vector3 mPosition;
    Vector3 mDirection;
};
struct ChangePlayerCarEvent : public GameEvent<E_EVENT_CHANGE_PLAYER_CAR>
{
    CgsID mCarModelId;
    CgsID mWheelModelId;
    bool mbResetPlayerCamera;
    bool mbKeepResetSection;
};
CGS_STATIC_ASSERT((sizeof(TeleportPlayerCarEvent) == 32), "ARTIST teleport payload");
CGS_STATIC_ASSERT((sizeof(ChangePlayerCarEvent) == 24), "ARTIST car-change payload");

// ARTIST ProcessGameEvents cases 4/5/6/82; declaration names from DecFIGS.
struct SelectPlayerCarEvent : public GameEvent<E_EVENT_SELECT_PLAYER_CAR>
{
    CgsID mCarModelId;
    CgsID mWheelModelId;
};
struct ChangePlayerCarColourEvent : public GameEvent<E_EVENT_CHANGE_PLAYER_CAR_COLOUR>
{
    u32 muPaletteIndex;
    u32 muColourIndex;
};
struct PlayerCarColourRequestEvent : public GameEvent<E_EVENT_PLAYER_CAR_COLOUR_REQUEST>
{
    CgsID mCarId;
};
struct UnlockedLiveryRequest : public GameEvent<E_EVENT_UNLOCKED_LIVERY_REQUEST>
{
    CgsID mCgsID;
};

// Put the player's car at a pose with a given car and wheel (ProcessGameEvents case 0 copies
// the pose into the reset action and reads the two ids at +0x20 / +0x28).
struct SetupPlayerCarEvent : public GameEvent<E_EVENT_SETUP_PLAYER_CAR>
{
    Vector3 mPosition;      // +0x00
    Vector3 mDirection;     // +0x10
    CgsID   mCarModelId;    // +0x20
    CgsID   mWheelModelId;  // +0x28
};
CGS_STATIC_ASSERT((offsetof(SetupPlayerCarEvent, mCarModelId) == 0x20 &&
              offsetof(SetupPlayerCarEvent, mWheelModelId) == 0x28),
              "case 0 reads the car id at +0x20 and the wheel id at +0x28");

// The GUI moved the car select to another step (case 94 reads the step at +0 and the car-select
// type at +4).
struct CarSelectStateChangedEvent : public GameEvent<E_EVENT_CARSELECT_STATE_CHANGED>
{
    ECarSelectState meState;          // +0x00
    ECarSelectType  meCarSelectType;  // +0x04
};
CGS_STATIC_ASSERT((sizeof(CarSelectStateChangedEvent) == 8), "two words: step, car-select type");

// Add a car to the profile as a sponsor car (case 105 reads the id at +0).
struct RequestCarUnlockEvent : public GameEvent<E_EVENT_REQUEST_CAR_UNLOCK_EVENT>
{
    CgsID mCarModelId;   // +0x00
};

// X360 element of EventQueue<HitOverheadSignEvent,100> (DWARF BrnGameEvents.h:429). Single byte.
class HitOverheadSignEvent : public GameEvent<E_EVENT_OVERHEAD_SIGN_HIT>
{
public:
    u8 muRaceCarId;   // 0x00
};

// X360 element of EventQueue<RecordPropHitEvent,50> (DWARF BrnGameEvents.h:413). 16-byte aligned
// via the leading Vector3.
// DWARF BrnGameEvents.h:744 -- the "a module finished streaming" event
// (E_EVENT_STREAMING_COMPLETE == 9). WorldEntityModule::UpdateStream posts it with
// meModule == E_MODULE_WORLD_GRAPHICS when a GameAction asked to be told the world
// stream settled (the X360 16-byte payload {2, 0}).
struct StreamingCompleteEvent : public GameEvent<E_EVENT_STREAMING_COMPLETE>
{
    // BrnGameEvents.h:757 nested enum; value 2 attested by the X360 UpdateStream store.
    // ADDITIVE (crash parity FX-TRAFFICLIGHTS, 2026-09-25): the rest of the DWARF enumerator set
    // (EModule, DWARF BrnGameEvents.h:746: TRAFFIC_ENTITY 0, RACE_CAR_ENTITY 1, WORLD_ENTITY 2,
    // GUI_SCREEN 3, COUNT 4). The traffic answers a WaitForStreamingAction with module 0
    // (TrafficEntityModule::HandleExternalRequests `li r11, 0` @0x8274BC60, PostPhysicsUpdate
    // 0x8274E77C / 0x8274EC98); GameStateModule tallies the four modules' answers.
    enum EModule
    {
        E_MODULE_TRAFFIC_ENTITY  = 0,
        E_MODULE_RACE_CAR_ENTITY = 1,
        E_MODULE_WORLD_GRAPHICS = 2,    // DWARF name E_MODULE_WORLD_ENTITY (the world entity module posts it)
        E_MODULE_GUI_SCREEN      = 3,
        E_MODULE_COUNT           = 4,
    };

    EModule meModule;   // :757
    CgsID   mUserId;    // :758
};

class RecordPropHitEvent : public GameEvent<E_EVENT_RECORD_PROP_HIT>
{
public:
    Vector3 mPosition;   // 0x00 (rw::math::vpu, 16-byte SIMD)
    u16     muZoneId;    // 0x10
    u16     muPropId;    // 0x12
    bool    mbHitBefore; // 0x14
};

// [gateui] PINNED 2026-08-20. This event's neighbours in this header were pinned and it was not,
// even though it is a WIRE IMAGE: PropEntityModule::ProcessContacts writes it into an
// EventQueue<RecordPropHitEvent,50>, VariableEventQueue<1536,16>::Append<RecordPropHitEvent,50>
// @0x827AEC10 copies it with a hard `li r6, 0x20` (== 32) size immediate, and
// GameStateModule::ProcessGameEvents' case-111 arm reads it back at the console's three literal
// offsets (`lvx128 v1,r0,r25` @+0x00, `lhz r4,0x10(r25)`, `lhz r5,0x12(r25)`). Every one of those
// four numbers has to survive the widen to the host -- and it does, because the struct is
// POINTER-FREE and the empty GameEvent<T> base folds away (EBO), so the leading 16-byte-aligned
// Vector3 fixes the whole layout. If any of these four ever fires, the prop-hit wire is silently
// corrupt at the seam and the case-111 arm is reading the wrong halfword.
CGS_STATIC_ASSERT((offsetof(RecordPropHitEvent, mPosition)   == 0x00), "RecordPropHitEvent position at +0x00");
CGS_STATIC_ASSERT((offsetof(RecordPropHitEvent, muZoneId)    == 0x10), "RecordPropHitEvent zone id at +0x10");
CGS_STATIC_ASSERT((offsetof(RecordPropHitEvent, muPropId)    == 0x12), "RecordPropHitEvent prop id at +0x12");
CGS_STATIC_ASSERT((offsetof(RecordPropHitEvent, mbHitBefore) == 0x14), "RecordPropHitEvent hit-before flag at +0x14");
CGS_STATIC_ASSERT((sizeof(RecordPropHitEvent) == 32), "RecordPropHitEvent is the Append<...,50> `li r6,0x20` wire size");

// [gateui] DWARF BrnGameEvents.h:442 -- EMPTY, exactly as the DWARF declares it (the event id IS
// the whole payload: "somebody wants the prop-progression census re-sent"). Homed here so owner
// `bridge` can name it on the world->GameState prop leg without forking a second declaration.
struct RequestPropProgression : public GameEvent<E_EVENT_REQUEST_PROP_PROGRESSION>
{
};

// DWARF BrnGameEvents.h:800 -- EMPTY as well: the race-car pre-scene bridge posts it (size 1, id 12)
// when the module is requesting a rival update (ARTIST 0x827AF350..0x827AF364).
struct RivalUpdateRequestedEvent : public GameEvent<E_EVENT_RIVAL_UPDATE_REQUESTED>
{
};

// BrnGameEvents.h -- the replay module's "left the replay" signal. Empty: the
// restoring pass posts it with size 1 once every serialiser has restored.
struct LeaveReplayEvent : public GameEvent<E_EVENT_LEAVE_REPLAY>
{
};

// The network state manager's "every player is synced" signal. Empty: AddEvent copies one byte.
struct FinishedSyncingPlayersEvent : public GameEvent<E_EVENT_FINISHED_SYNCING_PLAYERS>
{
};
CGS_STATIC_ASSERT((sizeof(FinishedSyncingPlayersEvent) == 1), "posted with size 1");

// Online car selection starts (posted once a launch succeeds). Empty signal.
struct OnlineCarSelectEvent : public GameEvent<E_EVENT_ONLINE_CAR_SELECT>
{
};
CGS_STATIC_ASSERT((sizeof(OnlineCarSelectEvent) == 1), "posted with size 1");

// The player left the current mode; ProcessGameEvents answers with ModeManager::
// UserCancelCurrentMode and TakedownManager::ClearRaceCarData. Empty signal.
struct PlayerExitedModeEvent : public GameEvent<E_EVENT_PLAYER_EXITED_MODE>
{
};
CGS_STATIC_ASSERT((sizeof(PlayerExitedModeEvent) == 1), "posted with size 1");

// A module finished preparing for an invite. The payload is the module
// (EModulePreparedForInvite: 0 game state, 1 network); the network state manager posts 1.
struct PreparedForInviteEvent : public GameEvent<E_EVENT_PREPARED_FOR_INVITE>
{
    EModulePreparedForInvite meModulePreparedForInvite;   // +0x00 FLAG: typed s32 until EModulePreparedForInvite has a home
};
CGS_STATIC_ASSERT((sizeof(PreparedForInviteEvent) == 4), "posted with size 4");

// The local player lost the connection. Empty signal.
typedef GameEvent<E_EVENT_LOCAL_PLAYER_DISCONNECTED> LocalPlayerDisconnectedEvent;
CGS_STATIC_ASSERT((sizeof(LocalPlayerDisconnectedEvent) == 1), "posted with size 1");

// mNetworkPlayerID at offset 0. 32 bytes: the network bridge builds it from
// the network OUT record 18 and ProcessGameEvents case 7 reads it. The float at +0x18 is a
// console-only member; the bridge copies it through.
struct ChangeNetworkCarEvent : public GameEvent<E_EVENT_CHANGE_NETWORK_CAR>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;  // 0x00
    CgsID                       mCarModelId;       // 0x08
    CgsID                       mWheelModelId;     // 0x10
    f32                         mf18;              // 0x18 (console-only member; unnamed)

    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lNetworkPlayerID)   // ARTIST 0x823A78F0
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3362);
        mNetworkPlayerID = lNetworkPlayerID;
    }
    void SetModelID(CgsID lModelID) { mCarModelId = lModelID; }
    void SetWheelID(CgsID lWheelID) { mWheelModelId = lWheelID; }

    // DWARF BrnGameEvents.h:634 / :641 / :648, header-inline.
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; }
    CgsID GetModelID() const { return mCarModelId; }
    CgsID GetWheelID() const { return mWheelModelId; }
    // Console-only, so no build names it; ARTIST reads the value ahead of the other arguments, as an accessor's result
    // (lfs f31 at 0x823A17D0, before the two ids). Named after SetupNetworkCarAction's parameter.
    f32 GetBaseDeformationAmount() const { return mf18; }
};

// mNetworkPlayerID at offset 0x10 (after two CgsID). 40 bytes: ProcessGameEvents
// case 127 copies the ids, the team, the float at +0x18 and the two paint indices into the
// online-player-added action. The float is a console-only member.
struct OnlinePlayerAddedEvent : public GameEvent<E_EVENT_ONLINE_PLAYER_ADDED>
{
    CgsID                       mModelID;                 // 0x00
    CgsID                       mWheelID;                 // 0x08
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;         // 0x10
    EPlayerTeam                 meTeam;                   // 0x14
    f32                         mf18;                     // 0x18 (console-only member; unnamed)
    u16                         mu16CarColourIndex;       // 0x1C
    u16                         mu16CarPaintFinishIndex;  // 0x1E
    bool                        mbIsLocalPlayer;          // 0x20

    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lNetworkPlayerID)   // ARTIST 0x823A77D0
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3207);
        mNetworkPlayerID = lNetworkPlayerID;
    }
    void SetModelID(CgsID lModelID) { mModelID = lModelID; }
    void SetWheelID(CgsID lWheelID) { mWheelID = lWheelID; }
    void SetTeam(EPlayerTeam leTeam) { meTeam = leTeam; }
    void SetLocalPlayer(bool lbIsLocalPlayer) { mbIsLocalPlayer = lbIsLocalPlayer; }
    void SetCarColourIndex(u16 lu16CarColourIndex) { mu16CarColourIndex = lu16CarColourIndex; }
    void SetCarPaintFinishIndex(u16 lu16CarPaintFinishIndex) { mu16CarPaintFinishIndex = lu16CarPaintFinishIndex; }

    // DWARF BrnGameEvents.h:2306 / :2313 / :2320 / :2327 / :2334 / :2341 / :2348, header-inline.
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; }
    CgsID GetModelID() const { return mModelID; }
    CgsID GetWheelID() const { return mWheelID; }
    EPlayerTeam GetTeam() const { return meTeam; }
    bool IsLocalPlayer() const { return mbIsLocalPlayer; }
    u16 GetCarColourIndex() const { return mu16CarColourIndex; }
    u16 GetCarPaintFinishIndex() const { return mu16CarPaintFinishIndex; }
};

// X360 0x823A7830. mNetworkPlayerID at offset 0.
struct OnlinePlayerFinalisedEvent : public GameEvent<E_EVENT_ONLINE_PLAYER_FINALISED>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;

    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lNetworkPlayerID)   // ARTIST 0x823A7830
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3221);
        mNetworkPlayerID = lNetworkPlayerID;
    }

    // DWARF BrnGameEvents.h:3075, header-inline (BurnoutSkillzManager::ProcessGameEventInputQueuePreWorld 0x82345CF8).
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; }
};

// mNetworkPlayerID at offset 0. 8 bytes.
struct OnlinePlayerRemovedEvent : public GameEvent<E_EVENT_ONLINE_PLAYER_REMOVED>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;        // 0x00
    bool                        mbIsLocalPlayerInGame;   // 0x04

    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lNetworkPlayerID)   // ARTIST 0x823A7890
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3331);
        mNetworkPlayerID = lNetworkPlayerID;
    }
    void SetIsLocalPlayerInGame(bool lbIsLocalPlayerInGame) { mbIsLocalPlayerInGame = lbIsLocalPlayerInGame; }

    // DWARF BrnGameEvents.h:2400 / :2407, header-inline.
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; }
    bool IsLocalPlayerInGame() const { return mbIsLocalPlayerInGame; }
};

// The three records above are pointer-free, so the console offsets and sizes hold on the host.
CGS_STATIC_ASSERT((offsetof(ChangeNetworkCarEvent, mCarModelId)  == 0x08), "ChangeNetworkCarEvent car model at +0x08");
CGS_STATIC_ASSERT((offsetof(ChangeNetworkCarEvent, mWheelModelId) == 0x10), "ChangeNetworkCarEvent wheel model at +0x10");
CGS_STATIC_ASSERT((offsetof(ChangeNetworkCarEvent, mf18)         == 0x18), "ChangeNetworkCarEvent float at +0x18");
CGS_STATIC_ASSERT((sizeof(ChangeNetworkCarEvent) == 32), "ChangeNetworkCarEvent is posted as 32 bytes");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerAddedEvent, meTeam)                  == 0x14), "OnlinePlayerAddedEvent team at +0x14");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerAddedEvent, mf18)                    == 0x18), "OnlinePlayerAddedEvent float at +0x18");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerAddedEvent, mu16CarColourIndex)      == 0x1C), "OnlinePlayerAddedEvent colour at +0x1C");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerAddedEvent, mu16CarPaintFinishIndex) == 0x1E), "OnlinePlayerAddedEvent paint finish at +0x1E");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerAddedEvent, mbIsLocalPlayer)         == 0x20), "OnlinePlayerAddedEvent local flag at +0x20");
CGS_STATIC_ASSERT((sizeof(OnlinePlayerAddedEvent) == 40), "OnlinePlayerAddedEvent is posted as 40 bytes");
CGS_STATIC_ASSERT((offsetof(OnlinePlayerRemovedEvent, mbIsLocalPlayerInGame) == 0x04), "OnlinePlayerRemovedEvent flag at +0x04");
CGS_STATIC_ASSERT((sizeof(OnlinePlayerRemovedEvent) == 8), "OnlinePlayerRemovedEvent is posted as 8 bytes");

// X360 0x823A7770. mNetworkPlayerID at offset 0.
struct RemotePlayerDisconnectedEvent : public GameEvent<E_EVENT_REMOTE_PLAYER_DISCONNECTED>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;

    void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lNetworkPlayerID)   // ARTIST 0x823A7770
    {
        CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
                      CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3189);
        mNetworkPlayerID = lNetworkPlayerID;
    }

    // DWARF BrnGameEvents.h:2205, header-inline.
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; }
};

// ===== Online lobby events (ProcessGameEvents cases 122 / 124 / 125 / 139 / 140) =====
// The offsets are the ones the case arms read.

// Case 122: the local player's network id at +0 (stored as the module's local id).
struct LocalPlayerConnectedEvent : public GameEvent<E_EVENT_LOCAL_PLAYER_CONNECTED>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;   // +0x00
};

// Case 124: the local player left the lobby. Empty signal (posted with size 1).
struct LocalPlayerLeftLobby : public GameEvent<E_EVENT_LOCAL_PLAYER_LEFT_LOBBY> {};
CGS_STATIC_ASSERT((sizeof(LocalPlayerLeftLobby) == 1), "posted with size 1");

// Case 125: the lobby's game parameters changed (mode word at +0, ranked byte at +4).
struct OnlineGameParamsChanged : public GameEvent<E_EVENT_ONLINE_GAME_PARAMS_CHANGED>
{
    EGameModeType meGameMode;   // +0x00
    bool          mbIsRanked;   // +0x04
};

// Case 139: a remote player's burnout-skillz record. The network bridge posts it as 64 bytes:
// player id +0, the 56-byte skillz table +4, the initial-data byte +0x3C.
struct NewRemoteBurnoutSkillzEvent : public GameEvent<E_EVENT_ONLINE_NEW_BURNOUT_SKILLZ>
{
    BrnNetwork::NetworkPlayerID mPlayerID;       // +0x00
    BurnoutSkillzData           mNewSkillzData;  // +0x04
    bool                        mbInitialData;   // +0x3C
};
CGS_STATIC_ASSERT((offsetof(NewRemoteBurnoutSkillzEvent, mNewSkillzData) == 0x04), "skillz table at +0x04");
CGS_STATIC_ASSERT((offsetof(NewRemoteBurnoutSkillzEvent, mbInitialData)  == 0x3C), "initial-data byte at +0x3C");
CGS_STATIC_ASSERT((sizeof(NewRemoteBurnoutSkillzEvent) == 64), "posted as 64 bytes");

// Case 140: host change. Two bytes (the network bridge's {isLocalNowHost, isFirstHost}).
struct OnlineNewHostEvent : public GameEvent<E_EVENT_ONLINE_NEW_HOST>
{
    bool mbIsLocalPlayerNowHost;   // +0x00
    bool mbIsFirstHost;            // +0x01
};

// Case 126: the online game launched. The arm tests mbSuccessfulLaunch (+5) and hands the class
// limit (+0) and the host-choice byte (+4) to OnlineCarSelectManager::EnterOnlineCarSelect.
struct OnlineGameLaunchedEvent : public GameEvent<E_EVENT_ONLINE_GAME_LAUNCHED>
{
    s32  miVehicleClassLimit;         // +0x00
    bool mbHostChoiceCarAndNotHost;   // +0x04
    bool mbSuccessfulLaunch;          // +0x05
};
CGS_STATIC_ASSERT((offsetof(OnlineGameLaunchedEvent, mbSuccessfulLaunch)        == 0x05), "launch byte at +0x05");

// Case 20: the player accepted a mode. The members' placement is the one the case-20 arm reads: the
// count byte at +0x4C, the run it passes as AddCheckpoint's landmark argument at +0x08 and the run
// it passes as the AI-section argument at +0x2C, which leaves exactly the 4-byte mode word at
// +0x28.
struct PlayerAcceptedModeEvent : public GameEvent<E_EVENT_PLAYER_ACCEPTED_MODE>
{
    CgsID         mRaceId;                       // +0x00
    LandmarkIndex maLandmarkIndices[16];         // +0x08
    EGameModeType meModeType;                    // +0x28
    u16           mauLandmarkSectionIds[16];     // +0x2C
    u8            muNumLandmarks;                // +0x4C
};
CGS_STATIC_ASSERT((offsetof(PlayerAcceptedModeEvent, maLandmarkIndices)     == 0x08), "landmark run at +0x08");
CGS_STATIC_ASSERT((offsetof(PlayerAcceptedModeEvent, mauLandmarkSectionIds) == 0x2C), "section run at +0x2C");
CGS_STATIC_ASSERT((offsetof(PlayerAcceptedModeEvent, muNumLandmarks)        == 0x4C), "count byte at +0x4C");

// ===== Freeburn-challenge selection / remote events (cases 162..164, 168..170) =====

// Case 162, built by BridgeGuiToGameState from GUI 573: the challenge id at +0, the selector
// action at +8 (the arm's switch), the challenge style at +0xC.
struct FreeburnChallengeSelectedEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_SELECTED>
{
    enum EFreeburnChallengeAction
    {
        E_ACTION_CHOSEN   = 0,
        E_ACTION_CANCELED = 1,
        E_ACTION_SHOWN    = 2,
        E_ACTION_HIDDEN   = 3,
    };

    CgsID                    mChallengeID;               // +0x00
    EFreeburnChallengeAction meAction;                   // +0x08
    s32                      meFreeburnChallengeStyle;   // +0x0C (ChallengeListEntry::EFreeburnChallengeStyle)
};
CGS_STATIC_ASSERT((offsetof(FreeburnChallengeSelectedEvent, meAction) == 0x08), "selector action at +0x08");
CGS_STATIC_ASSERT((sizeof(FreeburnChallengeSelectedEvent) == 16), "posted as 16 bytes");

// Cases 163 / 164: the challenge id at +0 (8 bytes each).
struct FreeburnChallengeSelectedRemotelyEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_SELECTED_REMOTELY>
{
    CgsID mChallengeID;   // +0x00
};
struct FreeburnChallengeTriggeredRemotelyEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_TRIGGERED_REMOTELY>
{
    CgsID mChallengeID;   // +0x00
};

// Case 168: the challenge id at +0 and the end status at +8 (16 bytes).
struct FreeburnChallengeEndedEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_ENDED>
{
    CgsID            mChallengeID;        // +0x00
    EChallengeStatus meChallengeStatus;   // +0x08
};
CGS_STATIC_ASSERT((offsetof(FreeburnChallengeEndedEvent, meChallengeStatus) == 0x08), "status at +0x08");
CGS_STATIC_ASSERT((sizeof(FreeburnChallengeEndedEvent) == 16), "posted as 16 bytes");

// Case 170: empty signal (GUI 580 bridge, size 1).
struct FreeburnChallengeRequestEveryPlayerStatusEvent : public GameEvent<E_EVENT_REQUEST_EVERY_PLAYER_COMPLETION_STATUS> {};

// X360 0x82542068 (Clear) / 0x825420C8 (SetPlayerData). Full 256-byte X360 layout (grown from the
// former minimal slice): the three X360 facts that NetworkRoundManager::NetworkGameStarted bakes --
// miNumRounds @ offset 8, mbIsStartingGameAfterPlayerJoin @ offset 248, sizeof == 256 (memcpy) --
// all land EXACTLY with this member set/order. mafPlayerData[8] is RETAINED (it pushes
// mbIsStartingGameAfterPlayerJoin to 248; absent from the PS3 DWARF, but the X360 offset proves it
// real). meBoostType spelled s32 (BrnNetwork::EBoostType has no committed home; same 4B storage).
struct StartNetworkGameEvent : public GameEvent<E_EVENT_START_NETWORK_GAME>
{
    s32                         miNumRaceCars;                            // 0x00
    EGameModeType               meGameMode;                               // 0x04
    s32                         miNumRounds;                              // 0x08
    u32                         muRandomSeedForGame;                      // 0x0C
    bool                        mbRefreshOnly;                            // 0x10
    CgsID                       maCarIds[KI_MAX_RACE_CARS];               // 0x18
    u16                         mau16CarColourIndex[KI_MAX_RACE_CARS];
    u16                         mau16CarPaintFinishIndex[KI_MAX_RACE_CARS];
    EPlayerTeam                 maePlayerTeam[KI_MAX_RACE_CARS];
    BrnNetwork::NetworkPlayerID maNetworkPlayerID[KI_MAX_RACE_CARS];
    f32                         mafPlayerData[KI_MAX_RACE_CARS];          // 0xB8
    bool                        mabPlayerHasFever[KI_MAX_RACE_CARS];
    BrnNetwork::NetworkPlayerID mLocalNetworkPlayerID;                    // 0xE0 (224)
    s32                         miHostGridPosition;                       // 0xE4 (228)
    s32                         miNumRunnerCrashes;                       // 0xE8 (232)
    s32                         meBoostType;                              // 0xEC (236) BrnNetwork::EBoostType (s32)
    f32                         mfTimeLimit;                              // 0xF0 (240)
    bool                        mbRedTeamHaveInfiniteBoost;               // 0xF4 (244)
    bool                        mbIsTrafficOn;                            // 0xF5 (245)
    bool                        mbIsTrafficCheckingOn;                    // 0xF6 (246)
    bool                        mbIsRanked;                               // 0xF7 (247)
    bool                        mbIsStartingGameAfterPlayerJoin;          // 0xF8 (248)
    bool                        mbIsStartingFreeburnLobbyAfterOnlineEvent; // 0xF9 (249)
    bool                        mbForceStartFreeburnLobby;                // 0xFA (250)

    void Clear();
    // DWARF BrnGameEvents.h:861 (header-inline, no assert: the accessors at :861 / :865 / :869 are four
    // lines each). ModeManager::SetOnlineRoadRageTeamsGameParams reads the teams through it.
    EPlayerTeam GetPlayerTeam(s32 liPlayerIndex) const { return maePlayerTeam[liPlayerIndex]; }
    // DWARF BrnGameEvents.h:865 / :877 / :891 / :907 / :921, header-inline.
    CgsID GetPlayerCarID(s32 liPlayerIndex) const { return maCarIds[liPlayerIndex]; }
    BrnNetwork::NetworkPlayerID GetNetworkPlayerID(s32 liPlayerIndex) const { return maNetworkPlayerID[liPlayerIndex]; }
    BrnNetwork::NetworkPlayerID GetLocalNetworkPlayerID() const { return mLocalNetworkPlayerID; }
    bool GetStartingGameAfterPlayerJoin() const { return mbIsStartingGameAfterPlayerJoin; }
    bool GetForceStartFreeburnLobby() const { return mbForceStartFreeburnLobby; }
    // DWARF BrnGameEvents.h:897 / :900 / :924 / :927 / :930 / :933 (three lines each: header-inline, no assert).
    // The online modes' Start bodies read the event through them.
    bool GetTrafficOn() const                          { return mbIsTrafficOn; }
    bool GetRedTeamInfiniteBoost() const               { return mbRedTeamHaveInfiniteBoost; }
    bool IsTrafficCheckingOn() const                   { return mbIsTrafficCheckingOn; }
    s32  GetBoostType() const                          { return meBoostType; }   // BrnNetwork::EBoostType, s32 here
    s32  GetNumRunnerCrashes() const                   { return miNumRunnerCrashes; }
    f32  GetTimeLimit() const                          { return mfTimeLimit; }

    // DWARF BrnGameEvents.h:937 (SetTimeLimit), :857 (SetGameData), :888 (SetLocalNetworkPlayerID): header-inline,
    // defined further down the header on the PS3 build (inline-expanded rows 3447 / 3353..3358 / 3333..3334 in
    // StateManager::StartGameMode). ARTIST has no standalone copy of any of the three and expands them in
    // StateManager::StartGameMode (0x8256EFC0..0x8256F044), so StartGameMode calls them.
    void SetTimeLimit(f32 lfTimeLimit)
    {
        mfTimeLimit = lfTimeLimit;
    }
    // The stores follow the PS3 line order: ranked, traffic, traffic checking, infinite boost, boost type, runner
    // crashes, then SetTimeLimit. DWARF's parameter list is (bool, bool, bool, bool, EBoostType, int32_t, float32_t).
    void SetGameData(bool lbIsRanked, bool lbIsTrafficOn, bool lbRedTeamHaveInfiniteBoost, bool lbIsTrafficCheckingOn,
                     s32 leBoostType, s32 liNumRunnerCrashes, f32 lfTimeLimit)
    {
        mbIsRanked                 = lbIsRanked;
        mbIsTrafficOn              = lbIsTrafficOn;
        mbIsTrafficCheckingOn      = lbIsTrafficCheckingOn;
        mbRedTeamHaveInfiniteBoost = lbRedTeamHaveInfiniteBoost;
        meBoostType                = leBoostType;
        miNumRunnerCrashes         = liNumRunnerCrashes;
        SetTimeLimit(lfTimeLimit);
    }
    // ARTIST's assert string carries this header's path at line 3522 (0x8256F04C).
    void SetLocalNetworkPlayerID(BrnNetwork::NetworkPlayerID lLocalNetworkPlayerID)
    {
        CGS_ASSERT_AT(lLocalNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
            "lLocalNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3522);
        mLocalNetworkPlayerID = lLocalNetworkPlayerID;
    }

    // Reference shape plus the console's f32 after the paint-finish index (it lands in
    // mafPlayerData). The wheel id is taken and not stored. lbIsHost makes this slot the
    // host's grid position.
    void SetPlayerData(s32                         liPlayerIndex,
                       BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                       CgsID                       lCarId,
                       CgsID                       lWheelId,
                       u16                         lu16CarColourIndex,
                       u16                         lu16CarPaintFinishIndex,
                       f32                         lfPlayerData,
                       EPlayerTeam                 lePlayerTeam,
                       bool                        lbIsHost,
                       bool                        lbPlayerHasFever);
};

// X360 element copied as 10 dwords (40 bytes) by NetworkRoundManager::NetworkRoundStarted
// (0x823589E8). sizeof == 40: 16*LandmarkIndex(2) + LightTriggerId(4) + s32 (DWARF h:972).
struct StartNetworkRoundEvent : public GameEvent<E_EVENT_START_NETWORK_ROUND>
{
    BrnGameState::LandmarkIndex maLandmarks[16];      // 0x00, 16*2 = 32 bytes
    BrnTraffic::LightTriggerId  mLightTriggerID;      // 0x20
    s32                         miNumLandmarksInRound; // 0x24
}; // sizeof == 40

// ===== Freeburn-challenge events (ChallengeManager keystone) =====
// (LastSecondChallengeSuccess == FastBitArray<60> lives at its DWARF home,
//  BrnGameStateSharedIO.h:313, pulled in by the include above.)

// DWARF BrnGameEvents.h:2893 (member set + order); X360 field offsets attested by
// ChallengeManager::HandleSuccessUpdateEvent 0x8233CDE0 (mask u64 @0x00, arci @0x08,
// frame @0x0C -- compared against the manager's miLastChallengeResetFrame -- action @0x10).
struct FburnChallengeSuccessUpdateEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_SUCCESS_UPDATE>
{
    LastSecondChallengeSuccess mChallengeSuccessUpdate; // 0x00 (FastBitArray<60>, 8 bytes)
    EActiveRaceCarIndex        meActiveRaceCarIndex;    // 0x08
    s32                        miChallengeUpdateFrame;  // 0x0C
    s32                        miActionIndex;           // 0x10
};

// DWARF BrnGameEvents.h:2910 (member set + order). X360 DRIFT: HandleChallengeSuccessEvent
// 0x82316AE0 reads a frame number @0x0C (gated against miLastChallengeResetFrame) and the
// ARCI @0x10 -- the X360 build inserted miChallengeUpdateFrame before meActiveRaceCarIndex
// (absent from the PS3 DWARF member list).
struct FburnChallengeSuccessEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_SUCCESS>
{
    f32                 mafActionScores[2];         // 0x00
    bool                mabSuccessfulActions[2];    // 0x08
    bool                mabAccumulationThisFrame[2];// 0x0A
    s32                 miChallengeUpdateFrame;     // 0x0C (X360-only member; asm-attested)
    EActiveRaceCarIndex meActiveRaceCarIndex;       // 0x10
};

// ===== Road-rules events (StreetManager keystone, wave B) =====
// ADDITIVE GROW. Layouts are DWARF BrnGameEvents.h:1054/:2063/:2424/:2440/:2454/:2467;
// field offsets X360-proven by the StreetManager handler bodies (the GameEvent<> base is
// empty, so payloads start at +0 -- e.g. ProcessNetworkHighScoreEvent @ 0x82349F10 copies
// the 56-byte score from event+0 and reads the challenge index at +60 / friend flag at +64;
// ProcessConnectedOnlineEvent @ 0x8234A148 reads the reset time at +0).
// The E_EVENT_* tag values below are placeholders (template tags only, X360 discriminants
// owned by the GameStateModule::ProcessGameEvents dispatcher TU) on the committed
// unconfirmed-value precedent above.

// Buddy removed from the friends list (DWARF :1054): just the removed buddy's name.
// ProcessBuddyRemoved @ 0x8234A5A8 hands &mRemovedBuddyName straight to
// ClearAllChallengeDataForBuddy (CgsNetwork::PlayerName semantics, 16 bytes).
struct BuddyRemovedEvent : public GameEvent<E_EVENT_BUDDY_REMOVED>
{
    CgsNetwork::PlayerName mRemovedBuddyName;   // 0x00 (16B)
};

// ===== GUI data-request payloads (GameStateModule::ProcessGameEvents) =====
// Names and types are the debug info's; every offset is the one the ProcessGameEvents arm loads.

// The GUI asks for the preset race that starts at one landmark (`lhz` of +0x00).
struct LandmarkInfoRequestEvent : public GameEvent<E_EVENT_LANDMARK_VARIABLE_INFO_REQUEST>
{
    LandmarkIndex mLandmarkIndex;   // 0x00
};

// The GUI asks which district a world position lies in (one 16-byte vector load of +0x00).
struct RegionFromPositionRequestEvent : public GameEvent<E_EVENT_REGION_FROM_POSITION_REQUEST>
{
    Vector3 mPosition;   // 0x00
};

// The GUI asks for one road's rule data (0 == the road the player is on).
struct RoadRulesDataRequestEvent : public GameEvent<E_EVENT_ROAD_RULE_DATA_REQUEST>
{
    CgsID mRoadId;   // 0x00
};

// The GUI turns road-rule switching on or off (one byte).
struct RoadRuleInteractionChangeEvent : public GameEvent<E_EVENT_ROAD_RULE_INTERACTION_CHANGE>
{
    bool mbSwitchRoadRulesEnabled;   // 0x00
};

// The GUI switches the road rules between their offline and online flavour (one byte).
struct RoadRuleModeSwitchEvent : public GameEvent<E_EVENT_ROAD_RULE_MODE_SWITCH>
{
    bool mbIsOnline;   // 0x00
};

// The GUI asks for one rival's details.
struct RivalriesOneDataRequestEvent : public GameEvent<E_EVENT_ONE_RIVALRY_DATA_REQUEST>
{
    CgsID mRivalID;   // 0x00
};

// The GUI picks the road rule to play (`lwz` of +0x00, compared unsigned against 1 and 3).
struct GUISwitchRoadRuleStateEvent : public GameEvent<E_EVENT_GUI_SWITCHES_ROAD_RULE_STATE>
{
    enum ERoadRuleState
    {
        E_ROAD_RULE_STATE_OFF   = 0,
        E_ROAD_RULE_STATE_TIME  = 1,
        E_ROAD_RULE_STATE_CRASH = 2,
        E_ROAD_RULE_STATE_COUNT = 3
    };

    ERoadRuleState meRoadRuleState;   // 0x00
};

// The GUI gives the player's car to the player (true) or takes it away (one byte).
struct CarControlChangeRequestEvent : public GameEvent<E_CAR_CONTROL_CHANGE_REQUEST>
{
    bool mbPlayerShouldHaveControl;   // 0x00
};

// A remote player collected a stunt element (`ld` +0x00, `lwz` +0x08 and +0x0C).
struct OnlineNetworkPlayerCollectableEvent : public GameEvent<E_EVENT_ONLINE_COLLECTABLE>
{
    CgsID                       mID;               // 0x00
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;  // 0x08
    StuntElementType            meType;            // 0x0C
};

// The front end starts (true) or leaves an instant free-burn (one byte).
struct InstantFreeburnEvent : public GameEvent<E_EVENT_INSTANT_FREEBURN>
{
    bool mbIsDoingInstantFreeburn;   // 0x00
};

// The next four are console-only ids (104, 152, 153, 175) with no name in the image or the debug
// info, so they carry no GameEvent<> tag. Each struct is named after the local the arm asserts on.

// Id 104 ("lpEventDataRequest"): the GUI asks for the target score stored for one event.
struct EventDataRequestEvent : public GameEvent<static_cast<EGameEventType>(104)>
{
    CgsID mEventId;   // 0x00
};

// Id 152 ("lpTargetEventScore"): a target score to store for an event, or to remove. The first
// 24 bytes are the record head Profile::SetTargetEventScore takes by value; its first bytes are
// the target holder's name, which the arm hands to CgsNetwork::PlayerName::Construct.
struct TargetEventScoreEvent : public GameEvent<static_cast<EGameEventType>(152)>
{
    TargetEventScore::OpaqueHead mHead;      // 0x00
    CgsID                        mEventId;   // 0x18
    s32                          miScore;    // 0x20
    bool                         mbRemove;   // 0x24  true: remove the event's target score
};

// Id 153 ("lpDldScoreboardEvent"): a downloaded scoreboard names the event whose target holder
// the GUI shows.
struct DldScoreboardEvent : public GameEvent<static_cast<EGameEventType>(153)>
{
    CgsID mEventId;   // 0x00
};

// Id 175 ("lpUploadedModeScoresEvent"): the events whose pending score uploads completed.
struct UploadedModeScoresEvent : public GameEvent<static_cast<EGameEventType>(175)>
{
    CgsContainers::Array<s64, 15> maEventIds;   // 0x00 (count word at +0x78)
};

// GUI requests the score breakdown for one road (DWARF :2063).
struct RoadRulesScoreRequestEvent : public GameEvent<E_EVENT_ROAD_RULE_ROAD_SCORE_REQUEST>
{
    BrnStreetData::ChallengeIndex mRoadChallengeIndex;   // 0x00 (Road::ChallengeIndex == int32)
};

// A downloaded online personal-best record (DWARF :2424).
struct OnlineRoadRulesPersonalBestRecvEvent : public GameEvent<E_EVENT_ONLINE_ROAD_RULES_PB_RECV>
{
    BrnStreetData::ChallengeHighScoreEntry mPersonalBestScore;          // 0x00 (56B)
    BrnNetwork::NetworkPlayerID            mPersonalBestPlayerID;       // 0x38 (RoadRulesRecvData::NetworkPlayerID == s32)
    BrnStreetData::ChallengeIndex          mPersonalBestChallengeIndex; // 0x3C
    bool                                   mbWasPBByFriend;             // 0x40
};

// Road-rules score upload completed for a challenge-index range (DWARF :2440).
struct OnlineRoadRulesUploadedEvent : public GameEvent<E_EVENT_ONLINE_ROAD_RULES_UPLOADED>
{
    BrnStreetData::ChallengeIndex mStartUploadIndex;   // 0x00
    BrnStreetData::ChallengeIndex mEndUploadIndex;     // 0x04
};

// Road-rules download completed (DWARF :2454).
struct OnlineRoadRulesDownloadedEvent : public GameEvent<E_EVENT_ONLINE_ROAD_RULES_DOWNLOADED>
{
    u32 muTimestampOfDownload;   // 0x00
};

// Road-rules server connect info (DWARF :2467).
struct OnlineRoadRulesConnectInfoEvent : public GameEvent<E_EVENT_ONLINE_ROAD_RULES_CONNECT_INFO>
{
    u32 muLastRoadRulesResetTime;   // 0x00
};

// ===== ChallengeManager::ProcessEvent payloads (ChallengeManager keystone, wave C) =====
// ADDITIVE GROW. The sole reconstructed consumer is ChallengeManager::ProcessEvent
// (X360 0x8233D6A8); every field offset below is attested by that body's raw loads (the
// GameEvent<> base is empty, so payloads start at +0x00). DWARF BrnGameEvents.h lines
// noted per struct; the two stunt events DRIFT heavily from the lean PS3 records and are
// modelled X360-authoritatively (flagged members).

// Power-park scored (DWARF :2812). X360 case 54: meOutcome (lwz +0) == 1 (E_PPO_SUCCESS)
// gates; miOtherPlayersInvolved (lwz +8) >= 2 selects PLAYER_POWER_PARKING(11) over
// TRAFFIC_POWER_PARKING(12); miOverallRating (lwz +4, fcfid -> f32) is the score.
// meOutcome is BrnWorld::EPowerParkOutcome stored as s32 (the enum's home is
// BrnPowerParkingManager.h, reached through BrnGameActions.h; s32 storage keeps this header
// decoupled -- StartNetworkGameEvent precedent).
struct PowerParkResultEvent : public GameEvent<E_EVENT_POWER_PARK_RESULT>
{
    BrnWorld::EPowerParkOutcome meOutcome;               // 0x00 (:2814, BrnWorld::EPowerParkOutcome; s32 storage)
    s32 miOverallRating;         // 0x04 (:2815)
    s32 miOtherPlayersInvolved;  // 0x08 (:2816)
};

// Boost ran out / completed (DWARF :2826). X360 case 55: the f32 at +0 feeds
// E_FREEBURN_SKILL_BOOST_TIME(14).
struct BoostTimeCompleteEvent : public GameEvent<E_EVENT_BOOST_TIME_COMPLETE>
{
    f32 mfTimeSpentBoosting;   // 0x00 (:2828)
};

// Near miss scored (DWARF :1489). X360 case 65: miCount (lwz +0, fcfid -> f32) feeds
// E_FREEBURN_SKILL_NEAR_MISS(4). meNearMissType is BrnWorld::ENearMissType stored as s32
// (its committed home is BrnNearMissManager.h; not read by this consumer).
struct NearMissEvent : public GameEvent<E_EVENT_NEAR_MISS>
{
    s32 miCount;         // 0x00 (:1490)
    BrnWorld::ENearMissType meNearMissType;  // 0x04 (:1491, BrnWorld::ENearMissType; s32 storage)
};

// Near-miss chain completed (DWARF :1516). X360 case 66: miCount (lwz +0, fcfid) feeds
// E_FREEBURN_SKILL_NEAR_MISS(4) -- same tail as case 65.
struct NearMissChainCompleteEvent : public GameEvent<E_EVENT_NEAR_MISS_CHAIN_COMPLETED>
{
    s32  miCount;                 // 0x00 (:1517)
    bool mbCompletedSuccessfully; // 0x04 (:1518; not read by ProcessEvent)
};

// Drift scored (DWARF :1586). X360 case 67: the f32 at +0 feeds E_FREEBURN_SKILL_DRIFT(3).
struct DriftingEvent : public GameEvent<E_EVENT_DRIFTING>
{
    f32 mfDistance;   // 0x00 (:1587)
};

// Oncoming (driving into oncoming traffic) in progress / completed (DWARF :1975/:1988).
// X360 cases 70/71: the f32 at +0 feeds E_FREEBURN_SKILL_ONCOMING(0).
struct OncomingEvent : public GameEvent<E_EVENT_ONCOMING>
{
    f32 mfDistance;   // 0x00 (:1976)
};
struct OncomingCompletedEvent : public GameEvent<E_EVENT_ONCOMING_COMPLETED>
{
    f32 mfDistance;   // 0x00 (:1989)
};

// ====================================================================================
// ⭐⭐⭐ [boost-ticker wave 2026-09-14] The remaining boost-ticker world-event payloads.
// Member names/types are the DecFIGS DWARF's (BrnGameEvents.h :1490/:1601/:1615/:1532/
// :1546/:1559); every offset is attested by the console PRODUCER's stores and re-attested
// by GameStateModule::ProcessGameEvents' arm, which copies exactly these words into the
// game action it posts.
// ====================================================================================

// The SCORED near miss (X360 id 64). Producer NearMissManager::NearMissEvent @0x822F88B8
// (`AddEvent(q, {miNearMissCount, leNearMissType}, 64, 8)`); ProcessGameEvents case 64
// copies both words into game action 171, which becomes GUI event 384.
// This is the SAME two-word shape the DWARF gives its `NearMissEvent`; the tree's
// `struct NearMissEvent` above is the ChallengeManager-facing one at id 65 (see the
// enumerator note) and is left alone.
struct NearMissScoredEvent : public GameEvent<E_EVENT_NEAR_MISS_SCORED>
{
    s32 miCount;         // 0x00 (:1490)
    BrnWorld::ENearMissType meNearMissType;  // 0x04 (:1491, BrnWorld::ENearMissType; s32 storage -- same
                         //       decoupling the sibling NearMissEvent above uses)
};

// Flat spin (X360 id 68). Producer BoostStrategy::Update @0x822F8130 posts the live
// mfSpinAngle whenever it is outside +/-FLT_EPSILON; ProcessGameEvents case 68 -> action 173.
struct SpinningEvent : public GameEvent<E_EVENT_SPINNING>
{
    f32 mfSpinAngle;   // 0x00 (:1601)
};

// Airborne (X360 id 69). Producer AirTimeManager::Update @0x822F8C88 (two AddEvent sites,
// both `..., 69, 8`); ProcessGameEvents case 69 copies both words into action 174 AND
// keeps the session maximum of mfCurrentJumpAirTime.
struct InAirEvent : public GameEvent<E_EVENT_IN_AIR>
{
    f32 mfCumulativeAirTime;   // 0x00 (:1615)
    f32 mfCurrentJumpAirTime;  // 0x04 (:1616)
};

// Tailgating (X360 id 72). Producer BoostStrategy::Update @0x822F8130
// (`AddEvent(q, {mfTailgatingDistance, meTailgatedCarIndex}, 72, 8)`); ProcessGameEvents
// case 72 copies both words into action 176 (the GUI event keeps only the distance).
struct TailgatingEvent : public GameEvent<E_EVENT_TAILGATING>
{
    f32 mfDistance;             // 0x00 (:1532)
    ::EActiveRaceCarIndex meTailgatedCarIndex;    // 0x04 (:1533, EActiveRaceCarIndex; s32 storage keeps this
                                //       header free of BurnoutConstants.h)
};

// ⭐⭐⭐ [boost-wave2 2026-09-14] A rival-vs-player vehicle impact (X360 id 31, 12 bytes).
// DWARF BrnGameEvents.h:1324-1329 gives all three members and their order; the X360 consumer
// SendVehicleImpactMessages @0x82381A00 confirms every one of them:
//   `lwz r11, 0(r31)` -> the impact type, used to index the two 9-entry message-id tables
//   `lwz r30, 4(r31)` -> compared against GetPlayerActiveRaceCarIndex() to choose action 53
//                        (the player is the AGGRESSOR) vs action 54 (the player is the victim)
//   `lwz r9,  8(r31)` -> copied through untouched; ProcessGameEvents' case-31 arm compares it
//                        against the player index too, for the victim-side rumble.
struct VehicleImpactEvent : public GameEvent<E_EVENT_VEHICLE_IMPACT>
{
    BrnPhysics::Vehicle::EImpactType meImpactType;                  // 0x00 (:1327, BrnPhysics::Vehicle::EImpactType; s32
                                       //       storage keeps this header free of the physics
                                       //       constants header, same reason meTailgatedCarIndex
                                       //       above stores EActiveRaceCarIndex as s32)
    ::EActiveRaceCarIndex meAggressorActiveRaceCarIndex; // 0x04 (:1328, EActiveRaceCarIndex)
    ::EActiveRaceCarIndex meVictimActiveRaceCarIndex;    // 0x08 (:1329, EActiveRaceCarIndex)
};

// ---- The crash / pickup / training payloads ProcessGameEvents reads. Member names and
// types are the debug info's (BrnGameEvents.h line per member); every offset is the arm's own load.

// The player's car was placed on track (id 37, DWARF h:1155, no members; posted with size 1 at 0x822F4700).
struct PlayerResetOnTrackEvent : public GameEvent<E_EVENT_PLAYER_RESET_ON_TRACK> {};

// A race car drove into a crash (id 38). The arm copies the index into action 10.
struct RaceCarDrivingInCrashEvent : public GameEvent<E_EVENT_RACE_CAR_DRIVING_IN_CRASH>
{
    EActiveRaceCarIndex meActiveRaceCarIndex;   // +0x00
};

// Start a crash breaker (id 44, 32 bytes). The arm copies the whole record into action 135 and
// hands it to CrashModeScoring::DealWithCrashbreakerRequest, which reads mfTimeUntilStart.
struct TriggerCrashBreakerEvent : public GameEvent<E_EVENT_TRIGGER_CRASH_BREAKER>
{
    Vector3             mPosition;          // +0x00
    EActiveRaceCarIndex meRaceCarIndex;     // +0x10
    f32                 mfNormMagnitude;    // +0x14
    f32                 mfTimeUntilStart;   // +0x18
    f32                 mfDurationTime;     // +0x1C
};
CGS_STATIC_ASSERT((offsetof(TriggerCrashBreakerEvent, meRaceCarIndex)   == 0x10), "event 44 race car index at +0x10");
CGS_STATIC_ASSERT((offsetof(TriggerCrashBreakerEvent, mfTimeUntilStart) == 0x18), "event 44 start delay at +0x18");
CGS_STATIC_ASSERT((sizeof(TriggerCrashBreakerEvent) == 32), "event 44 is 32 bytes");

// Cancel a crash breaker (id 45). The arm copies the index into action 136.
struct CancelCrashBreakerEvent : public GameEvent<E_EVENT_CANCEL_CRASH_BREAKER>
{
    EActiveRaceCarIndex meRaceCarIndex;   // +0x00
};

// A crash-mode pickup was collected (id 46); CrashModeScoring::DealWithPickup takes it.
struct PickupEvent : public GameEvent<E_EVENT_PICKUP>
{
    EActiveRaceCarIndex meRaceCarIndex;   // +0x00
};

// Cars leapt over in a crash (id 47, 4 bytes); CrashModeScoring::DealWithVehicleLeaping adds the
// count to its running total.
struct VehicleLeaptEvent : public GameEvent<E_EVENT_VEHICLE_LEAPT>
{
    s32 miVehicleLeaptCount;   // +0x00
};

// A race car or traffic vehicle crashed (id 63, 32 bytes). DWARF BrnGameEvents.h:1468..1476 names the six
// members and their order. VehicleManager::SetNetworkCarCrashing writes the first two, the flag, the
// float and the index at 0x82634800..0x82634818 and leaves the CgsID untouched.
struct VehicleCrashedEvent : public GameEvent<E_EVENT_VEHICLE_CRASHED>
{
    CgsSceneManager::EntityId mCrashedEntityID;       // +0x00 (:1471)
    CgsSceneManager::EntityId mCrashedIntoEntityID;   // +0x04 (:1472)
    CgsID                     mCrashedEntityCgsId;    // +0x08 (:1473)
    bool                      mbIsTraffic;            // +0x10 (:1474)
    f32                       mfTrafficVehicleMass;   // +0x14 (:1475)
    EActiveRaceCarIndex       meActiveRaceCarIndex;   // +0x18 (:1476)
};
CGS_STATIC_ASSERT((offsetof(VehicleCrashedEvent, mbIsTraffic)           == 0x10), "event 63 flag byte at +0x10 (stb 0x140)");
CGS_STATIC_ASSERT((offsetof(VehicleCrashedEvent, mfTrafficVehicleMass)  == 0x14), "event 63 float at +0x14 (stfs 0x144)");
CGS_STATIC_ASSERT((offsetof(VehicleCrashedEvent, meActiveRaceCarIndex)  == 0x18), "event 63 index at +0x18 (stw 0x148)");
CGS_STATIC_ASSERT((sizeof(VehicleCrashedEvent) == 32), "event 63 is posted with size 32 (li r6,0x20)");

// The crashing car reached a new road (id 48, 1 byte). The arm copies the flag into action 141.
struct EnterNewRoadEvent : public GameEvent<E_EVENT_ENTER_NEW_ROAD>
{
    bool mbIsJunction;   // +0x00
};

// One crash-combo entry (id 75). The arm copies both words into action 124 and bumps the crash
// scorer's stunt count. meEntryType is BrnWorld::EComboEntryType, stored as s32 (the enum has no
// home in this tree yet).
struct CrashComboItemEvent : public GameEvent<E_EVENT_CRASH_COMBO_ITEM>
{
    BrnWorld::EComboEntryType meEntryType;   // +0x00
    f32 mfValue;       // +0x04
};

// Aftertouch input on a crashing car (id 76). The arm copies the three words into action 178.
struct AftertouchEvent : public GameEvent<E_EVENT_AFTERTOUCH>
{
    EActiveRaceCarIndex meRaceCarIndex;         // +0x00
    f32                 mfForwardAftertouch;    // +0x04
    f32                 mfSidewaysAftertouch;   // +0x08
};

// A training tip was asked for (id 113); the arm hands the type to TrainingManager::RequestTraining.
// meTrainingType is BrnProgression::ETrainingType, stored as s32.
struct RequestGameTrainingEvent : public GameEvent<E_EVENT_GAME_TRAINING_REQUEST>
{
    BrnProgression::ETrainingType meTrainingType;   // +0x00
};

// [FX-SHOWTIME2 2026-09-24] The showtime bounce report (X360 id 52, 32 bytes). DWARF
// BrnGameEvents.h:2782-2790 gives the seven members, their order and their names.
// PRODUCER VehicleManager::ProcessAftertouchEvents @0x82633DE8: RaceCarPhysics::GetRecentBounce
// (DWARF :319, lpiBounceChain .. lpContactPoint) writes STRAIGHT INTO the stack record -- r4 = +0x00,
// r5/r6/r7/r8 = +0x04/+0x05/+0x06/+0x07, r9 = +0x08, r10 = +0x10 (@0x82633E80..0x82633E98) -- and the
// record is posted with `li r6, 0x20`.
// CONSUMER ProcessGameEvents case 52 @0x823A3D74..0x823A3DF0: `lwz 0` / `lbz 4, 5, 6, 7` / `lwz 8` /
// `lvx128 +0x10`. The four bytes at +0x0C are the Vector3's alignment pad (nothing reads or writes them).
struct JustBouncedEvent : public GameEvent<E_EVENT_JUST_BOUNCED>
{
    s32      miBounceChain;       // +0x00 (:2784)
    bool     mbFromStationary;    // +0x04 (:2785)
    bool     mbOnCar;             // +0x05 (:2786)
    bool     mbBoostedBounce;     // +0x06 (:2787)
    bool     mbGoodImpact;        // +0x07 (:2788)
    CgsSceneManager::EntityId midImpactEntityId;   // +0x08 (:2789)
    Vector3  mContactPoint;       // +0x10 (:2790)
};
CGS_STATIC_ASSERT((sizeof(JustBouncedEvent) == 32),                      "event 52 wire size (li r6, 0x20 @0x82633EB0)");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, miBounceChain)     == 0x00), "GetRecentBounce r4 / case 52 lwz 0");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, mbFromStationary)  == 0x04), "GetRecentBounce r5 / case 52 lbz 4");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, mbOnCar)           == 0x05), "GetRecentBounce r6 / case 52 lbz 5");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, mbBoostedBounce)   == 0x06), "GetRecentBounce r7 / case 52 lbz 6");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, mbGoodImpact)      == 0x07), "GetRecentBounce r8 / case 52 lbz 7");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, midImpactEntityId) == 0x08), "GetRecentBounce r9 / case 52 lwz 8");
CGS_STATIC_ASSERT((offsetof(JustBouncedEvent, mContactPoint)     == 0x10), "GetRecentBounce r10 / case 52 lvx128 +0x10");

// [FX-SHOWTIME2 2026-09-24] "An extra spin was just applied" (X360 id 53, 1 byte). DWARF :2801 -- no
// members. The producer posts it once per consumed latch (ProcessAftertouchEvents @0x82633EC4..
// 0x82633EF0); ProcessGameEvents case 53 relays it as action 145.
struct JustAppliedExtraSpinEvent : public GameEvent<E_EVENT_JUST_APPLIED_EXTRA_SPIN> {};
CGS_STATIC_ASSERT((sizeof(JustAppliedExtraSpinEvent) == 1), "event 53 wire size (li r6, 1 @0x82633EE0)");

// A traffic check landed (X360 id 73) -- the 2-byte vehicle index. Consumed by
// TrafficCheckManager::Update (which counts the chain) and by ProcessGameEvents case 73,
// which forwards it as action 107 so RaceCarEntityModule can award the boost.
struct TrafficCheckingEvent : public GameEvent<E_EVENT_TRAFFIC_CHECKING>
{
    u16 muVehicleIndex;   // 0x00 (:1546)
};

// The running traffic-check chain (X360 id 74). Producer TrafficCheckManager::Update
// @0x822F8F20 (`AddEvent(out, &miCurrentCheckChain, 74, 4)`); ProcessGameEvents case 74
// forwards it as action 108, which becomes GUI event 383.
struct TrafficCheckingChainEvent : public GameEvent<E_EVENT_TRAFFIC_CHECKING_CHAIN>
{
    s32 miChainSize;   // 0x00 (:1559)
};

// A freeburn-challenge action succeeded (network echo) (DWARF :2507). X360 case 165:
// mChallengeID (64-bit compare vs mpCurrentChallenge's id), miActionIndex (bound-asserted
// "lpActionSuccessEvent->miActionIndex < mpCurrentChallenge->GetNumActions()").
struct FreeburnChallengeActionSuccessEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_ACTION_SUCCESS>
{
    CgsID mChallengeID;  // 0x00 (:2509)
    s32   miActionIndex; // 0x08 (:2510)
};

// A freeburn challenge (or one of its action slots) was reset (DWARF :2522). SHARED by the
// X360 cases 166 (reset the one slot miActionIndex) and 167 (reset slots 0..miActionIndex)
// -- both assert "lpResetEvent" and 64-bit-compare mChallengeID vs the current challenge's
// (Hex-Rays renders that cmpld as a nonsense self-compare of the entry's id halves; the raw
// asm is `ld +0(event); ld +0xC0(challenge); cmpld`).
struct FreeburnChallengeResetAllActionsEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_RESET_ALL_ACTIONS>
{
    CgsID mChallengeID;    // 0x00
    s32   miActionIndex;   // 0x08
};
struct FreeburnChallengeResetEvent : public GameEvent<E_EVENT_FREEBURN_CHALLENGE_RESET>
{
    CgsID mChallengeID;  // 0x00 (:2524)
    s32   miActionIndex; // 0x08 (:2525)
};

// The active-challenge announcement received on join (DWARF :2927). X360 case 173 reads
// count @0x28, walks the ARCI block from +0x00 (bound asserts spell
// "lpActiveChallengeEvent->maePlayersInChallengeARCI[liIndex] ...") and resolves the
// challenge from the CgsID @0x20. NOTE: this event KEEPS the PS3 member order -- the
// matching ActiveFburnChallengeAction (BrnGameActions.h) is the one whose X360 order drifts.
struct ActiveFburnChallengeEvent : public GameEvent<E_EVENT_ACTIVE_FREEBURN_CHALLENGE>
{
    static const s32 KI_MAX_NETWORK_PLAYERS = 7;

    EActiveRaceCarIndex maePlayersInChallengeARCI[KI_MAX_NETWORK_PLAYERS]; // 0x00..0x1B (:2929)
    CgsID               mChallengeID;             // 0x20 (:2930; 8-aligned)
    s32                 miNumPlayersInChallenge;  // 0x28 (:2931)
}; // sizeof == 0x30

// ---- X360 stunt events (heavy X360-vs-DWARF drift; modelled X360-authoritatively) ----
// The PS3 DWARF records CompletedStuntEvent (:497) / InProgressStuntEvent (:524) as lean
// scalar structs. The X360 build's records are LARGER: they carry a per-stunt-run-slot
// score/flag block (the 19 X360-only stunt-run skills) and, on the in-progress event, the
// same convoy block OnStuntElementCompleteAction (BrnGameActions.h) carries at identical
// offsets (member ids @0x44, count @0x64). Every named field below is offset-attested by
// a ProcessEvent raw load; DWARF names are applied where the consuming skill id proves the
// semantic (noted); X360-only members are FLAGGED. maReserved* gaps are DWARF-silent.
//
// The stunt-run block: both events read f32 @ (4 * K) and (completed only) the byte
// @ (0x44 + K - 1), where K == the type-22/23 action's GetTargetValue(1) (the action's
// 1-BASED stunt-run slot; ChallengeListEntryAction+0x38). So mafStuntRunScores[K-1] sits
// at +0x04 and mabStuntRunScored[K-1] at +0x44. The [12] extents are the largest that fit
// the attested neighbours (scores < +0x34 tail region, flags < +0x50) -- FLAGGED. On the
// in-progress event the scores stop at +0x24, where the convoy leg distances start.
struct CompletedStuntEvent : public GameEvent<E_EVENT_COMPLETED_STUNT>
{
    u32  muStuntActionComplete;        // 0x00 (:499; completed-stunt-kind bit mask: 0x1 barrel
                                       //       roll, 0x2 flatspin, 0x10 landing, 0x40/0x80 drift,
                                       //       0x100 air, 0x200 air distance, 0x400 stunt-run,
                                       //       0x800 skill-37 count)
    // The producer OutputStuntsCompleted copies 32, 32 and 8 bytes to +0x04, +0x24 and +0x44 and stores a word at +0x4C
    // (0x8263B44C..0x8263B4D0).
    f32  mafStuntRunScores[8];         // 0x04..0x23 FLAG: X360-only, 1-based slot K reads [K-1]
    s32  maConvoyMemberARCIs[8];       // 0x24..0x43 FLAG: X360-only
    bool mabStuntRunScored[8];         // 0x44..0x4B FLAG: X360-only ("slot K scored" gate)
    s32  miConvoyMemberCount;          // 0x4C FLAG: X360-only
    s32  miCompletedBarrelRolls;       // 0x50 (:511; lwz+fcfid, feeds BARREL_ROLL(9)/(10))
    s32  miCompletedSkill37Count;      // 0x54 FLAG: X360-only count (lwz+fcfid, feeds drifted skill 37)
    f32  mfCompletedBarrelRollAngle;   // 0x58 (reference order; ProcessGameEvents case 119 copies it to
                                       //       CompletedStuntAction +0x04)
    f32  mfCompletedAirSpinAngle;      // 0x5C (:502; radians -- consumer scales by 57.29578,
                                       //       feeds FLATSPIN(1)/FLATSPIN_REVERSE(2))
    f32  mfCompletedHandbreakTurnAngle; // 0x60 (reference order; case 119 -> action +0x0C, and the
                                        //       profile's best handbrake-turn stat)
    f32  mfCompletedDriftTime;         // 0x64 (reference order; case 119 -> action +0x10)
    f32  mfCompletedDriftDistance;     // 0x68 (feeds DRIFT(3); drift skill is distance-valued per
                                       //       DriftingEvent -- DWARF also lists a DriftTime, FLAG)
    f32  mfCompletedAirTime;           // 0x6C (:506; feeds AIR(15))
    f32  mfCompletedAirDistance;       // 0x70 (:508; feeds AIR_DISTANCE(16))
    u8   maReserved0x74[0xC];          // 0x74..0x7F
    bool mbSuccessfulLanding;          // 0x80 (:507; feeds SUCCESSFUL_LANDING(5)/(6))
    bool mbInReverse;                  // 0x81 (:509; selects the _REVERSE twin skill)
    bool mbStuntRunEnded;              // 0x82 FLAG: X360-only (latches drifted skill 19 to 0.0)
};

struct InProgressStuntEvent : public GameEvent<E_EVENT_INPROGRESS_STUNT>
{
    u32  muStuntActionInProgress;      // 0x00 (:526; in-progress bit mask: 0x1 barrel roll,
                                       //       0x2 flatspin, 0x20 air, 0x40 air distance,
                                       //       0x80 convoy/stunt-run)
    f32  mafStuntRunScores[8];         // 0x04..0x23 FLAG: console-only (same 1-based slot block; the
                                       //       convoy distances below bound it to eight)
    f32  maConvoyLegDistances[8];      // 0x24..0x43 ProcessGameEvents case 120 reads the player's
                                       //       entry (same offsets as OnStuntElementCompleteAction's)
    s32  maConvoyMemberARCIs[8];       // 0x44..0x63 FLAG: X360-only (walked player-by-player;
                                       //       same offsets as OnStuntElementCompleteAction's
                                       //       maConvoyMemberIds)
    s32  miConvoyMemberCount;          // 0x64 FLAG: X360-only (the `count > 0` loop bound)
    f32  mfInProgressBarrelRollAngle;  // 0x68 (:528; radians -- consumer converts to whole rolls,
                                       //       feeds BARREL_ROLL(9)/(10))
    f32  mfInProgressAirSpinAngle;     // 0x6C (:529; radians, feeds FLATSPIN(1)/(2))
    f32  mfInProgressHandbreakTurnAngle; // 0x70 (; case 120 copies 0x68..0x78 into action 16)
    f32  mfInProgressDriftTime;        // 0x74
    f32  mfInProgressDriftDistance;    // 0x78
    f32  mfTimeInAir;                  // 0x7C (:533; feeds AIR(15))
    f32  mfDistanceInAir;              // 0x80 (:534; feeds AIR_DISTANCE(16))
    u8   maReserved0x84[0xC];          // 0x84..0x8F
    bool mbInReverse;                  // 0x90 (:535; selects the _REVERSE twin skill)
};
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, maConvoyLegDistances)        == 0x24), "case 120 reads the leg distances at +0x24");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, maConvoyMemberARCIs)         == 0x44), "convoy members at +0x44");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, mfInProgressBarrelRollAngle) == 0x68), "case 120 copies +0x68..+0x78");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, mfTimeInAir)                 == 0x7C), "air time at +0x7C");

// ============================================================================================
// [!!] [stuntrace waveB CLOSURE round, 2026-08-26] PlayerFinishedModeEvent -- RE-HOMED HERE.
//
// This record was DEFINED IN A .cpp (BrnModeManager_UpdateMode.cpp, at real
// BrnGameState::GameStateModuleIO scope, i.e. with external linkage) because BrnGameEvents.h had
// no owning definition and that partfile could not edit this header. That copy is DELETED in the
// same change as this one: two external-linkage definitions of one class is an ODR violation the
// compiler cannot see across TUs, and the moment this header became reachable from that TU it
// would have been a hard redefinition. Do not re-add it there.
//
// DWARF home: GameSource/GameState/BrnGameEvents.h:1342
// (`struct PlayerFinishedModeEvent : public GameEvent<E_EVENT_PLAYER_FINISHED_MODE>`), which IS
// this file -- so this is the true owning home, not a re-home of convenience. The GameEvent<T>
// base is the empty template tag (no instance data, no vtable -- :98 above), so mbTimedOut is at
// +0x00, which is what the consumer's byte offsets require.
//
// LAYOUT IS ASM-PINNED. BrnGameState::ModeManager::PlayerFinishedMode @0x823280D8 reads exactly
// three bytes off the record (r30 == the event, r31 == the ModeManager):
//     0x82328118  lbz r11, 0(r30)  -> if set, `stbx r28(1), r31, 0x94FD`
//     0x82328134  lbz r11, 1(r30)  -> if set, `stbx r28(1), r31, 0x94FE`
//     0x8232814C  lbz r11, 2(r30)  -> if set, ScoringSystem::RegisterFinishForCar(1, player, simTime)
// The PS3 DWARF declares only the first TWO (:1344 mbTimedOut, :1345 mbCarDestroyed); byte 2 is
// an X360 addition and its name is taken from its ONLY consumer (it is what registers a finish
// for the player car), so it is FLAGGED.
struct PlayerFinishedModeEvent : public GameEvent<E_EVENT_PLAYER_FINISHED_MODE>
{
    bool mbTimedOut;             // +0x00  DWARF BrnGameEvents.h:1344
    bool mbCarDestroyed;         // +0x01  DWARF BrnGameEvents.h:1345
    bool mbCrossedFinishLine;    // +0x02  X360-only; FLAG: named from its sole consumer
};

// Pin the attested offsets (both structs are pointer-free -> absolute on the x64 gate).
CGS_STATIC_ASSERT((offsetof(PlayerFinishedModeEvent, mbTimedOut) == 0x00), "PlayerFinishedModeEvent timed-out byte at +0 (lbz 0(r30) @0x82328118)");
CGS_STATIC_ASSERT((offsetof(PlayerFinishedModeEvent, mbCarDestroyed) == 0x01), "PlayerFinishedModeEvent car-destroyed byte at +1 (lbz 1(r30) @0x82328134)");
CGS_STATIC_ASSERT((offsetof(PlayerFinishedModeEvent, mbCrossedFinishLine) == 0x02), "PlayerFinishedModeEvent crossed-finish byte at +2 (lbz 2(r30) @0x8232814C)");
CGS_STATIC_ASSERT((offsetof(CompletedStuntEvent, mabStuntRunScored) == 0x44), "CompletedStuntEvent stunt-run flags at +0x44");
CGS_STATIC_ASSERT((offsetof(CompletedStuntEvent, miCompletedBarrelRolls) == 0x50), "CompletedStuntEvent barrel rolls at +0x50");
CGS_STATIC_ASSERT((offsetof(CompletedStuntEvent, mfCompletedAirSpinAngle) == 0x5C), "CompletedStuntEvent air-spin angle at +0x5C");
CGS_STATIC_ASSERT((offsetof(CompletedStuntEvent, mbSuccessfulLanding) == 0x80), "CompletedStuntEvent landing flag at +0x80");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, maConvoyMemberARCIs) == 0x44), "InProgressStuntEvent convoy ids at +0x44");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, mfTimeInAir) == 0x7C), "InProgressStuntEvent air time at +0x7C");
CGS_STATIC_ASSERT((offsetof(InProgressStuntEvent, mbInReverse) == 0x90), "InProgressStuntEvent reverse flag at +0x90");
CGS_STATIC_ASSERT((offsetof(ActiveFburnChallengeEvent, mChallengeID) == 0x20), "ActiveFburnChallengeEvent id at +0x20");
CGS_STATIC_ASSERT((offsetof(ActiveFburnChallengeEvent, miNumPlayersInChallenge) == 0x28), "ActiveFburnChallengeEvent count at +0x28");

// ============================================================================================
// [FX-BRIDGES CC-11, 2026-09-24] THE CHECKPOINT-DISTANCE ROUTE PAIR.
//
// LandmarkRouteRequestEvent -- DWARF BrnGameEvents.h:1679..1695. A two-point route question: each
// end is a landmark (by id), a junction or the player's position (by world position). It travels
// as game event 84 (the GUI's requests) and, for the mode manager's checkpoint distances, straight
// into GameStateModule::SendRouteRequestAction @0x82381DC8, which reads every member below at the
// DWARF's offsets: node types `lwz 0(r26)` from +0x20 (stride 4), landmark ids `ld 0(r20)` from
// +0x30 (stride 8), positions `lvx128 v127, r0, r29` from +0x00 (stride 16), the event id
// `lhz 0x44(r30)`. ModeManager::UpdateCheckpointDistanceRequests @0x823279B8 is the producer the
// mode manager runs (its stores @0x82327AC8..0x82327B84 land on the same offsets).
struct CGS_ALIGN(16) LandmarkRouteRequestEvent : public GameEvent<E_EVENT_LANDMARK_ROUTE_REQUEST>
{
    // DWARF BrnGameEvents.h:1679
    enum ERouteEndPointType
    {
        E_ROUTE_END_POINT_TYPE_LANDMARK  = 0,
        E_ROUTE_END_POINT_TYPE_JUNCTION  = 1,
        E_ROUTE_END_POINT_TYPE_PLAYERPOS = 2,
        E_ROUTE_END_POINT_TYPE_COUNT     = 3
    };

    static const s32 KI_MAX_POINTS = 2;            // :1688

    Vector3            maPositions[KI_MAX_POINTS];      // +0x00  :1690
    ERouteEndPointType mePointTypes[KI_MAX_POINTS];     // +0x20  :1691
    u32                muJunctionIDs[KI_MAX_POINTS];    // +0x28  :1692
    CgsID              maLandmarkIDs[KI_MAX_POINTS];    // +0x30  :1693
    u16                maSectionIndices[KI_MAX_POINTS]; // +0x40  :1694
    u16                mu16EventID;                     // +0x44  :1695
};
CGS_STATIC_ASSERT((offsetof(LandmarkRouteRequestEvent, mePointTypes)     == 0x20), "node types at +0x20 (lwz 0(r26), r26 = event + 0x20 @0x82381E5C)");
CGS_STATIC_ASSERT((offsetof(LandmarkRouteRequestEvent, muJunctionIDs)    == 0x28), "junction ids at +0x28 (DWARF order)");
CGS_STATIC_ASSERT((offsetof(LandmarkRouteRequestEvent, maLandmarkIDs)    == 0x30), "landmark ids at +0x30 (ld 0(r20), r20 = event + 0x30 @0x82381E58)");
CGS_STATIC_ASSERT((offsetof(LandmarkRouteRequestEvent, maSectionIndices) == 0x40), "section indices at +0x40 (sth @0x82327B7C / 0x82327B84)");
CGS_STATIC_ASSERT((offsetof(LandmarkRouteRequestEvent, mu16EventID)      == 0x44), "event id at +0x44 (lhz 0x44(r30) @0x82381FDC)");
CGS_STATIC_ASSERT((sizeof(LandmarkRouteRequestEvent) == 0x50), "the 16-byte-aligned record the producer builds on its stack");

// ModeManagerRouteInfoEvent -- DWARF BrnGameEvents.h:3008/3009. The answer to a mode-manager route
// request: which checkpoint pair it measured and how long the route is. BridgeWorldToGameState
// @0x823E5368 builds it from every RouteResponse whose owner is E_OWNER_MODE_MANAGER
// (`stw r11, var_1450` = the response's u16 event id, `stfs f0, var_144C` = the distance) and posts
// it as event 174, size 8 (@0x823E5530..0x823E5540); ModeManager::HandleCheckpointDistanceResponse
// @0x8231E6C8 compares `lwz 0(r27)` against the next checkpoint and hands `lfs f1, 4(r27)` to
// ScoringSystem::SetCheckpointDistances.
struct ModeManagerRouteInfoEvent : public GameEvent<E_EVENT_MODE_MANAGER_ROUTE_INFO>
{
    s32 miEventId;          // +0x00  :3008
    f32 mfRouteDistance;    // +0x04  :3009
};
CGS_STATIC_ASSERT((offsetof(ModeManagerRouteInfoEvent, mfRouteDistance) == 0x04), "distance at +4 (lfs f1, 4(r27) @0x8231E75C)");
CGS_STATIC_ASSERT((sizeof(ModeManagerRouteInfoEvent) == 8), "posted with size 8 (li r6, 8 @0x823E5534)");

// ---- the mode-flow / pause / showtime / invite / online records ProcessGameEvents' group-5 arms
//      read. Names from the debug info (BrnGameEvents.h); offsets from the arms' loads.

// A controller was unplugged (true) or plugged back in (false): pause / unpause the sim.
struct ControllerDisconnectedEvent : public GameEvent<E_EVENT_CONTROLLER_DISCONNECTED>
{
    bool mbDisconnected;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(ControllerDisconnectedEvent) == 1), "one byte, read with lbz 0");

// The map menu asks for the preset races of one game mode.
struct RequestSpecificPreSetRaces : public GameEvent<E_EVENT_REQUEST_SPECIFIC_PRESET_RACES>
{
    EGameModeType meRequiredGameMode;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RequestSpecificPreSetRaces) == 4), "one word, read with lwz 0");

// The player paused (mbActivated) or resumed. The two stall flags ride along into RequestPause.
struct PlayerPauseStateChangedEvent : public GameEvent<E_EVENT_PLAYER_PAUSE_STATE_CHANGED>
{
    bool mbActivated;    // +0x00
    bool mbStalled;      // +0x01
    bool mbWasStalled;   // +0x02
};
CGS_STATIC_ASSERT((sizeof(PlayerPauseStateChangedEvent) == 3), "three bytes, read with lbz 0/1/2");

// A training tip opened (mbActivated) or closed.
struct TrainingPauseStateChangedEvent : public GameEvent<E_EVENT_TRAINING_PAUSE_STATE_CHANGED>
{
    bool mbActivated;   // +0x00
};

// The crash-navigation map opened or closed.
struct CrashNavStateChangedEvent : public GameEvent<E_EVENT_CRASHNAV_STATE_CHANGED>
{
    bool mbActivated;   // +0x00
};

// A player's running showtime score.
struct ShowtimeUpdateEvent : public GameEvent<E_EVENT_SHOWTIME_UPDATE>
{
    BrnNetwork::NetworkPlayerID mPlayerID;         // +0x00
    s32                         miShowtimeScore;   // +0x04
};
CGS_STATIC_ASSERT((offsetof(ShowtimeUpdateEvent, miShowtimeScore) == 0x04), "score read with lwz 4");

// A player entered or left showtime, with the score it finished on.
struct ShowtimeModeSwitchEvent : public GameEvent<E_EVENT_SHOWTIME_MODE_SWITCH>
{
    BrnNetwork::NetworkPlayerID mPlayerID;            // +0x00
    s32                         miFinalScore;         // +0x04
    bool                        mbEnteringShowtime;   // +0x08
};
CGS_STATIC_ASSERT((offsetof(ShowtimeModeSwitchEvent, mbEnteringShowtime) == 0x08), "flag read with lbz 8");

// The crash player wants (or no longer wants) the bounce prompt on screen.
struct ShowtimeBouncePromptEvent : public GameEvent<E_EVENT_SHOWTIME_BOUNCE_PROMPT>
{
    bool mbPromptNeeded;   // +0x00
};

// An invite or join request with its 0x9C-byte parameter block.
struct RequestInviteEvent : public GameEvent<E_EVENT_REQUEST_INVITE>
{
    BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams mInviteParams;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(RequestInviteEvent) == 0x9C), "the arm copies 0x9C bytes");

// The invite manager is ready: carry the invite out.
struct PerformInviteEvent : public GameEvent<E_EVENT_PERFORM_INVITE>
{
    BrnNetwork::BrnNetworkModuleIO::InviteOrJoinParams mInviteParams;   // +0x00
};
CGS_STATIC_ASSERT((sizeof(PerformInviteEvent) == 0x9C), "the arm copies 0x9C bytes");

// The invite finished, successfully or not.
struct InviteCompleteEvent : public GameEvent<E_EVENT_INVITE_COMPLETE>
{
    bool mbSuccess;   // +0x00
};

// A remote player's car went through a checkpoint of the current online mode.
struct RemotePlayerTriggeredCheckpoint : public GameEvent<E_EVENT_REMOTE_PLAYER_TRIGGERED_CHECKPOINT>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;     // +0x00
    s32                         miCheckpointIndex;    // +0x04
};
CGS_STATIC_ASSERT((offsetof(RemotePlayerTriggeredCheckpoint, miCheckpointIndex) == 0x04), "index read with lwz 4");

// How many rivals the online session has added.
struct OnlineRivalCount : public GameEvent<E_EVENT_ONLINE_RIVAL_COUNT>
{
    s32 miRivalCount;   // +0x00
};

// Burning Home Run: the runner role moved to another player.
struct BurningHomeRunSwitchRunnerEvent : public GameEvent<E_EVENT_BURNING_HOME_RUN_SWITCHED_RUNNER>
{
    BrnNetwork::NetworkPlayerID mNewRunnerPlayerID;   // +0x00
};

// Ids 142, 143 and 154 have no enumerator: no name for them exists. Their records are the network
// bridge's copies of the network OUT records 47 (StuntScoreUpdated), 34 (StuntMultiplier) and 21
// (TeamSelection), and the structs are named after those.
// Id 142: a remote player's online stunt score.
struct StuntScoreUpdatedEvent : public GameEvent<static_cast<EGameEventType>(142)>
{
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;   // +0x00
    s32                         miStuntScore;       // +0x04
};
CGS_STATIC_ASSERT((sizeof(StuntScoreUpdatedEvent) == 8), "posted with size 8");

// Id 143: a remote player's stunt multiplier.
struct StuntMultiplierEvent : public GameEvent<static_cast<EGameEventType>(143)>
{
    s64                         mi64MultiplierData;   // +0x00
    s32                         miStuntMultiplier;    // +0x08
    BrnNetwork::NetworkPlayerID mNetworkPlayerID;     // +0x0C
};
CGS_STATIC_ASSERT((sizeof(StuntMultiplierEvent) == 16), "posted with size 16");
CGS_STATIC_ASSERT((offsetof(StuntMultiplierEvent, mNetworkPlayerID) == 0x0C), "player read with lwz 0xC");

// Id 154: the host's team for each active race car.
struct TeamSelectionEvent : public GameEvent<static_cast<EGameEventType>(154)>
{
    EPlayerTeam maePlayerTeam[E_ACTIVE_RACE_CAR_INDEX_COUNT];   // +0x00, one word per car
};
CGS_STATIC_ASSERT((sizeof(TeamSelectionEvent) == 32), "posted with size 32");

// The remaining payload records BridgeGuiToGameState posts (ARTIST 0x823DDB78; DWARF line per member, X360 ids).
struct ConfigControllerEvent : public GameEvent<static_cast<EGameEventType>(11)> { bool mbSixAxisShowtime; bool mbSixAxisSteering; bool mbForceFeedback; };   // h:786
struct StartOfflineGameModeEvent : public GameEvent<static_cast<EGameEventType>(56)> { bool mbConfirm; };                                                  // h:1373
struct CarSelectionRequestEvent : public GameEvent<static_cast<EGameEventType>(88)> { bool mbUnlocked; bool mbDummy; };                                    // h:1757
struct AddCustomRaceEvent : public GameEvent<static_cast<EGameEventType>(90)> { BrnProgression::Race mRace; };                                             // h:1826
struct RemoveCustomRaceEvent : public GameEvent<static_cast<EGameEventType>(92)> { CgsID mRaceId; };                                                       // h:1855
struct ProgressionProfileLoadedEvent : public GameEvent<E_EVENT_PROGRESSION_PROFILE_LOADED> { BrnProgression::Profile* mpProgressionProfile; };   // h:1910
struct RequestFreeRoamTrackerEvent : public GameEvent<static_cast<EGameEventType>(116)> { Vector3 mTargetPosition; u16 muTargetSectionId; };                // h:1950

// The empty events (DWARF line per name; ARTIST posts each as one byte under the id given).
struct CheckGameCompleteEvent : public GameEvent<E_EVENT_CHECK_FOR_COMPLETION> {};   // h:468, id 114
struct PlayerEntersRaceMap : public GameEvent<E_EVENT_PLAYER_ENTERS_RACE_MAP> {};   // h:701, id 15
struct PrepareForOnlineEvent : public GameEvent<E_EVENT_PREPARE_FOR_ONLINE> {};   // h:731, id 29
struct MarkedManLoadedEvent : public GameEvent<E_EVENT_MARKED_MAN_LOADED> {};   // h:998, id 21
struct RivalShutDownDisplayFinshedEvent : public GameEvent<E_EVENT_RIVAL_SHUTDOWN_DISPLAY_FINSHED> {};   // h:1040, id 149
struct PostEventLeaveEvent : public GameEvent<E_EVENT_RESULTS_FINISHED> {};   // h:1311, id 26 (PS3 27, E_EVENT_POST_EVENT_LEAVE: the X360 enum lacks PS3's RESULTS_FINISHED)
struct PrepareForInviteEvent : public GameEvent<E_EVENT_PREPARE_FOR_INVITE> {};   // h:1399, id 58
struct EventStateRequestEvent : public GameEvent<E_EVENT_EVENT_STATE_REQUEST> {};   // h:1628, id 77
struct GuiStartedGameEvent : public GameEvent<E_GUI_HAS_STARTED_GAME> {};   // h:1639, id 78
struct GameStatsRequestEvent : public GameEvent<E_EVENT_GAME_STATS_REQUEST> {};   // h:1651, id 79
struct RankInfoRequestEvent : public GameEvent<E_EVENT_RANK_INFO_REQUEST> {};   // h:1663, id 80
struct CarPersistentInfoRequestEvent : public GameEvent<E_EVENT_CAR_PERSISTENT_INFO_REQUEST> {};   // h:1719, id 86
struct PlayerInfoRequest : public GameEvent<E_EVENT_PLAYER_INFO_REQUEST> {};   // h:1731, id 81
struct CarVariableInfoRequestEvent : public GameEvent<E_EVENT_CAR_VARIABLE_INFO_REQUEST> {};   // h:1743, id 87
struct CarUnlockTickerClosed : public GameEvent<E_EVENT_CAR_UNLOCK_TICKER_CLOSED> {};   // h:1798, id 83
struct GuiAwardSequenceStartEvent : public GameEvent<E_EVENT_GUI_AWARD_SEQUENCE_START> {};   // h:1881, id 107
struct GuiAwardSequenceEndEvent : public GameEvent<E_EVENT_GUI_AWARD_SEQUENCE_END> {};   // h:1894, id 108
struct ResetProfileRequestEvent : public GameEvent<E_EVENT_RESET_PROFILE_REQUEST> {};   // h:1922, id 110
struct RoadRulesBatchDataRequestEvent : public GameEvent<E_EVENT_ROAD_RULE_BATCH_DATA_REQUEST> {};   // h:2075, id 98
struct RivalriesAllDataRequestEvent : public GameEvent<E_EVENT_ALL_RIVALRY_DATA_REQUEST> {};   // h:2118, id 101
struct LeftOnlinePostEventEvent : public GameEvent<E_EVENT_LEFT_ONLINE_POST_EVENT> {};   // h:2256, id 145
struct OnlineCaptureWinnerPhotoFinishEvent : public GameEvent<E_EVENT_ONLINE_CAPTURE_WINNER_PHOTO_FINISH> {};   // h:2581, id 137
struct OnlineCaughtFever : public GameEvent<E_EVENT_ONLINE_CAUGHT_FEVER> {};   // h:2969, id 146
struct OnlineMugshotSent : public GameEvent<E_EVENT_ONLINE_MUGSHOT_SENT> {};   // h:2980, id 147
struct OnlineCreatedCustomRouteEvent : public GameEvent<E_EVENT_ONLINE_CREATED_CUSTOM_ROUTE> {};   // h:2992, id 148
typedef GameEvent<E_EVENT_LOADING_SCREEN_LOADED> LoadingScreenLoadedEvent;   // h:690, id 14
typedef GameEvent<E_EVENT_FINISHED_SPLASH> FinishedSplashEvent;   // h:1010, id 23
typedef GameEvent<E_EVENT_FINISHED_MAP_PAN> FinishedMapPanEvent;   // h:1020, id 24
typedef GameEvent<E_EVENT_GUI_FINISHED_OFFLINE_PRE_EVENT> GuiFinishedOfflinePreEventEvent;   // h:1030, id 25
typedef GameEvent<E_EVENT_PAYBACK_TRIGGERABLE> PaybackTriggerableEvent;   // h:1117, id 34

// DWARF BrnGameEvents.h:3463.
template <class DerivedGameEvent>
bool
GameEventQueue::AddGameEvent(const DerivedGameEvent& lEvent)
{
    return AddEvent(&lEvent,
                    DerivedGameEvent::mseType,
                    sizeof(DerivedGameEvent));
}
}
}


namespace BrnGameState { namespace GameStateModuleIO {
// ARTIST 0x82542068. Header-inline: the PS3 build expands it at every caller, and ARTIST's callers in the network manager
// unit order their loads as if they knew its body. Reset the start-network-game event to empty defaults. The console does
// not reset mabPlayerHasFever, the network player ids or mbIsStartingGameAfterPlayerJoin: only the members below.
inline void StartNetworkGameEvent::Clear()
{
    // ARTIST 0x82542068..0x825420BC: the counted loop clears CarIds, the team, both u16 indices and the f32 player data (not the
    // network player ids), and the tail clears +0xF9 / +0xFA / +0x10 / +0xE4 in that order (mbIsStartingGameAfterPlayerJoin at +0xF8 is untouched).
    for (s32 liPlayerDataIndex = 0; liPlayerDataIndex < KI_MAX_RACE_CARS; ++liPlayerDataIndex)
    {
        maCarIds[liPlayerDataIndex]                 = 0;
        maePlayerTeam[liPlayerDataIndex]            = E_PLAYER_TEAM_NONE;
        mau16CarColourIndex[liPlayerDataIndex]      = 0;
        mau16CarPaintFinishIndex[liPlayerDataIndex] = 0;
        mafPlayerData[liPlayerDataIndex]            = 0.0f;
    }

    mbIsStartingFreeburnLobbyAfterOnlineEvent = false;
    mbForceStartFreeburnLobby                 = false;
    mbRefreshOnly                             = false;
    miHostGridPosition                        = 0;
}

// Populate one player's slot; the host's slot index becomes the host grid position.
inline void StartNetworkGameEvent::SetPlayerData(s32                         liPlayerIndex,
                                          BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                                          CgsID                       lCarId,
                                          CgsID                       lWheelId,
                                          u16                         lu16CarColourIndex,
                                          u16                         lu16CarPaintFinishIndex,
                                          f32                         lfPlayerData,
                                          EPlayerTeam                 lePlayerTeam,
                                          bool                        lbIsHost,
                                          bool                        lbPlayerHasFever)
{
    (void)lWheelId;

    CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
        "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE_BRNGAMEEVENTS_H, 3447 /* ARTIST 0x82542104 */);


    maNetworkPlayerID[liPlayerIndex]        = lNetworkPlayerID;
    maCarIds[liPlayerIndex]                 = lCarId;
    mau16CarColourIndex[liPlayerIndex]      = lu16CarColourIndex;
    mau16CarPaintFinishIndex[liPlayerIndex] = lu16CarPaintFinishIndex;
    mafPlayerData[liPlayerIndex]            = lfPlayerData;
    maePlayerTeam[liPlayerIndex]            = lePlayerTeam;
    mabPlayerHasFever[liPlayerIndex]        = lbPlayerHasFever;

    if (lbIsHost)
    {
        miHostGridPosition = liPlayerIndex;
    }
}
}}
