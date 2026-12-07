// BrnGuiEventRoadRuleUpcomingRoads.cpp -- the road-rule GUI event family TU.
// Reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   BrnGui::GuiEventRoadRuleUpcomingRoads::ConvertGamestateEnumToGuiEnum (export truncated to ConvertG) @ 0x824F6170
//   BrnGui::GuiEventRoadRuleEnter::Construct()                  @ 0x824F60B8
//   BrnGui::GuiEventRoadRuleUpcomingRoads::Construct()          @ 0x824F6108
//
// H2 (2026-08-25): this TU's old local header declared its OWN
// `GuiEventRoadRuleUpcomingRoads : CgsModule::Event` -- an ODR fork of the full
// BrnGuiEventTypeDefs.h struct (the documented fork hazard, caught before mounting).
// The header is retired; this TU now works against the single TypeDefs home, and the
// two default Constructs (both this family's reset paths, called by
// RoadRuleComponent's Construct / HandleLeaveRoadEvent / ShowUpcomingRoads) land here.
//
// Maps a 3-valued game-state enum to this event's road category id. Two non-fatal
// guards bracket the switch:
//
//   1. if !(luGameState in [0,2]):  build "Invalid enum after cast - original value was
//      <v>, cast to <v>\n" into the assert buffer and fire (DWARF :513).
//   2. switch: 0 -> return 0; 1 -> return 2; 2 -> return 1; default: build
//      "Invalid gamestate enum (<v>)\n" and fire (DWARF :539), then fall through to
//      return 0.
//
// The X360 builds each assert message by streaming the runtime value through a
// CgsDev::StrStream over the shared assert message buffer; reproduced here with the
// same stream so the formatted value is preserved; the file and line are ARTIST's.

#include <cstring>
#include "GameSource/Gui/Events/BrnGuiEventRoadRuleData.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"               // the single struct home (fork retired)

#include "GameShared/GameClasses/Core/CgsAssert.h"            // CgsDev::Assert::Begin/Fire/End
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream
#include "SharedClasses/StreetData/BrnStreetData.h"           // KI_INVALID_ROAD_INDEX (dword_820A766C)

// ARTIST's ConvertGamestateEnumToGuiEnum asserts report BrnGuiEventTypeDefs.cpp:513 / :539 (r4 = 0x82072800 in
// 0x824F6170): the function's DWARF home is that file (cpp:506), not this one.
#define CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP "..\\..\\..\\GameSource\\Gui/BrnGuiEventTypeDefs.cpp"

