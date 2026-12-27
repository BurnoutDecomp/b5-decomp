#pragma once

// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h
// ============================================================================
// KEYSTONE home for BrnGameState::ScoringSystem and the file-local records the DWARF places
// alongside it: CarData, RaceCarPositioningData, NetworkRoundData.
//
// SHAPE is DWARF-authoritative
// (references/DecFIGS/dwarfdump/.../BrnScoringSystem.h): the ScoringSystem member run, the
// CarData / RaceCarPositioningData / NetworkRoundData layouts, and EVERY method signature are
// reproduced from the full dwarfdump in declared order + types (float32_t -> f32).
//
// This header is the single owner of these three types -- grow it in place, do NOT fork. The
// trivial getters/setters that are a 1-3 line read/write off the layout are given INLINE bodies;
// every substantial method (AddPlayer, ProcessFinishDistances, UpdateNetworkPlayerResults, the
// team logic, Construct/Release, the per-mode score updates, ...) is DECLARE-ONLY -- its body
// lands with BrnScoringSystem's own TU in a later round (the gate here is `cl /c`, compile only).
//
// EMBED-BY-VALUE rule: ScoringSystem embeds the per-mode sub-scorers (CrashModeScoring,
// StuntModeScoring, RoadRageModeScoring, OnlineRaceModeScoring, OnlineRoadRageModeScoring,
// OnlineBurningHomeRunModeScoring) and the BurnoutSkillzData[8] tally BY VALUE; each is a
// COMPLETE, COMPILABLE slice (named members + the right ORDER/TYPES), not a byte-exact sizeof.
//
// INCLUDE-CYCLE note: the two online-RACE / BURNING-HOME-RUN scorer headers themselves #include
// THIS header (their .cpp reaches the per-car records through ScoringSystem::GetCarData). They
// only name ScoringSystem / CarData BY POINTER in their class bodies, so the forward declarations
// below (emitted before those includes) satisfy them on the first pass; the full definitions here
// then let ScoringSystem embed the scorers by value.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

#include "GameSource/BurnoutConstants.h"                  // EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT (== 8)
#include "GameSource/World/BrnWorldSharedConstants.h"     // BrnWorld::KF_INVALID_DISTANCE (RaceCarPositioningData::Construct)
#include "GameSource/GameState/BrnGameStateSharedIO.h"    // GameStateModuleIO::{CarScoreData, EPlayerTeam, EPlayerScoringIndex,
                                                          //   EGameModeType, ERoadRageCrashType, ScoringOutputInterface,
                                                          //   OnlineScoringOutputInterface, OutputBuffer}
#include "GameSource/GameState/BrnGameStateTypes.h"       // BrnGameState::LandmarkIndex
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h" // BrnNetwork::NetworkPlayerID (== s32), BrnNetwork::Road::ChallengeIndex
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h" // GameStateToNetworkInterface::DirtyTrickQueue (UpdatePaybackTakedowns)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT (the inline per-car accessors)
// The header spelling the linked ScoringSystem::GetLead / GetLast copies carry (ARTIST 0x82022420).
#define CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Scoring/BrnScoringSystem.h"
#include "GameShared/GameClasses/System/Timer/CgsTime.h"  // CgsSystem::Time
#include "GameShared/GameClasses/Containers/CgsArray.h"   // Array<T,N>
#include "GameShared/GameClasses/Core/CgsID.h"            // CgsID (== u64)
#include "SharedClasses/StreetData/BrnChallengeData.h"    // BrnStreetData::ScoreType (by-value param)
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystemEventQueues.h" // the three event-queue typedefs

// CgsMemory::HeapMalloc is the network-heap allocator (DWARF type; no committed home in the tree
// yet -- distinct from CgsMemory::LinearMalloc). Used by pointer only (CarData::Prepare,
// ScoringSystem::Prepare, CarData::mpNetworkHeapMalloc), so a forward declaration suffices.
namespace CgsMemory { class HeapMalloc; }

// ---- forward declarations for the embedded sub-scorers (defined by the slice includes below) ----
// Emitted BEFORE the slice includes so that the online-scorer headers -- which include THIS header
// and name ScoringSystem / CarData by pointer -- resolve them on their first parse pass.
namespace BrnGameState
{
    class  ScoringSystem;        // keystone (defined below)
    struct CarData;              // file-local record (defined below)
    struct RaceCarPositioningData;
    struct NetworkRoundData;
}

#include "GameSource/GameState/ModeManager/Scoring/BrnCrashModeScoringRecentCrash.h"        // CrashModeScoring (by value)
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"                   // StuntModeScoring (by value) + AchievementManager
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoringOnline.h"             // StuntModeScoringOnline (by value, the X360 ss+0x2620 online stunt scorer)
#include "GameSource/GameState/ModeManager/Scoring/BrnRoadRageModeScoring.h"                // RoadRageModeScoring (by value)
#include "GameSource/GameState/ModeManager/Scoring/BrnPursuitModeScoring.h"                 // KF_OUT_OF_RANGE_TO_LOSE_TIME (its word: 0x82014874)
#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineRaceModeScoring.h"              // OnlineRaceModeScoring (by value)
#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineRoadRageModeScoring.h"          // OnlineRoadRageModeScoring (by value)
#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineBurningHomeRunModeScoring.h"    // OnlineBurningHomeRunModeScoring (by value)
#include "GameSource/GameState/ModeManager/Scoring/BrnOnlineStuntRunModeScoring.h"          // OnlineStuntRunModeScoring (by value, the X360 ss+0x4D44 online stunt-run scorer)
#include "GameSource/GameState/ModeManager/Scoring/BrnBaseOnlineModeScoring.h"              // BaseOnlineModeScoring (mpCurrentOnlineModeScoring*)
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h"                  // BurnoutSkillzData (by value)
#include "GameSource/GameState/BrnGameActions.h"                                            // GameStateModuleIO::OnlineGameResults (by value, the X360 +19920 member)

// ---- forward-declared peripheral types used BY POINTER/REFERENCE in declare-only signatures ----
// (No instance data; pointer/reference use only -- full homes are reconstructed by their own TUs.)
// The DWARF qualifies the event queues under per-system NAMESPACES (the project models them as
// `namespace X { struct Queue; }`, matching the BrnCarSelectManager / RoadRageScoring precedents),
// so each is forward-declared as a namespace + nested struct rather than a class with a nested type.

// The two RaceCarEntityModuleIO output interfaces the ScoringSystem update pass reads are real
// namespace-scoped types (defined in BrnRaceCarEntityModuleOutputInterface.h, which the .cpp
// partials include). Forward-declare them so the BrnGameState typedefs below can alias them by
// pointer without pulling that heavy IO header into the keystone (StuntModeScoring.h precedent).
namespace BrnWorld { namespace RaceCarEntityModuleIO {
    struct RCEntityActiveRaceCarOutputInterface;
    struct RCEntityGlobalRaceCarOutputInterface;
} }

// UpdateNetworkPlayerResults' lpResults param is BrnNetwork::BrnNetworkModuleIO::PlayerResultsInterface
// (proven: the X360 body's per-record assert path is
// GameSource/Network/SharedIO/BrnNetworkModulePlayerResultsInterface.h; the DWARF type is the network
// one). Forward-declare it and alias it into BrnGameState so the keystone names it BY POINTER without
// pulling the heavy network IO header in -- the body TU (BrnScoringSystem_UpdateB.cpp) includes
// BrnNetworkModuleIO.h to complete it for the deref.
namespace BrnNetwork { namespace BrnNetworkModuleIO { struct PlayerResultsInterface; } }
namespace BrnAI { namespace AIModuleIO { struct AICarOutputInterface; } }  // real home BrnAICarOutputInterface.h

namespace BrnGameState
{
    class  GameModeParams;
    class  ModeManager;
    typedef BrnNetwork::BrnNetworkModuleIO::PlayerResultsInterface PlayerResultsInterface;
    // DWARF typedefs: ActiveRaceCarOutputInterface / GlobalRaceCarOutputInterface ARE the
    // RaceCarEntityModuleIO output interfaces (NOT distinct GameState types). The .cpp partials
    // #include BrnRaceCarEntityModuleOutputInterface.h to complete them for member access.
    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface ActiveRaceCarOutputInterface;
    typedef BrnWorld::RaceCarEntityModuleIO::RCEntityGlobalRaceCarOutputInterface GlobalRaceCarOutputInterface;
    // DWARF typedef: AICarOutputInterface IS BrnAI::AIModuleIO::AICarOutputInterface (reconstructed,
    // BrnAICarOutputInterface.h). The .cpp partials #include that header to deref it; pointer use here.
    typedef BrnAI::AIModuleIO::AICarOutputInterface AICarOutputInterface;

    // GameActionQueue is the real GameStateModuleIO typedef (BrnGameStateSharedIO.h); the three
    // queue typedefs (takedown, race-car crash, traffic state) come from BrnScoringSystemEventQueues.h.
    // The game state names the network interface unqualified; UpdatePaybackTakedowns takes its
    // real DirtyTrickQueue (EventQueue<DirtyTrickEvent,28>).
    typedef BrnNetwork::BrnNetworkModuleIO::GameStateToNetworkInterface GameStateToNetworkInterface;

    // Pointer-only param of OnRoadRagePlayerCrashed. Full home is BrnGameStateModuleIO.h; a forward
    // declaration keeps that heavy IO header out of the keystone.
    namespace GameStateModuleIO { struct OutputBuffer; }
}

namespace BrnStreetData
{
    class ChallengeHighScoreEntry;           // pointer-only param of Get/SetRoadRulesScores etc.
}

// By-value enum param of the declare-only OnPlayerHitsRival. Opaque-enum forward declaration with
// the committed underlying type (BrnVehicleConstants.h: `enum EImpactType : s32`) so the keystone
// can name it by value without pulling the physics-constants header in.
namespace BrnPhysics { namespace Vehicle { enum EImpactType ; } }

namespace BrnGameState
{
    // ------------------------------------------------------------------------
    // File-scope constants the DWARF places in this header (BrnScoringSystem.h:52/53).
    // ------------------------------------------------------------------------
    const s32 KI_MAX_ROAD_RAGE_TAKEDOWN_COUNT = 3;
    const s32 KI_MAX_MARKED_MAN_TAKEDOWN_COUNT = 3;

    // ------------------------------------------------------------------------
    // Medal-target selector. DWARF home BrnScoringSystemMedals.h:26 (not yet reconstructed in
    // the source tree); the ScoringSystem keystone is the first type to need it, so it is grown
    // here. Enumerators verbatim from the DWARF.
    // ------------------------------------------------------------------------
    enum ECurrentMedalTargetTime : s32
    {
        E_CURRENT_MEDAL_TARGET_TIME_START  = 0,
        E_CURRENT_MEDAL_TARGET_TIME_GOLD   = 0,
        E_CURRENT_MEDAL_TARGET_TIME_SILVER = 1,
        E_CURRENT_MEDAL_TARGET_TIME_BRONZE = 2,
        E_CURRENT_MEDAL_TARGET_TIME_NONE   = 3,
        E_CURRENT_MEDAL_TARGET_TIME_SIZE   = 4,
    };

    // ------------------------------------------------------------------------
    // NetworkRoundData -- per-round cumulative network stats. DWARF home BrnScoringSystem.h:69.
    // Full member run is DWARF-authoritative (in order); both accessors are declare-only.
    // ------------------------------------------------------------------------
    struct NetworkRoundData
    {
        CgsSystem::Time mSecondsInEvent;             // :73
        s32 miNumberOfCrashes;                       // :74
        f32 mfMetersDriven;                          // :75
        s32 miNumberOfRounds;                        // :76

        s32 miTakedownsFor;                          // :78
        s32 miTakedownsAgainst;                      // :79

        s32 miTraitorousTakedownsFor;                // :81
        s32 miTraitorousTakedownsAgainst;            // :82

        s32 miMarksFor;                              // :85
        s32 miMarksAgainst;                          // :86
        s32 miMarkedManTakedownsFor;                 // :87
        s32 miMarkedManTakedownsAgainst;             // :88
        s32 miPaybacksUsedFor;                       // :89
        s32 miPaybacksUsedAgainst;                   // :90
        s32 miPaybacksSuceededFor;                   // :91
        s32 miPaybacksSuccededAgainst;               // :92

        // DWARF :97 / :101 -- declare-only (bodies in this TU).
        void SetPosition(s32 liIndex, s32 liPosition);
        s32  GetPosition(s32 liIndex) const;

    private:
        s32 maiPositions[10];                        // :104
    };

    // ------------------------------------------------------------------------
    // RaceCarPositioningData -- transient per-car race-position scratch. DWARF home
    // BrnScoringSystem.h:109. Full member run in order; Construct is declare-only.
    // ------------------------------------------------------------------------
    struct RaceCarPositioningData
    {
        EActiveRaceCarIndex meActiveRaceCarIndex;    // :111
        f32  mfDistanceToNextCheckpoint;             // :112
        f32  mfDistanceToFinish;                     // :113
        s32  miCurrentCheckpoint;                    // :114
        s32  miFinishPosition;                       // :115
        bool mbDisconnected;                         // :116

        // :119. ARTIST has no function of this name: ScoringSystem::ClearData stores the six fields of
        // each of the eight slots in line (0x8232A5A0..0x8232A5E4), so the body is header-inline.
        void Construct()
        {
            miCurrentCheckpoint        = -1;                                // +0x0C
            mfDistanceToNextCheckpoint = BrnWorld::KF_INVALID_DISTANCE;     // +0x04
            mfDistanceToFinish         = BrnWorld::KF_INVALID_DISTANCE;     // +0x08
            meActiveRaceCarIndex       = E_ACTIVE_RACE_CAR_INDEX_INVALID;   // +0x00  (-1)
            miFinishPosition           = E_ACTIVE_RACE_CAR_INDEX_COUNT;     // +0x10  (8)
            mbDisconnected             = false;                             // +0x14
        }
    };

