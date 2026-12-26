#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "BrnCommonTypes.h"               // CgsID (== u64)
#include "GameSource/BurnoutConstants.h"  // EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT (== 8)
#include "GameShared/GameClasses/Containers/CgsBitArray.h"   // BitArray<N>
#include "GameShared/GameClasses/Containers/CgsObjectPool.h" // ObjectPool<BufferedCrashingCar,8,s32> (mBufferedCrashingCars)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // VariableEventQueue<256,16>
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h" // ScoringSystem, CarData (by pointer),
                                                                       // StuntModeScoring + StuntInfo (GenerateStuntMessage)
#include "GameSource/GameState/BrnGameStateSharedIO.h"               // GameStateModuleIO::EPlayerTeam
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"          // BrnNetwork::NetworkPlayerID
#include "GameShared/GameClasses/System/Timer/CgsTime.h"             // CgsSystem::Time

#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystemEventQueues.h" // the takedown and race-car crash queue typedefs

// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Hud/BrnHUDMessageLogic.h
// ============================================================================
// Home for BrnGameState::HUDMessageLogic -- the per-frame HUD message / notification
// generator for online stunt-run, Burning Home Run, and race modes. It watches the
// ScoringSystem and mode state, then pushes typed records into its embedded action queue.
//
// LAYOUT NOTE: the DecFIGS DWARF carries no dump for this TU, so this layout is
// semantic-parity (named members, right order/types), NOT byte-exact. The X360 binary
// reaches each member at a fixed offset (the action queue at object offset 0; the
// stunt-run tracker scalars at +0x1D0..+0x1E8; the team-change bit set at +0x240); the
// member run below preserves that ordering -- queue first, then the tracker scalars,
// then the bit set -- so the by-name accesses in the .cpp mirror the X360 store-for-store.
namespace BrnPhysics { namespace Vehicle { struct VehicleOutputInterface; } }   // GenerateOnlineTeamChangeMessages (by pointer)

namespace BrnGameState
{
class ModeManager;

class HUDMessageLogic
{
public:
    // BrnHUDMessageLogic.h:244 -- one car queued for an online-crash HUD message.
    struct BufferedCrashingCar
    {
        CgsID               mRivalID;               // BrnHUDMessageLogic.h:246 (u64, +0)
        f32                 mfTimeUntilUnbuffered;  // BrnHUDMessageLogic.h:247 (+8)
        EActiveRaceCarIndex meActiveRaceCarIndex;   // BrnHUDMessageLogic.h:248 (+12)
    };

    HUDMessageLogic() : mBufferedCrashingCars(
        CgsContainers::ObjectPool<BufferedCrashingCar, 8, s32>::ModeOwnerNoInitTag())
    {}   // the queue marks itself unconstructed (0x827E3C38)

    // ------------------------------------------------------------------------
    // HUD notification (action-queue event) types. The X360 queues each record into the
    // action queue with one of these literal type IDs (0x10A..0x10F); each ID selects how
    // the HUD presentation layer renders the record. Names are domain-derived from the
    // generator method that emits each ID.
    // ------------------------------------------------------------------------
    enum EHUDMessageType : s32
    {
        E_HUD_MESSAGE_BHR_CHECKPOINT        = 252,  // two words -> GUI 454
        E_HUD_MESSAGE_BHR_RUNNER_CRASHED    = 253,  // two words -> GUI 455
        E_HUD_MESSAGE_STUNT_RUN_ELIMINATION = 266,  // 0x10A  GenerateOnlineStuntRunEliminationMessages
        E_HUD_MESSAGE_STUNT_RUN_LEADING     = 267,  // 0x10B  GenerateOnlineStuntRunLeadingMessages
        E_HUD_MESSAGE_STUNT_RUN_VICTORY     = 268,  // 0x10C  GenerateOnlineStuntRunVictoryMessages
        E_HUD_MESSAGE_STUNT_RUN_COMBO_END   = 269,  // 0x10D  GenerateOnlineStuntRunTimeMessages (combo)
        E_HUD_MESSAGE_STUNT_RUN_SCORE       = 270,  // 0x10E  GenerateOnlineStuntRunScoreMessages
        E_HUD_MESSAGE_STUNT_RUN_TIME        = 271,  // 0x10F  GenerateOnlineStuntRunTimeMessages (30s)