namespace BrnGui
{

// @ 0x824F60B8 -- reset the enter payload. The X360 loop zeroes, per score type: the
// friend-name lead byte (+0x4C+16i), the AI-leader qword (+0x08+8i), the ACTIVE
// leader word (+0x18+4i), the challenge flag (+0x6C+i) and the ACTIVE best value
// (+0x30+4i); then the road id and the road index. The offline/online mirrors are
// deliberately NOT touched (they survive a reset).
void GuiEventRoadRuleEnter::Construct()
{
    for ( s32 liType = 0; liType < BrnStreetData::E_SCORE_TYPE_COUNT; ++liType )
    {
        maFriendLeader[liType].macName[0] = '\0';
        maAILeaderId[liType]              = 0;
        maeRoadRuleLeaderType[liType]     = E_ROADRULELEADERTYPE_AI;
        mabChallenge[liType]              = false;
        maiBestValues[liType]             = 0;
    }
    mRoadId     = 0;
    miRoadIndex = 0;
}

// @ 0x824F6108 -- reset the upcoming-roads payload. Per side: zero the ACTIVE leader
// pair (+0x30+8s), the road id, the road state; turning index := KI_INVALID_ROAD_INDEX
// (the X360 loads the shared -1 global dword_820A766C); zero the entrance position.
// Then current sign state := E_ROADSTATE_COUNT (3) and current index := -1. The
// offline/online leader mirrors are deliberately NOT touched.
void GuiEventRoadRuleUpcomingRoads::Construct()
{
    for ( s32 liSide = 0; liSide < E_ROAD_COUNT; ++liSide )
    {
        // DWARF BrnGuiEventTypeDefs.cpp:323 liType; the DecFIGS PS3 body (0x5386E0) loops it.
        for ( s32 liType = 0; liType < BrnStreetData::E_SCORE_TYPE_COUNT; ++liType )
        {
            maaeLeaderTypes[liSide][liType] = E_ROADRULELEADERTYPE_AI;
        }
        mRoadIds[liSide]             = 0;
        meRoadStates[liSide]         = E_ROADSTATE_NORMAL;
        maiTurningRoadIndices[liSide] = BrnStreetData::KI_INVALID_ROAD_INDEX;
        maRoadEntrancePosition[liSide].SetZero();
    }
    meCurrentSignState = E_ROADSTATE_COUNT;
    miCurrentRoadIndex = BrnStreetData::KI_INVALID_ROAD_INDEX;
}

// @ 0x824F6170 (DWARF BrnGuiEventTypeDefs.cpp:506; the `this` in r3 is unused, the value arrives in r4)
// Maps the game action's sign state (UpcomingRoadChangeAction::ESignState, DWARF BrnGameActions.h:4829: GREEN 0, RED 1,
// FLASHING 2; the tree's action keeps the three states as s32) to the GUI road state: GREEN -> NORMAL (0),
// RED -> WRONG (2), FLASHING -> SUGGESTED (1). The two locals are DWARF's leGamestateEnum (:508) and leGuiEnum (:515).
GuiEventRoadRuleUpcomingRoads::ERoadState
GuiEventRoadRuleUpcomingRoads::ConvertGamestateEnumToGuiEnum( s32 liCastGamestateEnum )
{
    const s32 leGamestateEnum = liCastGamestateEnum;
    // ARTIST 0x824F6198 `cmpwi 0 ; blt`, `cmpwi 3 ; blt`: a signed range test, text built at :513.
    CGS_ASSERT_STREAM_AT( leGamestateEnum >= 0 && leGamestateEnum < 3,
        "Invalid enum after cast - original value was " << liCastGamestateEnum
        << ", cast to " << leGamestateEnum << "\n",
        CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 513 );

    // ARTIST returns GREEN (0x824F625C `blt`) and the failed default through the one `mr r3,r23` of the hoisted zero:
    // both arms assign E_ROADSTATE_NORMAL.
    ERoadState leGuiEnum;
    switch ( leGamestateEnum )
    {
        case 0:
            leGuiEnum = E_ROADSTATE_NORMAL;
            break;
        case 1:
            leGuiEnum = E_ROADSTATE_WRONG;
            break;
        case 2:
            leGuiEnum = E_ROADSTATE_SUGGESTED;
            break;
        default:
            CGS_FAIL_STREAM_AT( "Invalid gamestate enum (" << leGamestateEnum << ")\n",
                CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 539 );
            leGuiEnum = E_ROADSTATE_NORMAL;
            break;
    }
    return leGuiEnum;
}

} // namespace BrnGui

