// ============================================================================
// b5-decomp/src/GameSource/GameState/ModeManager/GameModes/BrnBurnoutSkillzManager.cpp
//
// BrnGameState::BurnoutSkillzManager -- the burnout-skillz game-mode manager.
// Semantic reconstruction (console binary authoritative) of all 16 functions owned by this
// TU: Construct / PreWorldUpdate / SendUpdatePlayerSkillsEvent / ProcessNewRoadScore /
// OnEnterRoad / ClearAllBurnoutSkillzData / UpdateBoostChains / UpdateLobbyRoadRulesScores /
// ProcessNetworkRoadRulePB / Get/SetRoadRuleHighScore / ProcessGameEventInputQueue{Pre,Post}World /
// SetNewSkillIfGreater / GetActiveRaceCarIndex / UpdateBurnoutSkillzTotals.
//
// Members are accessed BY NAME. The dirty-flags FastBitArray<8> bit walks that the console
// inlines (SetBit / SetAll / GetFirstBitSet / GetNextBitSet, each wrapped in CgsDev::StrStream
// out-of-range assert machinery) are reconstructed as clean FastBitArray<8> API calls; that
// folded assert/StrStream scaffolding is intentionally NOT reproduced bit-for-bit (assert
// parity is benign). The per-car maiBurnoutSkillsUpdatedFlags[] bit-OR stores (bits 4/8/0xE)
// are kept as the named-member integer ORs the console performs.
//
// House CGS_ASSERT replaces the inlined CgsDev::Assert::Begin/Fire/EndAssert triples.
// ============================================================================
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/ModeManager/GameModes/BrnBurnoutSkillzManager.cpp"
#include "GameSource/GameState/ModeManager/GameModes/BrnBurnoutSkillzManager.h"
#include "GameSource/GameState/BrnGameStateModule.h"
#define CGS_ARTIST_FILE_BRNRACECARENTITYMODULEOUTPUTINTERFACE "..\\..\\..\\GameSource\\World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                                // CGS_ASSERT
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"            // ScoringSystem + CarData
#include "GameSource/GameState/ModeManager/BrnModeManager.h"                      // ModeManager::GetScoringSystem
#include "GameSource/GameState/MugshotManager/BrnMugshotManager.h"                // MugshotManager::ProcessBeatenRoadRuleEvent
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"            // StreetManager::GetStreetData
#include "SharedClasses/StreetData/BrnStreetData.h"                               // BrnStreetData::StreetData / Road (GetRoad/GetId)
#include "GameSource/GameState/AchievementManager/BrnGameStateAchievementManagerBase.h" // AchievementManagerBase::OnFreeburnSkillzTotalChange
#include "GameSource/GameState/ModeManager/Scoring/BrnStuntModeScoring.h"         // StuntModeScoring::AchievementManager (== AchievementManagerPS3)
#include "GameSource/GameState/BrnGameStateModuleIO.h"                            // PreWorld/PostWorld/OutputBuffer, GameEventQueue, GameActionQueue
#include "GameSource/World/EntityModules/RaceCarEntityModule/SharedIO/BrnRaceCarEntityModuleOutputInterface.h" // RCEntityActiveRaceCarOutputInterface, BoostOutputInfo, RaceCarState
#include "GameSource/Network/Utilities/BrnNetworkRounder.h"                       // BrnNetwork::NetworkRounder::RoundFloatToAccuracy
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                  // CgsModule::VariableEventQueue<>
#include "GameSource/Network/SharedIO/BrnNetworkSharedIO.h"                       // BrnNetwork::PlayerName, RoadRulesRecvData, RoadRulesMessageData

#include "rw/math/fpu/constants.h"                                                // rw::math::fpu::RADIANS_TO_DEGREES (fpu/constants.h:59)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                       // [skillz] the road-score witness rung

#include <cstring>  // memcpy
#include <cstdlib>  // getenv (BRN_STUNT_DIAG)

namespace BrnGameState
{

// The race-car output interface, boost-info and race-car-state types this TU reads through.
typedef BrnWorld::RaceCarEntityModuleIO::BoostOutputInfo BoostOutputInfo;
typedef BrnPhysics::Vehicle::RaceCarState                RaceCarState;

// The two GameStateModuleIO event queues are the concrete VariableEventQueue
// instantiations the console dispatches to (GameEventQueue == <1536,16>,
// GameActionQueue == <13312,16>); alias them so the bodies read the events / push the
// actions through their real templated API by name.
typedef CgsModule::VariableEventQueue<1536, 16>  GameEventQueueImpl;
typedef CgsModule::VariableEventQueue<13312, 16> GameActionQueueImpl;

// KI_MAX_CHALLENGES (the road-rule challenge table width, 64 entries) now comes from
// the frozen BrnGameStateStreetManager.h, its home header; the former file-local
// duplicate was removed with the wave-B StreetManager freeze.

// ARTIST action169 is 24 bytes: ID at0, message selector at8, skill at12, owner at16.
// ProcessNewRoadScore (823454BC..82345554) and ProcessNetworkRoadRulePB
// (823458EC..82345968) write every named field; only alignment tail bytes are unwritten.
struct RoadRuleBeatenNetEvent
{
    u64 mu64RoadID;
    s32 miActionValue;
    BurnoutSkillzData::EBurnoutSkillType meSkill;
    EActiveRaceCarIndex meNewOwner;
};
CGS_STATIC_ASSERT((offsetof(RoadRuleBeatenNetEvent, miActionValue) == 8 &&
              offsetof(RoadRuleBeatenNetEvent, meSkill) == 12 &&
              offsetof(RoadRuleBeatenNetEvent, meNewOwner) == 16 &&
              sizeof(RoadRuleBeatenNetEvent) == 24), "ARTIST action169 producer layout");

// ----------------------------------------------------------------------------
// Construct.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::Construct(ModeManager* lpModeManager)
{
    CGS_ASSERT_AT(lpModeManager, "lpModeManager", CGS_ARTIST_FILE, 51);

    mpScoringSystem = lpModeManager->GetScoringSystem();
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 54);

    // The achievement manager is the subobject embedded in the owning GameStateModule
    // (the console reaches it as modeManager->mpGameStateModule + 181680).
    mpAchievementManager = lpModeManager->GetGameStateModule()->GetAchievementManager();
    CGS_ASSERT_AT(mpAchievementManager, "mpAchievementManager", CGS_ARTIST_FILE, 57);

    mabDirtyFlags.Construct();        // zero the dirty-flag bit set
    mfCurrentTimeInAir = 0.0f;
    mbIsInCrashedState = false;
    miCurrentTrafficChain = 0;
    miCurrentBoostChains = 0;
    // The EActiveRaceCarIndex walk with the BurnoutConstants.h:39 tripwire (ARTIST 0x82332758..0x82332788).
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] = 0;
    }
    miCurrentRoadIndex = 0;

    mBufferedChallengeScore.Construct();
    mBufferedScoreChallengeIndex = BrnStreetData::KI_INVALID_ROAD_INDEX;   // ARTIST loads the extern const's word, 0x820A766C
    meBufferedScoreType = BrnStreetData::E_SCORE_TYPE_COUNT;   // == 2
}

// ----------------------------------------------------------------------------
// ClearAllBurnoutSkillzData. Reset every car's road-rule scores +
// clear the whole scoring-system skillz tally + zero the per-frame skill scalars/flags.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::ClearAllBurnoutSkillzData()
{
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 94);

    // DWARF locals leActiveRaceCarIndex (:91) and lePlayerScoringIndex (:92); calls GameStateModuleIO::operator++ and
    // operator++. Both loops are the enum walks with their inlined postfix tripwires (BrnGameStateSharedEnums.h:155,
    // ARTIST 0x82322524; BurnoutConstants.h:39, 0x82322590).
    for (GameStateModuleIO::EPlayerScoringIndex lePlayerScoringIndex = GameStateModuleIO::E_PLAYER_SCORING_INDEX_0;
         lePlayerScoringIndex < GameStateModuleIO::E_PLAYER_SCORING_INDEX_COUNT; lePlayerScoringIndex++)
    {
        CarData* lpCarData = mpScoringSystem->GetCarDataFromPlayerScoringIndex(lePlayerScoringIndex);
        CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 101);
        lpCarData->ResetRoadRulesScores();
    }

    mpScoringSystem->ClearAllBurnoutSkillzData();

    miCurrentTrafficChain = 0;
    miCurrentBoostChains = 0;
    mfCurrentTimeInAir = 0.0f;
    mabDirtyFlags.Construct();
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] = 0;
    }
    miCurrentRoadIndex = 0;
}