    // ------------------------------------------------------------------------
    // CarData -- per-car scoring record. DWARF home BrnScoringSystem.h:123. Embeds the per-car
    // CarScoreData at offset 0 (so GetScoreData() yields the same address as the CarData*), then
    // carries the car id, cumulative points, team/status, race-car index and network player id.
    //
    // The full member run + every method signature are DWARF-authoritative. The cluster-1 online
    // scorers reach the per-car record exclusively through GetScoreData() / GetActiveRaceCarIndex()
    // / GetNetworkPlayerID(), whose signatures are PRESERVED. Most methods are declare-only; the
    // trivial field getters/setters are given inline bodies.
    // ------------------------------------------------------------------------
    struct CarData
    {
    public:
        // DWARF BrnScoringSystem.h:126. Per-car play/eliminated status.
        enum EPlayerStatus
        {
            E_PLAYER_STATUS_PLAYING    = 0,
            E_PLAYER_STATUS_ELIMINATED = 1,
            E_PLAYER_STATUS_COUNT      = 2,
        };

        // ---- lifecycle (declare-only; bodies in this TU) ----
        void Construct();                                                 // :135
        bool Prepare(CgsMemory::HeapMalloc* lpNetworkHeapMalloc);         // :139
        bool Release();                                                   // :142
        void Clear();                                                     // :145
        // :148. ARTIST has no function of this name: ScoringSystem::ClearCumulativeData 0x8231F140 stores
        // the pair for all eight records in line (0x5030 / 0x5034 + 0x158 * slot), so the body is
        // header-inline as DWARF's header declaration places it.
        void ClearCumulativeData()
        {
            miCumulativePoints    = 0;    // +0x130
            miRoundDisconnectedIn = -1;   // +0x134 ("not disconnected")
        }

        // ---- per-car score record (embedded CarScoreData @ offset 0) ----
        // DWARF :151 / :154. Trivial address-of; inline. Signatures the online scorers call.
        GameStateModuleIO::CarScoreData*       GetScoreData()       { return &mCarScoreData; }
        const GameStateModuleIO::CarScoreData* GetScoreData() const { return &mCarScoreData; }

        // ---- field getters (trivial reads; inline) ----
        CgsID       GetCarID() const                  { return mCarId; }                  // :157
        s32         GetCumulativePoints() const       { return miCumulativePoints; }      // :160
        s32         GetRoundDisconnected() const      { return miRoundDisconnectedIn; }   // :163
        f32         GetDriftDistance() const          { return mfCurrentDriftDistance; }  // :166
        GameStateModuleIO::EPlayerTeam GetTeam() const           { return mePlayerTeam; }            // :172
        GameStateModuleIO::EPlayerTeam GetRoundStartTeam() const { return meRoundStartPlayerTeam; }  // :175
        EActiveRaceCarIndex GetActiveRaceCarIndex() const { return meRaceCarIndex; }      // :178 (scorers call this)
        BrnNetwork::NetworkPlayerID GetNetworkPlayerID() const { return mNetworkPlayerID; } // :181 (scorers call this)

        // ⭐ RETIRED 2026-09-03 (link-closure lane P3). Two declare-only grows stood here for the
        // BrnGameState::DeveloperChallengeManager TU:
        //     s32  GetFinishScore() const;    // "the finish score word at CarData+252"
        //     bool IsFlawless() const;        // "the flawless/no-damage flag at CarData+32"
        // Neither is in the DWARF and neither reading survives the asm:
        //   * CarData+252 (0xFC) is inside the embedded CarScoreData and is already named there --
        //     miBarrelRollCount, pinned by ScoringSystem::PlayerPerformedBarrelRolls @0x823634D0
        //     (`lwz/add/stw 0xFC(GetCarData)`). DeveloperChallengeManager::OnEventWin @0x8238DE64
        //     reads that same slot, so the call site now says GetScoreData()->GetBarrelRollCount().
        //   * "CarData+32" was a mis-attribution: OnEventWin's flawless test @0x8238DF78..0x8238DF8C
        //     reads +0x20 of a DIFFERENT object -- the BoostOutputInfo the ACTIVE-CAR OUTPUT
        //     INTERFACE hands back (GetBoostOutputInfoN @0x823101C0 returns iface+0x210+36*idx, and
        //     +0x20 of that 36-byte record is BoostOutputInfo::meBoostType). Nothing on CarData.
        // Both had exactly one caller and no body anywhere in the tree, so they are removed rather
        // than given invented bodies; the caller now reads the two real members by name.

        // ---- field setters (trivial writes; inline) ----
        void SetCarID(CgsID lCarId)                       { mCarId = lCarId; }                 // :186
        void SetCumulativePoints(s32 liPoints)            { miCumulativePoints = liPoints; }   // :190
        void SetRoundDisconnected(s32 liRound)            { miRoundDisconnectedIn = liRound; } // :194
        void SetDriftDistance(f32 lfDistance)             { mfCurrentDriftDistance = lfDistance; } // :198
        void SetTeam(GameStateModuleIO::EPlayerTeam leTeam)            { mePlayerTeam = leTeam; }           // :206
        void SetRoundStartTeam(GameStateModuleIO::EPlayerTeam leTeam)  { meRoundStartPlayerTeam = leTeam; } // :210

        // ---- road-rules high-score table (declare-only; touches mpaOnlineGameRoadRuleHighScores) ----
        void GetRoadRulesScores(BrnNetwork::Road::ChallengeIndex lChallenge,
                                BrnStreetData::ChallengeHighScoreEntry* lpEntry) const;       // :216
        void SetRoadRulesScores(BrnNetwork::Road::ChallengeIndex lChallenge,
                                BrnStreetData::ChallengeHighScoreEntry* lpEntry);             // :222
        void ResetRoadRulesScores();                                                          // :226

        // ---- more trivial setters (inline) ----
        void SetActiveRaceCarIndex(EActiveRaceCarIndex leIndex)        { meRaceCarIndex = leIndex; }       // :230
        void SetNetworkPlayerID(BrnNetwork::NetworkPlayerID lID)       { mNetworkPlayerID = lID; }         // :234
        void IncrementCumulativePoints(s32 liPoints)                  { miCumulativePoints += liPoints; } // :239
        void IncrementDriftDistance(f32 lfDistance)                   { mfCurrentDriftDistance += lfDistance; } // :243
        void IncrementCheckpointCount()                               { ++miCurrentCheckPoint; }          // :249
        s8   GetCurrentCheckPoint()                                   { return miCurrentCheckPoint; }     // :252
        void SetCurrentCheckPoint(s8 liCheckPoint)                    { miCurrentCheckPoint = liCheckPoint; } // :256
        void SetHasFever(bool lbHasFever)                             { mbHasFever = lbHasFever; }        // :260
        bool HasFever()                                              { return mbHasFever; }              // :263

    private:
        // ---- data members (DWARF declared order + types) ----
        GameStateModuleIO::CarScoreData mCarScoreData;        // :268  (offset 0)
        CgsID                           mCarId;               // :269
        s32                             miCumulativePoints;   // :270
        s32                             miRoundDisconnectedIn;// :271
        f32                             mfCurrentDriftDistance;// :272

        GameStateModuleIO::EPlayerTeam  mePlayerTeam;         // :276
        GameStateModuleIO::EPlayerTeam  meRoundStartPlayerTeam;// :279

        EActiveRaceCarIndex             meRaceCarIndex;       // :281
        BrnNetwork::NetworkPlayerID     mNetworkPlayerID;     // :282

        BrnStreetData::ChallengeHighScoreEntry* mpaOnlineGameRoadRuleHighScores; // :285
        CgsMemory::HeapMalloc*          mpNetworkHeapMalloc;  // :286

        // DWARF's mbIsEliminated (:288) is a Dec-2007 member ARTIST no longer has: the byte after the
        // heap pointer (+0x154) is the checkpoint counter that CarData::Construct clears
        // (0x82327124), ClearData's SetCurrentCheckPoint(0) clears and IncrementCheckpointCount bumps
        // (RaceCarHasReachedCheckPointWithinEvent 0x82326EEC), and the fever flag follows at +0x155
        // (PrepareForMode 0x82342930, GameStateModule 0x8238FDD0). The elimination flag lives on
        // CarScoreData (+0xD9). Same trim as the PS3 mePlayerStatus (:275), absent here already.
        s8                              miCurrentCheckPoint;  // :289 (DWARF int8_t) +0x154
        bool                            mbHasFever;           // :290 +0x155
    };

    // ------------------------------------------------------------------------
    // ScoringSystem -- the per-game scoring system. DWARF home BrnScoringSystem.h:306.
    // Member run + every method signature are DWARF-authoritative (in order). The per-mode
    // sub-scorers + maCarData[8] + the positioning / skillz arrays are embedded by value.
    //
    // Trivial getters/setters get inline bodies; substantial methods are declare-only.
    // ------------------------------------------------------------------------
    class ScoringSystem
    {
        // [road-rage wave 2026-09-02] ModeManager::SetupGameMode @0x8234B5C8..0x8234B5D8 writes the
        // medal seed (mauiMedalScores[0..2] @ss+0x4B60, meCurrentMedalTarget @0x5D08,
        // meCurrentMedalAchieved @0x5D0C) directly -- the DWARF declares no setter for them, so the
        // only shape that reproduces those stores by name is a friend grant. Additive; no member moves.
        friend class ModeManager;

    public:
        // X360 0x827E0998. Default constructor. The X360 body sets each embedded sub-object's
        // vtable + its internal -1 sentinels and runs the per-car array element ctors (all of
        // which are AUTOMATIC in C++ via the embedded members' own constructors) and zero-inits
        // the four head CgsSystem::Time members (also automatic -- Time's default ctor yields
        // {0, 0.0f}); the only ScoringSystem-OWNED scalar it explicitly stores is the tail
        // miUpdateRacePositionsPM = -1 sentinel. All other ScoringSystem scalars are left for the
        // post-construction ClearData() pass (the X360 ctor does not touch them either).
        // ScoringSystem() is implicit: ARTIST emits it (0x827E0998) among the compiler-made members.

        // ===== lifecycle / mode hooks (declare-only -- substantial) =====
        void Construct(StuntModeScoring::AchievementManager* lpAchievementManager); // :314 / X360 0x82337FE0
        bool Prepare(CgsMemory::HeapMalloc* lpHeapMalloc);                          // :319 / 0x8232A430
        bool Release();                                                             // :323 / 0x823124A0
        void OnModeStart(GameStateModuleIO::EGameModeType leGameMode,
                         const GameModeParams* lpParams, bool lbRestart, s32 liNumRounds);           // :330 / 0x82338220
        void OnModeEnd(bool lbAbort);                                               // :333
        void ClearCumulativeData();                                                 // :337 / 0x8231F140

        // ===== player roster (declare-only -- substantial) =====
        GameStateModuleIO::EPlayerScoringIndex AddPlayer();                                                  // :341
        GameStateModuleIO::EPlayerScoringIndex AddPlayer(BrnNetwork::NetworkPlayerID lID,
                                                         GameStateModuleIO::EPlayerTeam leTeam);             // :347 / 0x8231E288
        void SetPlayerRaceCarIndex(GameStateModuleIO::EPlayerScoringIndex leScoringIndex,
                                   EActiveRaceCarIndex leRaceCarIndex);                                      // :353 / 0x82310FB0
        void RemovePlayer(EActiveRaceCarIndex leRaceCarIndex);                                               // :358 / 0x8236B0A0
        void SetRivalEliminated(EActiveRaceCarIndex leRaceCarIndex);                                         // :362
        void RemovePlayer(BrnNetwork::NetworkPlayerID lID);                                                  // :367

        // X360 0x8232AE98 carries a 4th arg (r7) the PS3 DWARF 3-param sig drops: the player's
        // active-race-car index, used for out.mePlayerRaceCarIndex + the online GetCarData(idx) path.
        void WriteDataToOutput(GameStateModuleIO::ScoringOutputInterface* lpOutput,
                               GameStateModuleIO::OnlineScoringOutputInterface* lpOnlineOutput,
                               bool lbOnline,
                               EActiveRaceCarIndex lePlayerRaceCarIndex);                                    // :374 / 0x8232AE98

        // ===== mode timer =====
        void StartModeTimer(const CgsSystem::Time& lTime);                          // :381
        bool IsPlayerTotalled() const { return mbPlayerTotalled; }                  // :385 (inline)

        void OnRoadRagePlayerCrashed(GameStateModuleIO::OutputBuffer* lpOutput,
                                     GameStateModuleIO::ERoadRageCrashType leCrashType); // :391 / 0x823444B0
        // :394, header-inline: both callers store the crash count alone (0x8231F0B0 in ModeManagerDebugComponent::RenderHUD,
        // 0x8239BBD8 in DriveThruManager::ProcessDriveThru); mbPlayerTotalled is not touched.
        void ResetRoadRageCrashesForPlayer() { miCurrentPlayerCrashedNumber = 0; }
        s32  GetRoadRagePlayerCrashes() { return miCurrentPlayerCrashedNumber; }    // DWARF :397, ARTIST 0x8235ABD8
        s32  GetPlayerCrashesRemaining();                                           // :400

        void StopModeTimer(const CgsSystem::Time& lTime, EActiveRaceCarIndex leRaceCarIndex, bool lbForce); // :407 / 0x8231F590
        void StartOnlineGameModeScoring(GameStateModuleIO::EGameModeType leGameMode); // :412 / 0x823126C8
        // :417. ARTIST has no function of this name: ScoringSystem::ClearData stores the -1 in line
        // (0x8232A4C0, stw r27,0(ss)), so the body is header-inline.
        void ClearModeTimer() { mStartTime.SetSeconds(-1); }
        void ClearHighestPositions();                                               // :422 / 0x82326690
        bool IsTimerActive() const { return mStartTime.GetSeconds() >= 0; }                                                 // :426