        // ---- the stunt-scorer notification set (X360 GenerateStuntMessage @0x82394DF8) ----
        // GenerateStuntMessage queues exactly ONE of the three notification records per frame and,
        // for the stunt and combo records, follows it with the running-score record. The four
        // literals are the X360's own AddEvent type arguments (`li r5, 0x85` @0x82394E98,
        // `li r5, 0x84` @0x82394EF8, `li r5, 0x86` @0x82394F44, `li r5, 0x14` @0x82394EB0/F20).
        // FLAG (names, not values): the DecFIGS EGameActionType dump is the PS3 enum and carries
        // this semantic triple as E_ACTION_HUD_MESSAGE_STUNT_PERFORMED / _COMBO_PERFORMED /
        // _STUNT_TIME_UP; the names below are taken from it, the VALUES from the X360 asm. The
        // fourth (20) is the running-score push both banking arms make -- name is role-derived.
        // Re-confirm all four when the X360 EGameActionType band holding 20 / 132..134 is dumped.
        E_HUD_MESSAGE_SCORE_UPDATE          = 20,   // 0x14   running score, 4 bytes
        E_HUD_MESSAGE_STUNT_PERFORMED       = 132,  // 0x84   the banked StuntInfo record
        E_HUD_MESSAGE_COMBO_PERFORMED       = 133,  // 0x85   combo timer + score + validity
        E_HUD_MESSAGE_STUNT_TIME_UP         = 134,  // 0x86   1 byte, no payload

        // GenerateOnlineTeamChangeMessages: the car that changed team, 4 bytes.
        E_HUD_MESSAGE_ONLINE_TEAM_CHANGE    = 254,  // 0xFE
    };

    // ------------------------------------------------------------------------
    // Action-queue payload records. Each is the exact byte image the X360 builds on the
    // stack and hands to VariableEventQueue::AddEvent (the trailing liSize argument gives
    // the byte count). Named so the generators fill them by member, not raw offset.
    // ------------------------------------------------------------------------

    // Burning Home Run records emitted by the mode-13 PostWorldUpdate branch (ARTIST actions 252/253).
    struct BurningHomeRunCheckpointMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_HUD_MESSAGE_BHR_CHECKPOINT>
    {
        EActiveRaceCarIndex meActiveRaceCarIndex; // +0
        s32                 miNumCheckpointsToGo; // +4
    };
    CGS_STATIC_ASSERT((sizeof(BurningHomeRunCheckpointMessage) == 8), "ARTIST action 252 size 8");

    struct BurningHomeRunRunnerCrashedMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_HUD_MESSAGE_BHR_RUNNER_CRASHED>
    {
        EActiveRaceCarIndex meActiveRaceCarIndex; // +0
        s32                 miNumCrashesToGo;     // +4
    };
    CGS_STATIC_ASSERT((sizeof(BurningHomeRunRunnerCrashedMessage) == 8), "ARTIST action 253 size 8");

    // 12-byte record for the team-eliminated / new-leader / victory notifications.
    // AddGameAction posts the type tag of the record itself, so each notification is its own type.
    template <EHUDMessageType leMessageType>
    struct StuntRunTeamMessage : public GameStateModuleIO::GameAction<static_cast<GameStateModuleIO::EGameActionType>(leMessageType)>
    {
        s32                         miTeam;               // +0 the team this message is about (0 when reporting an individual)
        BrnNetwork::NetworkPlayerID mNetworkPlayerID;     // +4 the reported player (-1 when reporting a team)
        bool                        mbLocalPlayerOnTeam;  // +8 the local player belongs to miTeam
        bool                        mbLocalPlayerIsSubject;// +9 the message subject is the local player
    };
    typedef StuntRunTeamMessage<E_HUD_MESSAGE_STUNT_RUN_ELIMINATION> StuntRunEliminationMessage;
    typedef StuntRunTeamMessage<E_HUD_MESSAGE_STUNT_RUN_VICTORY>     StuntRunVictoryMessage;
    typedef StuntRunTeamMessage<E_HUD_MESSAGE_STUNT_RUN_LEADING>     StuntRunLeadingMessage;