// ----------------------------------------------------------------------------
// OnEnterRoad. Record the new road, mark every car's dirty bit, and
// OR the "on a road" flag (bit 4) into each car's updated-flags slot.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::OnEnterRoad(BrnNetwork::Road::ChallengeIndex liRoadIndex)
{
    miCurrentRoadIndex = liRoadIndex;
    mabDirtyFlags.SetAll();
    for (EActiveRaceCarIndex leActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] |= 4u;
    }
}

// ----------------------------------------------------------------------------
// GetActiveRaceCarIndex. Look up the car record for a network player
// id and return its active-race-car index, or E_ACTIVE_RACE_CAR_INDEX_INVALID.
// ----------------------------------------------------------------------------
::EActiveRaceCarIndex BurnoutSkillzManager::GetActiveRaceCarIndex(BrnNetwork::NetworkPlayerID lNetworkPlayerID)
{
    CGS_ASSERT_AT(mpScoringSystem,
        "mpScoringSystem",
            "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
            "../GameState/ModeManager/GameModes/BrnBurnoutSkillzManager.cpp", 1221 /* ARTIST 0x82322B48 */);


    CarData* lpData = mpScoringSystem->GetCarData(lNetworkPlayerID);
    if (lpData)
    {
        return lpData->GetActiveRaceCarIndex();
    }
    return ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
}

// ----------------------------------------------------------------------------
// GetRoadRuleHighScore. Copy a challenge's stored high-score entry out
// of the network player's car record; returns false if the player has no car record.
// ----------------------------------------------------------------------------
bool BurnoutSkillzManager::GetRoadRuleHighScore(BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                                                BrnNetwork::Road::ChallengeIndex liIndex,
                                                BrnStreetData::ChallengeHighScoreEntry* lpData)
{
    CGS_ASSERT_AT(mpScoringSystem,
        "mpScoringSystem", CGS_ARTIST_FILE, 784 /* ARTIST 0x823227F8 */);

    CarData* lpCarData = mpScoringSystem->GetCarData(lNetworkPlayerID);
    if (lpCarData)
    {
        CGS_ASSERT_AT(lpData,
            "lpData", CGS_ARTIST_FILE, 794 /* ARTIST 0x82322834 */);
        CGS_ASSERT_AT(liIndex < KI_MAX_CHALLENGES && liIndex >= 0,
            "liIndex < BrnGameState::KI_MAX_CHALLENGES && liIndex >= 0",
                CGS_ARTIST_FILE, 795 /* ARTIST 0x82322860 */);

        lpCarData->GetRoadRulesScores(liIndex, lpData);
        return true;
    }
    return false;
}

// ----------------------------------------------------------------------------
// SetRoadRuleHighScore. Store a challenge's high-score entry into the
// network player's car record.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::SetRoadRuleHighScore(BrnNetwork::NetworkPlayerID lNetworkPlayerID,
                                                BrnNetwork::Road::ChallengeIndex liIndex,
                                                BrnStreetData::ChallengeHighScoreEntry* lpData)
{
    CGS_ASSERT_AT(mpScoringSystem,
        "mpScoringSystem", CGS_ARTIST_FILE, 818 /* ARTIST 0x823228D8 */);

    CarData* lpCarData = mpScoringSystem->GetCarData(lNetworkPlayerID);
    CGS_ASSERT_AT(lpCarData,
        "lpCarData", CGS_ARTIST_FILE, 822 /* ARTIST 0x8232290C */);
    CGS_ASSERT_AT(lpData,
        "lpData", CGS_ARTIST_FILE, 825 /* ARTIST 0x82322930 */);
    CGS_ASSERT_AT(liIndex < KI_MAX_CHALLENGES && liIndex >= 0,
        "liIndex < BrnGameState::KI_MAX_CHALLENGES && liIndex >= 0",
            CGS_ARTIST_FILE, 826 /* ARTIST 0x8232295C */);

    lpCarData->SetRoadRulesScores(liIndex, lpData);
}

// ----------------------------------------------------------------------------
// SetNewSkillIfGreater. If the new value beats the car's stored skill,
// bank it, set the car's dirty bit, and OR the "skills updated" flags (0xE) into its slot.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::SetNewSkillIfGreater(BurnoutSkillzData::EBurnoutSkillType leSkillType,
                                                BurnoutSkillzData* lpSkillzData,
                                                ::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex,
                                                f32 lfNewValue)
{
    CGS_ASSERT_AT(lpSkillzData, "lpSkillzData", CGS_ARTIST_FILE, 551);
    CGS_ASSERT_AT(leSkillType >= BurnoutSkillzData::E_BURNOUT_SKILL_START,
               "leSkillType >= BurnoutSkillzData::E_BURNOUT_SKILL_START", CGS_ARTIST_FILE, 552);
    CGS_ASSERT_AT(leSkillType < BurnoutSkillzData::E_BURNOUT_SKILL_COUNT,
               "leSkillType < BurnoutSkillzData::E_BURNOUT_SKILL_COUNT", CGS_ARTIST_FILE, 553);
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
               leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "( leLocalPlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE, 554);

    if (lfNewValue > lpSkillzData->GetBurnoutSkill(leSkillType))
    {
        lpSkillzData->SetBurnoutSkill(leSkillType, lfNewValue);
        mabDirtyFlags.SetBit(static_cast<u32>(leLocalPlayerActiveRaceCarIndex));
        maiBurnoutSkillsUpdatedFlags[leLocalPlayerActiveRaceCarIndex] |= 0xEu;
    }
}

// ----------------------------------------------------------------------------
// SendUpdatePlayerSkillsEvent. Mark the car dirty and OR the
// "send update" flags into its slot (bit 4 always, bit 8 when a HUD message is wanted).
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::SendUpdatePlayerSkillsEvent(::EActiveRaceCarIndex leActiveRaceCarIndex,
                                                       bool lbShowHudMessage)
{
    CGS_ASSERT_AT(leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "leActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1194);
    CGS_ASSERT_AT(leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1195);

    mabDirtyFlags.SetBit(static_cast<u32>(leActiveRaceCarIndex));
    maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] |= 4u;
    if (lbShowHudMessage)
    {
        maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] |= 8u;
    }
}

// ----------------------------------------------------------------------------
// UpdateBoostChains. When a boost chain ends (boost-output flag clears),
// bank the accumulated chain count as the BOOST_CHAIN skill and reset the chain counter.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::UpdateBoostChains(
    BurnoutSkillzData* lpSkillzData,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
    ::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex)
{
    CGS_ASSERT_AT(lpActiveCarInterface, "lpActiveCarInterface", CGS_ARTIST_FILE, 513);
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "leLocalPlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 514);
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 515);

    const BoostOutputInfo* lpBoostInfo =
        lpActiveCarInterface->GetBoostOutputInfoN(leLocalPlayerActiveRaceCarIndex);
    CGS_ASSERT_AT(lpBoostInfo, "lpBoostInfo", CGS_ARTIST_FILE, 519);

    // muNumChained (+0x0C): the live boost-chain count. While it is non-zero the chain is
    // still going; when it drops to zero and we have a banked chain count, award it.
    if (lpBoostInfo->muNumChained == 0 && miCurrentBoostChains > 0)
    {
        SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_BOOST_CHAIN, lpSkillzData,
                             leLocalPlayerActiveRaceCarIndex,
                             static_cast<f32>(miCurrentBoostChains));
        miCurrentBoostChains = 0;
    }
}