        void SetTimeLimitSeconds(f32 lfSeconds);                                    // :432 / 0x82310838
        void SetMedalModeTimer(f32 lfGold, f32 lfSilver, f32 lfBronze);             // :439 / 0x823108E0
        void SetTimeLimitPerKm(f32 lfSecondsPerKm);                                 // :445 / 0x82312740
        const CgsSystem::Time GetTimeLimit() const;                                 // :449
        bool IsTimeLimitActive() const { return IsTimerActive() && mEndTime.GetSeconds() >= 0; }                                             // :453
        void IncreaseTimeLimit(f32 lfSeconds);                                      // :458 / 0x823109E8
        // :462. Inlined the same way (ClearData 0x8232A4C4, stw r27,8(ss)); no ARTIST symbol.
        void ClearTimeLimit() { mEndTime.SetSeconds(-1); }
        // :468, header-inline (ARTIST holds no ScoringSystem::GetElapsedTime; SaveNetworkRoundData 0x8232BD8C calls
        // Time::operator-(lTime, mStartTime) itself). A stopped timer answers with the total time (0x8236CFE0..0x8236D020).
        const CgsSystem::Time GetElapsedTime(const CgsSystem::Time& lTime) const
        {
            if (!IsTimerActive())
            {
                return mTotalTime;
            }
            return lTime - mStartTime;
        }
        const CgsSystem::Time GetModeTimeRemaining(const CgsSystem::Time& lTime);   // :474 / 0x82310A80
        bool HasModeTimeExpired(const CgsSystem::Time& lTime);                      // :480 / 0x82310B20
        void UpdateTimerForEliminator(const CgsSystem::Time& lTime);                // :485

        // Inlined at ARTIST0x82329188: checkpoint progress is reset for all eight slots.
        void SetCheckPointsForCarsWithinRace(s32 liCheckpoints)
        {
            for (s32 i = 0; i < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++i)
                maRaceCarPositioningData[i].miCurrentCheckpoint = liCheckpoints;
        }
        bool AcheivedGold();                                                        // :493
        bool HasCrashModeEnded() const;                                             // :497
        // X360 0x82326708: the PS3 DWARF 1-Time sig is wrong; the body + its caller pass (Time&,
        // raceCarIndex, online-flag) -- the index picks the looked-up car (SetEliminated @+0xD9) and
        // the flag selects the online (mOnlineStuntModeScoring) vs offline (mStuntModeScoring) scorer.
        bool HasStuntAttackModeEnded(CgsSystem::Time lTime, EActiveRaceCarIndex leRaceCarIndex, bool lbOnline); // :501 / 0x82326708

        // ===== laps / checkpoints / landmarks (trivial scalars inline) =====
        void SetTotalLaps(u32 luTotalLaps)            { muTotalLaps = luTotalLaps; }       // :508
        u32  GetTotalLaps() const                     { return muTotalLaps; }              // :512
        void SetTotalCheckpoints(s32 liTotalCheckpoints) { miTotalCheckpoints = liTotalCheckpoints; } // :517
        s32  GetTotalCheckpoints() const              { return miTotalCheckpoints; }       // :521
        void SetOnlineLandmarks(LandmarkIndex* lpLandmarks, s32 liCount);                  // :527 (declare-only)
        s32  GetTotalOnlineLandmarks() const          { return miTotalOnlineLandmarks; }   // :531

        void SetCheckpointDistances(u32 luCheckpoint, f32 lfDistance);              // :537 / 0x82310C30
        void SetPlayerDistanceToFinish(f32 lfDistance) { mfPlayerDistanceToFinishLastFrame = lfDistance; } // :542
        f32  GetPlayerDistanceToFinish()              { return mfPlayerDistanceToFinishLastFrame; } // :546
        f32  GetCheckpointDistanceToFinish(u32 luCheckpoint) const;                // :551 / 0x82310CC8
        bool IsCheckPointDistanceToFinishReady() const { return mbCheckPointDistancesToFinishReady; } // :555
        void ProcessFinishDistances(s32 liNumCheckpoints);                         // :560 / 0x823124F0
        const f32 GetTotalRaceDistance() const        { return mfTotalRaceDistance; } // :563

        // ===== gameplay event hooks (declare-only -- substantial) =====
        void OnPlayerDoesATakedown(CgsSystem::Time lTime,
                                   GameStateModuleIO::GameActionQueue* lpQueue);          // :569 / 0x8234CE08
        void OnPlayerHitsRival(BrnPhysics::Vehicle::EImpactType leImpactType);      // :574
        void RegisterFinishForCar(bool lbFinished, EActiveRaceCarIndex leRaceCarIndex,
                                  const CgsSystem::Time& lTime);                    // :582 / 0x8231F198
        void RegisterCheckpointForCar(GameStateModuleIO::EGameModeType leGameMode, s32 liCheckpoint,
                                      LandmarkIndex lLandmark, EActiveRaceCarIndex leRaceCarIndex); // :589
        void RaceCarHasReachedCheckPointWithinEvent(EActiveRaceCarIndex leRaceCarIndex,
                                                    GameStateModuleIO::EGameModeType leGameMode);  // :594 / 0x82326E50
        bool IsOnlineLandmarkVisited(EActiveRaceCarIndex leRaceCarIndex, LandmarkIndex lLandmark); // :599
        s32  GetOnlineLandmarksVisited(EActiveRaceCarIndex leRaceCarIndex);                        // :603

        // ===== per-car race queries (declare-only -- search/compute) =====
        f32  GetRaceCarLapTimeSeconds(EActiveRaceCarIndex leRaceCarIndex, u32 luLap) const;  // :610
        u32  GetRaceCarNumCompletedLaps(EActiveRaceCarIndex leRaceCarIndex) const;           // :615 / 0x82326900
        CgsSystem::Time GetRaceCarTimeInCurrentTeam(EActiveRaceCarIndex leRaceCarIndex) const; // :620
        // DWARF :625. Header-inline: the ledger and the PS3 export name no out-of-line copy, and DWARF's call list of
        // ModeManager::HandleOnlineTeamCheckForModeFinished names it. ARTIST's inlined copy there is
        // GetRaceCarNumCompletedLaps (0x82328A14) followed by the muTotalLaps read (+0x4ED8) and an unsigned compare
        // (`cmplw`, 0x82328A18..1C): the finish test is "completed laps have reached the total". The member is read
        // directly: through GetTotalLaps() the XDK moves the +0x4ED8 load above the call (an extra saved register,
        // 68.2), where ARTIST loads it after the call (0x82328A18) and the function compiles exact.
        bool HasRaceCarFinished(EActiveRaceCarIndex leRaceCarIndex) const                    // :625
        {
            return GetRaceCarNumCompletedLaps(leRaceCarIndex) >= muTotalLaps;
        }
        u32  GetCarRacePosition(EActiveRaceCarIndex leRaceCarIndex) const;                   // :630 / 0x82326980
        s32  GetCarRaceFinishPosition(EActiveRaceCarIndex leRaceCarIndex) const;             // :635 / 0x82326A08
        f32  GetRaceCarDistanceToFinish(EActiveRaceCarIndex leRaceCarIndex) const;           // :640 / 0x82326A90
        f32  GetRaceCarDistanceToPlayer(EActiveRaceCarIndex leRaceCarIndex) const;           // :645
        // DWARF :650 / :664. Header-inline on the X360 (no out-of-line symbol): their only inlined
        // copies, in HUDMessageLogic::GenerateLeaderMessages @0x82394110, are bare loads out of the
        // sorted maRaceCarPositioningData (this+0x59C0, stride 24) with no range assert --
        // `lfs 0x59C8` / `lfs 0x59E0` (slots 0 / 1, +0x08 mfDistanceToFinish) and `lwz 0x59C0`
        // (slot 0, +0x00 meActiveRaceCarIndex). Both call sites pass constants, so the image cannot
        // show whether the argument is the slot or the slot + 1; it is read as the slot (0 = leader).
        f32  GetPositionedCarDistanceToFinish(s32 liPosition) const
        {
            return maRaceCarPositioningData[liPosition].mfDistanceToFinish;
        }
        f32  GetRaceCarDistanceToFinishAtRoundEnd(EActiveRaceCarIndex leRaceCarIndex) const; // :655 / 0x82326B18
        bool HasAnyCarFinished() const                { return mbACarHasFinishedTheRace; }   // :659 (inline)
        EActiveRaceCarIndex GetPositionedCarIndex(s32 liPosition) const                      // :664 (see :650)
        {
            return maRaceCarPositioningData[liPosition].meActiveRaceCarIndex;
        }
        EActiveRaceCarIndex GetRaceCarEliminatorIndex(EActiveRaceCarIndex leRaceCarIndex) const; // :669 / 0x82326BB0
        s32  GetNumberOfEliminations(EActiveRaceCarIndex leRaceCarIndex) const;              // :674 / 0x82326C38
        // DWARF :679. Header-inline on the X360: its one inlined copy, GameStateModule::
        // EmmPreWorldUpdate @0x8238F2A4..0x8238F2FC, is the range assert (BrnScoringSystem.h:2227,
        // `li r5, 0x8B3`), the const GetCarData (0x8231DC18) and `lbz 0x44` -- CarScoreData::
        // mbRacePositionImproved, which UpdateRacePositions raises on the frame the car gains a place --
        // false when the car has no record.
        bool GetOvertakenRival(EActiveRaceCarIndex leRaceCarIndex) const                     // :679
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2227);