namespace BrnGui {
// ARTIST 0x82504718. Comparisons use (candidate, current best), except the
// online tie test, which deliberately gives a tied personal best to the player.
void GuiEventRoadRuleEnter::SetupRoadRule(const RoadRulesEnterRoadAction* action, BrnStreetData::ScoreType type)
{
    using BrnStreetData::ChallengeData;
    maeRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_AI;
    action->mParScores.GetScore(type, &maiBestValues[type], &maAILeaderId[type]);
    maeOfflineRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_AI;
    action->mParScores.GetScore(type, &maiBestOfflineValues[type], &maAILeaderId[type]);
    maiBestOnlineValues[type] = 0;
    maeOnlineRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_FRIEND;
    maAILeaderId[type] = action->maParRivalIds[type];
    if (action->mFriendScores.ContainsData(type))
    {
        s32 score; CgsNetwork::PlayerName name;
        action->mFriendScores.GetScore(type, &score, &name);
        std::memcpy(&maFriendLeader[type], &name, sizeof(name));
        if (ChallengeData::CompareScores(type, score, maiBestValues[type]) < 0)
        {
            maiBestValues[type] = score;
            maeRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_FRIEND;
        }
        maiBestOnlineValues[type] = score;
    }
    else
    {
        CgsNetwork::PlayerName name;
        name.Construct(type == BrnStreetData::E_SCORE_TYPE_TIME ? "HUD_NOTIME" : "HUD_NOCRASH");
        std::memcpy(&maFriendLeader[type], &name, sizeof(name));
    }
    if (action->mUserScores.ContainsData(type))
    {
        const s32 score = action->mUserScores.GetScore(type);
        if (ChallengeData::CompareScores(type, score, maiBestValues[type]) < 0)
        {
            maiBestValues[type] = score;
            maeRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_PLAYER;
        }
        if (ChallengeData::CompareScores(type, score, maiBestOfflineValues[type]) < 0)
        {
            maeOfflineRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_PLAYER;
            maiBestOfflineValues[type] = score;
        }
        if (!action->mFriendScores.ContainsData(type) ||
            ChallengeData::CompareScores(type, maiBestOnlineValues[type], score) >= 0)
        {
            maeOnlineRoadRuleLeaderType[type] = E_ROADRULELEADERTYPE_PLAYER;
            maiBestOnlineValues[type] = score;
        }
    }
}

// ARTIST sub_8250B9E0 (the action constructor).
void GuiEventRoadRuleEnter::Construct(const RoadRulesEnterRoadAction* action)
{
    SetupRoadRule(action, BrnStreetData::E_SCORE_TYPE_CRASH);
    SetupRoadRule(action, BrnStreetData::E_SCORE_TYPE_TIME);
    mRoadId = action->mRoadId;
    miRoadIndex = action->miRoadIndex;
}

// ARTIST 0x82504B78.
void GuiEventRoadRuleUpcomingRoads::FindRoadRuler(ERoadSide side,
    const UpcomingRoadChangeAction* action, BrnStreetData::ScoreType type)
{
    using BrnStreetData::ChallengeData;
    const BrnStreetData::ChallengeParScoresEntry& par =
        side == E_ROAD_LEFT ? action->mLeftParScore : action->mRightParScore;
    const BrnStreetData::ChallengeHighScoreEntry& friends =
        side == E_ROAD_LEFT ? action->mLeftFriendHighScore : action->mRightFriendHighScore;
    const BrnStreetData::ChallengePlayerScoreEntry& user =
        side == E_ROAD_LEFT ? action->mLeftUserScore : action->mRightUserScore;
    CGS_ASSERT(par.ContainsData(type), "Failed to find road rule scores for upcoming road");
    maaeLeaderTypes[side][type] = E_ROADRULELEADERTYPE_AI;
    s32 parScore; CgsID rival;
    par.GetScore(type, &parScore, &rival);
    s32 bestScore = parScore, friendScore = 0;
    if (friends.ContainsData(type))
    {
        CgsNetwork::PlayerName name;
        friends.GetScore(type, &friendScore, &name);
        if (ChallengeData::CompareScores(type, friendScore, bestScore) < 0)
        {
            bestScore = friendScore;
            maaeLeaderTypes[side][type] = E_ROADRULELEADERTYPE_FRIEND;
        }
    }
    if (user.ContainsData(type))
    {
        const s32 score = user.GetScore(type);
        if (ChallengeData::CompareScores(type, score, bestScore) < 0)
            maaeLeaderTypes[side][type] = E_ROADRULELEADERTYPE_PLAYER;
        maaeOfflineLeaderTypes[side][type] = ChallengeData::CompareScores(type, score, parScore) < 0
            ? E_ROADRULELEADERTYPE_PLAYER : E_ROADRULELEADERTYPE_AI;
        maaeOnlineLeaderTypes[side][type] = friends.ContainsData(type) && ChallengeData::CompareScores(type, friendScore, score) < 0
            ? E_ROADRULELEADERTYPE_FRIEND : E_ROADRULELEADERTYPE_PLAYER;
    }
    else
    {
        maaeOfflineLeaderTypes[side][type] = E_ROADRULELEADERTYPE_AI;
        maaeOnlineLeaderTypes[side][type] = E_ROADRULELEADERTYPE_FRIEND;
    }
}

// ARTIST sub_8250BA98.
void GuiEventRoadRuleUpcomingRoads::Construct(const UpcomingRoadChangeAction* action)
{
    CGS_ASSERT(action != 0, "lpGamePlayAction");
    mRoadIds[0] = action->mLeftRoadId;
    mRoadIds[1] = action->mRightRoadId;
    for (s32 i = 0; i < 2; ++i)
    {
        const bool interstate = i == 0 ? action->mu8LeftRoadIsInterstate != 0 : action->mu8RightRoadIsInterstate != 0;
        if (interstate) meRoadStates[i] = E_ROADSTATE_NORMAL;
        else
        {
            meRoadStates[i] = ConvertGamestateEnumToGuiEnum(i == 0 ? action->miLeftRoadHighlightState : action->miRightRoadHighlightState);
            if (mRoadIds[i] != 0)
            {
                FindRoadRuler(static_cast<ERoadSide>(i), action, BrnStreetData::E_SCORE_TYPE_TIME);
                FindRoadRuler(static_cast<ERoadSide>(i), action, BrnStreetData::E_SCORE_TYPE_CRASH);
            }
        }
    }
    meCurrentSignState = ConvertGamestateEnumToGuiEnum(action->miCurrentRoadHighlightState);
    maRoadEntrancePosition[0] = action->mJunctionPosition;
    maRoadEntrancePosition[1] = action->mSecondJunctionPosition;
    miCurrentRoadIndex = action->miCurrentRoadIndex;
    maiTurningRoadIndices[0] = action->miLeftRoadIndex;
    maiTurningRoadIndices[1] = action->miRightRoadIndex;
}
}