// ----------------------------------------------------------------------------
// ProcessGameEventInputQueuePostWorld. Walk the frame's post-world game
// events and feed completed stunts / near-miss / oncoming / power-park / in-air / traffic
// chains into the per-car skill records.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::ProcessGameEventInputQueuePostWorld(
    BurnoutSkillzData* lpSkillzData,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
    const GameStateModuleIO::GameEventQueue* lpQueue,
    ::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex)
{
    CGS_ASSERT_AT(lpSkillzData, "lpSkillzData", CGS_ARTIST_FILE, 851);
    CGS_ASSERT_AT(lpQueue, "lpQueue", CGS_ARTIST_FILE, 852);
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "leLocalPlayerActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 853);
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 854);

    const GameEventQueueImpl* lpQueueImpl = reinterpret_cast<const GameEventQueueImpl*>(lpQueue);

    // DWARF :806..:810.
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventType;
    bool lbInAirReceived;
    bool lbTrafficChainRecieved;
    liEventType = lpQueueImpl->GetFirstEvent(&lpEvent, &liEventSize);
    lbInAirReceived = false;
    lbTrafficChainRecieved = false;
    while (lpEvent)
    {
        // The arms follow the PS3 line order (DWARF blocks :831, :873, :889, :909, :922, :936), which is
        // ARTIST's layout (0x82332B0C stunt, 0x82332BBC oncoming, 0x82332BE8 near miss, ...).
        switch (liEventType)
        {
        case GameStateModuleIO::E_EVENT_COMPLETED_STUNT:
        {
            const GameStateModuleIO::CompletedStuntEvent* lpCompletedStuntEvent =
                reinterpret_cast<const GameStateModuleIO::CompletedStuntEvent*>(lpEvent);
            CGS_ASSERT_AT(lpCompletedStuntEvent, "lpCompletedStuntEvent", CGS_ARTIST_FILE, 872);
            SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_SPIN, lpSkillzData,
                                 leLocalPlayerActiveRaceCarIndex,
                                 lpCompletedStuntEvent->mfCompletedAirSpinAngle * rw::math::fpu::RADIANS_TO_DEGREES);   // 0x82020B08 = 0x42652EE1
            SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_BARREL_ROLL, lpSkillzData,
                                 leLocalPlayerActiveRaceCarIndex,
                                 static_cast<f32>(lpCompletedStuntEvent->miCompletedBarrelRolls));
            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x40) == 0x40)
            {
                SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_DRIFT, lpSkillzData,
                                     leLocalPlayerActiveRaceCarIndex, lpCompletedStuntEvent->mfCompletedDriftDistance);
            }
            if ((lpCompletedStuntEvent->muStuntActionComplete & 0x200) == 0x200)
            {
                SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_AIR_DISTANCE, lpSkillzData,
                                     leLocalPlayerActiveRaceCarIndex, lpCompletedStuntEvent->mfCompletedAirDistance);
            }
            break;
        }
        case GameStateModuleIO::E_EVENT_ONCOMING_COMPLETED:
        {
            const GameStateModuleIO::OncomingCompletedEvent* lpOncomingEvent =
                reinterpret_cast<const GameStateModuleIO::OncomingCompletedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpOncomingEvent, "lpOncomingEvent", CGS_ARTIST_FILE, 914);
            SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_ONCOMING, lpSkillzData,
                                 leLocalPlayerActiveRaceCarIndex, lpOncomingEvent->mfDistance);
            break;
        }
        case GameStateModuleIO::E_EVENT_NEAR_MISS_CHAIN_COMPLETED:
        {
            const GameStateModuleIO::NearMissChainCompleteEvent* lpNearMissEvent =
                reinterpret_cast<const GameStateModuleIO::NearMissChainCompleteEvent*>(lpEvent);
            CGS_ASSERT_AT(lpNearMissEvent, "lpNearMissEvent", CGS_ARTIST_FILE, 931);
            if (lpNearMissEvent->mbCompletedSuccessfully)
            {
                SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_NEAR_MISSES, lpSkillzData,
                                     leLocalPlayerActiveRaceCarIndex,
                                     static_cast<f32>(lpNearMissEvent->miCount));
            }
            break;
        }
        case GameStateModuleIO::E_EVENT_IN_AIR:
        {
            const GameStateModuleIO::InAirEvent* lpInAirEvent =
                reinterpret_cast<const GameStateModuleIO::InAirEvent*>(lpEvent);
            CGS_ASSERT_AT(lpInAirEvent, "lpInAirEvent", CGS_ARTIST_FILE, 951);
            lbInAirReceived = true;
            mfCurrentTimeInAir = lpInAirEvent->mfCumulativeAirTime;
            break;
        }
        case GameStateModuleIO::E_EVENT_TRAFFIC_CHECKING_CHAIN:
        {
            const GameStateModuleIO::TrafficCheckingChainEvent* lpTrafficCheckEvent =
                reinterpret_cast<const GameStateModuleIO::TrafficCheckingChainEvent*>(lpEvent);
            CGS_ASSERT_AT(lpTrafficCheckEvent, "lpEvent", CGS_ARTIST_FILE, 964);
            lbTrafficChainRecieved = true;
            miCurrentTrafficChain = lpTrafficCheckEvent->miChainSize;
            break;
        }
        case GameStateModuleIO::E_EVENT_POWER_PARK_RESULT:
        {
            const GameStateModuleIO::PowerParkResultEvent* lpPowerParkEvent =
                reinterpret_cast<const GameStateModuleIO::PowerParkResultEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPowerParkEvent, "lpPowerParkEvent", CGS_ARTIST_FILE, 975);
            if (lpPowerParkEvent->meOutcome == 1)
            {
                SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_POWER_PARKING, lpSkillzData,
                                     leLocalPlayerActiveRaceCarIndex,
                                     static_cast<f32>(lpPowerParkEvent->miOverallRating));
            }
            break;
        }
        default:
            break;
        }

        liEventType = lpQueueImpl->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    // While the player is crashing, or the car's transform was reset, drop any pending in-air
    // time. The console reads element +0x44A (mbCrashing) first and only then +0x44E
    // (mbResetCarTransform) -- re-fetching the state for the second arm, i.e. short-circuit.
    // ARTIST 0x82332D00 / 0x82332D20 calls GetPlayerRaceCarState once per arm (DWARF's call list holds two).
    if (lpActiveCarInterface->GetPlayerRaceCarState()->mbCrashing ||
        lpActiveCarInterface->GetPlayerRaceCarState()->mbResetCarTransform)
    {
        mfCurrentTimeInAir = 0.0f;
    }

    // No in-air event this frame -> the air time just ended; bank it as the AIR_TIME skill.
    if (!lbInAirReceived)
    {
        if (mfCurrentTimeInAir > 0.0f)
        {
            SetNewSkillIfGreater(BurnoutSkillzData::E_BURNOUT_SKILL_AIR_TIME, lpSkillzData,
                                 leLocalPlayerActiveRaceCarIndex, mfCurrentTimeInAir);
            mfCurrentTimeInAir = 0.0f;
        }
    }
}