            const CarData* lpCarData = GetCarData(leRaceCarIndex);
            if (lpCarData == NULL)
            {
                return false;
            }
            return lpCarData->GetScoreData()->GetRacePositionImproved();
        }

        // ===== lead / last (trivial inline) =====
        // :683 / 0x82310DA0 and :687 / 0x82356028. Header-inline with the header's own plain asserts (ARTIST
        // lines 2251 / 2252 and 2268 / 2269, the absolute header path), kept out of line there: their callers
        // (ModeManager::SendModeStopMessages, HUDMessageLogic::GenerateFirstOrLastMessage) call them.
        EActiveRaceCarIndex GetLead() const
        {
            CGS_ASSERT_AT(meLeadRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                          "meLeadRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2251);
            CGS_ASSERT_AT(meLeadRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID,
                          "meLeadRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2252);
            return meLeadRaceCarIndex;
        }
        EActiveRaceCarIndex GetLast() const
        {
            CGS_ASSERT_AT(meLastRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
                          "meLastRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2268);
            CGS_ASSERT_AT(meLastRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID,
                          "meLastRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2269);
            return meLastRaceCarIndex;
        }
        bool GetNewLeader() const                     { return mbNewLeader; }                // :691
        bool GetNewLast() const                       { return mbNewLastPlace; }             // :695

        CgsSystem::Time GetFinishTime(EActiveRaceCarIndex leRaceCarIndex) const;             // :700 / 0x82326CB8
        const CgsSystem::Time GetRaceCarTotalTime(EActiveRaceCarIndex leRaceCarIndex,
                                                  const CgsSystem::Time& lTime) const;       // :707 / 0x8231F480
        EActiveRaceCarIndex GetCurrentLastPlaceActiveRaceCar();                              // :711
        void SetNumberOfCarsForEliminator(u32 luNumCars);                                    // :716
        const CgsSystem::Time GetRaceCarFastestLapTime(EActiveRaceCarIndex leRaceCarIndex) const; // :721 / 0x8231F880

        const s32 GetNumberOfTakedowns(EActiveRaceCarIndex leRaceCarIndex) const;            // :726 / 0x82326D50
        // Header-inline (BaseOnlineModeScoring::AwardNetworkRatings inlines it): the crash tally at
        // CarScoreData +0x54, 0 when the car has no record. The assert is BrnScoringSystem.h:2361
        // (`li r5,0x939` @0x8232E3F4).
        const s32 GetNumberOfCrashes(EActiveRaceCarIndex leRaceCarIndex) const               // :731
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2361);

            const CarData* lpCarData = GetCarData(leRaceCarIndex);
            if (lpCarData == NULL)
            {
                return 0;
            }
            return lpCarData->GetScoreData()->GetMarkedManTakedownsFor();
        }
        const s32 GetNumberOfTakedownsAgainst(EActiveRaceCarIndex leRaceCarIndex) const;     // :736 / 0x82326DD0

        // ===== ADDITIVE GROW (declare-only) for the AchievementManagerBase TU =====
        // FLAG: these three accessors name the deep reads AchievementManagerBase makes
        // THROUGH its mpScoringSystem back-pointer (X360 OnBodyShop 0x8235AA18, OnTakedown
        // 0x8235AAE0, OnEventWin 0x82372978). The X360 reads them as raw offsets into the
        // ScoringSystem and its embedded RoadRage/CarScore sub-objects; the precise members
        // these offsets land on are owned by the ScoringSystem TU and are NOT mapped here.
        // Signatures + semantics are X360-asm-attested; offsets are out of scope. Bodies land
        // with the ScoringSystem TU; declare-only suffices for the `cl /c` compile gate.

        // OnBodyShop: count of cars newly wrecked-but-not-yet-repaired this frame -- the X360
        // computes (this+0x4B58) - (this+0x4B5C) and fires E_ACHIEVEMENT_REPAIR_FIRST_WRECKED_CAR
        // when it equals 1 in E_MODE_ROAD_RAGE.
        // Defined in the class: ARTIST has no out-of-line copy and OnBodyShop reads both words in
        // line (0x8235AA9C / 0x8235AAA0).
        s32 GetNewlyWreckedCarCount() const { return miMaximumPlayerCrashedNumber - miCurrentPlayerCrashedNumber; }

        // OnTakedown: takedowns the player has scored in the current (road-rage) mode; X360
        // reads this+0x4B40 and requires it >= 10 for the perfect-road-rage achievement.
        s32 GetPlayerModeTakedowns() const;

        // OnTakedown: crashes the player has suffered in the current (road-rage) mode; X360
        // reads this+0x4B5C and requires it == 0 (no crashes) for perfect-road-rage.
        s32 GetPlayerModeCrashes() const;

        // OnEventWin (E_MODE_STUNT_ATTACK): the player's score for the millionaires-club check.
        // The X360 selects the online (this+0x2620) vs offline (this+0x350) car-score block by
        // lbOnline and reads its +0x10 score field, comparing >= 1,000,000.
        s32 GetPlayerScore(bool lbOnline) const;

        const u32 GetNumberOfActiveCars() const       { return muCarsInCurrentMode; }        // :739 (inline)
        const s32 GetNumberOfFinishedCars() const     { return static_cast<s32>(muNumCarsFinishedRace); } // :743

        // ===== road-rules high scores (declare-only) =====
        void GetOnlinePlayersChallengeHighScores(BrnNetwork::Road::ChallengeIndex lChallenge,
                                                 BrnStreetData::ChallengeHighScoreEntry* lpEntries); // :749
        void GetHighestLobbyRoadRuleScore(BrnNetwork::Road::ChallengeIndex lChallenge,
                                          BrnStreetData::ScoreType leScoreType,
                                          s32* lpiScore, EActiveRaceCarIndex* lpeRaceCarIndex);      // :757 / 0x8232B280

        // ===== per-frame update pass (declare-only -- substantial) =====
        void UpdateNumberOfCarsInMode(const ActiveRaceCarOutputInterface* lpOutput);         // :762 / 0x8231F3F0
        void UpdateRacePositions(const ActiveRaceCarOutputInterface* lpActive,
                                 const GlobalRaceCarOutputInterface* lpGlobal,
                                 const AICarOutputInterface* lpAI,
                                 ModeManager* lpModeManager);                                 // :770 / 0x8232A668
        void UpdateTeamStats(f32 lfDeltaTime);                                                // :775 / 0x8231F308
        // X360 0x8232AC88 takes FOUR arguments (r3 this, r4 queue, r5 -> r21 the player active race-car
        // index, r6 -> r20 the stunt-challenge flag; no floats, so not f32 phantoms); the caller
        // ModeManager::PostWorldUpdate loads r5 = lwzx +0x8038 mePlayerActiveRaceCarIndex @0x8234AC4C and
        // r6 = lbzx +0x950D mbStuntChallengeActive @0x8234AC44. The PS3 DWARF's one-argument form is
        // build drift; the asm decides.
        void UpdateTakedowns(const InputBuffer::TakedownEventQueue* lpQueue,
                             ::EActiveRaceCarIndex lePlayerActiveRaceCarIndex,
                             bool lbStuntChallengeActive);                                    // :780 / 0x8232AC88
        void UpdatePaybackTakedowns(const GameStateToNetworkInterface::DirtyTrickQueue* lpQueueA,
                                    const GameStateToNetworkInterface::DirtyTrickQueue* lpQueueB); // :786 / 0x82338320
        void UpdateCrashes(const VehicleManagerOutputInterface::RaceCarCrashEventQueue* lpQueue); // :791 / 0x8231F9B8
        void UpdateNetworkPlayerResults(const PlayerResultsInterface* lpResults, bool lbFinal); // :797 / 0x8231FA90
        void UpdateCumulativeResults(u32 luRound, s32 liNumCars, bool lbFinal);               // :804 / 0x8231FCA0
        static int CompareRaceCarDistances(const void* lpA, const void* lpB);                 // :810 / 0x823125B8
        void UpdateDistanceToPlayer(const ActiveRaceCarOutputInterface* lpOutput);            // :815 / 0x8232B408
        void DetectPlayerDrivingWrongWay(const ActiveRaceCarOutputInterface* lpOutput, f32 lfDeltaTime); // :821 / 0x8232B6B8
        void DetectPlayerStationary(const ActiveRaceCarOutputInterface* lpOutput, f32 lfDeltaTime);      // :827 / 0x82320008
        void UpdateCrashModeScore(const ActiveRaceCarOutputInterface* lpOutput,
                                  const VehicleOutputInterface::PhysicalTrafficStateQueue* lpQueue,
                                  f32 lfDeltaTime);                                            // :834
        void UpdateStuntAttackModeScore(const ActiveRaceCarOutputInterface* lpOutput, f32 lfDeltaTime); // :840
        void UpdateRoadRageModeScore(const ActiveRaceCarOutputInterface* lpOutput, f32 lfDeltaTime);    // :846
        void SetRoadRageDetails(u32 luTargetTakedowns, u32 luExtensionTime);                  // :851
        void CheckRoadRageMedalAwarded(u32 luTakedowns);                                      // :855 / 0x82312840
        void UpdateGeneralStats(const ActiveRaceCarOutputInterface* lpOutput, f32 lfDeltaTime, bool lbOnline); // :864 / 0x8232B8C0

        // ===== stunt-score setters / online-stunt pre-world (bodies in BrnScoringSystem_UpdateB.cpp) =====
        // Per-car online stunt score (CarScoreData +0xD4). SetPlayerStuntScore keys by active-race-car
        // slot, SetNetworkStuntScore by network player id; both store via CarData::GetScoreData().
        void SetPlayerStuntScore(EActiveRaceCarIndex leRaceCarIndex, s32 liScore);                         // 0x8231F0C8
        void SetNetworkStuntScore(BrnNetwork::NetworkPlayerID lID, s32 liScore);                           // 0x8231FC20
        // 0x8231FC50 receives the complete eight-byte multiplier payload.
        void SetNetworkStuntMultiplier(BrnNetwork::NetworkPlayerID lID, s32 liMultiplier,
                                       BrnNetwork::StuntMultiplierMessage::MultiplierInfo lMultiplierInfo);

        // PlayerPerformedBarrelRolls (0x823634D0) adds liCount to the per-car barrel-roll tally at
        // CarScoreData +0xFC (carved as miBarrelRollCount). Body in BrnScoringSystem_UpdateB.cpp.
        void PlayerPerformedBarrelRolls(EActiveRaceCarIndex leRaceCarIndex, s32 liCount);                  // 0x823634D0

        // Forward a world-stunt element (type in r4, 64-bit id in r5) to the online (mOnlineStuntModeScoring) or
        // offline (mStuntModeScoring) stunt scorer; PROVISIONAL parameter names, as on StuntModeScoring::DealWithStunt.
        void DealWithStunt(StuntElementType leStuntElementType, CgsID lStuntElementId, bool lbOnline);     // 0x823384F0
        // Per-frame pre-world step driving the online stunt scorer's PreWorldUpdate (reconciled
        // AddEvent-queue signature). VariableEventQueue<13312,16> is forward-declared via the stunt header.
        void UpdateOnlineStuntModeScorePreWorld(s32 liCurrentTimeMs,
                                                CgsModule::VariableEventQueue<13312, 16>* lpOutputActionQueue,
                                                bool lbStuntChallengeActive); // 0x8234CE48; the last one is passed (r6, 0x82353C60) and never read

        // ===== points leader / loser / standings (declare-only -- search) =====
        BrnNetwork::NetworkPlayerID GetPointsLeader() const;                                  // :868 / 0x82312648
        EActiveRaceCarIndex GetPointsLoser() const;                                           // :872
        s32  GetRaceCarStandingsPosition(EActiveRaceCarIndex leRaceCarIndex) const;           // :877 / 0x82320190
        s32  GetCumulativePoints(EActiveRaceCarIndex leRaceCarIndex);                         // :882

        CarData::EPlayerStatus GetPlayerStatus(EActiveRaceCarIndex leRaceCarIndex) const;     // :886
        void SetPlayerStatus(EActiveRaceCarIndex leRaceCarIndex, CarData::EPlayerStatus leStatus); // :891
        void SetPlayerEliminated(EActiveRaceCarIndex leRaceCarIndex, EActiveRaceCarIndex leEliminator); // :897 / 0x823267A0
        void SetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID);                          // :902 / 0x8231D950
        // [!] ADDRESSES CORRECTED 2026-08-26 (wave-B fix round) -- the two overloads were swapped.
        // I dumped both: 0x8231DA00 fires "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID"
        // (@0x8231DA30) and ends in `lbz r3, 0x4F69(r11)` -- that is the NetworkPlayerID overload.
        // The EActiveRaceCarIndex overload is the header-inline the compiler folded at 0x82326878:
        // its assert is "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR..." (BrnScoringSystem.h:1900) and
        // its body is `GetCarData(i) ? carData+0x69 : 0` (`lbz r3, 0x69(r3)` @0x823268E4).
        // Header-inline (its assert names this header, line 1900): ARTIST inlines it into
        // ModeManager::HandleOnlineTeamCheckForModeFinished (0x82328910..0x823289D8) and keeps the standalone copy
        // 0x82326878. Both copies call the const GetCarData (0x8231DC18) TWICE: once for the null test and once
        // for the read (0x823268CC / 0x823268E0), so the expression names GetCarData twice, with no local.
        bool GetPlayerDisconnected(EActiveRaceCarIndex leRaceCarIndex) const                  // :907 / folded @0x82326878
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1900);

            if (GetCarData(leRaceCarIndex) == NULL)
            {
                return false;
            }
            return GetCarData(leRaceCarIndex)->GetScoreData()->GetDisconnected();
        }
        bool GetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID) const;                    // :911 / 0x8231DA00
        void ClearDisconnectedPlayers();                                                      // :915 / 0x8231DBB0

        // ===== team (declare-only -- search) =====
        GameStateModuleIO::EPlayerTeam GetPlayerTeam(EActiveRaceCarIndex leRaceCarIndex) const;        // :919 / 0x8231FDB8
        void SetPlayerTeam(EActiveRaceCarIndex leRaceCarIndex, GameStateModuleIO::EPlayerTeam leTeam); // :924 / 0x8231FE38
        GameStateModuleIO::EPlayerTeam GetRoundStartPlayerTeam(EActiveRaceCarIndex leRaceCarIndex) const; // :929
        void SetRoundStartPlayerTeam(EActiveRaceCarIndex leRaceCarIndex, GameStateModuleIO::EPlayerTeam leTeam); // :935
        // Per-team online-stunt-score queries (bodies in BrnScoringSystem_Standings.cpp). Team index ranges
        // over the per-player team slots, not the 3-value EPlayerTeam enum.
        s32 GetTeamStuntScore(s32 liTeam) const;                                                          // 0x82320650
        s32 GetLeadingStuntTeam(s32 liTeamToExclude) const;                                               // 0x823206E0
        // Per-team roster / elimination queries (bodies in BrnScoringSystem_Standings.cpp). Team index is
        // the raw per-player team slot (free-for-all stunt-run), compared against CarData::GetTeam() as
        // an s32 -- the GetTeamStuntScore convention. Reconciled from the X360 search-loop bodies.
        s32                          GetTeamPlayerCount(s32 liTeam) const;                                 // 0x823203D8
        BrnNetwork::NetworkPlayerID  GetFirstTeamPlayer(s32 liTeam) const;                                 // 0x82320460
        bool                         IsTeamEliminated(s32 liTeam) const;                                   // 0x823205B8
        bool                         AreAllOtherTeamsEliminated(s32 liTeam) const;                         // 0x82320770

        // ===== sub-scorer accessors (trivial address-of; inline) =====
        CrashModeScoring*           GetCrashScorer()         { return &mCrashModeScoring; }   // :939
        StuntModeScoring*           GetStuntScorer()         { return &mStuntModeScoring; }   // :943
        // Address-of the X360-only ONLINE stunt scorer (mOnlineStuntModeScoring @ ss+0x2620).
        // Additive accessor (no layout change) so HUDMessageLogic's online stunt-run time
        // generator can poll IsComboInProgress() on the online scorer by name -- the X360 reads
        // ss+0x2620 directly (BrnHUDMessageLogic.cpp / 0x82394B88).
        StuntModeScoringOnline*     GetOnlineStuntScorer()   { return &mOnlineStuntModeScoring; }
        // X360 addition, name ours: ARTIST takes the ScoringSystem's address, then selects +0x2620 or +0x350
        // (ProcessEvent 0x82340B00..0x82340B14, ShowModeResults 0x823438A4..0x823438BC).
        StuntModeScoring*           GetStuntScorer(bool lbOnline)
        {
            if (lbOnline)
            {
                return &mOnlineStuntModeScoring;
            }
            return &mStuntModeScoring;
        }
        RoadRageModeScoring*        GetRoadRageScoring()       { return &mRoadRageModeScoring; } // :947
        const RoadRageModeScoring*  GetRoadRageScoring() const { return &mRoadRageModeScoring; } // :950

        bool IsBlueTeamEliminated() const;                                                    // :954 / 0x8231FEE8
        bool PrepareRoadRageScoring(s32 liTargetNumTakedowns, u16 luExtensionTime)            // :960, header-inline (PS3 h:2527)
        {
            return mRoadRageModeScoring.Prepare(liTargetNumTakedowns, luExtensionTime);
        }
        bool AreAllRemotePlayersDisconnected(EActiveRaceCarIndex leRaceCarIndex);             // :965
        s32  GetNumberOfNonDisconnectedPlayers();                                             // :969 / 0x8231FF80
        void SetCheckPointDistancesToFinishReady(bool lbReady) { mbCheckPointDistancesToFinishReady = lbReady; } // :974 (inline)
        void StoreCarIds(const ActiveRaceCarOutputInterface* lpOutput);                       // :979 / 0x8232B7C0

        // Header-inline (inlined into AwardNetworkRatings): the distance accumulator at CarScoreData
        // +0xDC, 0.0f when the car has no record. The assert is BrnScoringSystem.h:2562
        // (`li r5,0xA02` @0x8232E45C).
        f32  GetTotalDistanceDriven(EActiveRaceCarIndex leRaceCarIndex) const                 // :984
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2562);

            const CarData* lpCarData = GetCarData(leRaceCarIndex);
            if (lpCarData == NULL)
            {
                return 0.0f;
            }
            return lpCarData->GetScoreData()->GetDistanceAccumulator();
        }

        // Header-inline (inlined into AwardNetworkRatings): the has-finished byte at CarScoreData
        // +0x45, false when the car has no record. The assert is BrnScoringSystem.h:2584
        // (`li r5,0xA18` @0x8232E4A8).
        bool IsNetworkCarsDistanceDrivenValid(EActiveRaceCarIndex leRaceCarIndex) const       // :989
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2584);

            const CarData* lpCarData = GetCarData(leRaceCarIndex);
            if (lpCarData == NULL)
            {
                return false;
            }
            return lpCarData->GetScoreData()->GetHasFinished();
        }
        CgsSystem::Time GetTimeSpentInFirstPlace(EActiveRaceCarIndex leRaceCarIndex) const;   // :994 / 0x82326F28
        CgsSystem::Time GetTimeSpentInLastPlace(EActiveRaceCarIndex leRaceCarIndex) const;    // :999 / 0x82326FC0
        // :1003, header-inline (PS3 line table BrnScoringSystem.h:2713): UpdateGeneralStats folds it in (0x8232B9D4..0x8232B9F8).
        bool HaveCarsBeenSortedIntoRacePositions() const
        {
            return meLeadRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0 && meLastRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0;
        }
        CgsSystem::Time GetTimeSpentBoosting(EActiveRaceCarIndex leRaceCarIndex) const;       // :1008 / 0x82327058
        // Header-inline (inlined into AwardNetworkRatings): CarScoreData +0xF8, 0.0f when the car
        // has no record. The assert is BrnScoringSystem.h:2684 (`li r5,0xA7C` @0x8232E558).
        f32  GetLongestDrift(EActiveRaceCarIndex leRaceCarIndex) const                        // :1013
        {
            CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                       (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                       "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && "
                       "(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2684);

            const CarData* lpCarData = GetCarData(leRaceCarIndex);
            if (lpCarData == NULL)
            {
                return 0.0f;
            }
            return lpCarData->GetScoreData()->GetLongestDrift();
        }
        s32  GetMarkedManTakedowns(EActiveRaceCarIndex leRaceCarIndex) const;                 // :1018

        // ===== network round data (declare-only + trivial accessor) =====
        void SaveNetworkRoundData(BrnNetwork::NetworkPlayerID lID, CgsSystem::Time lTime,
                                  EActiveRaceCarIndex leRaceCarIndex,
                                  GameStateModuleIO::EGameModeType leGameMode);                         // :1025 / 0x8232BC78
        void ClearNetworkRoundData();                                                         // :1029

        f32  GetPlayerWrongWayTime() const            { return mfPlayerTimeHeadingTheWrongWay; } // :1037
        f32  GetPlayerStationaryTime() const          { return mfPlayerTimeStationary; }      // :1041
        f32  GetPlayerNoInputTime() const             { return mfPlayerTimeWithoutInput; }    // :1045
        void ResetPlayerNoInputTime()                 { mfPlayerTimeWithoutInput = 0.0f; }    // :1049
        void ResetPlayerStationaryTime()              { mfPlayerTimeStationary = 0.0f; }      // :1053

        // ===== per-car record lookup (the keystone surface the cluster-1 scorers call) =====
        // X360 0x8231DC18 (non-const) / 0x8231DCD0 (const). Returns &maCarData[slot] whose
        // meRaceCarIndex matches leActiveRaceCarIndex, else NULL. Declare-only (search loop body
        // lands in this TU); the signatures the online scorers depend on are PRESERVED.
        const CarData* GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex) const;            // :1057 / 0x8231DC18
        CarData*       GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex);                  // :1061 / 0x8231DCD0
        CarData*       GetCarData(BrnNetwork::NetworkPlayerID lID);                           // :1065
        const CarData* GetCarData(BrnNetwork::NetworkPlayerID lID) const;                     // :1069

        // ADDITIVE GROW (declare-only) for the BrnGameState::DeveloperChallengeManager TU.
        // OnTakedown's "took down every rival" sweep compares the taken-down count against the number
        // of cars in the scoring system minus one (X360 reads the car-count word at ss+20200). Body +
        // the real count member land with the ScoringSystem TU. FLAG: offset 20200, count semantics.
        s32 GetCarCount() const;

        // X360 0x82310E30 (non-const). Direct index by player scoring slot (no match search).
        CarData*       GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex);       // :1073 / 0x82310E30
        const CarData* GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex) const; // :1077

        // DWARF :1081, header-inline. The body is the scan of the eight per-player records for the one whose
        // stored active-race-car index matches (ARTIST's out-of-line copy in the GameState unity, 0x82363450,
        // called from GameStateModule::SendSetupPlayerCarEvent 0x8239AA14): each step is the enum's postfix
        // operator++ (BrnGameStateSharedEnums.h:155, `li r5,0x9b`), and a miss falls out of the loop to slot 0
        // (`li r3,0`, 0x823634B4) with no assert of its own. 0x8231DE38 is the network-id overload below.
        GameStateModuleIO::EPlayerScoringIndex GetPlayerScoringIndex(EActiveRaceCarIndex leRaceCarIndex) const   // :1081
        {
            for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
                 leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
            {
                if (maCarData[leScoreIndex].GetActiveRaceCarIndex() == leRaceCarIndex)
                {
                    return leScoreIndex;
                }
            }
            return GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
        }
        GameStateModuleIO::EPlayerScoringIndex GetPlayerScoringIndex(BrnNetwork::NetworkPlayerID lID) const;      // :1085
        bool IsPlayerInScoringSystem(GameStateModuleIO::EPlayerScoringIndex leIndex) const;   // :1089 / 0x8231DFC8
        bool IsNetworkPlayerInScoringSystem(BrnNetwork::NetworkPlayerID lID) const;           // :1093 / 0x8231E050

        s32  GetNumberOfNetworkPlayers() const;                                               // :1098 / 0x82311020
        s32  GetNumberOfNetworkPlayersStillConnected() const;                                 // :1101 / 0x823560B8
        bool AreAllRaceCarsSetup() const;                                                     // :1104 / 0x82311098
        // :1108, header-inline (PS3 BrnScoringSystem.h:3497..:3500); ARTIST expands it in SendModeStopMessages
        // (0x8234C408..0x8234C424).
        void LocalPlayerQuit(BrnNetwork::NetworkPlayerID lID)
        {
            CarData* lpCarData = GetCarData(lID);
            if (lpCarData != NULL)
            {
                lpCarData->SetRoundDisconnected(mOnlineGameResults.miNumberOfRoundsPlayed);
            }
        }

        // ===== medal / eliminator targets (declare-only -- substantial) =====
        void SetNextMedalTargetTime();                                                        // :1111
        void SetNextEliminatorTargetTime();                                                   // :1114
        void SetNextTargetTime();                                                             // :1117
        f32  GetCurrentLandmarkDistance();                                                    // :1120
        const CgsSystem::Time GetCurrentModeTimeTarget() const { return mEndTime - mStartTime; }   /* ARTIST 0x8236D050..0x8236D080 */                            // :1123
        const ECurrentMedalTargetTime GetCurrentMedalTarget()   { return meCurrentMedalTarget; }   // :1126 (inline)
        const ECurrentMedalTargetTime GetCurrentMedalAchieved() { return meCurrentMedalAchieved; } // :1129 (inline)

        EActiveRaceCarIndex GetNextTeamMember(EActiveRaceCarIndex leRaceCarIndex,
                                              GameStateModuleIO::EPlayerTeam leTeam) const;    // :1135 / 0x82320270

        // The embedded online stunt-run sub-scorer (X360 ss+0x4D44). Callers that need the team
        // standings reach it inline (e.g. OnlineStuntRunMode::ShouldFinish @0x8233A3F0 calls
        // GetWinnerTea on `a2+0x4D44`, and WriteDataToOutput calls GetTeamScore there). De-inlined to
        // this named address-of accessor over the embedded member, mirroring GetScoreData()'s pattern.
        const OnlineStuntRunModeScoring* GetOnlineStuntRunScorer() const { return &mOnlineStuntRunModeScoring; }
        // X360 addition, name ours: ARTIST expands it at 0x8234BD24..0x8234BD2C (FinishCurrentMode) from the ScoringSystem's address.
        s32 GetOnlineStuntRunWinnerTeam() { return mOnlineStuntRunModeScoring.GetWinnerTeam(this, muCarsInCurrentMode); }

        // ===== burnout-skillz tally (declare-only) =====
        void AddPlayerBurnoutSkillz(BrnNetwork::NetworkPlayerID lID, BrnNetwork::NetworkPlayerID lOtherID); // :1141 / 0x823561D0
        // by-active-race-car-index entry 0x8231E408: translates the index to a key (per-car table
        // @ scoring+0x5044, stride 0x158) then forwards to the inner by-key lookup at 0x82311110.
        BurnoutSkillzData* GetBurnoutSkillzData(EActiveRaceCarIndex leRaceCarIndex);          // :1146 / 0x8231E408
        BurnoutSkillzData* GetBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID);             // :1151
        void ClearAllBurnoutSkillzData();                                                     // :1155 / 0x82311198
        void ClearPlayersBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID);                  // :1160 / 0x82311210
        void SetBurnoutSkillzData(BrnNetwork::NetworkPlayerID lID, const BurnoutSkillzData* lpData); // :1166 / 0x82356138

        bool DidPlayerFinishOnlineEventFirst(EActiveRaceCarIndex leRaceCarIndex);             // :1171
        s32  GetOnlineFinishPosition(EActiveRaceCarIndex leRaceCarIndex);                     // :1176 / 0x823112A8
        // :1180, header-inline (no ARTIST copy).
        bool HasBeatenRoadRageTarget() { return GetRoadRageScoring()->HasBeatenRoadRageTarget(); }
        // :1183, header-inline (neither ScoringSystem nor StuntModeScoring has an ARTIST copy of the name; FinishCurrentMode
        // 0x8234BD4C and GetPlayersFinishPosition inline the stunt scorer's +0x10 >= +0x14 test).
        bool HasTargetScoreBeenExceeded() const { return mStuntModeScoring.HasTargetScoreBeenExceeded(); }
        void ResetOnlineCheckpointsVisited(EActiveRaceCarIndex leRaceCarIndex);               // :1188
        // :1192, header-inline: ARTIST holds no standalone copy and its StartGameMode (0x8234FF80..
        // 0x8234FFAC) loads this header's path with line 3561 for the assert, i.e. the body is
        // defined in the class: store the decremented allowance, then assert on the new value.
        void ReducePlayerDurability()
        {
            --miMaximumPlayerCrashedNumber;
            CGS_ASSERT_AT(miMaximumPlayerCrashedNumber > 0, "miMaximumPlayerCrashedNumber > 0",
                          CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3561);
        }

        // [!!] MOVED TO public 2026-08-26 (wave-B fix round) -- ACCESS ONLY, declaration text
        // unchanged. The DWARF's `private:` placement cannot be right for this build: the X360
        // ModeManager::SendModeStopMessages @0x8234BEC0 calls it directly from OUTSIDE the class --
        // `addi r3, r28, 0xDB0` (== &mScoringSystem) / `mr r4, r29` / `bl ScoringSystem::ClearData`
        // at 0x8234C6B0 -- and a cross-class caller cannot reach a private member (measured:
        // C2248 when the parked call site is un-parked). Keeping it private is what forces that
        // call to stay parked, and while it is parked every event's scores/timers/finish flags leak
        // into the next event.
        // [x] LINK FRONTIER CLOSED 2026-08-26 (stuntrace waveB CLOSURE round). The note that used
        // to stand here -- "ClearData(bool) has NO body anywhere in src/" -- is REFUTED: the body
        // is BrnScoringSystem_Lookup.cpp:474 `void ScoringSystem::ClearData(bool lbResetCarData)`,
        // a full reconstruction of 0x8232A4A8 (ClearModeTimer / ClearTimeLimit, the six sub-scorer
        // resets, the FLT_MAX distance seeds). Both halves are therefore in the tree, and
        // BrnModeManager_Start.cpp:828 calls it un-parked -- that call site's own banner records
        // what was at stake (every event's scores/timers/finish flags leaking into the next).
        void ClearData(bool lbFull);                                                          // :1197 / 0x8232A4A8

        // [stuntrace waveB fix round, 2026-08-26] DECLARE-ONLY. maRaceCarPositioningData[8] is
        // private with no accessor, and two console legs reach it from ModeManager:
        // StartGameMode's 8-iteration `*(this + 0x677C + 24*i) = 0` loop and
        // SetUpCheckPointsForGameMode's identical sweep at 0x82329188-0x823291A4 -- both are
        // "every car is back at no-checkpoint/no-finish-position". ss+0x59C0 stride 0x18 is already
        // pinned in the tree (BrnCarData.cpp:33, BrnScoringSystem_UpdateA.cpp:367), so 0x59CC is the
        // fourth dword. hazards H9 forbids reaching it by raw offset from ModeManager, which is why
        // both legs are parked without this pair.
        RaceCarPositioningData*       GetRaceCarPositioningData(::EActiveRaceCarIndex leActiveRaceCarIndex);
        const RaceCarPositioningData* GetRaceCarPositioningData(::EActiveRaceCarIndex leActiveRaceCarIndex) const;

    private:

        // ===== data members (DWARF declared order + types) =====
        CgsSystem::Time mStartTime;                  // :1199
        CgsSystem::Time mEndTime;                    // :1200
        CgsSystem::Time mTotalTime;                  // :1201
        CgsSystem::Time mTimeRemaining;              // :1202

        CrashModeScoring    mCrashModeScoring;       // :1206 (by value)
        StuntModeScoring    mStuntModeScoring;       // :1209 (by value)  X360 ss+0x350 (offline stunt scorer)
        // X360-only SECOND StuntModeScoring at ss+0x2620 -- the ONLINE-path stunt scorer (the PS3
        // DecFIGS DWARF omits it; X360 carries extra online-stunt machinery). Pinned by:
        //   * Construct (0x82337FE0) refreshes its vtable right after mStuntModeScoring@0x350 and
        //     before the online scorers (`addi r3, r31, 0x2620` at 0x823380E0);
        //   * HasStuntAttackModeEnded (0x82326708): online branch (a4!=0) uses `ss+0x2620`, offline
        //     branch uses `ss+0x350`;
        //   * WriteDataToOutput (0x8232AE98): selects `v20 = ss+0x2620` (online) vs `ss+0x350`
        //     (offline) and reads its stunt-display fields.
        // Embedded by value -- a big slice (sizeof StuntModeScoring == 0x2620-0x350 == 0x22D0 on X360),
        // but ScoringSystem reaches it by NAME only (no byte-exact sizeof asserted on the keystone).
        // [FX-GS 2026-09-23, crash-parity G10-D8] TYPED AS THE ONLINE CLASS. The X360 ScoringSystem ctor
        // @0x827E0998 stores the StuntModeScoringOnline vtable (off_820CF9EC, slot 0 =
        // StuntModeScoringOnline::Construct 0x8232D060) at ss+0x2620, and the object spans
        // ss+0x2620..ss+0x4B37 (the online members run to +0x2516) -- it was modelled as a base
        // StuntModeScoring, so UpdateTakedowns could not reach StuntModeScoringOnline::DealWithTakedown.
        StuntModeScoringOnline mOnlineStuntModeScoring; // X360 ss+0x2620 (online stunt scorer)
        RoadRageModeScoring mRoadRageModeScoring;    // :1212 (by value)
        s32  miMaximumPlayerCrashedNumber;           // :1213  X360 ss+0x4B58
        s32  miCurrentPlayerCrashedNumber;           // :1214  X360 ss+0x4B5C
        // [!!] ORDER CORRECTED 2026-08-26 (wave-B fix round). The DWARF declaration order put
        // mbPlayerTotalled first, which seats the bool at ss+0x4B60 and the array at 0x4B64..0x4B74.
        // The asm says the opposite, and it is not a judgement call -- the two claims are mutually
        // exclusive and both halves are attested:
        //   * mbPlayerTotalled is a BYTE at ss+0x4B70: `stb r30, 0x4B70(r31)` in
        //     ScoringSystem::Construct @0x823381BC and in OnModeStart @0x823382F8, `stb r29, 0x4B70`
        //     in OnRoadRagePlayerCrashed @0x823445AC, and it is read back as a byte by
        //     SurvivorMode::FillInGameModeSpecificResults @0x823163A8 (`lbz r11, 0x4B70(r4)`).
        //   * the medal scores are WORDS starting at ss+0x4B60: ModeManager::SetupGameMode
        //     @0x8234B158 writes the run in one go -- `stw r29, 0x4B60` / `stw r9, 0x4B64` /
        //     `stw r8, 0x4B68` @0x8234B5D0..0x8234B5D8.
        // The old order also happened to end at 0x4B74 (where mOnlineRaceModeScoring starts), so the
        // "the 28 bytes only close with this order" argument is NOT what settles it -- the byte
        // store at 0x4B70 and the word stores at 0x4B60/64/68 are.
        u32  mauiMedalScores[4];                     // :1216  X360 ss+0x4B60..0x4B6F
        bool mbPlayerTotalled;                       // :1215  X360 ss+0x4B70

        OnlineRaceModeScoring           mOnlineRaceModeScoring;        // :1219 (by value)  X360 ss+0x4B74
        OnlineRoadRageModeScoring       mOnlineRoadRageScoring;        // :1220 (by value)  X360 ss+0x4BF8
        OnlineBurningHomeRunModeScoring mOnlineBurningHomeRunScoring;  // :1221 (by value)  X360 ss+0x4CC0
        // X360-only FOURTH online sub-scorer at ss+0x4D44 (the PS3 DecFIGS DWARF omits it). Pinned by:
        //   * StartOnlineGameModeScoring (0x823126C8): the game-mode switch assigns
        //     mpCurrentOnlineModeScoring (ss+0x4DC8) to ss+0x4D44 for game-mode cases 12/14/17, the
        //     three online stunt-run modes (`addi r11, r3, 0x4D44; stw r11, 0x4DC8(r3)`);
        //   * WriteDataToOutput (0x8232AE98): calls OnlineStuntRunModeScoring::GetTeamScore on
        //     `ss+0x4D44` (`addi r3, r31, 0x4D44; bl ...OnlineStuntRunModeScoring__GetTeamScore`).
        // It is the LAST online scorer (next member mpCurrentOnlineModeScoring is at 0x4DC8). Embedded
        // by value -- it derives from BaseOnlineModeScoring and (like its siblings) adds no own data.
        OnlineStuntRunModeScoring       mOnlineStuntRunModeScoring;    // X360 ss+0x4D44 (online stunt-run scorer)

        BaseOnlineModeScoring* mpCurrentOnlineModeScoring;            // :1224  X360 ss+0x4DC8

        // X360 ScoringSystem +0x4DD0. The per-event online results aggregate the keystone
        // layout previously omitted -- restored as a by-value member so SaveNetworkRoundData /
        // ClearData / WriteDataToOutput can reach it by name (the full type is in BrnGameActions.h,
        // its own DWARF home; semantic-parity placement, not byte-exact -- accessed by name only).
        GameStateModuleIO::OnlineGameResults mOnlineGameResults;

        u32  muTotalLaps;                            // :1230
        u32  muNumCarsFinishedRace;                  // :1231
        s32  miTotalCheckpoints;                     // :1232
        s32  miTotalOnlineLandmarks;                 // :1233
        // NOTE: muCarsInCurrentMode IS the X360 ss+0x4EE8 member -- it is NOT a separate player
        // active-race-car-index field. Layout-anchored backward from the tail bools:
        //   ss+0x4EF8 mbNewLeader, +0x4EF9 mbNewLastPlace, +0x4EFA mbACarHasFinishedTheRace
        //   (ClearData 0x8232A4A8 stb's); +0x4EF0 meLeadRaceCarIndex (GetLead 0x82310DA0),
        //   +0x4EF4 meLastRaceCarIndex (GetLast 0x82356028); so +0x4EEC = muActualNumberOfCars...
        //   and +0x4EE8 = muCarsInCurrentMode. UpdateNumberOfCarsInMode (0x8231F3F0) STORES the
        //   active-car COUNT here (assert "Too many global race cars ... in the current mode", <=8);
        //   WriteDataToOutput (0x8232AE98) reads ss+0x4EE8 and passes it as the online Update
        //   virtual's `liNumberOfCars` 2nd arg -- a car count, not a player index. (The work-item
        //   instruction to add a NEW mePlayerActiveRaceCarIndex@0x4EE8 was a misread of this slot.)
        u32  muCarsInCurrentMode;                    // :1234  X360 ss+0x4EE8 (active-car count)
        u32  muActualNumberOfCarsInCurrentMode;      // :1235  X360 ss+0x4EEC
        EActiveRaceCarIndex meLeadRaceCarIndex;      // :1236  X360 ss+0x4EF0
        EActiveRaceCarIndex meLastRaceCarIndex;      // :1237  X360 ss+0x4EF4
        bool mbNewLeader;                            // :1238
        bool mbNewLastPlace;                         // :1239
        bool mbACarHasFinishedTheRace;               // :1240

        CarData                maCarData[8];                 // :1243 (by value)
        RaceCarPositioningData maRaceCarPositioningData[8];  // :1244
        BrnNetwork::NetworkPlayerID maBurnoutSkillzPlayerIDs[8]; // :1245
        BurnoutSkillzData      maBurnoutSkillzData[8];       // :1246 (by value)

        f32  mafCheckpointSeparations[16];           // :1248
        f32  mafCheckpointDistancesToFinish[16];     // :1249
        bool mbCheckPointDistancesToFinishReady;     // :1250

        f32  mfTotalRaceDistance;                    // :1252

        f32  mfPlayerDistanceToFinishLastFrame;      // :1255
        f32  mfPlayerTimeHeadingTheWrongWay;         // :1256
        f32  mfPlayerTimeStationary;                 // :1257
        f32  mfPlayerTimeWithoutInput;               // :1258

        f32  mafMedalTimes[4];                       // X360 +0x5CF8
        ECurrentMedalTargetTime meCurrentMedalTarget;   // +0x5D08
        ECurrentMedalTargetTime meCurrentMedalAchieved; // +0x5D0C
        bool mbMedalMode;                            // +0x5D10

        EActiveRaceCarIndex mLastCarRaceCarIndex;
        f32  mfEliminatorTimeStep;
        u32  muCarsThatHaventBeenEliminated;
        bool mbEliminationMode;                      // +0x5D20
        bool mbPlayerElimated;                       // +0x5D21
        bool mbEliminationRequired;                  // +0x5D22

        CgsContainers::Array<EActiveRaceCarIndex, 7u> maEliminatedActiveRaceCarIndexs; // :1275

        s32  miUpdateRacePositionsPM;                // :1279
    };

    // ---- the per-car race query group: header-inline ----------------------------------------
    // ARTIST's FireAssert file for these ten is this header (string 0x82022420) at lines 1968, 2027, 2048,
    // 2070, 2130, 2179, 2202, 2314, 2335 and 2387, and DWARF's per-file dumps hold no body for any of them:
    // each is defined inline in the header. ARTIST keeps out-of-line copies (GetCarRacePosition 0x82326980,
    // GetRaceCarNumCompletedLaps 0x82326900, GetRaceCarDistanceToFinish 0x82326A90, ...) and expands the rest
    // at the callers (HUDMessageLogic::GenerateOnlineLeaderMilestoneMessage 0x82395548 loads the 2027 assert
    // inline, then GetCarData twice). Each reads the per-car record GetCarData() returns, or a default.
    inline u32 ScoringSystem::GetRaceCarNumCompletedLaps(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1968);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0;
        }
        return static_cast<u32>(lpCarData->GetScoreData()->GetCompletedLaps());
    }

    inline u32 ScoringSystem::GetCarRacePosition(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2027);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return static_cast<u32>(E_ACTIVE_RACE_CAR_INDEX_COUNT);
        }
        return static_cast<u32>(lpCarData->GetScoreData()->GetRacePosition());
    }

    inline s32 ScoringSystem::GetCarRaceFinishPosition(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2048);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return static_cast<s32>(E_ACTIVE_RACE_CAR_INDEX_COUNT);
        }
        return lpCarData->GetScoreData()->GetFinishPosition();
    }

    inline f32 ScoringSystem::GetRaceCarDistanceToFinish(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2070);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0.0f;
        }
        return lpCarData->GetScoreData()->GetDistanceToFinishLive();
    }

    // DWARF BrnScoringSystem.h:645 / :603. Only the mode debug component's dropped online helpers read them, so no ARTIST copy or
    // assert line exists. The counter ARTIST has in that role is the cumulative checkpoint count.
    inline f32 ScoringSystem::GetRaceCarDistanceToPlayer(EActiveRaceCarIndex leRaceCarIndex) const
    {
        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0.0f;
        }
        return lpCarData->GetScoreData()->GetDistanceToPlayer();
    }

    inline s32 ScoringSystem::GetOnlineLandmarksVisited(EActiveRaceCarIndex leRaceCarIndex)
    {
        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0;
        }
        return lpCarData->GetScoreData()->GetCumulativeCheckpoints();
    }

    inline f32 ScoringSystem::GetRaceCarDistanceToFinishAtRoundEnd(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT((leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2130);

        // ARTIST 0x82326B6C / 0x82326B8C calls GetCarData twice: once for the test, once for the read.
        if (GetCarData(leActiveRaceCarIndex) == NULL)
        {
            return 0.0f;
        }
        return GetCarData(leActiveRaceCarIndex)->GetScoreData()->GetDistanceToFinish();
    }

    inline EActiveRaceCarIndex ScoringSystem::GetRaceCarEliminatorIndex(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2179);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return E_ACTIVE_RACE_CAR_INDEX_INVALID;
        }
        return lpCarData->GetScoreData()->GetEliminatorRaceCarIndex();
    }

    inline s32 ScoringSystem::GetNumberOfEliminations(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2202);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0;
        }
        return lpCarData->GetScoreData()->GetNumEliminations();
    }

    inline CgsSystem::Time ScoringSystem::GetFinishTime(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
                          (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2314);

        const CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
        if (lpCarData == NULL)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCarData->GetScoreData()->GetFinishTime();
    }

    inline const s32 ScoringSystem::GetNumberOfTakedowns(EActiveRaceCarIndex leActiveRaceCarIndex) const
    {
        CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) &&
                          (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>=E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2335);

        const CarData* lpCarData = GetCarData(leActiveRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0;
        }
        return lpCarData->GetScoreData()->GetTakedowns();
    }

    inline const s32 ScoringSystem::GetNumberOfTakedownsAgainst(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                          (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                      "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2387);

        const CarData* lpCarData = GetCarData(leRaceCarIndex);
        if (lpCarData == NULL)
        {
            return 0;
        }
        return lpCarData->GetScoreData()->GetTakedownsAgainst();
    }

    // Header-inline (PS3 line table h:1600..1604 and h:1620..1627, expanded in GameStateDebugComponent::RenderHUD).
    // X360 0x82310A80. Remaining time until the deadline (mEndTime - lTime); also caches the result
    // in mTimeRemaining and returns it by value.
    inline const CgsSystem::Time ScoringSystem::GetModeTimeRemaining(const CgsSystem::Time& lTime)
    {
        CGS_ASSERT_AT(IsTimeLimitActive(), "IsTimeLimitActive()", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1600);

        mTimeRemaining = mEndTime - lTime;
        return mTimeRemaining;
    }

    // X360 0x82310B20. True once the mode deadline has passed. The X360 body offsets lTime back by
    // 0.99s before measuring the remaining time, then reports expired when the remaining time has
    // fallen to zero or below. Returns false outright when no time limit is active.
    inline bool ScoringSystem::HasModeTimeExpired(const CgsSystem::Time& lTime)
    {
        // DWARF's one local, `Time lCurrentTimePlusASecond` (BrnScoringSystem.h:1620), is declared first: ARTIST stores its default
        // value before the IsTimeLimitActive test (0x82310B38..0x82310B54) and builds the zero as a temporary through the
        // out-of-line Time(float) (0x82310BC0), before the GetModeTimeRemaining call.
        CgsSystem::Time lCurrentTimePlusASecond;
        if (!IsTimeLimitActive())
        {
            return false;
        }

        lCurrentTimePlusASecond.SetFloatVal(lTime.GetFloatVal() - 0.99f);
        return GetModeTimeRemaining(lCurrentTimePlusASecond) <= CgsSystem::Time(0.0f);
    }
}