    // 8-byte record for the score-milestone notification.
    struct StuntRunScoreMessage : public GameStateModuleIO::GameAction<static_cast<GameStateModuleIO::EGameActionType>(E_HUD_MESSAGE_STUNT_RUN_SCORE)>
    {
        BrnNetwork::NetworkPlayerID mNetworkPlayerID;     // +0 the player who crossed the milestone
        s32                         miScore;              // +4 the milestone score (1,000,000)
    };

    // 1-byte combo-ending notification (no payload fields; the type ID carries the meaning).
    struct StuntRunComboEndMessage : public GameStateModuleIO::GameAction<static_cast<GameStateModuleIO::EGameActionType>(E_HUD_MESSAGE_STUNT_RUN_COMBO_END)>
    {
        u8 muUnused;
    };

    // 4-byte time-warning notification carrying the warning threshold (seconds).
    struct StuntRunTimeMessage : public GameStateModuleIO::GameAction<static_cast<GameStateModuleIO::EGameActionType>(E_HUD_MESSAGE_STUNT_RUN_TIME)>
    {
        f32 mfWarningTimeSeconds;
    };

    // The banked-stunt notification: the StuntInfo record WasStuntRecentlyPerformed hands back.
    // The X360 posts the very buffer it passed to that query (`addi r4, r1, var_30` is both the
    // query's out-param and the AddEvent payload), with liSize 24 -- six dwords, matching the
    // query's own `v5 = 6` copy loop. StuntInfo now includes the four-byte opaque X360 tail so
    // sizeof(StuntPerformedMessage) and the typed query output remain the attested 24 bytes.
    struct StuntPerformedMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_HUD_MESSAGE_STUNT_PERFORMED>
    {
        StuntInfo mStuntInfo;
    };
    CGS_STATIC_ASSERT((sizeof(StuntPerformedMessage) == 24), "X360 action 132 payload size");

    // 12-byte combo-completed notification. The X360 builds it as the THREE out-params of
    // WasComboRecentlyPerformed in three adjacent stack slots and posts the block from the lowest
    // of them (`addi r6, r1, var_48` = the f32*, `addi r4, r1, var_44` = the s32*, `addi r5, r1,
    // var_40` = the bool*; AddEvent takes var_48 with liSize 12) -- so the record IS
    // { f32; s32; bool } in that order, and the query fills it in place.
    struct ComboPerformedMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_HUD_MESSAGE_COMBO_PERFORMED>
    {
        f32  mfComboTime;   // +0  mfRecentComboTime      (+0x88)
        s32  miComboScore;  // +4  miRecentComboScore     (+0x84)
        bool mbValidCombo;  // +8  miRecentComboScore >= miCurrentScore/2
    };

    // 4-byte running-score notification, pushed straight after a stunt or combo record.
    struct ScoreUpdateMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_STUNT_SCORE_UPDATED>
    {
        s32 miScore;
    };

    // 1-byte "stunt time is up" notification. The X360 posts an UNINITIALISED one-byte stack local
    // (`addi r4, r1, var_50`, no preceding store): the type ID carries the whole meaning.
    struct StuntTimeUpMessage : public GameStateModuleIO::GameAction<GameStateModuleIO::E_ACTION_HUD_MESSAGE_STUNT_TIME_UP>
    {
        u8 muUnused;
    };

    // ------------------------------------------------------------------------
    // Lifecycle + per-frame entry points.
    // ------------------------------------------------------------------------

    // X360 0x8236F530. Binds the action queue's buffer, seeds the latched mode type to
    // E_MODE_NONE and runs Prepare(). ModeManager::Construct calls it (console 0x82340008).
    void Construct();

    // X360 0x82366478. Re-seeds every message edge-tracker. Called by Construct and by
    // PostWorldUpdate the first frame the game mode changes.
    void Prepare();
    void Destruct(); // ARTIST 0x8236F5E8

    // X360 0x82389248. Drains a frame of notifications into the module's outgoing game-action
    // queue and empties the local one. ModeManager::PreWorldUpdate calls it (console 0x82353CF4).
    void PreWorldUpdate(GameStateModuleIO::GameActionQueue* lpOutputGameActionQueue);