// ----------------------------------------------------------------------------
// ProcessNewRoadScore. A buffered road score is finalised: tell the
// mugshot manager if it beat someone, push the "road rule beaten" + "set" game actions,
// update the local car's road-rule high-score table, broadcast the score, and (for the
// local player) mark the car dirty.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::ProcessNewRoadScore(GameStateModuleIO::OutputBuffer* lpOutputBuffer,
                                               BrnStreetData::ChallengePlayerScoreEntry lChallegeScore,
                                               BrnStreetData::ScoreType leScoreType,
                                               BrnNetwork::Road::ChallengeIndex lChallengeIndex,
                                               ::EActiveRaceCarIndex leLocalActiveRaceCarIndex)
{
    CGS_ASSERT_AT(leLocalActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
               leLocalActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "( leLocalActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( leLocalActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE, 365);
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 368);

    // DWARF :349/:350 declare both without an initialiser: ARTIST stores nothing before the call, and
    // GetHighestLobbyRoadRuleScore writes both out parameters unconditionally (0x8232B3F4 / 0x8232B3F8).
    s32                   liCurrentHighScore;
    ::EActiveRaceCarIndex leCurrentHighScoreRaceCarIndex;
    mpScoringSystem->GetHighestLobbyRoadRuleScore(lChallengeIndex, leScoreType,
                                                  &liCurrentHighScore, &leCurrentHighScoreRaceCarIndex);

    if (lChallegeScore.CompareScores(leScoreType, lChallegeScore.GetScore(leScoreType), liCurrentHighScore) < 0)
    {
        if (leCurrentHighScoreRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
            leCurrentHighScoreRaceCarIndex != leLocalActiveRaceCarIndex)
        {
            CGS_ASSERT_AT(mpMugshotManager, "mpMugshotManager", CGS_ARTIST_FILE, 381);
            const BrnStreetData::Road* lpRoad =
                mpStreetManager->GetStreetData()->GetRoad(lChallengeIndex);
            mpMugshotManager->ProcessBeatenRoadRuleEvent(
                lpOutputBuffer, leCurrentHighScoreRaceCarIndex,
                lpRoad->GetId(), leScoreType);
        }

        CGS_ASSERT_AT(mpStreetManager, "mpStreetManager", CGS_ARTIST_FILE, 386);

        // Original action169 selector2 announces the local record; skill0 maps to12,
        // all other score types to13. Store the owner before the road lookup as in ARTIST.
        RoadRuleBeatenNetEvent lSkillzAction;
        lSkillzAction.meNewOwner = leLocalActiveRaceCarIndex;
        lSkillzAction.miActionValue = 2;
        lSkillzAction.meSkill = static_cast<BurnoutSkillzData::EBurnoutSkillType>(
            leScoreType == BrnStreetData::E_SCORE_TYPE_TIME ? 12 : 13);
        const BrnStreetData::Road* lpRoad =
            mpStreetManager->GetStreetData()->GetRoad(lChallengeIndex);
        lSkillzAction.mu64RoadID = lpRoad->GetId();
        CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_FILE, 400);
        CGS_ASSERT_AT(lpOutputBuffer->GetGameActionQueue(), "lpOutputBuffer->GetGameActionQueue()", CGS_ARTIST_FILE, 401);
        // Cast cited: DWARF :363 types this local BurnoutRoadRulesSkillzAction (AddGameAction<>), which BrnGameActions.h
        // does not declare (header lead); RoadRuleBeatenNetEvent is the static-asserted 24-byte mirror of action 169
        // (ARTIST 0x82345548..0x82345554: li r6,0x18 / li r5,0xA9), so the record goes through the raw queue.
        reinterpret_cast<GameActionQueueImpl*>(lpOutputBuffer->GetGameActionQueue())
            ->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lSkillzAction), 169, 24);

        // DWARF :393 lTrainingRequest, AddGameAction<RequestGameTrainingAction> (action 149, 4 bytes; ARTIST
        // 0x82345554..0x82345574 posts the training type 44 = E_TRAINING_TYPE_WON_ROAD_RULE_ONLINE).
        GameStateModuleIO::RequestGameTrainingAction lTrainingRequest;
        lTrainingRequest.meTrainingType = BrnProgression::E_TRAINING_TYPE_WON_ROAD_RULE_ONLINE;
        lpOutputBuffer->GetGameActionQueue()->AddGameAction(lTrainingRequest);
    }

    // Build a high-score entry from the buffered score and merge it into the car record.
    BrnStreetData::ChallengeHighScoreEntry lNewScoreAsHighScore;
    lNewScoreAsHighScore.Construct(&lChallegeScore);

    CarData* lpLocalCarData = mpScoringSystem->GetCarData(leLocalActiveRaceCarIndex);
    if (lpLocalCarData)
    {
        BrnStreetData::ChallengeHighScoreEntry lCurrentLocalHighScore;
        lpLocalCarData->GetRoadRulesScores(lChallengeIndex, &lCurrentLocalHighScore);
        const bool lbPlayerSetNewPersonalBest = lCurrentLocalHighScore.UpdateEntry(&lNewScoreAsHighScore, 0);
        lpLocalCarData->SetRoadRulesScores(lChallengeIndex, &lCurrentLocalHighScore);

        if (lbPlayerSetNewPersonalBest)
        {
            // Broadcast the new player score (DWARF lNewPBScoreAction, action 233 / 0x30 bytes).
            // ARTIST 0x823455DC..0x823455F0: the score copy, then +0x28 index, +0x2C lobby flag = 1.
            GameStateModuleIO::RoadRulesPersonalBestAction lNewPBScoreAction;
            lNewPBScoreAction.mPersonalBestScore.Copy(&lChallegeScore);
            lNewPBScoreAction.mChallengeIndex = lChallengeIndex;
            lNewPBScoreAction.mbLobbyPersonalBest = true;
            CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_FILE, 436);
            lpOutputBuffer->GetGameActionQueue()->AddGameAction(lNewPBScoreAction);

            if (lChallengeIndex == miCurrentRoadIndex)
            {
                mabDirtyFlags.SetBit(static_cast<u32>(leLocalActiveRaceCarIndex));
                maiBurnoutSkillsUpdatedFlags[leLocalActiveRaceCarIndex] |= 4u;
            }

        }
    }
}