#ifndef CGS_ARTIST_BURNOUTCONSTANTS_H_FILE
#define CGS_ARTIST_BURNOUTCONSTANTS_H_FILE "..\\..\\..\\GameSource\\BurnoutConstants.h"   // the header-inline accessors' assert path
#endif

namespace BrnGameState {
    // ------------------------------------------------------------------------
    // CarData::GetRoadRulesScores  (X360 0x8231E0D0)
    // ------------------------------------------------------------------------
    // Copy this car's recorded high-score entry for one challenge OUT into lpEntry.
    // Three leading guards (lpEntry non-NULL; lChallenge in [0, KI_MAX_CHALLENGES);
    // the indexed table slot non-NULL), then ChallengeHighScoreEntry::Copy from the
    // table slot into the caller's entry. The 0x40 bound is KI_MAX_CHALLENGES (== 64);
    // the slot address mpaOnlineGameRoadRuleHighScores[lChallenge] is the X360
    // `*(a1+332) + 56*a2`.
    inline void CarData::GetRoadRulesScores(BrnNetwork::Road::ChallengeIndex lChallenge,
                                     BrnStreetData::ChallengeHighScoreEntry* lpEntry) const
    {
        CGS_ASSERT_AT(lpEntry,
            "lpEntry", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3140 /* ARTIST 0x8231E100 */);
        CGS_ASSERT_AT(lChallenge < 0x40 && lChallenge >= 0,
            "lChallengeIndex < BrnGameState::KI_MAX_CHALLENGES && lChallengeIndex >= 0",
                CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3141 /* ARTIST 0x8231E12C */);


        BrnStreetData::ChallengeHighScoreEntry* lpChallenge =
            &mpaOnlineGameRoadRuleHighScores[lChallenge];
        CGS_ASSERT_AT(lpChallenge,
            "lpChallenge", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3147 /* ARTIST 0x8231E15C */);

        lpEntry->Copy(lpChallenge);
    }

