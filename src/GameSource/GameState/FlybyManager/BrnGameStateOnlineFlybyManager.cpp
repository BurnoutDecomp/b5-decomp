#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert text
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/FlybyManager/BrnGameStateOnlineFlybyManager.cpp"
#include <stdlib.h> // qsort
#define CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateSharedIO.cpp"
#define CGS_ARTIST_FILE_BRNGAMESTATEFLYBYMANAGER_H "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\flybymanager\\BrnGameStateFlybyManager.h"
#include "GameSource/GameState/FlybyManager/BrnGameStateOnlineFlybyManager.h"
#include "GameShared/GameClasses/Containers/CgsArray.h"     // Array<E*RivalryCompare,N> (the Add* candidate lists)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"     // CgsCore::SPrintf (the message parameter)
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"          // CgsNetwork::K_INVALID_PLAYER_ID
#include "GameShared/GameClasses/System/Timer/PS3/CgsDateAndTimePS3.h"   // CgsSystem::DateAndTime (the recent-activity test)
#include "GameSource/GameState/BrnGameStateModule.h"                     // GameStateModule::GetLocalPlayerNetworkID / GetPlayerActiveRaceCarIndex
#include "GameSource/GameState/ModeManager/Scoring/BrnScoringSystem.h"   // ScoringSystem::GetPointsLeader / GetNumberOfNetworkPlayersStillConnected

// ===========================================================================
// BrnGameState::OnlineFlybyManager -- online flyby / rival-rating subsystem.
//
// Twelve functions recovered from the X360 ARTIST build. Every per-player record lookup below is
// the interface's GetPlayerStatusDataByPlayerID linear search, which the console inlines at each
// site: walk the first miNumPlayers records comparing mNetworkPlayerID against the wanted id; on a
// miss the record pointer is null and the caller fires its own "lpPlayerStatusData" /
// "lpRelationship" assert.
// ===========================================================================

// (the file-path array is the CGS_ARTIST_FILE macro above: one definition per path)



