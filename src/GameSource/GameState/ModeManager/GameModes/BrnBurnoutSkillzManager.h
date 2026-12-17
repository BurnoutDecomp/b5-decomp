#pragma once
#define CGS_ARTIST_BRNBURNOUTSKILLZMANAGER_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\modemanager\\gamemodes\\BrnBurnoutSkillzManager.h"
#include "types.hpp"

#include "GameSource/BurnoutConstants.h"                                          // ::EActiveRaceCarIndex, E_ACTIVE_RACE_CAR_INDEX_COUNT (== 8)
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"                        // BrnNetwork::NetworkPlayerID (s32), BrnNetwork::Road::ChallengeIndex
#include "GameSource/Network/SharedIO/BrnNetworkModuleGameStateIOInterfaces.h" // NetworkToGameStateInterface::RoadRulesReceivedQueue (UpdateLobbyRoadRulesScores param)
#include "SharedClasses/StreetData/BrnChallengeData.h"                            // BrnStreetData::{ChallengeData, ChallengePlayerScoreEntry, ScoreType}
#include "GameSource/GameState/StreetData/BrnChallengeHighScoreEntry.h"           // BrnStreetData::ChallengeHighScoreEntry
#include "GameSource/GameState/ModeManager/Scoring/BrnBurnoutSkillzData.h"        // BrnGameState::BurnoutSkillzData
#include "GameShared/GameClasses/Containers/CgsFastBitArray.h"                    // CgsContainers::FastBitArray<8> (mabDirtyFlags)
#include "GameShared/GameClasses/Core/CgsAssert.h"                                // CGS_ASSERT (inline setters)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// ---------------------------------------------------------------------------
// BrnGameState::BurnoutSkillzManager  (DWARF home BrnBurnoutSkillzManager.h:53)
//
// The "burnout skillz" game-mode manager: tallies the per-player skill records (air
// time, drift, spin, near misses, ...), buffers and dispatches new road-rule scores,
// and reconciles online road-rule personal-bests against the local scoring system.
// It is embedded by value inside the online free-burn lobby mode (OnlineFreeBurnLobbyMode
// owns one and forwards Construct/PreWorldUpdate/ProcessNewRoadScore to it).
//
// Member run + types are DWARF-authoritative (BrnBurnoutSkillzManager.h:130-149), in
// declared order, accessed BY NAME (no raw-offset casts). The two 8-element int arrays
// occupy +0x00 and +0x20; mBufferedChallengeScore (ChallengePlayerScoreEntry) follows at
// +0x40; the four manager back-pointers, the per-frame scalars, the dirty-flags
// FastBitArray<8> (+0x90) and the crashed-state bool (+0x98) close out the layout. The
// X360 asm pins those offsets (e.g. a1[28]==mpScoringSystem@+0x70, a1[35]==miCurrentRoadIndex
// @+0x8C, a1[36]==mabDirtyFlags@+0x90), and the named members here land on exactly those.
//
// The heavy IO/queue/interface dependency types (the input/output buffers, the per-car
// race-car output interface, the network road-rules queue, the manager peers) are only
// touched through pointers in this TU's bodies, so they are forward-declared here and the
// .cpp pulls their real homes.
// ---------------------------------------------------------------------------

// ---- forward declarations (passed by pointer only; real homes pulled by the .cpp) ----
namespace CgsModule { template <s32 BUFSIZE, s32 ALIGN> class VariableEventQueue; }

namespace BrnNetwork { namespace BrnNetworkModuleIO { struct NetworkToGameStateInterface; } }

namespace BrnWorld { namespace RaceCarEntityModuleIO { struct RCEntityActiveRaceCarOutputInterface; } }
namespace BrnPhysics { namespace Vehicle { struct RaceCarState; } }

namespace BrnGameState
{
class ScoringSystem;
struct MugshotManager;
class ModeManager;
struct StreetManager;

namespace GameStateModuleIO
{
    struct PreWorldInputBuffer;
    struct PostWorldInputBuffer;
    struct OutputBuffer;
    class  GameEventQueue;                 // : public CgsModule::VariableEventQueue<1536,16>
    struct OnlineRoadRulesPersonalBestRecvEvent;

    // GameActionQueue and NetworkToGameStateInterface are ALIASES in this namespace, not
    // classes of their own: the canonical declarations (BrnGameStateSharedIO.h and
    // BrnGameStateModuleIO.h) typedef them onto the concrete queue instantiation and onto
    // the network module's own interface aggregate. Repeat the aliases verbatim -- a
    // `class GameActionQueue;` / `struct NetworkToGameStateInterface;` forward declaration
    // here names a DIFFERENT type and collides with every TU that also pulls the real IO
    // headers, which is what kept this TU off the build.
    template <s32 liBufferSize> class BaseGameActionQueue;          // BrnBaseGameActionQueue.h (DWARF BrnGameActions.h:492)
    typedef BaseGameActionQueue<13312>                                   GameActionQueue;
    typedef BrnNetwork::BrnNetworkModuleIO::NetworkToGameStateInterface  NetworkToGameStateInterface;
}
}