    // ------------------------------------------------------------------------
    // CarData::SetRoadRulesScores  (X360 0x8231E188)
    // ------------------------------------------------------------------------
    // Copy lpEntry INTO this car's table slot for one challenge. Two leading guards
    // (lpEntry non-NULL; lChallenge in [0, KI_MAX_CHALLENGES)), then
    // ChallengeHighScoreEntry::Copy from lpEntry into the indexed table slot
    // (X360 `Copy(*(a1+332) + 56*a2, a3)` == slot.Copy(lpEntry)).
    inline void CarData::SetRoadRulesScores(BrnNetwork::Road::ChallengeIndex lChallenge,
                                     BrnStreetData::ChallengeHighScoreEntry* lpEntry)
    {
        CGS_ASSERT_AT(lpEntry,
            "lpEntry", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3157 /* ARTIST 0x8231E1B8 */);
        CGS_ASSERT_AT(lChallenge < 0x40 && lChallenge >= 0,
            "lChallengeIndex < BrnGameState::KI_MAX_CHALLENGES && lChallengeIndex >= 0",
                CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3158 /* ARTIST 0x8231E1E4 */);


        mpaOnlineGameRoadRuleHighScores[lChallenge].Copy(lpEntry);
    }

    // ------------------------------------------------------------------------
    // X360 0x82310C30. Store the per-checkpoint *separation* distance for the
    // checkpoint counted back from the finish line. The X360 fires two asserts: a
    // value-validity check (fcmpu f31,f31 -- a NaN self-compare) and the index bound
    // (luCheckpoint < KI_MAX_LANDMARKS_IN_MODE == 16).
    // ------------------------------------------------------------------------
    inline void ScoringSystem::SetCheckpointDistances(u32 luCheckpoint, f32 lfDistance)
    {
        // DWARF (BrnGameStateScoringAndModesUnity) lists rw::math::fpu::IsValid(float) here; ARTIST
        // materialises its bool (li 1 ; fcmpu f31,f31 ; bne ; li 0 ; clrlwi, 0x82310C4C).
        CGS_ASSERT_AT(rw::math::fpu::IsValid(lfDistance),
                   "RwMathFPU::IsValid( lfDistanceToFinish )", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1793);
        CGS_ASSERT_AT(luCheckpoint < static_cast<u32>(GameStateModuleIO::KI_MAX_LANDMARKS_IN_MODE),
                   "( luCheckpointIndexFromFinish >= 0 ) && ( luCheckpointIndexFromFinish < (uint32_t)KI_MAX_LANDMARKS_IN_MODE )", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1794);

        mafCheckpointSeparations[luCheckpoint] = lfDistance;
    }