namespace BrnGui {
// ARTIST 0x82504A08, scores for the map's current-road panel.
void GuiEventRoadRuleData::Construct(const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction* action)
{
    CGS_ASSERT_AT(action != 0, "lpGamePlayAction", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 271);
    mRoadID = action->mRoadId;
    for (s32 i = 0; i < 2; ++i)
    {
        const BrnStreetData::ScoreType type = static_cast<BrnStreetData::ScoreType>(i);
        GuiEventRoadRuleData::RoadRuleType& rule = mRules[i];
        rule.mFriendName.Construct("");
        rule.mRivalId = 0;
        rule.maiScores[0] = rule.maiScores[1] = rule.maiScores[2] = 0;
        if (action->mParScores.ContainsData(type))
        {
            CgsID rival;
            action->mParScores.GetScore(type, &rule.maiScores[0], &rival);
            rule.mRivalId = action->maParRivalIds[i];
        }
        if (action->mUserScores.ContainsData(type)) rule.maiScores[1] = action->mUserScores.GetScore(type);
        if (action->mFriendScores.ContainsData(type))
            action->mFriendScores.GetScore(type, &rule.maiScores[2], &rule.mFriendName);
    }
}
}

namespace BrnGui {
// The target panel's leader and best for one score type: AI (the running best starts at the
// worst possible time, or zero crash), then the friend best if it beats that (its name goes
// straight into the leader slot), then the local player's best if it beats the result.
void GuiEventRoadRuleUpdateTargetScores::SetupRoadRule(const RoadRulesUpdateTargetScoreAction* lpAction,
                                                       BrnStreetData::ScoreType leType)
{
    using BrnStreetData::ChallengeData;
    maeRoadRuleLeaderType[leType] = E_ROADRULELEADERTYPE_AI;
    if (leType == BrnStreetData::E_SCORE_TYPE_TIME)
    {
        maiBestValues[leType] = 0x7FFFFFFF;
    }
    else
    {
        maiBestValues[leType] = 0;
    }

    if (lpAction->mFriendScores.ContainsData(leType))
    {
        s32 liFriendScore;
        lpAction->mFriendScores.GetScore(leType, &liFriendScore, &maFriendLeader[leType]);
        if (ChallengeData::CompareScores(leType, liFriendScore, maiBestValues[leType]) < 0)
        {
            maiBestValues[leType]         = liFriendScore;
            maeRoadRuleLeaderType[leType] = E_ROADRULELEADERTYPE_FRIEND;
        }
    }

    if (lpAction->mUserScores.ContainsData(leType))
    {
        const s32 liUserScore = lpAction->mUserScores.GetScore(leType);
        if (ChallengeData::CompareScores(leType, liUserScore, maiBestValues[leType]) < 0)
        {
            maiBestValues[leType]         = liUserScore;
            maeRoadRuleLeaderType[leType] = E_ROADRULELEADERTYPE_PLAYER;
        }
    }
}

// Crash first, then time, then the road id.
void GuiEventRoadRuleUpdateTargetScores::Construct(const RoadRulesUpdateTargetScoreAction* lpAction)
{
    SetupRoadRule(lpAction, BrnStreetData::E_SCORE_TYPE_CRASH);
    SetupRoadRule(lpAction, BrnStreetData::E_SCORE_TYPE_TIME);
    mRoadId = lpAction->mRoadId;
}
}