    // X360 0x8239D998. The source signature carries ModeManager and VehicleOutputInterface for
    // the Burning Home Run and unconditional team-change paths, plus the current mode-progress byte.
    void PostWorldUpdate(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                         GameStateModuleIO::EGameModeType leGameModeType,
                         ModeManager* lpModeManager,
                         ScoringSystem* lpScoringSystem,
                         const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpRaceCarCrashQueue,
                         const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
                         const InputBuffer::TakedownEventQueue* lpTakedownQueue,
                         f32 lfDelta,
                         EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                         bool lbIsGameModeInProgress);

    // X360 0x82399C78 (DWARF BrnHUDMessageLogic.h:128). The race arm of PostWorldUpdate (modes 0 and
    // 10): the leader / finisher / checkpoint / crash / first-or-last / distance messages, in that
    // order, then the checkpoint latch is dropped.
    void GenerateRaceModeMessages(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                  ScoringSystem* lpScoringSystem,
                                  const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpRaceCarCrashQueue,
                                  const InputBuffer::TakedownEventQueue* lpTakedownQueue,
                                  EActiveRaceCarIndex lePlayerRaceCarIndex,
                                  f32 lfTimeStep);

    // DWARF BrnHUDMessageLogic.h:150. Inlined into GenerateRaceModeMessages on the X360
    // (0x82399CB4..0x82399CE8): the player-reached-checkpoint record (action 249, 24 bytes).
    void GeneratePlayerCheckpointMessage();

    // [FX-FLOW 2026-09-24, G11-D1 remainder] The five race-arm generators GenerateRaceModeMessages
    // calls around the checkpoint and crash legs (DWARF BrnHUDMessageLogic.h:138/:147/:155/:219/:224).
    // X360 0x82394110. On the frame the player passes a checkpoint (offline modes only): the time gap
    // to the leader -- or, when the player leads, to second place -- as action 245 (24 bytes).
    void GenerateLeaderMessages(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                ScoringSystem* lpScoringSystem);
    // X360 0x82394258. A rival that finished in the top three (ModeManager::RaceCarFinishes latches
    // it): action 247 (8 bytes), then the latch drops. The player's own finish stays latched.
    void GenerateFinisherMessage(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface);
    // X360 0x82394338. A rival passed a new checkpoint at least 500 m ahead of the player: action 248.
    void GenerateRivalCheckpointMessage(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                        ScoringSystem* lpScoringSystem);
    // X360 0x82395760. A new leader that held the lead for 1.5 s (action 242) and a new last place
    // held for 7.5 s (action 243), each timed on its own CgsSystem::Time.
    void GenerateFirstOrLastMessage(ScoringSystem* lpScoringSystem, f32 lfTimeStep,
                                    EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                    const StuntModeScoring::ActiveRaceCarOutputInterface* lpLastActiveRaceCarInterface);
    // X360 0x82395A88. The player crossing the next 500 m distance-to-finish mark: action 244.
    void GenerateDistanceToFinishMessage(ScoringSystem* lpScoringSystem, EActiveRaceCarIndex lePlayerRaceCarIndex);

    // X360 0x82394418 (DWARF BrnHUDMessageLogic.h:160). Offline race: one "X crashes" record
    // (action 250, 16 bytes) per non-player crash event this frame.
    void DetectCrashes(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                       const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpRaceCarCrashQueue);

    // X360 0x82394528 (DWARF BrnHUDMessageLogic.h:166). Online race / free-burn lobby: buffer each
    // non-player crash for 1.5 s (flt_82029F18), then post it unless the car left the race or is in
    // Showtime.
    void DetectOnlineCrashes(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                             const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpRaceCarCrashQueue,
                             f32 lfSimTimeStep);

    // X360 0x82366590 (DWARF BrnHUDMessageLogic.h:233). Drops the buffered crash of every car
    // taken down this frame, so a takedown victim gets no "crashed" message.
    void RemoveCrashingMessagesForTakendownPlayers(const InputBuffer::TakedownEventQueue* lpTakedownQueue);

    // X360 0x82394DF8. THE stunt scorer's notification pump, and the ONLY consumer of the
    // scorer's three one-shot latches (mbRecentCombo / mbRecentStunt / the time-up edge) in the
    // whole image. Runs for the offline stunt-attack mode and the online stunt-run family.
    void GenerateStuntMessage(ScoringSystem* lpScoringSystem);