namespace BrnGameState
{
// The achievement manager the manager caches. The DWARF spells the member's type as the platform
// typedef `StuntModeScoring::AchievementManager*`, which resolves to the SKU's concrete leaf --
// AchievementManagerX360 on the ARTIST spine (GameStateModule::Prepare/Release/PreWorldUpdate all
// call AchievementManagerX360::* on this+181680), AchievementManagerPS3 on DecFIGS. Held as the
// shared BASE here because the only method this manager calls through it, OnFreeburnSkillzTotalChange
// (X360 0x8235B500), is a base method -- and that is also how ProgressionManager holds it
// (BrnProgressionManager.h:350). Pointer only.
class AchievementManagerBase;
}

namespace BrnGameState
{
class BurnoutSkillzManager
{
    // ModeManager::PostWorldUpdate's free-burn-lobby arm reads mpScoringSystem and calls the private
    // SetNewSkillIfGreater inline, on the manager the lobby mode embeds.
    friend class ModeManager;

public:
    // BrnBurnoutSkillzManager.h:59 / X360 0x82332688
    void Construct(ModeManager* lpModeManager);

    // BrnBurnoutSkillzManager.h:67 / X360 0x8234D410
    void PreWorldUpdate(const GameStateModuleIO::PreWorldInputBuffer* lpInput,
                        const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                        GameStateModuleIO::OutputBuffer* lpOutput,
                        bool lbExitingFreeburnLobby);

    // X360 0x8233A560. The per-frame post-world entry point: resolve the local player's
    // active-race-car index from the post-world input buffer, feed the frame's post-world
    // game events into the per-car skill records, then bank the car's takedown count into
    // skill 9. The original header's name for it is UpdatePostWorld.
    void PostWorldUpdate(const GameStateModuleIO::PostWorldInputBuffer* lpInput);

    // BrnBurnoutSkillzManager.h:78 / X360 0x82322988
    void SendUpdatePlayerSkillsEvent(EActiveRaceCarIndex leActiveRaceCarIndex, bool lbShowHudMessage);

    // BrnBurnoutSkillzManager.h:87 / X360 0x82345348
    void ProcessNewRoadScore(GameStateModuleIO::OutputBuffer* lpOutputBuffer,
                             BrnStreetData::ChallengePlayerScoreEntry lChallengeScore,
                             BrnStreetData::ScoreType leScoreType,
                             BrnNetwork::Road::ChallengeIndex liChallengeIndex,
                             EActiveRaceCarIndex leLocalActiveRaceCarIndex);

    // Inlined into OnlineFreeBurnLobbyMode::BufferNewRoadScore; body in the .cpp.
    void BufferNewRoadScore(BrnStreetData::ChallengePlayerScoreEntry lChallengeScore,
                            BrnStreetData::ScoreType leScoreType,
                            BrnNetwork::Road::ChallengeIndex liChallengeIndex);

    // BrnBurnoutSkillzManager.h:99 / X360 0x82322B98
    void OnEnterRoad(BrnNetwork::Road::ChallengeIndex liRoadIndex);

    // Inline setters (inlined into ModeManager::Construct after the lobby mode's own assert).
    void SetStreetManager(StreetManager* lpStreetManager)
    {
        CGS_ASSERT_AT(lpStreetManager, "lpStreetManager", CGS_ARTIST_BRNBURNOUTSKILLZMANAGER_FILE, 265);
        mpStreetManager = lpStreetManager;
    }

    void SetMugshotManager(MugshotManager* lpMugshotManager)
    {
        CGS_ASSERT_AT(lpMugshotManager, "lpMugshotManager", CGS_ARTIST_BRNBURNOUTSKILLZMANAGER_FILE, 280);
        mpMugshotManager = lpMugshotManager;
    }

    // Inlined into ModeManager::SendModeStopMessages; body in the .cpp.
    void OnModeEnd(bool lbExitingFreeburnLobby);

private:
    // BrnBurnoutSkillzManager.h:153 / X360 0x82322480
    void ClearAllBurnoutSkillzData();

    // BrnBurnoutSkillzManager.h:157 (body in another TU)
    void ClearAllCurrentSkillzEarningData();

    // BrnBurnoutSkillzManager.h:164 / X360 0x823327B8
    void UpdateBoostChains(BurnoutSkillzData* lpSkillzData,
                           const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                           EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex);

    // BrnBurnoutSkillzManager.h:169 / X360 0x8233A668
    void UpdateLobbyRoadRulesScores(const GameStateModuleIO::NetworkToGameStateInterface::RoadRulesReceivedQueue* lpRoadRulesRecvQueue);