    // ------------------------------------------------------------------------
    // X360 0x82310CC8. Read back the precomputed distance-to-finish for a checkpoint.
    // Asserts the index bound and that the distances have been processed
    // (mbCheckPointDistancesToFinishReady) before the table is read.
    // ------------------------------------------------------------------------
    inline f32 ScoringSystem::GetCheckpointDistanceToFinish(u32 luCheckpoint) const
    {
        CGS_ASSERT_AT(luCheckpoint < static_cast<u32>(GameStateModuleIO::KI_MAX_LANDMARKS_IN_MODE),
                   "luCheckpointIndex < (uint32_t)KI_MAX_LANDMARKS_IN_MODE", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1821);
        // ARTIST 0x82310D14: the second failure streams its message (line 1822) instead of the condition text.
        CGS_ASSERT_STREAM_AT(mbCheckPointDistancesToFinishReady,
                   "Distance to finish not ready", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1822);

        return mafCheckpointDistancesToFinish[luCheckpoint];
    }

    // ------------------------------------------------------------------------
    // X360 0x82326E50. Hook fired when a race car triggers a checkpoint landmark inside an
    // event. Bumps the car's per-event checkpoint counter, then -- only in Eliminator mode --
    // flags that an elimination is now required if the car that reached this checkpoint is the
    // last-placed car (its live race position is the back of the field, count - 1).
    // ------------------------------------------------------------------------
    inline void ScoringSystem::RaceCarHasReachedCheckPointWithinEvent(EActiveRaceCarIndex leRaceCarIndex,
                                                               GameStateModuleIO::EGameModeType leGameMode)
    {
        CarData* lpCarData = GetCarData(leRaceCarIndex);
        // ARTIST 0x82326E70: the failure streams "No car data" (BrnScoringSystem.h line 2536) and the body runs
        // on into the counter bump, with no early return.
        CGS_ASSERT_STREAM_AT(lpCarData != 0, "No car data", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2536);

        lpCarData->IncrementCheckpointCount();

        if (leGameMode == GameStateModuleIO::E_MODE_ELIMINATOR)
        {
            const u32 luRacePosition = static_cast<u32>(lpCarData->GetScoreData()->GetRacePosition());
            if (luRacePosition == muActualNumberOfCarsInCurrentMode - 1)
            {
                mbEliminationRequired = true;
            }
        }
    }

// X360 0x82310FB0. Bind a scoring slot to its active-race-car index. Asserts the slot is either
// unbound (INVALID) or already bound to the same race car, then stores the index.
inline void ScoringSystem::SetPlayerRaceCarIndex(GameStateModuleIO::EPlayerScoringIndex leScoringIndex,
                                          EActiveRaceCarIndex leRaceCarIndex)
{
    // ARTIST indexes maCarData directly (0x82310FC4 mulli 0x158), as the assert text spells it;
    // the body is built from BrnScoringSystem.h (FireAssert 0x82310FFC, line 3278).
    CGS_ASSERT_AT((maCarData[leScoringIndex].GetActiveRaceCarIndex() == E_ACTIVE_RACE_CAR_INDEX_INVALID) ||
                      (maCarData[leScoringIndex].GetActiveRaceCarIndex() == leRaceCarIndex),
                  "(maCarData[ lePlayerIndex ].GetActiveRaceCarIndex() == E_ACTIVE_RACE_CAR_INDEX_INVALID) || "
                  "(maCarData[ lePlayerIndex ].GetActiveRaceCarIndex() == leActiveRaceCarIndex)",
                  CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3278);

    maCarData[leScoringIndex].SetActiveRaceCarIndex(leRaceCarIndex);
}

// X360 0x8231DCD0 (mutable). Linear search over maCarData[] for the slot whose stored
// active-race-car index matches leActiveRaceCarIndex; NULL if none. The X360 bound assert
// is the combined "(>= 0) && (< COUNT)" form on the unsigned argument.
inline CarData* ScoringSystem::GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex)
{
    CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                  "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                  CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2813);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetActiveRaceCarIndex() == leActiveRaceCarIndex)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x8231DC18 (const).
inline const CarData* ScoringSystem::GetCarData(EActiveRaceCarIndex leActiveRaceCarIndex) const
{
    CGS_ASSERT_AT((leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                  "(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)",
                  CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2793);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetActiveRaceCarIndex() == leActiveRaceCarIndex)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x8231DD88 (non-const, by network id). Linear search for the slot whose stored network
// player id matches lID; NULL if none.
inline CarData* ScoringSystem::GetCarData(BrnNetwork::NetworkPlayerID lID)
{
    CGS_ASSERT_AT(lID != CgsNetwork::K_INVALID_PLAYER_ID,
                  "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2832);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetNetworkPlayerID() == lID)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x823633A0 (const twin, by network id).
inline const CarData* ScoringSystem::GetCarData(BrnNetwork::NetworkPlayerID lID) const
{
    CGS_ASSERT_AT(lID != CgsNetwork::K_INVALID_PLAYER_ID,
                  "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2851);

    for (GameStateModuleIO::EPlayerScoringIndex leSlot = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leSlot < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leSlot++)
    {
        if (maCarData[leSlot].GetNetworkPlayerID() == lID)
        {
            return &maCarData[leSlot];
        }
    }
    return NULL;
}

// X360 0x82310E30 (non-const). Direct index by player scoring slot -- no match search.
inline CarData* ScoringSystem::GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex)
{
    // ARTIST 0x82310E44: the range test fails into a streamed message ("lePlayerScoringIndex=" then the index,
    // BrnScoringSystem.h line 2869), not the condition text.
    CGS_ASSERT_STREAM_AT((leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                         "lePlayerScoringIndex=" << leIndex, CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2869);
    return &maCarData[leIndex];
}

// X360 0x82310EF0 (const twin; ARTIST export is unnamed). Same body as the non-const copy with its own streamed
// assert line (BrnScoringSystem.h line 2878, li r5,0xb3e at 0x82310F84).
inline const CarData* ScoringSystem::GetCarDataFromPlayerScoringIndex(GameStateModuleIO::EPlayerScoringIndex leIndex) const
{
    CGS_ASSERT_STREAM_AT((leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0) && (leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT),
                         "lePlayerScoringIndex=" << leIndex, CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2878);
    return &maCarData[leIndex];
}

// X360 0x8231DE38 (network-id form). Player scoring slot whose stored network player id matches
// lID; fires the "not found in scoring system" assert and returns slot 0 if absent.
inline GameStateModuleIO::EPlayerScoringIndex ScoringSystem::GetPlayerScoringIndex(BrnNetwork::NetworkPlayerID lNetworkPlayerID) const
{
    CGS_ASSERT_AT(lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2906);

    for (GameStateModuleIO::EPlayerScoringIndex leIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leIndex++)
    {
        if (maCarData[leIndex].GetNetworkPlayerID() == lNetworkPlayerID)
        {
            return leIndex;
        }
    }

    CGS_FAIL_STREAM_AT("NetworkPlayerID " << lNetworkPlayerID << " not found in scoring system", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2916);
    return GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
}

// X360 0x8231DFC8. A scoring slot is "in the system" when its stored race-car index is not the
// COUNT sentinel.
inline bool ScoringSystem::IsPlayerInScoringSystem(GameStateModuleIO::EPlayerScoringIndex leIndex) const
{
    CGS_ASSERT_AT(leIndex >= GameStateModuleIO::E_PLAYER_SCORING_INDEX_0,
        "lePlayerScoringIndex >= GsmIO::E_PLAYER_SCORING_INDEX_0", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2924 /* ARTIST 0x8231DFF4 */);

    CGS_ASSERT_AT(leIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT,
        "lePlayerScoringIndex < GsmIO::E_PLAYER_SCORING_INDEX_COUNT", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2925 /* ARTIST 0x8231E018 */);


    return maCarData[leIndex].GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_COUNT;
}

// X360 0x823561D0. Register lID in the skillz tally: if already present, just clear its data;
// otherwise claim the first free (-1) parallel slot, record the id, and clear the data.
inline void ScoringSystem::AddPlayerBurnoutSkillz(BrnNetwork::NetworkPlayerID lID, BrnNetwork::NetworkPlayerID lOtherID)
{
    BurnoutSkillzData* lpData = GetBurnoutSkillzData(lID);
    if (lpData == NULL)
    {
        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maBurnoutSkillzPlayerIDs[leScoreIndex] == CgsNetwork::K_INVALID_PLAYER_ID)
            {
                maBurnoutSkillzPlayerIDs[leScoreIndex] = lID;
                maBurnoutSkillzData[leScoreIndex].Clear();

                // The message-filter-gated log line the console prints once the slot is claimed (0x82356304).
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    *CgsDev::Log::gpDebugPrint << "TOBY: Player added to burnout skillz. Player id:" << lID;
                }
                return;
            }
        }

        CGS_FAIL_STREAM_AT("Could not find room in burnout skillz for player id:" << lID, CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3511);
    }
    else
    {
        // ARTIST 0x82356384: both failures stream their id (BrnScoringSystem.h lines 3516 / 3511).
        CGS_ASSERT_STREAM_AT(lID == lOtherID, "WARNING: Player already in burnout skillz for player id:" << lID, CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3516);
        lpData->Clear();
    }
}

// X360 0x823112A8. Forward to the current online-mode scorer's per-car finishing position.
inline s32 ScoringSystem::GetOnlineFinishPosition(EActiveRaceCarIndex leRaceCarIndex)
{
    CGS_ASSERT_AT(mpCurrentOnlineModeScoring != NULL,
        "mpCurrentOnlineModeScoring", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3526 /* ARTIST 0x823112D8 */);

    CGS_ASSERT_AT(leRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
        "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3527 /* ARTIST 0x823112FC */);

    CGS_ASSERT_AT(leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
        "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3528 /* ARTIST 0x82311320 */);


    return mpCurrentOnlineModeScoring->GetPlayerPosition(leRaceCarIndex);
}

    // ------------------------------------------------------------------------
    // SetPlayerDisconnected -- X360 0x8231D950
    // Find the car holding this network player id and mark its per-car score
    // record disconnected. A miss leaves all records untouched (the X360 search
    // simply falls out of the loop).
    // ------------------------------------------------------------------------
    inline void ScoringSystem::SetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID)
    {
        CGS_ASSERT_AT(lID != -1, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1872);

        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maCarData[leScoreIndex].GetNetworkPlayerID() == lID)
            {
                maCarData[leScoreIndex].GetScoreData()->SetDisconnected(true);
                break;
            }
        }
    }

    // ------------------------------------------------------------------------
    // GetPlayerDisconnected -- X360 0x8231DA00
    // Look the car up by network player id and report its disconnected flag.
    // (The X360 body fires an assert and returns true when the id is not found;
    // the lookup-failure path is reproduced as that same `true` fallback.)
    // ------------------------------------------------------------------------
    inline bool ScoringSystem::GetPlayerDisconnected(BrnNetwork::NetworkPlayerID lID) const
    {
        CGS_ASSERT_AT(lID != -1, "lNetworkPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1927);

        for (GameStateModuleIO::EPlayerScoringIndex leScoreIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
             leScoreIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leScoreIndex++)
        {
            if (maCarData[leScoreIndex].GetNetworkPlayerID() == lID)
            {
                return maCarData[leScoreIndex].GetScoreData()->GetDisconnected();
            }
        }

        CGS_FAIL_STREAM_AT("In " << __FUNCTION__ << " could not find network id " << lID, CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1936);
        return true;
    }

    // ------------------------------------------------------------------------
    // SetPlayerEliminated -- X360 0x823267A0
    // Record that car leRaceCarIndex was eliminated by car leEliminator. On the
    // eliminated car's score record: stamp the eliminator's race-car index (+0x60),
    // raise the eliminated flag (+0xD9), and capture the live distance-to-finish
    // (+0x18) into the frozen distance-to-finish (+0x48). On the eliminator's record,
    // bump its elimination tally (+0x64). A missing slot is left untouched (the X360
    // null-checks each GetCarData result independently).
    // ------------------------------------------------------------------------
    inline void ScoringSystem::SetPlayerEliminated(EActiveRaceCarIndex leRaceCarIndex, EActiveRaceCarIndex leEliminator)
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1838);
        CGS_ASSERT_AT((leEliminator > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leEliminator < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leEliminatorIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leEliminatorIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1839);

        CarData* lpEliminatedCar = GetCarData(leRaceCarIndex);
        if (lpEliminatedCar)
        {
            GameStateModuleIO::CarScoreData* lpScore = lpEliminatedCar->GetScoreData();
            lpScore->SetEliminatorRaceCarIndex(leEliminator);
            lpScore->SetEliminated(true);
            // ARTIST 0x82326844 reads the live distance through a second GetCarData call.
            lpScore->SetDistanceToFinish(GetCarData(leRaceCarIndex)->GetScoreData()->GetDistanceToFinishLive());
        }

        CarData* lpEliminatorCar = GetCarData(leEliminator);
        if (lpEliminatorCar)
        {
            GameStateModuleIO::CarScoreData* lpEliminatorScore = lpEliminatorCar->GetScoreData();
            lpEliminatorScore->SetNumEliminations(lpEliminatorScore->GetNumEliminations() + 1);
        }
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentInFirstPlace -- X360 0x82326F28
    // The car's accumulated time-in-first-place (CarScoreData +0xE0), or a zeroed
    // Time when the car has no record.
    // ------------------------------------------------------------------------
    inline CgsSystem::Time ScoringSystem::GetTimeSpentInFirstPlace(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2606);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeInFirstPlace();
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentInLastPlace -- X360 0x82326FC0
    // The car's accumulated time-in-last-place (CarScoreData +0xE8), or a zeroed
    // Time when the car has no record.
    // ------------------------------------------------------------------------
    inline CgsSystem::Time ScoringSystem::GetTimeSpentInLastPlace(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2628);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeInLastPlace();
    }

    // ------------------------------------------------------------------------
    // GetTimeSpentBoosting -- X360 0x82327058
    // The car's accumulated time-boosting (CarScoreData +0xF0), or a zeroed Time
    // when the car has no record.
    // ------------------------------------------------------------------------
    inline CgsSystem::Time ScoringSystem::GetTimeSpentBoosting(EActiveRaceCarIndex leRaceCarIndex) const
    {
        CGS_ASSERT_AT((leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID) &&
                   (leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT),
                   "(leActiveRaceCarIndex>E_ACTIVE_RACE_CAR_INDEX_INVALID) && (leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT)", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 2662);

        const CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar == NULL)   // the missing record first (ARTIST `bne` past it)
        {
            return CgsSystem::Time(0.0f);
        }
        return lpCar->GetScoreData()->GetTimeBoosting();
    }

    // ------------------------------------------------------------------------
    // GetTeamStuntScore -- X360 0x82320650
    // Sum the per-car online stunt score (CarScoreData +0xD4) over every car slot
    // whose CarData team matches liTeam. liTeam is a raw team INDEX (free-for-all
    // stunt-run, so it ranges over the per-player team slots, not the 3-value
    // EPlayerTeam enum); cars on other teams simply contribute nothing. Walks all
    // E_ACTIVE_RACE_CAR_INDEX_COUNT (8) slots, null-checking each lookup.
    // ------------------------------------------------------------------------
    inline s32 ScoringSystem::GetTeamStuntScore(s32 liTeam) const
    {
        s32 liTeamScore = 0;

        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar && static_cast<s32>(lpCar->GetTeam()) == liTeam)
            {
                liTeamScore += lpCar->GetScoreData()->GetOnlineStuntScore();
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_BURNOUTCONSTANTS_H_FILE, 39 /* ARTIST 0x823206B4 */);

        }

        return liTeamScore;
    }

    // ------------------------------------------------------------------------
    // GetTeamPlayerCount -- X360 0x823203D8
    // Count the car slots whose CarData team matches liTeam. liTeam is a raw team
    // INDEX (free-for-all stunt-run; matches the GetTeamStuntScore convention), so
    // the per-car GetTeam() is compared as a plain s32. Walks all
    // E_ACTIVE_RACE_CAR_INDEX_COUNT (8) slots, null-checking each lookup.
    // ------------------------------------------------------------------------
    inline s32 ScoringSystem::GetTeamPlayerCount(s32 liTeam) const
    {
        s32 liCount = 0;

        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar && static_cast<s32>(lpCar->GetTeam()) == liTeam)
            {
                ++liCount;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_BURNOUTCONSTANTS_H_FILE, 39 /* ARTIST 0x82320438 */);

        }

        return liCount;
    }

    // ------------------------------------------------------------------------
    // IsTeamEliminated -- X360 0x823205B8
    // A team is "eliminated" when NO car slot on it is still playing: i.e. there is
    // no slot whose team matches liTeam and whose per-car eliminated flag
    // (CarScoreData +0xD9) is clear. Returns true when every team member has been
    // eliminated (or the team has no members). liTeam is a raw team INDEX.
    // ------------------------------------------------------------------------
    inline bool ScoringSystem::IsTeamEliminated(s32 liTeam) const
    {
        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar &&
                static_cast<s32>(lpCar->GetTeam()) == liTeam &&
                !lpCar->GetScoreData()->GetEliminated())
            {
                return false;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_BURNOUTCONSTANTS_H_FILE, 39 /* ARTIST 0x8232061C */);

        }

        return true;
    }

    // ------------------------------------------------------------------------
    // AreAllOtherTeamsEliminated -- X360 0x82320770
    // True when every car NOT on liTeam has been eliminated: there is no slot whose
    // team differs from liTeam and whose per-car eliminated flag (CarScoreData
    // +0xD9) is clear. liTeam is a raw team INDEX.
    // ------------------------------------------------------------------------
    inline bool ScoringSystem::AreAllOtherTeamsEliminated(s32 liTeam) const
    {
        for (s32 liSlot = 0; liSlot < E_ACTIVE_RACE_CAR_INDEX_COUNT; ++liSlot)
        {
            const CarData* lpCar = GetCarData(static_cast<EActiveRaceCarIndex>(liSlot));
            if (lpCar &&
                static_cast<s32>(lpCar->GetTeam()) != liTeam &&
                !lpCar->GetScoreData()->GetEliminated())
            {
                return false;
            }

            CGS_ASSERT_AT(liSlot + 1 <= E_ACTIVE_RACE_CAR_INDEX_COUNT,
                "leEnumIndex <= E_ACTIVE_RACE_CAR_INDEX_COUNT",
                    CGS_ARTIST_BURNOUTCONSTANTS_H_FILE, 39 /* ARTIST 0x823207D4 */);

        }

        return true;
    }