    // X360 0x82395BA8 (DWARF BrnHUDMessageLogic.h:199). The ROAD RAGE arm (mode 3): when the
    // player's car is not mid-crash and the road-rage scorer has a critical-damage message
    // armed, queue one DamageCriticalMessageAction (id 52, 1 byte, `true`) and disarm the
    // scorer's flag. PostWorldUpdate's case 3 is its only caller (console 0x8239D998).
    void GenerateCriticalDamageMessage(const StuntModeScoring::ActiveRaceCarOutputInterface* lpActiveRaceCarInterface,
                                       ScoringSystem* lpScoringSystem);

    // ------------------------------------------------------------------------
    // Online stunt-run per-frame message generators (this TU). Each takes the live
    // ScoringSystem and the local player's active-race-car index, examines the relevant
    // scoring state, and -- on a state transition -- pushes one record into mActionQueue.
    // ------------------------------------------------------------------------
    void GenerateOnlineStuntRunEliminationMessages(ScoringSystem* lpScoringSystem,
                                                   EActiveRaceCarIndex leLocalPlayerIndex); // X360 0x82394A78
    void GenerateOnlineStuntRunVictoryMessages(ScoringSystem* lpScoringSystem,
                                               EActiveRaceCarIndex leLocalPlayerIndex);     // X360 0x82394838
    void GenerateOnlineStuntRunLeadingMessages(ScoringSystem* lpScoringSystem,
                                               EActiveRaceCarIndex leLocalPlayerIndex,
                                               f32 lfCurrentTime);                          // X360 0x82394920
    void GenerateOnlineStuntRunTimeMessages(ScoringSystem* lpScoringSystem,
                                            f32 lfCurrentTime,
                                            f32 lfComboWarningTime);                        // X360 0x82394B88
    void GenerateOnlineStuntRunScoreMessages(ScoringSystem* lpScoringSystem);               // X360 0x82394CC0

    // Record that the given active-race-car has changed team this round (drives a HUD
    // team-change notification elsewhere). X360 0x8231E498.
    void OnlineTeamChange(EActiveRaceCarIndex leActiveRaceCarIndex);

    // Announce every recorded team change (one 4-byte car-index record each) and drop its flag,
    // while the local player's car is not crashing. PostWorldUpdate calls it after the mode switch.
    void GenerateOnlineTeamChangeMessages(const BrnPhysics::Vehicle::VehicleOutputInterface* lpVehicleOutputInterface,
                                          EActiveRaceCarIndex lePlayerActiveRaceCarIndex);

    // DWARF HUDMessageLogic::BurningHomeRunRunnerCrashes(int32_t, EActiveRaceCarIndex) (X360-INLINED:
    // OnlineBurningHomeRunMode::PreWorldUpdate stores `stw crashes, 0x6D4C(mm)` then `stw index, 0x6D48(mm)`
    // at 0x8234D170 / 0x8234D174; ModeManager+0x6B00 is this object, so these are its +0x24C and +0x248).
    // GenerateBurningHomeRunMessages sends the pair as action 253.
    void BurningHomeRunRunnerCrashes(s32 liCrashesRemaining, EActiveRaceCarIndex leRunnerRaceCarIndex)
    {
        miBurningHomeRunCrashesToGo             = liCrashesRemaining;
        meBurningHomeRunRunnerCrashRaceCarIndex = leRunnerRaceCarIndex;
    }

    // DWARF h:86, body lines :354-:357 (PS3).
    void PlayerReachesCheckpoint(CgsID lCurrentCheckpointID, CgsID lNextCheckpointID, bool lbIsLastCheckpoint)
    {
        mCurrentPlayerCheckpointID         = lCurrentCheckpointID;
        mNextPlayerCheckpointID            = lNextCheckpointID;
        mbIsLastCheckpoint                 = lbIsLastCheckpoint;
        mbPlayerHasJustTriggeredCheckpoint = true;
    }

    // DWARF h:94, body from line :377 (PS3): only a checkpoint no rival announced yet, and never the finish.
    void RaceCarReachesCheckpoint(CgsID lCheckpointID, EActiveRaceCarIndex leRaceCarIndex, s32 liCheckpointIndex, s32 liLastCheckpointIndex)
    {
        if (liCheckpointIndex >= miNextRivalCheckpoint && liCheckpointIndex < liLastCheckpointIndex)
        {
            meCheckpointTriggeringRaceCarIndex  = leRaceCarIndex;
            mRivalCheckpointID                  = lCheckpointID;
            miNextRivalCheckpoint               = liCheckpointIndex + 1;
        }
    }