namespace BrnGameState
{

// ---- weighting constants (BrnGameStateOnlineFlybyManager.cpp:29..) ----
// ---- weighting constants: OnlineFlybyManager static const members (DWARF .h:146..150, .cpp:29..49).
// Definition order = ARTIST's .rdata order (0x8202ACA4..0x8202ACE0). The word 20 between MARK_NONE and
// SQUARE_RELATIONSHIP has no DWARF name (the cpp line :32 is its slot): CalculateTeamRating adds it for a
// different team (ARTIST 0x823646E8).
const s32 OnlineFlybyManager::KI_WEIGHTING_MARK_TARGET = 40;   // h:146 / cpp:29
const s32 OnlineFlybyManager::KI_WEIGHTING_MARK_MARKED_ME = 30;   // h:147 / cpp:30 (the DWARF value is 20; ARTIST holds 30 at 0x8202ACA8)
const s32 OnlineFlybyManager::KI_WEIGHTING_MARK_NONE = 0;   // h:148 / cpp:31
const s32 OnlineFlybyManager::KI_WEIGHTING_DIFFERENT_TEAM = 20;   // PROVISIONAL NAME: no DWARF/PS3/SDK name found; ARTIST 0x8202ACB0 (CalculateTeamRating's different-team weight)
const s32 OnlineFlybyManager::KI_WEIGHTING_SQUARE_RELATIONSHIP = 9;   // cpp:33
const s32 OnlineFlybyManager::KI_WEIGHTING_LIVE_RELATIONSHIP = 8;   // cpp:34
const s32 OnlineFlybyManager::KI_WEIGHTING_NO_RELATIONSHIP_HIGHEST = 7;   // cpp:35
const s32 OnlineFlybyManager::KI_WEIGHTING_NO_RELATIONSHIP_LOWEST = 0;   // cpp:36
const s32 OnlineFlybyManager::KI_WEIGHTING_RANK_LEADER = 3;   // cpp:38
const s32 OnlineFlybyManager::KI_WEIGHTING_RANK_OUTSIDER = 2;   // cpp:39
const s32 OnlineFlybyManager::KI_WEIGHTING_RANK_BEGINNER = 1;   // cpp:40
const s32 OnlineFlybyManager::KI_WEIGHTING_POINTS_LEADER = 50;   // cpp:42
const s32 OnlineFlybyManager::KI_WEIGHTING_RECENT = 3;   // cpp:44
const s32 OnlineFlybyManager::KI_WEIGHTING_NO_RECENT = 0;   // cpp:45
const s32 OnlineFlybyManager::KI_RECENT_ACTIVITY_SECONDS = 300;   // cpp:47
const s32 OnlineFlybyManager::KI_MAX_STRING_ID_SIZE = 32;   // h:150 / cpp:49

// DWARF BrnGameStateOnlineFlybyManager.cpp:53..55: `const char[N]` arrays, so the message ids sit
// inline in the unity's .rdata block (ARTIST 0x8202AC..: "PRERACE_NO_RIVALRY_RANK_NONE",
// "PRERACE_POINTS_LEADER"), not as pooled string literals. KAC_MARKED_MAN[19] (:55) has no reader
// in this tree yet.
static const char KAC_NO_RIVAL_RANK_NONE[29] = "PRERACE_NO_RIVALRY_RANK_NONE";   // :53
static const char KAC_POINTS_LEADER[22]      = "PRERACE_POINTS_LEADER";          // :54

// ---- the pre-race rivalry message tables, as the image holds them. Rows the console leaves
// short end in null pairs; CountAvailable* stop at the first null plural id. ----
CombinedStringID KA_NEW_RIVALRY_MESSAGES[4][OnlineFlybyManager::E_MESSAGE_STYLE_COUNT][KI_MAX_MESSAGES] =
{
    {   // E_NEW_RIVALRY_CURRENT_STATUS
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_NEW_RIVALRY_YOUR_UP_BY_N_TAKEDOWN", "PRERACE_NEW_RIVALRY_YOUR_UP_BY_N_TAKEDOWN_S" },
            { "PRERACE_NEW_RIVALRY_TAKEDOWN_BEHIND", "PRERACE_NEW_RIVALRY_TAKEDOWN_BEHIND" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_NEW_RIVALRY_TAKEDOWN_AHEAD", "PRERACE_NEW_RIVALRY_TAKEDOWN_AHEAD_S" },
            { "PRERACE_NEW_RIVALRY_LEADING", "PRERACE_NEW_RIVALRY_LEADING_S" },
            { "PRERACE_NEW_RIVALRY_INFRONT", "PRERACE_NEW_RIVALRY_INFRONT_S" },
            { "PRERACE_NEW_RIVALRY_AHEAD", "PRERACE_NEW_RIVALRY_AHEAD_S" },
            { NULL, NULL },
        },
    },
    {   // E_NEW_RIVALRY_SCORE_SETTLED
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_NEW_RIVALRY_SCORE_SETTLED", "PRERACE_NEW_RIVALRY_SCORE_SETTLED_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_NEW_RIVALRY_THEY_SCORE_SETTLED", "PRERACE_NEW_RIVALRY_THEY_SCORE_SETTLED_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_NEW_RIVALRY_EVENTS
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_NEW_RIVALRY_BATTLED_N_TIMES", "PRERACE_NEW_RIVALRY_BATTLED_N_TIMES_S" },
            { "PRERACE_NEW_RIVALRY_RAGED_N_TIMES", "PRERACE_NEW_RIVALRY_RAGED_N_TIMES_S" },
            { "PRERACE_NEW_RIVALRY_CLASHED_N_TIMES", "PRERACE_NEW_RIVALRY_CLASHED_N_TIMES_S" },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_NEW_RIVALRY_BATTLED_N_TIMES", "PRERACE_NEW_RIVALRY_BATTLED_N_TIMES_S" },
            { "PRERACE_NEW_RIVALRY_RAGED_N_TIMES", "PRERACE_NEW_RIVALRY_RAGED_N_TIMES_S" },
            { "PRERACE_NEW_RIVALRY_CLASHED_N_TIMES", "PRERACE_NEW_RIVALRY_CLASHED_N_TIMES_S" },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_NEW_RIVALRY_LONGEST_STREAK
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_NEW_YOUR_ON_STREAK", "PRERACE_NEW_YOUR_ON_STREAK" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_NEW_STREAK_ON_YOU", "PRERACE_NEW_STREAK_ON_YOU" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
};

CombinedStringID KA_ONGOING_RIVALRY_MESSAGES[6][OnlineFlybyManager::E_MESSAGE_STYLE_COUNT][KI_MAX_MESSAGES] =
{
    {   // E_ONGOING_RIVALRY_MUGSHOTS_COLLECTED
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_COLLECTED_YOUR_MUGSHOT", "PRERACE_ONGOING_RIVALRY_COLLECTED_YOUR_MUGSHOT_S" },
            { "PRERACE_ONGOING_RIVALRY_YOU_APPEAR_IN_GALLERY", "PRERACE_ONGOING_RIVALRY_YOU_APPEAR_IN_GALLERY_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_COLLECTED_THEIR_MUGSHOT", "PRERACE_ONGOING_RIVALRY_COLLECTED_THEIR_MUGSHOT_S" },
            { "PRERACE_ONGOING_RIVALRY_THEY_APPEAR_IN_GALLERY", "PRERACE_ONGOING_RIVALRY_THEY_APPEAR_IN_GALLERY_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_ONGOING_RIVALRY_MARKS
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_MARKED_YOU_N_TIME", "PRERACE_ONGOING_RIVALRY_MARKED_YOU_N_TIME_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_MARKED_THEM_N_TIME", "PRERACE_ONGOING_RIVALRY_MARKED_THEM_N_TIME_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_ONGOING_RIVALRY_LONGEST_STREAK
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_LONGEST_STREAK_ON_THEM", "PRERACE_ONGOING_RIVALRY_LONGEST_STREAK_ON_THEM_S" },
            { "PRERACE_ONGOING_RIVALRY_ROLL_AGAINST_THEM", "PRERACE_ONGOING_RIVALRY_ROLL_AGAINST_THEM_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_LONGEST_STREAK_ON_YOU", "PRERACE_ONGOING_RIVALRY_LONGEST_STREAK_ON_YOU_S" },
            { "PRERACE_ONGOING_RIVALRY_ROLL_AGAINST_YOU", "PRERACE_ONGOING_RIVALRY_ROLL_AGAINST_YOU_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_ONGOING_RIVALRY_WINS
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_BEATEN_THEM_EVENT", "PRERACE_ONGOING_RIVALRY_BEATEN_THEM_EVENT_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_SCHOOLED_YOU_EVENT", "PRERACE_ONGOING_RIVALRY_SCHOOLED_YOU_EVENT_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_ONGOING_RIVALRY_PAYBACKS_SUCCESSFUL
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_YOU_PAYBACK_SUCESSFUL", "PRERACE_ONGOING_RIVALRY_YOU_PAYBACK_SUCESSFUL_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_THEY_PAYBACK_SUCESSFUL", "PRERACE_ONGOING_RIVALRY_THEY_PAYBACK_SUCESSFUL_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
    {   // E_ONGOING_RIVALRY_PAYBACKS_ESCAPED
        {   // E_MESSAGE_STYLE_POSITIVE
            { "PRERACE_ONGOING_RIVALRY_YOU_ESCAPED_PAYBACK", "PRERACE_ONGOING_RIVALRY_YOU_ESCAPED_PAYBACK_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
        {   // E_MESSAGE_STYLE_NEGATIVE
            { "PRERACE_ONGOING_RIVALRY_THEY_ESCAPED_PAYBACK", "PRERACE_ONGOING_RIVALRY_THEY_ESCAPED_PAYBACK_S" },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
            { NULL, NULL },
        },
    },
};

CombinedStringID KA_NO_RIVALRY_MESSAGES[OnlineFlybyManager::E_NO_RIVALRY_COUNT] =
{
    { "PRERACE_THEY_TAKEDOWNS_AHEAD", "PRERACE_THEY_TAKEDOWNS_AHEAD_S" },   // E_NO_RIVALRY_TAKEDOWNS
    { "PRERACE_THEY_RIVALS_AHEAD", "PRERACE_THEY_RIVALS_AHEAD_S" },   // E_NO_RIVALRY_TOTAL_RIVALS
    { "PRERACE_NO_RIVALRY_RANK_IN_WORLD", "PRERACE_NO_RIVALRY_RANK_IN_WORLD" },   // E_NO_RIVALRY_RANK
    { "PRERACE_THEY_EVENTS_AHEAD", "PRERACE_THEY_EVENTS_AHEAD_S" },   // E_NO_RIVALRY_EVENTS
    { "PRERACE_THEY_WINS_AHEAD", "PRERACE_THEY_WINS_AHEAD_S" },   // E_NO_RIVALRY_WINS
};

// ---------------------------------------------------------------------------
// CalculateNumberOfCarsInFlyby  @ 0x82357F08  (virtual)
// Returns the number of *rival* cars to show: connected network players minus one (the local
// player), clamped to [0, 3] (FlybyRivalData::KI_MAX_CARS_IN_FLYBY).
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::CalculateNumberOfCarsInFlyby()
{
    CGS_ASSERT_AT(GetScoringSystem(), "GetScoringSystem()", CGS_ARTIST_FILE, 468);

    const s32 liNumRivals = GetScoringSystem()->GetNumberOfNetworkPlayersStillConnected() - 1;

    if (liNumRivals <= 0)
    {
        return 0;
    }
    // ARTIST clamps through a select after the <= 0 early return (0x82357FBC..0x82357FC8); the const keeps the
    // count out of the result register until then (a plain if-assign reuses r3 and comes out 4 bytes short).
    return (liNumRivals >= 3) ? 3 : liNumRivals;
}

// ---------------------------------------------------------------------------
// GetRivalName
// Looks up the player record for lPlayerID and returns the address of its PlayerName. On a miss
// the record pointer is null and the name's address is taken off it all the same, as the console
// does (the caller, CalculateOnlineRivals, asserts the result is non-null).
// ---------------------------------------------------------------------------
const CgsNetwork::PlayerName* OnlineFlybyManager::GetRivalName(BrnNetwork::NetworkPlayerID lPlayerID)
{
    CGS_ASSERT_AT(lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
        "lPlayerID != CgsNetwork::K_INVALID_PLAYER_ID",
            CGS_ARTIST_FILE, 715 /* ARTIST 0x82358224 */);


    return &mPlayerInputInterface.GetPlayerStatusDataByPlayerID(lPlayerID)->mPlayerName;
}

// ARTIST 0x82364270: a disconnected player's rating is invalidated. The
// GetCarData result is dereferenced directly, matching the original continuation.
void OnlineFlybyManager::CalculateDisconnectRating(FlybyManager::RivalRating* lpRating)
{
    if (GetScoringSystem()->GetCarData(lpRating->mPlayerID)->GetScoreData()->GetDisconnected())
        lpRating->miRivalWeighting = -1;
}

// ARTIST 0x823646E8 reads each CarData current team at +0x13C; different teams gain 20.
void OnlineFlybyManager::CalculateTeamRating(FlybyManager::RivalRating* lpRating)
{
    const BrnNetwork::NetworkPlayerID lLocalPlayerID = GetGameStateModule()->GetLocalPlayerNetworkID();
    const ScoringSystem* lpScoringSystem = GetGameStateModule()->GetModeManager()->GetScoringSystem();
    const CarData* lpCarData = lpScoringSystem->GetCarData(lLocalPlayerID);
    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 1289);   // ARTIST li r5, 0x509 @0x82364790
    const GameStateModuleIO::EPlayerTeam leLocalTeam = lpCarData->GetTeam();

    lpScoringSystem = GetGameStateModule()->GetModeManager()->GetScoringSystem();
    lpCarData = lpScoringSystem->GetCarData(lpRating->mPlayerID);
    CGS_ASSERT_AT(lpCarData, "lpCarData", CGS_ARTIST_FILE, 1294);   // ARTIST li r5, 0x50E @0x823647EC
    if (leLocalTeam != lpCarData->GetTeam())
        lpRating->miRivalWeighting += KI_WEIGHTING_DIFFERENT_TEAM;
}

// ---------------------------------------------------------------------------
// CalculatePointsLeaderRating  @ 0x82358148
// +50 weighting if this rating's player is the current points leader.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::CalculatePointsLeaderRating(FlybyManager::RivalRating* lpRating)
{
    const BrnNetwork::NetworkPlayerID lPointsLeader = GetScoringSystem()->GetPointsLeader();

    CGS_ASSERT_AT(lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
               "lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 696);

    if (lpRating->mPlayerID == lPointsLeader)
        lpRating->miRivalWeighting += KI_WEIGHTING_POINTS_LEADER;
}

// ---------------------------------------------------------------------------
// CalculateMarkedManRivalryRating  @ 0x823642F0
// Two passes:
//  (1) find the *local* player's record; if its marked-man target == this rating's player, the
//      local player is marking this rival -> +40.
//  (2) find this rating's player's record; if its marked-man target == the local player, the
//      rival is marking us -> +30.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::CalculateMarkedManRivalryRating(FlybyManager::RivalRating* lpRating)
{
    // The two mpGameStateModule asserts cite the FlybyManager header (h:204), the two status-data asserts
    // this file (cpp:663 / cpp:674): ARTIST 0x82364324 / 0x823643A8 / 0x82364424 / 0x82364448.
    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE_BRNGAMESTATEFLYBYMANAGER_H, 204);

    const BrnNetwork::NetworkPlayerID lLocalId = mpGameStateModule->GetLocalPlayerNetworkID();

    // (1) the local player's record
    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpLocalStatusData =
        mPlayerInputInterface.GetPlayerStatusDataByPlayerID(lLocalId);
    CGS_ASSERT_AT(lpLocalStatusData, "lpPlayerStatusData", CGS_ARTIST_FILE, 663);

    if (lpLocalStatusData->mMarkedManPlayerID == lpRating->mPlayerID)
        lpRating->miRivalWeighting += KI_WEIGHTING_MARK_TARGET;

    // (2) the rival player's record
    const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpRivalStatusData =
        mPlayerInputInterface.GetPlayerStatusDataByPlayerID(lpRating->mPlayerID);
    CGS_ASSERT_AT(lpRivalStatusData, "lpPlayerStatusData", CGS_ARTIST_FILE, 674);

    CGS_ASSERT_AT(mpGameStateModule, "mpGameStateModule", CGS_ARTIST_FILE_BRNGAMESTATEFLYBYMANAGER_H, 204);

    if (lpRivalStatusData->mMarkedManPlayerID == mpGameStateModule->GetLocalPlayerNetworkID())
        lpRating->miRivalWeighting += KI_WEIGHTING_MARK_MARKED_ME;
}

// ---------------------------------------------------------------------------
// CalculateNewOrOngoingRivalryRating  @ 0x82358028
// Adds +9 (new: the current relationship is level) or +8 (ongoing: someone is ahead) plus a +3
// "recent" bonus if the relationship last changed within KI_RECENT_ACTIVITY_SECONDS of now.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::CalculateNewOrOngoingRivalryRating(FlybyManager::RivalRating* lpRating)
{
    const BrnNetwork::LiveRevengeRelationship* lpRelationship =
        GetLiveRevengeRelationship(lpRating->mPlayerID);

    // The relationship's +112 word (miCurrentScoreForPlayersPointOfView) decides "new" (level ->
    // +9) vs "ongoing" (someone ahead -> +8).
    if (!lpRelationship->IsCurrentRelationshipEqual())
        lpRating->miRivalWeighting += KI_WEIGHTING_LIVE_RELATIONSHIP;
    else
        lpRating->miRivalWeighting += KI_WEIGHTING_SQUARE_RELATIONSHIP;

    CgsSystem::DateAndTime lNow;
    lNow.SetLocal(false); // ARTIST 0x823580B4 sets UTC before Update.
    lNow.Update();

    CGS_ASSERT_AT(lpRelationship->Validate(), "lpRelationship->Validate()", CGS_ARTIST_FILE, 557);

    const s32 liSecondsSinceActivity =
        lNow.GetDifferenceInSeconds(lpRelationship->GetLastChangedTime());

    if (liSecondsSinceActivity < KI_RECENT_ACTIVITY_SECONDS)
        lpRating->miRivalWeighting += KI_WEIGHTING_RECENT;
}

// ---------------------------------------------------------------------------
// CalculateRivalryRating  @ 0x8236DAE0
// The dispatcher: disconnect -> points-leader -> marked-man -> team ratings, then either the
// no-relationship random jitter (when total takedowns == 0) or the new/ongoing rivalry rating.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::CalculateRivalryRating(FlybyManager::RivalRating* lpRating)
{
    CGS_ASSERT_AT(lpRating, "lpRating", CGS_ARTIST_FILE, 583);

    CalculateDisconnectRating(lpRating);

    if (lpRating->miRivalWeighting != -1)
    {
        CalculatePointsLeaderRating(lpRating);
        CalculateMarkedManRivalryRating(lpRating);
        CalculateTeamRating(lpRating);

        CGS_ASSERT_AT(lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
                   "lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 604);

        const BrnNetwork::LiveRevengeRelationship* lpRelationship =
            GetLiveRevengeRelationship(lpRating->mPlayerID);
        CGS_ASSERT_AT(lpRelationship, "lpRelationship", CGS_ARTIST_FILE, 607);

        const s32 liTotalTakedowns = lpRelationship->GetTotalTakedowns();
        lpRating->mbHasValidRelationship = (liTotalTakedowns > 0);

        if (lpRating->mbHasValidRelationship)
        {
            CalculateNewOrOngoingRivalryRating(lpRating);
        }
        else
        {
            // Jitter the ordering of equally weighted strangers by one three-bit draw.
            lpRating->miRivalWeighting += static_cast<s32>(mRandom.RandomUInt() & 7);
        }

        CGS_ASSERT_AT(lpRating->miRivalWeighting >= 0, "lpRating->miRivalWeighting >= 0", CGS_ARTIST_FILE, 628);
    }
}

// ---------------------------------------------------------------------------
// GetOngoingStat  @ 0x823582A0
// Reads an ongoing-rivalry stat out of the relationship's overall stats: the local player's block
// for the positive style, the rival's block for the negative one.
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::GetOngoingStat(FlybyManager::RivalRating* lpRating,
                                       EOngoingRivalryCompare leStatType, EMessageStyle leStyle)
{
    CGS_ASSERT_AT(lpRating,
        "lpRating", CGS_ARTIST_FILE, 983 /* ARTIST 0x823582D4 */);

    const BrnNetwork::LiveRevengeRelationship* lpRelationship =
        GetLiveRevengeRelationship(lpRating->mPlayerID);

    const BrnNetwork::CommonRelationshipStats* lpCommonRelationship =
        (leStyle != E_MESSAGE_STYLE_POSITIVE) ? &lpRelationship->GetOverallStats()->mRivalStats
                                              : &lpRelationship->GetOverallStats()->mPlayerStats;

    CGS_ASSERT_AT(lpCommonRelationship,
        "lpCommonRelationship", CGS_ARTIST_FILE, 996 /* ARTIST 0x82358344 */);

    switch (leStatType)
    {
    case E_ONGOING_RIVALRY_MUGSHOTS_COLLECTED:
        return lpCommonRelationship->miScalps;
    case E_ONGOING_RIVALRY_MARKS:
        return lpCommonRelationship->miMarks;
    case E_ONGOING_RIVALRY_LONGEST_STREAK:
        return lpCommonRelationship->miLongestStreak;
    case E_ONGOING_RIVALRY_WINS:
        return lpCommonRelationship->miWins;
    case E_ONGOING_RIVALRY_PAYBACKS_SUCCESSFUL:
        return lpCommonRelationship->miPaybacksScored;
    case E_ONGOING_RIVALRY_PAYBACKS_ESCAPED:
        return lpCommonRelationship->miPaybacksDealt - lpCommonRelationship->miPaybacksScored;
    default:
        CGS_FAIL_AT(
            "Unknow stat type", CGS_ARTIST_FILE, 1041 /* ARTIST 0x823583F4 */);
        return 0;
    }
}

// ---------------------------------------------------------------------------
// GetNewRivalryStat  @ 0x82358418
// Reads a new-rivalry stat. For the per-side stats (score settled, longest streak) leStyle selects
// the local player's block (positive) or the rival's block (negative); the current status is the
// score from that side's point of view and the event count is shared.
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::GetNewRivalryStat(FlybyManager::RivalRating* lpRating,
                                          ENewRivalryCompare leCompare, EMessageStyle leStyle)
{
    // DWARF :1060 / :1061, declared ahead of the asserts.
    const BrnNetwork::LiveRevengeRelationship* lpRelationship;
    const BrnNetwork::CommonRelationshipStats* lpCommonRelationship;

    CGS_ASSERT_AT(lpRating, "lpRating", CGS_ARTIST_FILE, 1069);

    lpRelationship = GetLiveRevengeRelationship(lpRating->mPlayerID);
    CGS_ASSERT_AT(lpRelationship, "lpRelationship", CGS_ARTIST_FILE, 1073);

    // PS3 :1070: the two stats that do not read the per-side block (ARTIST 0x823584C4..0x823584D0), then the
    // block chosen by an if / else (PS3 :1098 / :1100 / :1104; ARTIST 0x823584D4..0x823584E0), then the
    // per-side stats (PS3 :1107; ARTIST 0x823584E4..0x823584F0): two compare chains, never a jump table.
    switch (leCompare)
    {
    case E_NEW_RIVALRY_CURRENT_STATUS:
        if (leStyle == E_MESSAGE_STYLE_POSITIVE)
        {
            return lpRelationship->GetCurrentScoreForLocalPlayer();
        }
        else
        {
            return lpRelationship->GetCurrentScoreForRival();
        }
    case E_NEW_RIVALRY_EVENTS:
        return lpRelationship->GetTotalEvents();
    default:
        break;
    }

    if (leStyle == E_MESSAGE_STYLE_POSITIVE)
    {
        lpCommonRelationship = &lpRelationship->GetOverallStats()->mPlayerStats;
    }
    else
    {
        lpCommonRelationship = &lpRelationship->GetOverallStats()->mRivalStats;
    }

    switch (leCompare)
    {
    case E_NEW_RIVALRY_SCORE_SETTLED:
        return lpCommonRelationship->miScoresSettled;
    case E_NEW_RIVALRY_LONGEST_STREAK:
        return lpCommonRelationship->miLongestStreak;
    default:
        break;
    }
    CGS_FAIL_AT("Unknow stat type", CGS_ARTIST_FILE, 1130);
    return 0;
}

// ---------------------------------------------------------------------------
// GetNoRivalryStat  @ 0x82364488
// For the rating's player (or the local player when there is no rating) reads one of the
// player's network stats. On a record miss GetStatAsInt is called on the null record, as the
// console does.
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::GetNoRivalryStat(FlybyManager::RivalRating* lpRating,
                                         ENoRivalryCompare leStatType)
{
    const BrnNetwork::NetworkPlayerID lPlayerID =
        lpRating ? lpRating->mPlayerID : GetLocalPlayerNetworkID();

    switch (leStatType)
    {
    case E_NO_RIVALRY_TAKEDOWNS:
        return GetPlayerStats(lPlayerID)->GetStatAsInt(BrnNetwork::NetworkPlayerStats::E_STATS_VALUE_TAKEDOWNS);
    case E_NO_RIVALRY_TOTAL_RIVALS:
        return GetPlayerStats(lPlayerID)->GetStatAsInt(BrnNetwork::NetworkPlayerStats::E_STATS_VALUE_NUMBER_OF_RIVALS);
    case E_NO_RIVALRY_RANK:
        return GetPlayerStats(lPlayerID)->GetStatAsInt(BrnNetwork::NetworkPlayerStats::E_STATS_VALUE_RANK);
    case E_NO_RIVALRY_EVENTS:
        return GetPlayerStats(lPlayerID)->GetStatAsInt(BrnNetwork::NetworkPlayerStats::E_STATS_VALUE_TOTAL_GAMES_COMPLETED);
    case E_NO_RIVALRY_WINS:
        return GetPlayerStats(lPlayerID)->GetStatAsInt(BrnNetwork::NetworkPlayerStats::E_STATS_VALUE_WINS);
    default:
        CGS_FAIL_AT(
            "Unknown stat type", CGS_ARTIST_FILE, 1198 /* ARTIST 0x823646B0 */);
        return 0;
    }
}

// ---------------------------------------------------------------------------
// GetLiveRevengeRelationship
// The live-revenge relationship of the player's status record (record +0x88); on a miss the
// address is taken off the null record, as the console does.
// ---------------------------------------------------------------------------
const BrnNetwork::LiveRevengeRelationship* OnlineFlybyManager::GetLiveRevengeRelationship(
    BrnNetwork::NetworkPlayerID lPlayerID) const
{
    return &mPlayerInputInterface.GetPlayerStatusDataByPlayerID(lPlayerID)->mLiveRevengeRelationship;
}

// ---------------------------------------------------------------------------
// CountAvailableOngoingRivalryMessages  @ 0x82358570
// Walks the KA_ONGOING_RIVALRY_MESSAGES[leStatType][leStyle][] string-id row counting entries with a
// plural id, capped at KI_MAX_MESSAGES (5). Hitting the cap means an unterminated table row -> the
// X360 fires the "haven't null terminated a table entry" assert and returns 0.
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::CountAvailableOngoingRivalryMessages(EOngoingRivalryCompare leStatType,
                                                             EMessageStyle leStyle)
{
    for (s32 liCount = 0; liCount < KI_MAX_MESSAGES; ++liCount)
    {
        if (KA_ONGOING_RIVALRY_MESSAGES[leStatType][leStyle][liCount].mpcPluralStringID == NULL)
        {
            return liCount;
        }
    }
    CGS_FAIL_STREAM_AT(
               "Something has gone wrong, you probably haven't null terminated a table entry!",
               CGS_ARTIST_FILE, 1231);
    return 0;
}

// ---------------------------------------------------------------------------
// CountAvailableNewRivalryMessages  @ 0x82358648
// As above against KA_NEW_RIVALRY_MESSAGES.
// ---------------------------------------------------------------------------
s32 OnlineFlybyManager::CountAvailableNewRivalryMessages(ENewRivalryCompare leStatType,
                                                         EMessageStyle leStyle)
{
    for (s32 liCount = 0; liCount < KI_MAX_MESSAGES; ++liCount)
    {
        if (KA_NEW_RIVALRY_MESSAGES[leStatType][leStyle][liCount].mpcPluralStringID == NULL)
        {
            return liCount;
        }
    }
    CGS_FAIL_STREAM_AT(
               "Something has gone wrong, you probably haven't null terminated a table entry!",
               CGS_ARTIST_FILE, 1257);
    return 0;
}

// ---------------------------------------------------------------------------
// CalculateOnlineRivals  @ 0x823861C0
// The driver. Prepares the FlybyData payload, builds up to 8 RivalRating slots (one per network
// player, with the local player's slot marked invalid), scores each via CalculateRivalryRating,
// sorts by weighting, then emits the top N cars + their rivalry/points-leader/no-rivalry messages.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::CalculateOnlineRivals()
{
    GameStateModuleIO::FlybyData* lpFlybyData = GetFlybyData();

    const s32 liNumCars = CalculateNumberOfCarsInFlyby();
    lpFlybyData->Prepare();

    if (liNumCars == 0)
        return;

    const BrnNetwork::NetworkPlayerID lLocalId = GetLocalPlayerNetworkID();
    if (lLocalId == CgsNetwork::K_INVALID_PLAYER_ID)
        return;

    GameStateModule* lpModule = GetGameStateModule();
    const s32 leLocalActiveRaceCarIndex = lpModule->GetPlayerActiveRaceCarIndex();

    // Build the 8 rival-rating slots.
    FlybyManager::RivalRating laRivalRatings[8];
    s32 liPlayer = 0;
    const s32 liNumPlayers = mPlayerInputInterface.GetNumPlayers();
    for (; liPlayer < liNumPlayers; ++liPlayer)
    {
        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatusData =
            mPlayerInputInterface.GetPlayerStatusData(liPlayer);
        CGS_ASSERT_AT(lpPlayerStatusData, "lpPlayerStatusData", CGS_ARTIST_FILE, 359);

        const BrnNetwork::NetworkPlayerID lThisId = lpPlayerStatusData->mNetworkPlayerID;

        CGS_ASSERT(mpGameStateModule, "mpGameStateModule");

        // The X360 cross-references the player to its active-race-car index via the module's
        // player table (sub_8231DD88). When that index equals the local player's active-race-car
        // index this slot is the local player and is marked invalid (mPlayerID = -1).
        const s32 leActiveRaceCarIndex = mpGameStateModule->GetActiveRaceCarIndex(lThisId);

        laRivalRatings[liPlayer].mbHasValidRelationship = false;
        laRivalRatings[liPlayer].miRivalWeighting = 0;
        if (leLocalActiveRaceCarIndex == leActiveRaceCarIndex)
            laRivalRatings[liPlayer].mPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
        else
            laRivalRatings[liPlayer].mPlayerID = lThisId;
    }

    // Pad the remaining slots up to 8 as invalid.
    for (; liPlayer < 8; ++liPlayer)
    {
        laRivalRatings[liPlayer].mbHasValidRelationship = false;
        laRivalRatings[liPlayer].miRivalWeighting = 0;
        laRivalRatings[liPlayer].mPlayerID = CgsNetwork::K_INVALID_PLAYER_ID;
    }

    // Score every valid slot.
    for (s32 li = 0; li < 8; ++li)
    {
        if (laRivalRatings[li].mPlayerID == CgsNetwork::K_INVALID_PLAYER_ID)
            laRivalRatings[li].miRivalWeighting = 0;
        else
            CalculateRivalryRating(&laRivalRatings[li]);
    }

    // Sort highest-weighting first (invalid ids sink to the bottom -- see SortRivalsCallback).
    ::qsort(laRivalRatings, 8, sizeof(FlybyManager::RivalRating),
            &FlybyManager::RivalRating::SortRivalsCallback);

    // Emit the top liNumCars.
    for (s32 li = 0; li < liNumCars; ++li)
    {
        FlybyManager::RivalRating* lpRating = &laRivalRatings[li];

        CGS_ASSERT(mpGameStateModule, "mpGameStateModule");
        CGS_ASSERT(lpRating->mPlayerID != mpGameStateModule->GetLocalPlayerNetworkID(),
                   "laRivalRatings[liPlayerIndex].mPlayerID != GetLocalPlayerNetworkID()");
        CGS_ASSERT_AT(lpRating->miRivalWeighting != -1,
                   "laRivalRatings[liPlayerIndex].miRivalWeighting != -1", CGS_ARTIST_FILE, 401);

        const s32 leActiveRaceCarIndex =
            GetScoringSystem()->GetCarData(lpRating->mPlayerID)->GetActiveRaceCarIndex();
        CGS_ASSERT_AT(leActiveRaceCarIndex > -1, "leActiveRaceCarIndex > E_ACTIVE_RACE_CAR_INDEX_INVALID", CGS_ARTIST_FILE, 406);
        CGS_ASSERT_AT(leActiveRaceCarIndex < 8, "leActiveRaceCarIndex < E_ACTIVE_RACE_CAR_INDEX_COUNT", CGS_ARTIST_FILE, 407);

        const CgsNetwork::PlayerName* lpPlayerName = GetRivalName(lpRating->mPlayerID);
        CGS_ASSERT_AT(lpPlayerName, "lpPlayerName", CGS_ARTIST_FILE, 413);

        lpFlybyData->AddCar(static_cast<EActiveRaceCarIndex>(leActiveRaceCarIndex), lpPlayerName);
        lpFlybyData->AddMessage(KPC_GAMERTAG_STRING_ID, lpPlayerName->GetPlayerName());

        // Resolve this rival's relationship for the message-flavour decision.
        const BrnNetwork::LiveRevengeRelationship* lpRelationship =
            GetLiveRevengeRelationship(lpRating->mPlayerID);
        CGS_ASSERT_AT(lpRelationship, "lpLiveRevengeRelationship", CGS_ARTIST_FILE, 423);

        if (lpRating->mPlayerID == GetScoringSystem()->GetPointsLeader())
        {
            lpFlybyData->AddMessage(KAC_POINTS_LEADER, NULL);
            // The X360 then re-validates the car count and tags the just-added car as the
            // style 2; bounds asserts preserved verbatim.
            CGS_ASSERT_AT(lpFlybyData->miNumberOfCars > 0, "miNumberOfCars > 0", CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 305);
            CGS_ASSERT_AT(lpFlybyData->miNumberOfCars <= 3,
                       "miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 306);
            lpFlybyData->mRivalsToShow[lpFlybyData->miNumberOfCars - 1].meMessageStyle =
                static_cast<GameStateModuleIO::FlybyRivalData::EMessageStyle>(2);
        }
        else if (!lpRating->mbHasValidRelationship)
        {
            AddNoRivalryFlybyMessage(lpRating);
        }
        else
        {
            const s32 liTotalTakedowns = lpRelationship->GetTotalTakedowns();
            if (liTotalTakedowns >= 5)
            {
                if (liTotalTakedowns >= 10)
                    AddOngoingRivalryMessage(lpRating);
                else
                    AddNewRivalryMessage(lpRating);
            }
            else
            {
                AddNoRivalryFlybyMessage(lpRating);
            }
        }
    }
}

// ---------------------------------------------------------------------------
// AddNoRivalryFlybyMessage
// A rival we have no rivalry with: pick one of his non-zero stats (takedowns, rivals, rank,
// events, wins) that has not been shown yet -- every one again once all have been -- and add its
// message with the stat as the parameter, then mark that stat shown. With no non-zero stat at all
// the "no rank" message is added and the rival's flyby entry takes the neutral style.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::AddNoRivalryFlybyMessage(FlybyManager::RivalRating* lpRating)
{
    CGS_ASSERT_AT(lpRating, "lpRating", CGS_ARTIST_FILE, 736);
    CGS_ASSERT_AT(lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID,
               "lpRating->mPlayerID != CgsNetwork::K_INVALID_PLAYER_ID", CGS_ARTIST_FILE, 737);

    CgsContainers::FastBitArray<E_NO_RIVALRY_COUNT> lNonZeroMessages;
    lNonZeroMessages.Construct();
    for (ENoRivalryCompare leStatIndex = E_NO_RIVALRY_START; leStatIndex < E_NO_RIVALRY_COUNT; leStatIndex++)
    {
        if (GetNoRivalryStat(lpRating, leStatIndex) > 0)
        {
            lNonZeroMessages.SetBit(static_cast<u32>(leStatIndex));
        }
    }

    if (lNonZeroMessages.IsZero())
    {
        GameStateModuleIO::FlybyData* lpFlybyData = GetFlybyData();
        lpFlybyData->AddMessage(KAC_NO_RIVAL_RANK_NONE, NULL);
        CGS_ASSERT_AT(lpFlybyData->miNumberOfCars > 0, "miNumberOfCars > 0", CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 305);
        CGS_ASSERT_AT(lpFlybyData->miNumberOfCars <= 3,
                   "miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 306);
        lpFlybyData->mRivalsToShow[lpFlybyData->miNumberOfCars - 1].meMessageStyle =
            GameStateModuleIO::FlybyRivalData::E_MESSAGE_STYLE_NEUTRAL;
    }
    else
    {
        CgsContainers::FastBitArray<E_NO_RIVALRY_COUNT> lNotZeroAndNonShownMessage;
        CgsContainers::FastBitArray<E_NO_RIVALRY_COUNT>::Iterator lStatIt;
        s32 liRandomIndex;
        s32 liAvailableMessages;
        s32 liStatValue;

        lNotZeroAndNonShownMessage.Construct();
        lNotZeroAndNonShownMessage.SetAnd(mAvailableNoRivalryMessages, lNonZeroMessages);
        if (lNotZeroAndNonShownMessage.IsZero())
        {
            // Every message that applies has been shown: start again.
            mAvailableNoRivalryMessages.SetAll();
            lNotZeroAndNonShownMessage = lNonZeroMessages;
        }

        liAvailableMessages = 0;
        for (lStatIt = lNotZeroAndNonShownMessage.Begin(); lStatIt != lNotZeroAndNonShownMessage.End(); ++lStatIt)
        {
            ++liAvailableMessages;
        }

        liRandomIndex = mRandom.RandomInt(0, liAvailableMessages - 1);
        CGS_ASSERT_AT(liRandomIndex <= liAvailableMessages, "liRandomIndex <= liAvailableMessages", CGS_ARTIST_FILE, 786);

        lStatIt = lNotZeroAndNonShownMessage.Begin();
        while (liRandomIndex > 0)
        {
            --liRandomIndex;
            ++lStatIt;
            CGS_ASSERT_AT(lStatIt != lNotZeroAndNonShownMessage.End(), "lStatIt != lNotZeroAndNonShownMessage.End()", CGS_ARTIST_FILE, 794);
        }
        CGS_ASSERT_AT(lStatIt != lNotZeroAndNonShownMessage.End(), "lStatIt != lNotZeroAndNonShownMessage.End()", CGS_ARTIST_FILE, 797);

        liStatValue = GetNoRivalryStat(lpRating, static_cast<ENoRivalryCompare>(lStatIt.GetIndex()));

        if (liStatValue == 1)
        {
            const char* lpcMessage = KA_NO_RIVALRY_MESSAGES[lStatIt.GetIndex()].mpcSingularStringID;
            char lacParameter[16];
            CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", 1);
            GetFlybyData()->AddMessage(lpcMessage, lacParameter);
        }
        else
        {
            const char* lpcMessage = KA_NO_RIVALRY_MESSAGES[lStatIt.GetIndex()].mpcPluralStringID;
            char lacParameter[16];
            CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", liStatValue);
            GetFlybyData()->AddMessage(lpcMessage, lacParameter);
        }

        mAvailableNoRivalryMessages.UnSetBit(lStatIt);
    }
}

// ---------------------------------------------------------------------------
// AddNewRivalryMessage
// A rival we have a new rivalry with. With the current relationship level, one of the stats either
// side has a non-zero value of is picked at random; otherwise the current status. The side with the
// larger value picks the style, a random message of that stat and style is added with the value
// (singular form for exactly 1) as the parameter.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::AddNewRivalryMessage(FlybyManager::RivalRating* lpRating)
{
    const BrnNetwork::LiveRevengeRelationship* lpRelationship =
        GetLiveRevengeRelationship(lpRating->mPlayerID);
    CGS_ASSERT_AT(lpRelationship, "lpRelationship", CGS_ARTIST_FILE, 841);

    ENewRivalryCompare leCompareIndex = E_NEW_RIVALRY_START;
    if (lpRelationship->IsCurrentRelationshipEqual())
    {
        CgsContainers::Array<ENewRivalryCompare, E_NEW_RIVALRY_COUNT> laAvaiableMessageIndex;
        laAvaiableMessageIndex.Construct();
        // ARTIST 0x8236DD6C..0x8236DD94: the loop test is `!= COUNT` (re-compare after the operator++ range assert).
        for (leCompareIndex = E_NEW_RIVALRY_START; leCompareIndex != E_NEW_RIVALRY_COUNT; leCompareIndex++)
        {
            if (GetNewRivalryStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_POSITIVE) > 0 ||
                GetNewRivalryStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_NEGATIVE) > 0)
            {
                laAvaiableMessageIndex.Append(leCompareIndex);
            }
        }

        CGS_ASSERT_AT(laAvaiableMessageIndex.GetLength() > 0, "laAvaiableMessageIndex.GetLength() > 0", CGS_ARTIST_FILE, 869);
        leCompareIndex = laAvaiableMessageIndex[static_cast<u32>(
            mRandom.RandomInt(0, static_cast<s32>(laAvaiableMessageIndex.GetLength()) - 1))];
    }

    // The positive style is the local player's block, the negative the rival's (GetNewRivalryStat).
    const s32 liLocalPlayersStat  = GetNewRivalryStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_POSITIVE);
    const s32 liRemotePlayersStat = GetNewRivalryStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_NEGATIVE);
    EMessageStyle leMessageStyle;
    s32           liBestStat;
    if (liLocalPlayersStat > liRemotePlayersStat)
    {
        leMessageStyle = E_MESSAGE_STYLE_POSITIVE;
        liBestStat     = liLocalPlayersStat;
    }
    else
    {
        leMessageStyle = E_MESSAGE_STYLE_NEGATIVE;
        liBestStat     = liRemotePlayersStat;
    }

    const s32 liRandomMessage = mRandom.RandomInt(0, CountAvailableNewRivalryMessages(leCompareIndex, leMessageStyle) - 1);

    if (liBestStat == 1)
    {
        const char* lpcMessage = KA_NEW_RIVALRY_MESSAGES[leCompareIndex][leMessageStyle][liRandomMessage].mpcSingularStringID;
        char lacParameter[16];
        CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", 1);
        GetFlybyData()->AddMessage(lpcMessage, lacParameter);
    }
    else
    {
        const char* lpcMessage = KA_NEW_RIVALRY_MESSAGES[leCompareIndex][leMessageStyle][liRandomMessage].mpcPluralStringID;
        char lacParameter[16];
        CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", liBestStat);
        GetFlybyData()->AddMessage(lpcMessage, lacParameter);
    }
}

// ---------------------------------------------------------------------------
// AddOngoingRivalryMessage
// A rival we have an ongoing rivalry with: one of the stats either side has a non-zero value of is
// picked at random, the side with the larger value picks the style, and a random message of that
// stat and style is added with the value (singular form for exactly 1) as the parameter.
// ---------------------------------------------------------------------------
void OnlineFlybyManager::AddOngoingRivalryMessage(FlybyManager::RivalRating* lpRating)
{
    CgsContainers::Array<EOngoingRivalryCompare, E_ONGOING_RIVALRY_COUNT> laAvailableMessages;
    laAvailableMessages.Construct();
    EOngoingRivalryCompare leCompareIndex;
    for (leCompareIndex = E_ONGOING_RIVALRY_START; leCompareIndex < E_ONGOING_RIVALRY_COUNT; leCompareIndex++)
    {
        if (GetOngoingStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_POSITIVE) > 0 ||
            GetOngoingStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_NEGATIVE) > 0)
        {
            laAvailableMessages.Append(leCompareIndex);
        }
    }

    leCompareIndex = laAvailableMessages[static_cast<u32>(
        mRandom.RandomInt(0, static_cast<s32>(laAvailableMessages.GetLength()) - 1))];

    const s32 liLocalPlayersStat = GetOngoingStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_POSITIVE);
    const s32 liRemotePlayersStat = GetOngoingStat(lpRating, leCompareIndex, E_MESSAGE_STYLE_NEGATIVE);
    EMessageStyle leMessageStyle;
    s32           liBestStat;
    if (liLocalPlayersStat > liRemotePlayersStat)
    {
        leMessageStyle = E_MESSAGE_STYLE_POSITIVE;
        liBestStat  = liLocalPlayersStat;
    }
    else
    {
        leMessageStyle = E_MESSAGE_STYLE_NEGATIVE;
        liBestStat  = liRemotePlayersStat;
    }

    const s32 liRandomMessage = mRandom.RandomInt(0, CountAvailableOngoingRivalryMessages(leCompareIndex, leMessageStyle) - 1);

    if (liBestStat == 1)
    {
        const char* lpcMessage = KA_ONGOING_RIVALRY_MESSAGES[leCompareIndex][leMessageStyle][liRandomMessage].mpcSingularStringID;
        char lacParameter[16];
        CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", 1);
        GetFlybyData()->AddMessage(lpcMessage, lacParameter);
    }
    else
    {
        const char* lpcMessage = KA_ONGOING_RIVALRY_MESSAGES[leCompareIndex][leMessageStyle][liRandomMessage].mpcPluralStringID;
        char lacParameter[16];
        CgsCore::SPrintf(lacParameter, sizeof(lacParameter), "%i", liBestStat);
        GetFlybyData()->AddMessage(lpcMessage, lacParameter);
    }
}

}

// FOLDED FROM BrnGameStateOnlineFlybyManager_wBT_01.cpp
// BrnGameState::OnlineFlybyManager -- lifecycle (Construct / Prepare).
//
// The console inlines both into the owning GameStateModule (the manager sits at gsm+0x2D8E0):
// Construct right after the offline manager's in GameStateModule::Construct (the base Construct,
// then a doubleword zero on the "no rivalry" bit array), Prepare as GameStateModule::Prepare's
// stage 18 (the bit array zeroed, then FlybyData::Prepare on the manager's flyby payload).

#include "GameSource/GameState/FlybyManager/BrnGameStateOnlineFlybyManager.h"

namespace BrnGameState
{

void OnlineFlybyManager::Construct(GameStateModule* lpGameStateModule, ScoringSystem* lpScoringSystem)
{
    FlybyManager::Construct(lpGameStateModule, lpScoringSystem);
    mAvailableNoRivalryMessages.Construct();
}

bool OnlineFlybyManager::Prepare()
{
    mAvailableNoRivalryMessages.UnSetAll();
    GetFlybyData()->Prepare();
    return true;
}

}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO
#undef CGS_ARTIST_FILE_BRNGAMESTATEFLYBYMANAGER_H
