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
// The name shown when no friend holds the rule, by score type (0x82F27EE8).
const char* GuiEventRoadRuleEnter::KAC_DEFAULT_RULE_STRINGIDS[BrnStreetData::E_SCORE_TYPE_COUNT] =
{
    "HUD_NOTIME",
    "HUD_NOCRASH",
};

// ARTIST 0x82504718 (DWARF BrnGuiEventTypeDefs.cpp:113). Comparisons use (candidate, current best), except the
// online tie test, which deliberately gives a tied personal best to the player.
void GuiEventRoadRuleEnter::SetupRoadRule(const RoadRulesEnterRoadAction* lpGamePlayAction, BrnStreetData::ScoreType leRoadRuleType)
{
    using BrnStreetData::ChallengeData;

    maeRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_AI;
    lpGamePlayAction->mParScores.GetScore(leRoadRuleType, &maiBestValues[leRoadRuleType], &maAILeaderId[leRoadRuleType]);

    maeOfflineRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_AI;
    lpGamePlayAction->mParScores.GetScore(leRoadRuleType, &maiBestOfflineValues[leRoadRuleType], &maAILeaderId[leRoadRuleType]);

    maeOnlineRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_FRIEND;
    maiBestOnlineValues[leRoadRuleType]         = 0;

    maAILeaderId[leRoadRuleType]                = lpGamePlayAction->maParRivalIds[leRoadRuleType];

    if (lpGamePlayAction->mFriendScores.ContainsData(leRoadRuleType))
    {
        s32 liFriendBest;   // DWARF cpp:130
        lpGamePlayAction->mFriendScores.GetScore(leRoadRuleType, &liFriendBest, &maFriendLeader[leRoadRuleType]);
        if (ChallengeData::CompareScores(leRoadRuleType, liFriendBest, maiBestValues[leRoadRuleType]) < 0)
        {
            maiBestValues[leRoadRuleType]         = liFriendBest;
            maeRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_FRIEND;
        }
        maiBestOnlineValues[leRoadRuleType] = liFriendBest;
    }
    else
    {
        maFriendLeader[leRoadRuleType].Construct(KAC_DEFAULT_RULE_STRINGIDS[leRoadRuleType]);
    }

    if (lpGamePlayAction->mUserScores.ContainsData(leRoadRuleType))
    {
        const s32 liUserBest = lpGamePlayAction->mUserScores.GetScore(leRoadRuleType);   // DWARF cpp:149
        if (ChallengeData::CompareScores(leRoadRuleType, liUserBest, maiBestValues[leRoadRuleType]) < 0)
        {
            maiBestValues[leRoadRuleType]         = liUserBest;
            maeRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
        }
        if (ChallengeData::CompareScores(leRoadRuleType, liUserBest, maiBestOfflineValues[leRoadRuleType]) < 0)
        {
            maeOfflineRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
            maiBestOfflineValues[leRoadRuleType]         = liUserBest;
        }
        if (!lpGamePlayAction->mFriendScores.ContainsData(leRoadRuleType) ||
            ChallengeData::CompareScores(leRoadRuleType, maiBestOnlineValues[leRoadRuleType], liUserBest) >= 0)
        {
            maeOnlineRoadRuleLeaderType[leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
            maiBestOnlineValues[leRoadRuleType]         = liUserBest;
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

// ARTIST 0x82504B78 (DWARF BrnGuiEventTypeDefs.cpp:405).
void GuiEventRoadRuleUpcomingRoads::FindRoadRuler(ERoadSide leRoadSide,
    const UpcomingRoadChangeAction* lpGamePlayAction, BrnStreetData::ScoreType leRoadRuleType)
{
    using BrnStreetData::ChallengeData;

    const BrnStreetData::ChallengeParScoresEntry*   lpParScores;      // DWARF cpp:407
    const BrnStreetData::ChallengeHighScoreEntry*   lpFriendScores;   // DWARF cpp:408
    const ChallengeData*                            lpUserScores;     // DWARF cpp:409
    if (leRoadSide == E_ROAD_LEFT)
    {
        lpParScores    = &lpGamePlayAction->mLeftParScore;
        lpFriendScores = &lpGamePlayAction->mLeftFriendHighScore;
        lpUserScores   = &lpGamePlayAction->mLeftUserScore;
        CGS_ASSERT_STREAM_AT(lpParScores->ContainsData(leRoadRuleType),
            "Failed to find road rule type " << leRoadRuleType << " scores for upcoming road on left side: "
            << lpGamePlayAction->mLeftRoadId << "\n",
            CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 417);
    }
    else
    {
        lpParScores    = &lpGamePlayAction->mRightParScore;
        lpFriendScores = &lpGamePlayAction->mRightFriendHighScore;
        lpUserScores   = &lpGamePlayAction->mRightUserScore;
        CGS_ASSERT_STREAM_AT(lpParScores->ContainsData(leRoadRuleType),
            "Failed to find road rule type " << leRoadRuleType << " scores for upcoming road on right side: "
            << lpGamePlayAction->mRightRoadId << "\n",
            CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 424);
    }

    s32   liBestKnownScore;   // DWARF cpp:428
    CgsID lTempRivalID;       // DWARF cpp:429
    maaeLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_AI;
    lpParScores->GetScore(leRoadRuleType, &liBestKnownScore, &lTempRivalID);   // DWARF cpp:432
    s32 liParScore = liBestKnownScore;   // DWARF cpp:434

    s32 liFriendBest = 0;     // DWARF cpp:438
    if (lpFriendScores->ContainsData(leRoadRuleType))
    {
        PlayerName lTempName;   // DWARF cpp:441
        lpFriendScores->GetScore(leRoadRuleType, &liFriendBest, &lTempName);
        if (ChallengeData::CompareScores(leRoadRuleType, liFriendBest, liBestKnownScore) < 0)
        {
            liBestKnownScore = liFriendBest;
            maaeLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_FRIEND;
        }
    }

    if (lpUserScores->ContainsData(leRoadRuleType))
    {
        const s32 liUserBest = lpUserScores->GetScore(leRoadRuleType);   // DWARF cpp:454
        if (ChallengeData::CompareScores(leRoadRuleType, liUserBest, liBestKnownScore) < 0)
        {
            maaeLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
        }

        if (ChallengeData::CompareScores(leRoadRuleType, liUserBest, liParScore) < 0)
        {
            maaeOfflineLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
        }
        else
        {
            maaeOfflineLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_AI;
        }

        if (lpFriendScores->ContainsData(leRoadRuleType) &&
            ChallengeData::CompareScores(leRoadRuleType, liFriendBest, liUserBest) < 0)
        {
            maaeOnlineLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_FRIEND;
        }
        else
        {
            maaeOnlineLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_PLAYER;
        }
    }
    else
    {
        maaeOfflineLeaderTypes[leRoadSide][leRoadRuleType] = E_ROADRULELEADERTYPE_AI;
        maaeOnlineLeaderTypes[leRoadSide][leRoadRuleType]  = E_ROADRULELEADERTYPE_FRIEND;
    }
}

// ARTIST 0x8250BA98.
void GuiEventRoadRuleUpcomingRoads::Construct(const UpcomingRoadChangeAction* lpGamePlayAction)
{
    CGS_ASSERT_AT(lpGamePlayAction, "lpGamePlayAction", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 348);

    mRoadIds[E_ROAD_LEFT] = lpGamePlayAction->mLeftRoadId;
    if (!lpGamePlayAction->mu8LeftRoadIsInterstate)
    {
        meRoadStates[E_ROAD_LEFT] = ConvertGamestateEnumToGuiEnum(lpGamePlayAction->miLeftRoadHighlightState);
        if (mRoadIds[E_ROAD_LEFT] != 0)
        {
            FindRoadRuler(E_ROAD_LEFT, lpGamePlayAction, BrnStreetData::E_SCORE_TYPE_TIME);
            FindRoadRuler(E_ROAD_LEFT, lpGamePlayAction, BrnStreetData::E_SCORE_TYPE_CRASH);
        }
    }
    else
    {
        meRoadStates[E_ROAD_LEFT] = E_ROADSTATE_NORMAL;
    }

    mRoadIds[E_ROAD_RIGHT] = lpGamePlayAction->mRightRoadId;
    if (!lpGamePlayAction->mu8RightRoadIsInterstate)
    {
        meRoadStates[E_ROAD_RIGHT] = ConvertGamestateEnumToGuiEnum(lpGamePlayAction->miRightRoadHighlightState);
        if (mRoadIds[E_ROAD_RIGHT] != 0)
        {
            FindRoadRuler(E_ROAD_RIGHT, lpGamePlayAction, BrnStreetData::E_SCORE_TYPE_TIME);
            FindRoadRuler(E_ROAD_RIGHT, lpGamePlayAction, BrnStreetData::E_SCORE_TYPE_CRASH);
        }
    }
    else
    {
        meRoadStates[E_ROAD_RIGHT] = E_ROADSTATE_NORMAL;
    }

    meCurrentSignState = ConvertGamestateEnumToGuiEnum(lpGamePlayAction->miCurrentRoadHighlightState);

    maRoadEntrancePosition[E_ROAD_LEFT]  = lpGamePlayAction->mJunctionPosition;
    maRoadEntrancePosition[E_ROAD_RIGHT] = lpGamePlayAction->mSecondJunctionPosition;

    miCurrentRoadIndex                  = lpGamePlayAction->miCurrentRoadIndex;
    maiTurningRoadIndices[E_ROAD_LEFT]  = lpGamePlayAction->miLeftRoadIndex;
    maiTurningRoadIndices[E_ROAD_RIGHT] = lpGamePlayAction->miRightRoadIndex;
}
}

namespace BrnGui {
// DWARF BrnGuiEventTypeDefs.cpp:247, inlined by the constructor below (0x82504A84..0x82504AA4).
void GuiEventRoadRuleData::RoadRuleType::Construct()
{
    mFriendName.Construct("");
    mRivalId = 0;
    for (s32 liIndex = 0; liIndex < 3; ++liIndex)   // DWARF cpp:252
    {
        maiScores[liIndex] = 0;
    }
}

// ARTIST 0x82504A08 (DWARF BrnGuiEventTypeDefs.cpp:269), scores for the map's current-road panel.
void GuiEventRoadRuleData::Construct(const BrnGameState::GameStateModuleIO::RoadRulesEnterRoadAction* lpGamePlayAction)
{
    CGS_ASSERT_AT(lpGamePlayAction, "lpGamePlayAction", CGS_ARTIST_FILE_BRNGUIEVENTTYPEDEFS_CPP, 271);
    mRoadID = lpGamePlayAction->mRoadId;

    for (BrnStreetData::ScoreType leRuleType = BrnStreetData::E_SCORE_TYPE_TIME; leRuleType < BrnStreetData::E_SCORE_TYPE_COUNT; leRuleType++)   // DWARF cpp:275
    {
        s32           liScore;                                       // DWARF cpp:278
        RoadRuleType* lpBestRoadRules = &mRules[leRuleType];         // DWARF cpp:279
        lpBestRoadRules->Construct();

        if (lpGamePlayAction->mParScores.ContainsData(leRuleType))
        {
            CgsID lRivalId;   // DWARF cpp:287
            lpGamePlayAction->mParScores.GetScore(leRuleType, &liScore, &lRivalId);
            lpBestRoadRules->mRivalId     = lpGamePlayAction->maParRivalIds[leRuleType];
            lpBestRoadRules->maiScores[0] = liScore;
        }
        if (lpGamePlayAction->mUserScores.ContainsData(leRuleType))
        {
            liScore = lpGamePlayAction->mUserScores.GetScore(leRuleType);
            lpBestRoadRules->maiScores[1] = liScore;
        }
        if (lpGamePlayAction->mFriendScores.ContainsData(leRuleType))
        {
            lpGamePlayAction->mFriendScores.GetScore(leRuleType, &liScore, &lpBestRoadRules->mFriendName);
            lpBestRoadRules->maiScores[2] = liScore;
        }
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