    // DWARF h:99, body line :403 (PS3).
    void RaceCarReachesBHRCheckpoint(EActiveRaceCarIndex leRaceCarIndex)
    {
        meCheckpointTriggeringRaceCarIndex = leRaceCarIndex;
    }

private:
    void GenerateBurningHomeRunCheckpointMessage(ModeManager* lpModeManager, ScoringSystem* lpScoringSystem);
    void GenerateBurningHomeRunMessages(ModeManager* lpModeManager, ScoringSystem* lpScoringSystem);

    // X360 PostWorldUpdate case 11 calls these three generators in this order.
    void GenerateOnlineBlueTeamEscapingMessage(ScoringSystem* lpScoringSystem,
                                               f32 lfDelta,
                                               EActiveRaceCarIndex lePlayerActiveRaceCarIndex);
    void GenerateOnlineBlueTeamAreBehindYouMessage(ScoringSystem* lpScoringSystem,
                                                   f32 lfDelta,
                                                   EActiveRaceCarIndex lePlayerActiveRaceCarIndex);
    void GenerateOnlineLeaderMilestoneMessage(ScoringSystem* lpScoringSystem,
                                              f32 lfDelta,
                                              EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                                              bool lbIsGameModeInProgress);

    friend class ModeManager; // ARTIST inlined finish/checkpoint notification setters.
    // ===== data members (semantic-parity order; see LAYOUT NOTE above) =====
    // The action queue is the first member (object offset 0): the X360 passes `this`
    // directly as the queue pointer to AddEvent.
    typedef GameStateModuleIO::BaseGameActionQueue<256> SmallGameActionQueue;   // DWARF BrnGameActions.h:513
    SmallGameActionQueue mActionQueue;

    // X360 +0x110 (DWARF BrnHUDMessageLogic.h:265): the online crash messages waiting out their
    // 1.5 s buffer. Objects +0x110..+0x18F (8 x 16), free queue +0x190, free count +0x1B0,
    // occupancy bits +0x1B8 -- the store run Construct (0x8236F550..0x8236F5D4) and Prepare
    // (0x82366528..0x82366578) write. [FX-GS 2026-09-23, crash-parity G11-D2]
    CgsContainers::ObjectPool<BufferedCrashingCar, 8, s32> mBufferedCrashingCars;

    // The game mode this object is currently generating messages for (X360 +0x1C0). Construct
    // seeds it to E_MODE_NONE (`stw r28(-1), 0x1C0(r31)` @0x8236F5D8) and PostWorldUpdate latches
    // the incoming mode into it, re-running Prepare() on every change. GenerateStuntMessage reads
    // it to pick the online vs offline stunt scorer -- it is NOT a copy of ModeManager's own
    // meCurrentGameModeType, it is this object's one-frame-latched view of it.
    GameStateModuleIO::EGameModeType meCurrentGameModeType;   // +0x1C0 (448)

    // Seconds spent in the latched mode (X360 +0x1C4). PostWorldUpdate accumulates the frame
    // delta into it; Prepare zeroes it.
    f32                 mfTimeInMode;                 // +0x1C4 (452)

    // The rival that finished in the top three, until GenerateFinisherMessage posts it (X360 +0x1C8,
    // DWARF :274 -- the name its range asserts spell, "meFinishedRaceCarIndex >= ..." @0x82394294).
    EActiveRaceCarIndex meFinishedRaceCarIndex;  // ARTIST +456
    s32 miFinishPosition;                       // ARTIST +460

    // Stunt-run score-milestone tracker (X360 +0x1D0..+0x1D8): the rival whose milestone
    // is being watched plus the previous/current score samples used to detect the
    // 1,000,000-point crossing.
    EActiveRaceCarIndex miScoreMessageRaceCarIndex;   // +0x1D0  (-1 == none pending)
    s32                 miScoreSampleThisFrame;       // +0x1D4
    s32                 miScoreSampleLastFrame;        // +0x1D8