// ----------------------------------------------------------------------------
// ProcessNetworkRoadRulePB. A remote player's road-rule personal best
// arrived: compare it against the lobby high score, notify on a tie, push the beaten event,
// merge into the player's record, and mark the local car for a skill update.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::ProcessNetworkRoadRulePB(
    GameStateModuleIO::GameActionQueue* lpActionQueue,
    const GameStateModuleIO::OnlineRoadRulesPersonalBestRecvEvent* lpPersonalBestEvent,
    ::EActiveRaceCarIndex leLocalActiveRaceCarIndex)
{
    CGS_ASSERT_AT(lpPersonalBestEvent, "lpPersonalBestEvent", CGS_ARTIST_FILE, 668);

    GameActionQueueImpl* lpActionQueueImpl = reinterpret_cast<GameActionQueueImpl*>(lpActionQueue);

    // The leading 56 bytes are the event's ChallengeHighScoreEntry (ARTIST copies seven doublewords).
    BrnStreetData::ChallengeHighScoreEntry lPersonalBestScore = lpPersonalBestEvent->mPersonalBestScore;

    const BrnNetwork::Road::ChallengeIndex lChallengeIndex = lpPersonalBestEvent->mPersonalBestChallengeIndex;
    CGS_ASSERT_AT(lChallengeIndex < KI_MAX_CHALLENGES && lChallengeIndex >= 0,
               "lChallengeIndex < BrnGameState::KI_MAX_CHALLENGES && lChallengeIndex >= 0", CGS_ARTIST_FILE, 673);

    for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
         leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT; leScoreType++)
    {
        if (lPersonalBestScore.ContainsData(leScoreType))
        {
            CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 686);

            // DWARF :643..:645: no initialisers; GetHighestLobbyRoadRuleScore writes both out parameters
            // unconditionally (ARTIST 0x8232B3F4 / 0x8232B3F8).
            s32                   liCurrentHighScore;
            ::EActiveRaceCarIndex leCurrentHighScoreRaceCarIndex;
            mpScoringSystem->GetHighestLobbyRoadRuleScore(lChallengeIndex, leScoreType,
                                                          &liCurrentHighScore, &leCurrentHighScoreRaceCarIndex);

            // DWARF :642 / :644: GetScore writes the score and copies the 16-byte name (ARTIST 0x8231C4E0 / 0x8231C4E4).
            CgsNetwork::PlayerName lNetworkPBPlayerName;
            s32                    liNetworkPBScore;
            lPersonalBestScore.GetScore(leScoreType, &liNetworkPBScore, &lNetworkPBPlayerName);

            if (lPersonalBestScore.CompareScores(leScoreType, liNetworkPBScore, liCurrentHighScore) < 0)
            {
                ::EActiveRaceCarIndex leNewOwnerActiveRaceCarIndex = GetActiveRaceCarIndex(lpPersonalBestEvent->mPersonalBestPlayerID);
                if (leNewOwnerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                {
                    CGS_ASSERT_AT(mpStreetManager, "mpStreetManager", CGS_ARTIST_FILE, 703);

                    // ARTIST writes the skill before choosing selector0/1. If the local car
                    // was the previous holder, notification149 precedes the action169 post.
                    RoadRuleBeatenNetEvent lSkillzAction;
                    lSkillzAction.meSkill = static_cast<BurnoutSkillzData::EBurnoutSkillType>(
                        leScoreType == BrnStreetData::E_SCORE_TYPE_TIME ? 12 : 13);
                    if (leLocalActiveRaceCarIndex == leCurrentHighScoreRaceCarIndex)
                    {
                        lSkillzAction.miActionValue = 0;
                        // DWARF :682 lTrainingRequest, AddGameAction<RequestGameTrainingAction>: training type 45 =
                        // E_TRAINING_TYPE_LOST_ROAD_RULE_ONLINE (ARTIST 0x82345900 stw r22 = 0x2D = 45).
                        GameStateModuleIO::RequestGameTrainingAction lTrainingRequest;
                        lTrainingRequest.meTrainingType = BrnProgression::E_TRAINING_TYPE_LOST_ROAD_RULE_ONLINE;
                        lpActionQueue->AddGameAction(lTrainingRequest);
                    }
                    else
                    {
                        lSkillzAction.miActionValue = 1;
                    }
                    lSkillzAction.meNewOwner = leNewOwnerActiveRaceCarIndex;

                    const BrnStreetData::Road* lpRoad =
                        mpStreetManager->GetStreetData()->GetRoad(lChallengeIndex);
                    lSkillzAction.mu64RoadID = lpRoad->GetId();
                    CGS_ASSERT_AT(lpActionQueue, "lpActionQueue", CGS_ARTIST_FILE, 732);
                    // Cast cited as in ProcessNewRoadScore (BurnoutRoadRulesSkillzAction, DWARF :663, is undeclared):
                    // ARTIST 0x82345958..0x82345968 li r6,0x18 / li r5,0xA9.
                    lpActionQueueImpl->AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lSkillzAction), 169, 24);
                }
            }
        }
    }

    // Merge the received entry into the sender's car record (build a fresh blank entry first).
    BrnStreetData::ChallengeHighScoreEntry lCurrentHighScoreEntry;
    lCurrentHighScoreEntry.Construct();
    if (GetRoadRuleHighScore(lpPersonalBestEvent->mPersonalBestPlayerID, lChallengeIndex, &lCurrentHighScoreEntry))
    {
        lCurrentHighScoreEntry.UpdateEntry(&lPersonalBestScore, 0);
        SetRoadRuleHighScore(lpPersonalBestEvent->mPersonalBestPlayerID, lChallengeIndex, &lCurrentHighScoreEntry);
    }

    // If the sender's record is for the current road, kick a skill update for them.
    CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 1221);   // ARTIST 0x82345A24 (li r5,0x4C5)
    CarData* lpSenderCar = mpScoringSystem->GetCarData(lpPersonalBestEvent->mPersonalBestPlayerID);
    if (lpSenderCar)
    {
        if (lpSenderCar->GetActiveRaceCarIndex() != E_ACTIVE_RACE_CAR_INDEX_INVALID &&
            lChallengeIndex == miCurrentRoadIndex)
        {
            ::EActiveRaceCarIndex leNetworkPlayerActiveRaceCarIndex = GetActiveRaceCarIndex(lpPersonalBestEvent->mPersonalBestPlayerID);
            if (leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                CGS_ASSERT_AT(leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT,
                           "leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 759);
                SendUpdatePlayerSkillsEvent(leNetworkPlayerActiveRaceCarIndex, false);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// ProcessGameEventInputQueuePreWorld. Walk the frame's pre-world game
// events: clear-all, player finalised, network road-rule PB, and the burnout-skillz event.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::ProcessGameEventInputQueuePreWorld(
    const GameStateModuleIO::GameEventQueue* lpEventQueue,
    GameStateModuleIO::GameActionQueue* lpActionQueue,
    ::EActiveRaceCarIndex leLocalPlayersActiveRaceCarIndex)
{
    CGS_ASSERT_AT(lpActionQueue, "lpActionQueue", CGS_ARTIST_FILE, 1049);
    CGS_ASSERT_AT(lpEventQueue, "lpEventQueue", CGS_ARTIST_FILE, 1050);
    CGS_ASSERT_AT(leLocalPlayersActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0,
               "leLocalPlayersActiveRaceCarIndex >= E_ACTIVE_RACE_CAR_INDEX_0", CGS_ARTIST_FILE, 1051);
    CGS_ASSERT_AT(leLocalPlayersActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "leLocalPlayersActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1052);

    const GameEventQueueImpl* lpEventQueueImpl = reinterpret_cast<const GameEventQueueImpl*>(lpEventQueue);

    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventType = lpEventQueueImpl->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent)
    {
        switch (liEventType)
        {
        case GameStateModuleIO::E_EVENT_LOCAL_PLAYER_LEFT_LOBBY: // clear-all
            ClearAllBurnoutSkillzData();
            break;

        case GameStateModuleIO::E_EVENT_ONLINE_PLAYER_FINALISED:
        {
            const GameStateModuleIO::OnlinePlayerFinalisedEvent* lpPlayerFinalisedEvent =
                reinterpret_cast<const GameStateModuleIO::OnlinePlayerFinalisedEvent*>(lpEvent);
            CGS_ASSERT_AT(lpPlayerFinalisedEvent, "lpPlayerFinalisedEvent", CGS_ARTIST_FILE, 1076);

            CarData* lpCarData = mpScoringSystem->GetCarData(lpPlayerFinalisedEvent->mNetworkPlayerID);
            CGS_ASSERT_STREAM_AT(mpScoringSystem->GetBurnoutSkillzData(lpPlayerFinalisedEvent->mNetworkPlayerID),
                                 "Can't find player " << lpPlayerFinalisedEvent->mNetworkPlayerID << " in burnout skills data",
                                 CGS_ARTIST_FILE, 1081);   // ARTIST 0x82345CC4
            lpCarData->ResetRoadRulesScores();

            BurnoutSkillzData* lpSkillzData =
                mpScoringSystem->GetBurnoutSkillzData(leLocalPlayersActiveRaceCarIndex);
            CarData* lpLocalCarData = mpScoringSystem->GetCarData(leLocalPlayersActiveRaceCarIndex);
            CGS_ASSERT_AT(lpSkillzData, "lpSkillzData", CGS_ARTIST_FILE, 1088);
            CGS_ASSERT_AT(lpLocalCarData, "lpCarData", CGS_ARTIST_FILE, 1089);
            if (lpLocalCarData && lpSkillzData)
            {
                // Rebroadcast the local player's skillz totals (DWARF :1055 lAction, AddGameAction<BurnoutSkillzAction>;
                // action 168 / 68 bytes, ARTIST 0x82345DDC..0x82345DEC li r6,0x44 / li r5,0xA8).
                GameStateModuleIO::BurnoutSkillzAction lAction;
                lAction.mNetworkPlayerID = lpPlayerFinalisedEvent->mNetworkPlayerID;
                lAction.meActiveRaceCarIndex = leLocalPlayersActiveRaceCarIndex;
                lAction.mBurnoutSkillzData = *lpSkillzData;
                lAction.miActionFlags = GameStateModuleIO::BurnoutSkillzAction::KI_ACTION_TYPE_SEND_TO_SINGLE_PLAYER;
                lpActionQueue->AddGameAction(lAction);
            }
            break;
        }

        case GameStateModuleIO::E_EVENT_ONLINE_ROAD_RULES_PB_RECV:
            ProcessNetworkRoadRulePB(
                lpActionQueue,
                reinterpret_cast<const GameStateModuleIO::OnlineRoadRulesPersonalBestRecvEvent*>(lpEvent),
                leLocalPlayersActiveRaceCarIndex);
            break;

        case GameStateModuleIO::E_EVENT_ONLINE_NEW_BURNOUT_SKILLZ:
        {
            const GameStateModuleIO::NewRemoteBurnoutSkillzEvent* lpBurnoutSkillzEvent =
                reinterpret_cast<const GameStateModuleIO::NewRemoteBurnoutSkillzEvent*>(lpEvent);
            CGS_ASSERT_AT(lpBurnoutSkillzEvent, "lpBurnoutSkillzEvent", CGS_ARTIST_FILE, 1122);

            ::EActiveRaceCarIndex leNetworkPlayerActiveRaceCarIndex =
                GetActiveRaceCarIndex(lpBurnoutSkillzEvent->mPlayerID);
            if (leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
            {
                CGS_ASSERT_AT(leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT,
                              "leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 1128);

                if (lpBurnoutSkillzEvent->mbInitialData)
                {
                    // DWARF :1096..:1099. ARTIST 0x82345E70..0x82345F8C: the road-rule time/crash records go
                    // through the inlined BurnoutSkillzData::SetBurnoutSkill (slots 12/13, accuracy loaded from
                    // KF_NETWORK_DISTANCE_ACCURACY 0x82020B48 at 0x82345EE8 / 0x82345F54).
                    GameStateModuleIO::BurnoutSkillzAction lBurnoutSkillzAction;
                    BrnStreetData::ChallengeHighScoreEntry lHighScoreEntry;
                    CgsNetwork::PlayerName  lPlayerName;
                    s32                     liScore;

                    lBurnoutSkillzAction.mNetworkPlayerID = lpBurnoutSkillzEvent->mPlayerID;
                    lBurnoutSkillzAction.meActiveRaceCarIndex = leNetworkPlayerActiveRaceCarIndex;
                    lBurnoutSkillzAction.mBurnoutSkillzData = lpBurnoutSkillzEvent->mNewSkillzData;
                    lBurnoutSkillzAction.miActionFlags = GameStateModuleIO::BurnoutSkillzAction::KI_ACTION_TYPE_UPDATED_VALUE;

                    GetRoadRuleHighScore(lpBurnoutSkillzEvent->mPlayerID, miCurrentRoadIndex, &lHighScoreEntry);
                    if (lHighScoreEntry.ContainsData(BrnStreetData::E_SCORE_TYPE_TIME))
                    {
                        lHighScoreEntry.GetScore(BrnStreetData::E_SCORE_TYPE_TIME, &liScore, &lPlayerName);
                        f32 lfTime = static_cast<f32>(liScore) * 0.001f;   // 0x82013F90 (ARTIST 0x82345F00 fmuls)
                        lBurnoutSkillzAction.mBurnoutSkillzData.SetBurnoutSkill(BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_12, lfTime);
                    }
                    if (lHighScoreEntry.ContainsData(BrnStreetData::E_SCORE_TYPE_CRASH))
                    {
                        lHighScoreEntry.GetScore(BrnStreetData::E_SCORE_TYPE_CRASH, &liScore, &lPlayerName);
                        lBurnoutSkillzAction.mBurnoutSkillzData.SetBurnoutSkill(BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_13,
                                                                                 static_cast<f32>(liScore));
                    }
                    lpActionQueue->AddGameAction(lBurnoutSkillzAction);
                }
                else
                {
                    SendUpdatePlayerSkillsEvent(leNetworkPlayerActiveRaceCarIndex, true);
                }
            }
            break;
        }

        default:
            break;
        }

        liEventType = lpEventQueueImpl->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}

// ----------------------------------------------------------------------------
// UpdateLobbyRoadRulesScores. Drain the received road-rules queue,
// merging each remote player's scores into our records and kicking skill updates.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::UpdateLobbyRoadRulesScores(
    const GameStateModuleIO::NetworkToGameStateInterface::RoadRulesReceivedQueue* lpRoadRulesRecvQueue)
{
    CGS_ASSERT_AT(lpRoadRulesRecvQueue, "lpRoadRulesRecvQueue", CGS_ARTIST_FILE, 581);

    // DWARF :541 liIndex; the queue length is re-read each pass (ARTIST 0x8233A9A0 lwz 8(r30)).
    for (s32 liIndex = 0; liIndex < lpRoadRulesRecvQueue->GetLength(); ++liIndex)
    {
        // DWARF :552: a by-value copy of the record (ARTIST 0x8233A734 memcpy 0x108 bytes).
        const BrnNetwork::RoadRulesRecvData lRecvDataEvent = lpRoadRulesRecvQueue->GetEvent(liIndex);

        // DWARF :551 liRecvScoreIndex, :557 lCurrentHighScoreEntry, :558 lNewHighScoreEntry,
        // :559 lChallengeIndex, :560 leScoreType, :561 leNetworkPlayerActiveRaceCarIndex.
        for (s32 liRecvScoreIndex = 0; liRecvScoreIndex < lRecvDataEvent.miNumRoadRulesScoresRecv; ++liRecvScoreIndex)
        {
            BrnStreetData::ChallengeHighScoreEntry lCurrentHighScoreEntry;
            BrnStreetData::ChallengeHighScoreEntry lNewHighScoreEntry;
            CgsNetwork::PlayerName lPlayerName = lRecvDataEvent.mPlayerName;

            BrnNetwork::Road::ChallengeIndex lChallengeIndex = lRecvDataEvent.maRoadRulesData[liRecvScoreIndex].mChallengeIndex;
            // ARTIST 0x8233A760..0x8233A80C: the streamed form (li r5,0x25A) printing the index.
            CGS_ASSERT_STREAM_AT(lChallengeIndex < KI_MAX_CHALLENGES && lChallengeIndex >= 0,
                                 "Invalid Road Index: " << lChallengeIndex, CGS_ARTIST_FILE, 602);

            // Build a high-score entry from the received per-type scores.
            lNewHighScoreEntry.Construct();
            for (BrnStreetData::ScoreType leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                 leScoreType < BrnStreetData::E_SCORE_TYPE_COUNT; leScoreType++)
            {
                if (lRecvDataEvent.maRoadRulesData[liRecvScoreIndex].maScores[leScoreType])
                {
                    lNewHighScoreEntry.SetScore(leScoreType, lRecvDataEvent.maRoadRulesData[liRecvScoreIndex].maScores[leScoreType], &lPlayerName);
                }
            }

            lCurrentHighScoreEntry.Construct();
            if (GetRoadRuleHighScore(lRecvDataEvent.mPlayerID, lChallengeIndex, &lCurrentHighScoreEntry))
            {
                lCurrentHighScoreEntry.UpdateEntry(&lNewHighScoreEntry, 0);
                SetRoadRuleHighScore(lRecvDataEvent.mPlayerID, lChallengeIndex, &lCurrentHighScoreEntry);
            }

            if (lChallengeIndex == miCurrentRoadIndex)
            {
                CGS_ASSERT_AT(mpScoringSystem, "mpScoringSystem", CGS_ARTIST_FILE, 1221);
                CarData* lpCarData = mpScoringSystem->GetCarData(lRecvDataEvent.mPlayerID);
                if (lpCarData)
                {
                    ::EActiveRaceCarIndex leNetworkPlayerActiveRaceCarIndex = lpCarData->GetActiveRaceCarIndex();
                    if (leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                    {
                        CGS_ASSERT_AT(leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT,
                                   "leNetworkPlayerActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 638);
                        SendUpdatePlayerSkillsEvent(leNetworkPlayerActiveRaceCarIndex, false);
                    }
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// UpdateBurnoutSkillzTotals. Recompute the "best of" per-skill totals
// across all active cars, award the per-skill leader a point, and (when a total changes)
// mark the car dirty + notify the achievement manager for the local player.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::UpdateBurnoutSkillzTotals(::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex)
{
    // DWARF locals (BrnBurnoutSkillzManager.cpp:1227..:1233, the arrays sized 9 on the PS3 build): ARTIST sizes the three
    // per-skill arrays at E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT (11) and walks the skills with the enum's inlined
    // postfix tripwire (BrnBurnoutSkillzData.h:109) and the cars with BurnoutConstants.h:39's.
    ::EActiveRaceCarIndex leActiveRaceCarIndex;
    BurnoutSkillzData::EBurnoutSkillType leSkillType;
    f32                   lafNewRecord[BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT];
    ::EActiveRaceCarIndex laeRecordHolder[BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT];
    f32                   lafNewTotals[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    BurnoutSkillzData*    lapBurnoutSkillzData[E_ACTIVE_RACE_CAR_INDEX_COUNT];
    bool                  labRecordShared[BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT];

    for (leSkillType = BurnoutSkillzData::E_BURNOUT_SKILL_START;
         leSkillType < BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT; leSkillType++)
    {
        laeRecordHolder[leSkillType]  = ::E_ACTIVE_RACE_CAR_INDEX_INVALID;
        lafNewRecord[leSkillType]     = 0.0f;
        labRecordShared[leSkillType]  = false;
    }

    for (leActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        lafNewTotals[leActiveRaceCarIndex]          = 0.0f;
        lapBurnoutSkillzData[leActiveRaceCarIndex]  = mpScoringSystem->GetBurnoutSkillzData(leActiveRaceCarIndex);
    }

    // Find the leader (and ties) for each skill.
    for (leActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        if (lapBurnoutSkillzData[leActiveRaceCarIndex])
        {
            for (leSkillType = BurnoutSkillzData::E_BURNOUT_SKILL_START;
                 leSkillType < BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT; leSkillType++)
            {
                const f32 lfSkillValue = lapBurnoutSkillzData[leActiveRaceCarIndex]->GetBurnoutSkill(leSkillType);
                if (lfSkillValue > 0.0f)
                {
                    if (lfSkillValue == lafNewRecord[leSkillType] &&
                        laeRecordHolder[leSkillType] != ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
                    {
                        labRecordShared[leSkillType] = true;
                    }
                    if (lfSkillValue > lafNewRecord[leSkillType] ||
                        laeRecordHolder[leSkillType] == ::E_ACTIVE_RACE_CAR_INDEX_INVALID)
                    {
                        lafNewRecord[leSkillType]    = lfSkillValue;
                        laeRecordHolder[leSkillType] = leActiveRaceCarIndex;
                        labRecordShared[leSkillType] = false;
                    }
                }
            }
        }
    }

    // Award an outright leader (non-tie) one point per skill.
    for (leSkillType = BurnoutSkillzData::E_BURNOUT_SKILL_START;
         leSkillType < BurnoutSkillzData::E_BURNOUT_SKILL_TO_SEND_VIA_NETWORK_COUNT; leSkillType++)
    {
        if (laeRecordHolder[leSkillType] != ::E_ACTIVE_RACE_CAR_INDEX_INVALID && !labRecordShared[leSkillType])
        {
            lafNewTotals[laeRecordHolder[leSkillType]] += 1.0f;
        }
    }

    // Push any changed total into the per-car skillz record (SetBurnoutSkill rounds it), mark the car dirty, and
    // notify the achievement manager for the local player.
    for (leActiveRaceCarIndex = ::E_ACTIVE_RACE_CAR_INDEX_0;
         leActiveRaceCarIndex < ::E_ACTIVE_RACE_CAR_INDEX_COUNT; leActiveRaceCarIndex++)
    {
        if (lapBurnoutSkillzData[leActiveRaceCarIndex])
        {
            const f32 lfOldTotal = lapBurnoutSkillzData[leActiveRaceCarIndex]->GetBurnoutSkill(
                BurnoutSkillzData::E_BURNOUT_SKILL_TOTAL);
            if (lafNewTotals[leActiveRaceCarIndex] != lfOldTotal)
            {
                lapBurnoutSkillzData[leActiveRaceCarIndex]->SetBurnoutSkill(
                    BurnoutSkillzData::E_BURNOUT_SKILL_TOTAL, lafNewTotals[leActiveRaceCarIndex]);
                mabDirtyFlags.SetBit(leActiveRaceCarIndex);
                maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] |= 4u;
                if (leActiveRaceCarIndex == leLocalPlayerActiveRaceCarIndex)
                {
                    mpAchievementManager->OnFreeburnSkillzTotalChange(mpScoringSystem->GetNumberOfNetworkPlayers(),
                                                                      lafNewTotals[leActiveRaceCarIndex]);
                }
            }
        }
    }
}

// ----------------------------------------------------------------------------
// AreAllCarWheelsOnTheGround (DWARF BrnBurnoutSkillzManager.h:112; ARTIST inlines it into PreWorldUpdate
// 0x8234D684..0x8234D6B8, testing the wheel records at +0x98, +0x178, +0x28, +0x108 in that order).
// ----------------------------------------------------------------------------
inline bool BurnoutSkillzManager::AreAllCarWheelsOnTheGround(const BrnPhysics::Vehicle::RaceCarState* lpRaceCarState)
{
    return lpRaceCarState->maWheels[1].mRoadContact.mbIsOnGround &&
           lpRaceCarState->maWheels[3].mRoadContact.mbIsOnGround &&
           lpRaceCarState->maWheels[0].mRoadContact.mbIsOnGround &&
           lpRaceCarState->maWheels[2].mRoadContact.mbIsOnGround;
}

// ----------------------------------------------------------------------------
// PreWorldUpdate. The per-frame pre-world entry point: drain the input
// queues, flush any buffered road score, run boost-chain / skillz-total updates while the
// player is alive and grounded, and finally broadcast every dirty car's skillz update.
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::PreWorldUpdate(
    const GameStateModuleIO::PreWorldInputBuffer* lpInput,
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface,
    GameStateModuleIO::OutputBuffer* lpOutput,
    bool lbExitingFreeburnLobby)
{
    CGS_ASSERT_AT(lpActiveCarInterface, "lpActiveCarInterface", CGS_ARTIST_FILE, 159);
    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 160);
    CGS_ASSERT_AT(lpActiveCarInterface, "lpActiveCarInterface", CGS_ARTIST_FILE, 163);

    ::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex =
        lpActiveCarInterface->GetPlayerActiveRaceCarIndex();   // its own :980 assert is inlined once (ARTIST 0x8234D4B8)
    CGS_ASSERT_AT(leLocalPlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID &&
               leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT,
               "( leLocalPlayerActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID ) && ( leLocalPlayerActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT )", CGS_ARTIST_FILE, 165);

    ProcessGameEventInputQueuePreWorld(lpInput->GetGameEventQueue(), lpOutput->GetGameActionQueue(),
                                       leLocalPlayerActiveRaceCarIndex);
    UpdateLobbyRoadRulesScores(lpInput->GetNetworkToGameStateInterface()->GetRoadRulesReceivedQueue());

    // Flush a buffered road score (unless we are leaving the lobby).
    if (!lbExitingFreeburnLobby && mBufferedScoreChallengeIndex != BrnStreetData::KI_INVALID_ROAD_INDEX)
    {
        CGS_ASSERT_AT(meBufferedScoreType != BrnStreetData::E_SCORE_TYPE_COUNT,
                   "meBufferedScoreType != BrnStreetData::E_SCORE_TYPE_COUNT", CGS_ARTIST_FILE, 182);
        CGS_ASSERT_AT(mBufferedChallengeScore.ContainsData(BrnStreetData::E_SCORE_TYPE_COUNT),
                   "mBufferedChallengeScore.ContainsData()", CGS_ARTIST_FILE, 183);
        ProcessNewRoadScore(lpOutput, mBufferedChallengeScore, meBufferedScoreType,
                            mBufferedScoreChallengeIndex, leLocalPlayerActiveRaceCarIndex);
        mBufferedChallengeScore.Construct();
        mBufferedScoreChallengeIndex = BrnStreetData::KI_INVALID_ROAD_INDEX;   // ARTIST 0x8234D5FC loads 0x820A766C
        meBufferedScoreType = BrnStreetData::E_SCORE_TYPE_COUNT;
    }

    // DWARF :156 lpRaceCarState; ARTIST 0x8234D610..0x8234D614 calls GetRaceCarState(leLocalPlayerActiveRaceCarIndex).
    const RaceCarState* lpRaceCarState = lpActiveCarInterface->GetRaceCarState(leLocalPlayerActiveRaceCarIndex);
    CGS_ASSERT_AT(lpRaceCarState, "lpRaceCarState", CGS_ARTIST_FILE, 198);

    // The single byte the console tests here is element +0x44A, mbCrashing -- not the reset flag.
    if (lpRaceCarState->mbCrashing)
    {
        miCurrentTrafficChain = 0;
        miCurrentBoostChains = 0;
        mfCurrentTimeInAir = 0.0f;
        mbIsInCrashedState = true;
        return;
    }

    if (mbIsInCrashedState)
    {
        // Wait until all four wheels are back on the ground before resuming skill earning
        // (DWARF's call list for PreWorldUpdate names AreAllCarWheelsOnTheGround).
        if (!AreAllCarWheelsOnTheGround(lpRaceCarState))
        {
            return;
        }
        mbIsInCrashedState = false;
    }

    BurnoutSkillzData* lpSkillzData = mpScoringSystem->GetBurnoutSkillzData(leLocalPlayerActiveRaceCarIndex);
    if (lpSkillzData)
    {
        UpdateBoostChains(lpSkillzData, lpActiveCarInterface, leLocalPlayerActiveRaceCarIndex);
    }

    // If any car is dirty (the +0x90 bit set, not the per-car flag words), recompute the
    // cross-car totals.
    if (!mabDirtyFlags.IsZero())
    {
        UpdateBurnoutSkillzTotals(leLocalPlayerActiveRaceCarIndex);
    }

    // Broadcast every dirty car's skillz update (action 168 / 68 bytes), clearing its bit. DWARF :155
    // lDirtyFlagIterator; ARTIST expands Begin / != / ++ / GetIndex / UnSetBit with the header's own asserts.
    CgsContainers::FastBitArray<E_ACTIVE_RACE_CAR_INDEX_COUNT>::Iterator lDirtyFlagIterator;
    for (lDirtyFlagIterator = mabDirtyFlags.Begin();
         lDirtyFlagIterator != mabDirtyFlags.End();
         ++lDirtyFlagIterator)
    {
        // DWARF :240 / :241.
        ::EActiveRaceCarIndex leActiveRaceCarIndex = static_cast<::EActiveRaceCarIndex>(lDirtyFlagIterator.GetIndex());
        CarData* lpCarData = mpScoringSystem->GetCarData(leActiveRaceCarIndex);
        if (lpCarData)
        {
            // DWARF :251.
            const BurnoutSkillzData* lpBurnoutSkillzData = mpScoringSystem->GetBurnoutSkillzData(leActiveRaceCarIndex);
            if (lpBurnoutSkillzData)
            {
                // DWARF :258..:261. ARTIST 0x8234D928..0x8234DB24: the post is the inlined AddGameAction
                // (li r6,0x44 / li r5,0xA8) and GetRoadRuleHighScore's result is not tested.
                GameStateModuleIO::BurnoutSkillzAction lBurnoutSkillzAction;
                BrnStreetData::ChallengeHighScoreEntry lHighScoreEntry;
                CgsNetwork::PlayerName                 lPlayerName;
                s32                                    liScore;

                lBurnoutSkillzAction.meActiveRaceCarIndex = leActiveRaceCarIndex;
                lBurnoutSkillzAction.mNetworkPlayerID = lpCarData->GetNetworkPlayerID();
                lBurnoutSkillzAction.mBurnoutSkillzData = *lpBurnoutSkillzData;
                lBurnoutSkillzAction.miActionFlags = maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex];

                GetRoadRuleHighScore(lBurnoutSkillzAction.mNetworkPlayerID, miCurrentRoadIndex, &lHighScoreEntry);
                if (lHighScoreEntry.ContainsData(BrnStreetData::E_SCORE_TYPE_TIME))
                {
                    lHighScoreEntry.GetScore(BrnStreetData::E_SCORE_TYPE_TIME, &liScore, &lPlayerName);
                    f32 lfTime = static_cast<f32>(liScore) * 0.001f;   // ARTIST 0x8234D9C0 fmuls by 0x82013F90
                    lBurnoutSkillzAction.mBurnoutSkillzData.SetBurnoutSkill(BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_12, lfTime);
                }
                if (lHighScoreEntry.ContainsData(BrnStreetData::E_SCORE_TYPE_CRASH))
                {
                    lHighScoreEntry.GetScore(BrnStreetData::E_SCORE_TYPE_CRASH, &liScore, &lPlayerName);
                    lBurnoutSkillzAction.mBurnoutSkillzData.SetBurnoutSkill(BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_13,
                                                                             static_cast<f32>(liScore));
                }

                maiBurnoutSkillsUpdatedFlags[leActiveRaceCarIndex] = 0;
                mabDirtyFlags.UnSetBit(leActiveRaceCarIndex);   // ARTIST 0x8234DA4C: the int overload (assert h:452)
                lpOutput->GetGameActionQueue()->AddGameAction(lBurnoutSkillzAction);
            }
        }
    }
}

// ----------------------------------------------------------------------------
// PostWorldUpdate. The per-frame post-world entry point. Resolves the
// local player's active-race-car index from the post-world input buffer's active-car output
// interface, looks up that car's skillz record, feeds the frame's post-world game events into
// it, then banks the car's takedown count into skill slot 9. Returns nothing (the original
// header spells it UpdatePostWorld).
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::PostWorldUpdate(
    const GameStateModuleIO::PostWorldInputBuffer* lpInput)
{
    CGS_ASSERT_AT(lpInput, "lpInput", CGS_ARTIST_FILE, 314);

    // The active-car output interface lives inside the post-world input buffer.
    const BrnWorld::RaceCarEntityModuleIO::RCEntityActiveRaceCarOutputInterface* lpActiveCarInterface =
        lpInput->GetActiveRaceCarOutputInterface();
    // The "Player car index hasn't been set" assert (BrnRaceCarEntityModuleOutputInterface.h:980, ARTIST 0x8233A5BC)
    // is the accessor's own, inlined once; ARTIST has no mpScoringSystem test before the lookup (0x8233A5D8).
    ::EActiveRaceCarIndex leLocalPlayerActiveRaceCarIndex =
        lpActiveCarInterface->GetPlayerActiveRaceCarIndex();
    BurnoutSkillzData* lpSkillzData =
        mpScoringSystem->GetBurnoutSkillzData(leLocalPlayerActiveRaceCarIndex);
    if (lpSkillzData)
    {
        ProcessGameEventInputQueuePostWorld(lpSkillzData, lpInput->GetActiveRaceCarOutputInterface(),
                                            lpInput->GetGameEventQueue(),
                                            leLocalPlayerActiveRaceCarIndex);

        // Bank the car's takedown count (CarScoreData +0x4C) into skill 9, one of this build's
        // two extra scoring skills (the enum has no name for it; 11 is the TOTAL that
        // UpdateBurnoutSkillzTotals owns).
        CarData* lpCarData = mpScoringSystem->GetCarData(leLocalPlayerActiveRaceCarIndex);
        if (lpCarData)
        {
            const s32 liTakedowns = lpCarData->GetScoreData()->GetTakedowns();
            SetNewSkillIfGreater(static_cast<BurnoutSkillzData::EBurnoutSkillType>(9), lpSkillzData,
                                 leLocalPlayerActiveRaceCarIndex, static_cast<f32>(liTakedowns));
        }
    }
}

// ----------------------------------------------------------------------------
// BufferNewRoadScore. Inlined into OnlineFreeBurnLobbyMode::BufferNewRoadScore: hold the score
// until the next PreWorldUpdate hands it to ProcessNewRoadScore. Store order is the console's
// (score, then +0x6C type, then +0x68 index).
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::BufferNewRoadScore(BrnStreetData::ChallengePlayerScoreEntry lChallengeScore,
                                              BrnStreetData::ScoreType leScoreType,
                                              BrnNetwork::Road::ChallengeIndex liChallengeIndex)
{
    mBufferedChallengeScore.Construct();
    mBufferedChallengeScore.Copy(&lChallengeScore);
    meBufferedScoreType          = leScoreType;
    mBufferedScoreChallengeIndex = liChallengeIndex;
}

// ----------------------------------------------------------------------------
// OnModeEnd. Inlined into ModeManager::SendModeStopMessages, which passes the same flag it hands
// ScoringSystem::ClearData. When set, the buffered road score is dropped: the type goes back to
// the E_SCORE_TYPE_COUNT sentinel and the index to -1 (a rodata word that reads -1, not an
// immediate).
// ----------------------------------------------------------------------------
void BurnoutSkillzManager::OnModeEnd(bool lbExitingFreeburnLobby)
{
    if (lbExitingFreeburnLobby)
    {
        mBufferedChallengeScore.Construct();
        meBufferedScoreType          = BrnStreetData::E_SCORE_TYPE_COUNT;   // == 2
        mBufferedScoreChallengeIndex = -1;
    }
}

} // namespace BrnGameState

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNRACECARENTITYMODULEOUTPUTINTERFACE