    // BrnBurnoutSkillzManager.h:176 / X360 0x82345740
    void ProcessNetworkRoadRulePB(GameStateModuleIO::GameActionQueue* lpActionQueue,
                                  const GameStateModuleIO::OnlineRoadRulesPersonalBestRecvEvent* lpPersonalBestEvent,
                                  EActiveRaceCarIndex leLocalPlayersActiveRaceCarIndex);

    // BrnBurnoutSkillzManager.h:183 / X360 0x823227C0
    bool GetRoadRuleHighScore(BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                              BrnNetwork::Road::ChallengeIndex liIndex,
                              BrnStreetData::ChallengeHighScoreEntry* lpData);

    // BrnBurnoutSkillzManager.h:190 / X360 0x823228A0
    void SetRoadRuleHighScore(BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                              BrnNetwork::Road::ChallengeIndex liIndex,
                              BrnStreetData::ChallengeHighScoreEntry* lpData);

    // BrnBurnoutSkillzManager.h:197 / X360 0x82345AC0
    void ProcessGameEventInputQueuePreWorld(const GameStateModuleIO::GameEventQueue* lpEventQueue,
                                            GameStateModuleIO::GameActionQueue* lpActionQueue,
                                            EActiveRaceCarIndex leLocalPlayersActiveRaceCarIndex);

    // BrnBurnoutSkillzManager.h:205 / X360 0x823328D0
    void ProcessGameEventInputQueuePostWorld(BurnoutSkillzData* lpSkillzData,
                                             const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
                                             const GameStateModuleIO::GameEventQueue* lpQueue,
                                             EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex);

    // BrnBurnoutSkillzManager.h:214 / X360 0x823225C0
    void SetNewSkillIfGreater(BurnoutSkillzData::EBurnoutSkillType leSkillType,
                              BurnoutSkillzData* lpSkillzData,
                              EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex,
                              f32 lfNewValue);

    // BrnBurnoutSkillzManager.h:219 (inline body in BrnBurnoutSkillzManager.cpp; ARTIST inlines it into PreWorldUpdate)
    bool AreAllCarWheelsOnTheGround(const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState);

    // BrnBurnoutSkillzManager.h:224 / X360 0x82322B18
    EActiveRaceCarIndex GetActiveRaceCarIndex(BrnNetwork::NetworkPlayerID lNetworkPlayerID);

    // BrnBurnoutSkillzManager.h:228 / X360 0x82322C30
    void UpdateBurnoutSkillzTotals(EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex);

    // ===== data members (DWARF declared order + types; X360-pinned offsets) =====
    // BrnBurnoutSkillzManager.h:130 -- per-active-car "is this player on a road" int flag (@ +0x00).
    s32 maiRoadsPlayersAreOn[E_ACTIVE_RACE_CAR_INDEX_COUNT];

    // BrnBurnoutSkillzManager.h:131 -- per-active-car "skills updated" bit flags (@ +0x20). The
    // event/score paths OR bit 4 (new-record-this-frame), bit 8 (show-HUD), 0xE (all) into a slot.
    s32 maiBurnoutSkillsUpdatedFlags[E_ACTIVE_RACE_CAR_INDEX_COUNT];

    // BrnBurnoutSkillzManager.h:133 -- the road score buffered between PreWorld passes (@ +0x40).
    BrnStreetData::ChallengePlayerScoreEntry mBufferedChallengeScore;
    // BrnBurnoutSkillzManager.h:134 -- challenge index of the buffered score (@ +0x68).
    BrnNetwork::Road::ChallengeIndex         mBufferedScoreChallengeIndex;
    // BrnBurnoutSkillzManager.h:135 -- score type of the buffered score (@ +0x6C; sentinel == E_SCORE_TYPE_COUNT).
    BrnStreetData::ScoreType                 meBufferedScoreType;

    // BrnBurnoutSkillzManager.h:137-140 -- manager back-pointers (@ +0x70/+0x74/+0x78/+0x7C).
    ScoringSystem*                       mpScoringSystem;
    StreetManager*                       mpStreetManager;
    MugshotManager*                      mpMugshotManager;
    AchievementManagerBase*              mpAchievementManager;  // == StuntModeScoring::AchievementManager*

    // BrnBurnoutSkillzManager.h:142-145 -- per-frame skill-earning scalars (@ +0x80..+0x8C).
    f32                              mfCurrentTimeInAir;
    s32                              miCurrentBoostChains;
    s32                              miCurrentTrafficChain;
    BrnNetwork::Road::ChallengeIndex miCurrentRoadIndex;

    // BrnBurnoutSkillzManager.h:147 -- per-active-car "skills dirty -> send update" bit set (@ +0x90).
    CgsContainers::FastBitArray<E_ACTIVE_RACE_CAR_INDEX_COUNT> mabDirtyFlags;

    // BrnBurnoutSkillzManager.h:149 -- "player is mid-crash" latch (@ +0x98).
    bool mbIsInCrashedState;
};
}

#undef CGS_ARTIST_BRNBURNOUTSKILLZMANAGER_FILE