    // Stunt-run notification edge trackers (X360 +0x1DC..+0x1E4): the last value that
    // triggered each notification, so the message fires only on a transition.
    EActiveRaceCarIndex meEliminationRaceCarIndex;    // +0x1DC  pending "rival eliminated" car (-1 == none)
    s32                 miLastLeadingTeam;            // +0x1E0  last team reported as leading
    s32                 miLastVictoryTeam;            // +0x1E4  last team reported as victorious (0 == none yet)

    // Last time-warning threshold already announced (X360 +0x1E8), so the 30-second
    // warning fires once.
    f32                 mfLastTimeWarningAnnounced;   // +0x1E8

    CgsID mCurrentPlayerCheckpointID; // ARTIST +496
    CgsID mNextPlayerCheckpointID;    // ARTIST +504
    bool mbIsLastCheckpoint;         // ARTIST +512
    bool mbPlayerHasJustTriggeredCheckpoint; // ARTIST +513

    // DecFIGS BrnHUDMessageLogic.h:284-287; ARTIST Prepare and the three online Road Rage
    // generators pin these four words at +0x204..+0x210. They fill the gap before the two Time fields.
    f32 mfNextMileBoundaryForMessage; // +516 / +0x204
    f32 mfNextKMBoundaryForMessage;   // +520 / +0x208
    f32 mfBlueTeamIsAheadTime;        // +524 / +0x20C
    f32 mfBlueTeamIsBehindTime;       // +528 / +0x210

    // [FX-FLOW 2026-09-24] GenerateFirstOrLastMessage's two debounce clocks (DWARF :288/:289): the
    // time since the lead / last place last changed hands. X360 +0x214 / +0x21C (`addi r3, r27,
    // 0x214` @0x823957E8, `addi r3, r27, 0x21C` @0x8239593C); Prepare seeds them to the thresholds
    // (1.5 s / 7.5 s) so nothing is announced before the first change.
    CgsSystem::Time mTimeSinceNewLeader;     // ARTIST +532
    CgsSystem::Time mTimeSinceNewLast;       // ARTIST +540
    s32 miNextRivalCheckpoint;       // ARTIST +548
    EActiveRaceCarIndex meCheckpointTriggeringRaceCarIndex; // ARTIST +552
    CgsID mRivalCheckpointID;        // ARTIST +560
    bool mbDoneNeckAndNeck;          // +0x238, cleared by Prepare 0x82366540

    // Per-car "has changed team this round" flags (X360 +0x240). One bit per active race
    // car slot (E_ACTIVE_RACE_CAR_INDEX_COUNT == 8).
    CgsContainers::BitArray<E_ACTIVE_RACE_CAR_INDEX_COUNT> mTeamChangedBits; // +0x240 (8 bytes)

    // ARTIST GenerateBurningHomeRunMessages reads +0x248/+0x24C, resets only the index, and emits action 253.
    // Roles are inferred from that payload; this TU has no DecFIGS declaration dump.
    EActiveRaceCarIndex meBurningHomeRunRunnerCrashRaceCarIndex; // +0x248
    s32                 miBurningHomeRunCrashesToGo;             // +0x24C

    // [FX-FLOW 2026-09-24] The next distance-to-finish mark GenerateDistanceToFinishMessage announces
    // (DWARF :307, X360 +0x250): -1.0 until the first frame of the mode sets it, 0.0 once the last
    // mark is spent.
    f32 mfNextDistanceToFinishMessage;   // ARTIST +592
    f32 mfWrongWayTime;                 // +0x254, cleared by Prepare 0x82366538
};
}

#ifndef CGS_ARTIST_BRNHUDMESSAGELOGIC_H_FILE
#define CGS_ARTIST_BRNHUDMESSAGELOGIC_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Hud/BrnHUDMessageLogic.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState {
// X360 0x8231E498. Flag that the given active-race-car has changed team this round. The
// X360 inlines BitArray<8>::SetBit; its bounds guard fires the dynamic CgsBitArray.h:222
// "Index: N, Number of bits: 8" StrStream assert, reduced here to the static expression
// per the committed BrnGameStateSharedIO.cpp convention. (The X360 returns `this`; that is
// a calling-convention artifact, dropped for this void method.)
inline void HUDMessageLogic::OnlineTeamChange(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_BRNHUDMESSAGELOGIC_H_FILE, 465);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNHUDMESSAGELOGIC_H_FILE, 466);


    mTeamChangedBits.SetBit(static_cast<u32>(leActiveRaceCarIndex));
}
}