// X360 0x82310838. Set a plain time limit: deadline = start + lfSeconds. Clears medal mode
// and elimination mode and resets the medal targets to NONE (a plain time limit is neither a
// medal run nor an eliminator round).
inline void ScoringSystem::SetTimeLimitSeconds(f32 lfSeconds)
{
    CGS_ASSERT_AT(IsTimerActive(),
        "IsTimerActive()", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1406 /* ARTIST 0x82310868 */);

    mbMedalMode            = false;
    mbEliminationMode      = false;
    meCurrentMedalTarget   = E_CURRENT_MEDAL_TARGET_TIME_NONE;
    meCurrentMedalAchieved = E_CURRENT_MEDAL_TARGET_TIME_NONE;

    mEndTime = mStartTime + CgsSystem::Time(lfSeconds);
}

// X360 0x823108E0. Configure a medal-mode timer: store the gold/silver/bronze targets (plus a
// bronze+10s outer bound), reset the medal target/achieved trackers to the start (gold) bucket,
// clear elimination mode, and set the deadline to start + gold.
inline void ScoringSystem::SetMedalModeTimer(f32 lfGold, f32 lfSilver, f32 lfBronze)
{
    CGS_ASSERT_AT(IsTimerActive(),
        "IsTimerActive()", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1428 /* ARTIST 0x8231092C */);
    CGS_ASSERT_AT(lfGold > 0.0f,
        "lfGoldTimeLimitSeconds > 0.0f", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1430 /* ARTIST 0x82310958 */);


    mafMedalTimes[0] = lfGold;
    mafMedalTimes[1] = lfSilver;
    mafMedalTimes[2] = lfBronze;
    mafMedalTimes[3] = lfBronze + 10.0f;

    // NOTE: the X360 body (0x823108E0) does NOT write mbMedalMode -- its only byte store is
    // mbEliminationMode=false (stb r11=0, 0x5D20). mbMedalMode is set on a different path; do
    // not fabricate it here (caught by the body verifier).
    mbEliminationMode      = false;
    meCurrentMedalTarget   = E_CURRENT_MEDAL_TARGET_TIME_START;
    meCurrentMedalAchieved = E_CURRENT_MEDAL_TARGET_TIME_START;

    mEndTime = mStartTime + CgsSystem::Time(lfGold);
}

// X360 0x823109E8. Extend an already-active time limit by lfSeconds.
inline void ScoringSystem::IncreaseTimeLimit(f32 lfSeconds)
{
    bool lbTimeLimitActive = IsTimeLimitActive();
    CGS_ASSERT_AT(lbTimeLimitActive, "IsTimeLimitActive()", CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 1532);

    mEndTime += CgsSystem::Time(lfSeconds);
}

    // ------------------------------------------------------------------------
    // PlayerPerformedBarrelRolls -- X360 0x823634D0
    // ------------------------------------------------------------------------
    // Add liCount to the per-car barrel-roll tally (CarScoreData +0xFC) for the car at the
    // given active-race-car slot. The X360 body asserts the index is in
    // (E_ACTIVE_RACE_CAR_INDEX_INVALID, E_ACTIVE_RACE_CAR_INDEX_COUNT), looks the car up via
    // GetCarData(EActiveRaceCarIndex) (sub_8231DCD0) and, on a hit, does
    // *(record + 0xFC) += liCount (asm lwz/add/stw 0xFC).
    inline void ScoringSystem::PlayerPerformedBarrelRolls(::EActiveRaceCarIndex leRaceCarIndex, s32 liCount)
    {
        CGS_ASSERT_AT(leRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
                   leRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
            "( leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\Scoring/BrnScoringSystem.h", 3578 /* ARTIST 0x82363500 */);


        CarData* lpCar = GetCarData(leRaceCarIndex);
        if (lpCar)
        {
            lpCar->GetScoreData()->AddBarrelRolls(liCount);
        }
    }
}


namespace BrnGameState {
// X360 0x8231E340 (BrnScoringSystem.h:3351 / :3356; DWARF's locals are lePlayerIndex and leCheckPlayerIndex). Claim a
// free slot via the no-arg AddPlayer(), assert the id is not already registered on any live slot (the scoring-slot
// iterator's inlined postfix ++ fires BrnGameStateSharedEnums.h:155 after each increment, 0x8231E3C8), then stamp the
// slot's team, round-start team and network id straight through maCarData. Returns the new scoring index.
inline GameStateModuleIO::EPlayerScoringIndex ScoringSystem::AddPlayer(BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                                                                GameStateModuleIO::EPlayerTeam leTeam)
{
    GameStateModuleIO::EPlayerScoringIndex lePlayerIndex = AddPlayer();

    for (GameStateModuleIO::EPlayerScoringIndex leCheckPlayerIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         leCheckPlayerIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; leCheckPlayerIndex++)
    {
        CGS_ASSERT_AT((maCarData[leCheckPlayerIndex].GetActiveRaceCarIndex() == E_ACTIVE_RACE_CAR_INDEX_COUNT) ||
                          (lNetworkPlayerID != maCarData[leCheckPlayerIndex].GetNetworkPlayerID()),
                      "lNetworkPlayerID != maCarData[leCheckPlayerIndex].GetNetworkPlayerID()",
                      CGS_ARTIST_BRNSCORINGSYSTEM_H_ABS_FILE, 3260);
    }

    maCarData[lePlayerIndex].SetTeam(leTeam);
    maCarData[lePlayerIndex].SetRoundStartTeam(leTeam);
    maCarData[lePlayerIndex].SetNetworkPlayerID(lNetworkPlayerID);

    return lePlayerIndex;
}
}
