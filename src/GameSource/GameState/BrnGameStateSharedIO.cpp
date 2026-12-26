#include "GameSource/GameState/BrnGameStateSharedIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateSharedIO.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Network/CgsNetworkConstants.h"   // CgsNetwork::K_INVALID_PLAYER_ID
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (the streamed asserts)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"        // CgsCore::StrnCpy (AddMessage's inlined bounds check)
#include <cstring>  // memcpy, memset, strncpy, strlen
#define CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO "..\\..\\..\\GameSource\\GameState/BrnGameStateSharedIO.h"
// (the file-path array is the CGS_ARTIST_FILE macro above: one definition per path)

#define CGS_ARTIST_BRNGAMESTATESHAREDIO_FILE_ABSOLUTE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gamestate\\BrnGameStateSharedIO.h"
namespace BrnGameState
{
namespace GameStateModuleIO
{
// DWARF BrnGameStateSharedIO.cpp:30, ARTIST 0x82029F58: the modes in EGameModeType order (ARTIST holds one more than the PS3's 17).
static const char* const KAPC_MODE_DEBUG_NAMES[] =
{
    "Offline Race", "Face Off", "Offline Showtime", "Road Rage", "Pursuit", "Burning Route",
    "Eliminator", "Stunt Race", "Survivor", "Traffic Attack", "Online Race", "Online Road Rage",
    "Online Team Stunt run", "Online Burning Home Run", "Online Free-for-all stunt",
    "Online Free Burn Lobby", "Online Showtime", "Online Coop stunt",
};

// DWARF BrnGameStateSharedIO.cpp:62, ARTIST 0x82029FA0: the road of each challenge slot in the save game.
extern const ::CgsID KI_SAVE_GAME_CHALLENGE_INDEX_ROAD_ID_MAPPING[64] =
{
    0x000000000005DA6BULL, 0x000000000005E2C9ULL, 0x000000000005E344ULL, 0x000000000005E4A7ULL,
    0x000000000005E6AEULL, 0x000000000005E806ULL, 0x000000000005E851ULL, 0x000000000005E87EULL,
    0x000000000005F643ULL, 0x000000000005FC83ULL, 0x000000000005FD54ULL, 0x000000000005FD8DULL,
    0x000000000005FDECULL, 0x000000000005FDF0ULL, 0x000000000005FF25ULL, 0x000000000005FF66ULL,
    0x000000000005FFA0ULL, 0x000000000005FFCEULL, 0x000000000005FFEEULL, 0x000000000006021CULL,
    0x0000000000060220ULL, 0x0000000000060222ULL, 0x0000000000060284ULL, 0x00000000000602ACULL,
    0x00000000000602B7ULL, 0x0000000000060421ULL, 0x0000000000060442ULL, 0x00000000000604EAULL,
    0x00000000000604F7ULL, 0x0000000000060665ULL, 0x00000000000606D5ULL, 0x00000000000607BDULL,
    0x00000000000608E2ULL, 0x0000000000060950ULL, 0x0000000000060988ULL, 0x0000000000060A8DULL,
    0x0000000000060AB0ULL, 0x0000000000060B52ULL, 0x0000000000060B65ULL, 0x0000000000060B9CULL,
    0x0000000000060BC4ULL, 0x0000000000060CA8ULL, 0x0000000000060CACULL, 0x0000000000060DA2ULL,
    0x0000000000060DAEULL, 0x0000000000060DC6ULL, 0x0000000000060EBCULL, 0x0000000000060F4EULL,
    0x0000000000060F6DULL, 0x0000000000060F91ULL, 0x0000000000061024ULL, 0x0000000000061061ULL,
    0x000000000006108FULL, 0x0000000000061121ULL, 0x0000000000061186ULL, 0x000000000007B5E0ULL,
    0x000000000007BA1AULL, 0x000000000007BA97ULL, 0x0000000000082A9BULL, 0x0000000000082A9CULL,
    0x0000000000088FE1ULL, 0x0000000000089105ULL, 0x0000000000089107ULL, 0x0000000000089108ULL,
};

// X360 0x82356EA0. Zero every field of the record, in ARTIST's store order (seven bytes, then the
// multiplier record's fields, the score word and the trailing byte; the padding bytes are not stored).
void StuntScoreInfo::Clear()
{
    mChainedInfo.mu8ChainedAirCount = 0;
    mChainedInfo.mu8ChainedSpinCount = 0;
    mChainedInfo.mu8ChainedBarrelRollCount = 0;
    mChainedInfo.mu8ChainedSuperJumpCount = 0;
    mChainedInfo.mu8ChainedBillboardCount = 0;
    mChainedInfo.mu8ChainedCarLeapCount = 0;
    mChainedInfo.mu8ChainedTotal = 0;
    mMultiplierInfo.mbAwesomeFlatSpin = false;
    mMultiplierInfo.muFlatSpins = 0;
    mMultiplierInfo.muBarrelRolls = 0;
    mMultiplierInfo.mbAwesomeBarrelRoll = false;
    mMultiplierInfo.mbAwesomeStunt = false;
    mMultiplierInfo.muCarLeaps = 0;
    mMultiplierInfo.mu8CarLeapAwesome = 0;
    mMultiplierInfo.mu8TotalMultiplier = 0;
    miScore = 0;
    mbFlag18 = false;
}

// SpecificGameModeEventInterface::Event::Construct (X360 0x82354340) is header-inline now (see the
// header): DWARF places it in BrnGameStateSharedIO.h and ARTIST's assert names that header.

// X360 0x8240E7E0. Return one of this event's landmark indices by value. Bounds-asserts the index
// in [0, miNumLandmarks) (the X360 streams the live count as "GetNumLandmarks()" into the dynamic
// assert text; reduced to the static expressions per the committed convention). The X360 reads
// maLandmarkIndices[liIndex] (lhzx, 2-byte stride from offset 0) into the returned LandmarkIndex.
LandmarkIndex SpecificGameModeEventInterface::Event::GetLandmark(s32 liIndex) const
{
    // Header-inline member (BrnGameStateSharedIO.h:1929 / :1930, streamed, relative header path).
    CGS_ASSERT_STREAM_AT(liIndex >= 0, "liIndex=" << liIndex,
        CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 1929);
    CGS_ASSERT_STREAM_AT(liIndex < GetNumLandmarks(),
        "liIndex=" << liIndex << " GetNumLandmarks()=" << GetNumLandmarks(),
        CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO, 1930);

    return maLandmarkIndices[liIndex];
}








// X360 0x82357470. Reset the per-car race-distance interface: zero the 8 distance-to-finish
// floats and the active-car count, and set the total race distance to 0.0f. (The X360 zeroes the
// 8 words in a loop, then stores miNumActiveRaceCars=0 and mfTotalRaceDistance=0.0f from a baked
// 0.0f literal. The trailing `return this` is a void-function calling-convention artifact, dropped.)
void RaceCarRaceDistanceInterface::Clear()
{
    for (s32 liRaceCarIndex = 0; liRaceCarIndex < 8; ++liRaceCarIndex)
    {
        mafRaceCarDistanceToFinish[liRaceCarIndex] = 0.0f;
    }

    miNumActiveRaceCars = 0;
    mfTotalRaceDistance = 0.0f;
}

// X360 cpp:267 -- per-rival reset, inlined by the X360 build into FlybyData::Prepare
// (no standalone symbol). Invalidate the race-car slot, clear both message-ID buffers and both
// parameter buffers, zero the per-message parameter counts, default the style to NEUTRAL and the
// message count to 0. NOTE: mPlayerName is intentionally NOT reset (the X360 leaves it untouched).
void FlybyRivalData::Prepare()
{
    meRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;

    std::memset(maacMessageIDs, 0, sizeof(maacMessageIDs));
    std::memset(maacMessageParameter, 0, sizeof(maacMessageParameter));

    std::memset(maiNumberOfParameters, 0, sizeof(maiNumberOfParameters));

    meMessageStyle     = E_MESSAGE_STYLE_NEUTRAL;
    miNumberOfMessages = 0;
}

// X360 0x82363A08. Reset the whole flyby set: clear the car count, then Prepare() each of the
// (KI_MAX_CARS_IN_FLYBY == 3) rival slots. Returns true (the X360 returns 1). The per-slot reset
// is FlybyRivalData::Prepare, which the X360 build inlined here.
bool FlybyData::Prepare()
{
    miNumberOfCars = 0;

    for (s32 liFlybyCarIndex = 0;
         liFlybyCarIndex < FlybyRivalData::KI_MAX_CARS_IN_FLYBY;
         ++liFlybyCarIndex)
    {
        mRivalsToShow[liFlybyCarIndex].Prepare();
    }

    return true;
}

// X360 0x82356EF0. Append a rival to the flyby set: store its active-race-car index and copy its
// player name into the next free slot, then bump the count. Guards (verbatim baked file/line):
// count in [0, KI_MAX_CARS_IN_FLYBY), non-null name with a non-empty, < KI_USERNAME_LENGTH string.
// The X360 inlines lpPlayerName->GetPlayerName() to the name buffer; the 16-byte memcpy is the
// PlayerName struct copy. The trailing memcpy `return` is a void-function artifact, dropped.
void FlybyData::AddCar(EActiveRaceCarIndex leRaceCarIndex, const CgsNetwork::PlayerName* lpPlayerName)
{
    CGS_ASSERT_AT(miNumberOfCars >= 0,
        "miNumberOfCars >= 0", CGS_ARTIST_FILE, 242 /* ARTIST 0x82356F24 */);
    CGS_ASSERT_AT(miNumberOfCars < FlybyRivalData::KI_MAX_CARS_IN_FLYBY,
        "miNumberOfCars < FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_FILE, 243 /* ARTIST 0x82356F4C */);

    CGS_ASSERT_AT(lpPlayerName,
        "lpPlayerName", CGS_ARTIST_FILE, 244 /* ARTIST 0x82356F70 */);
    CGS_ASSERT_AT(lpPlayerName,
        "lpPlayerName->GetPlayerName()", CGS_ARTIST_FILE, 245 /* ARTIST 0x82356F8C */);

    CGS_ASSERT_AT(std::strlen(lpPlayerName->GetPlayerName()) != 0,
        "strlen( lpPlayerName->GetPlayerName() ) > 0", CGS_ARTIST_FILE, 246 /* ARTIST 0x82356FD4 */);

    CGS_ASSERT_AT(std::strlen(lpPlayerName->GetPlayerName()) < static_cast<u32>(CgsNetwork::PlayerName::KI_USERNAME_LENGTH),
        "strlen( lpPlayerName->GetPlayerName() ) < static_cast<uint32_t>(CgsNetwork::KI_USERNAME_LENGTH )", CGS_ARTIST_FILE, 247 /* ARTIST 0x8235701C */);


    mRivalsToShow[miNumberOfCars].meRaceCarIndex = leRaceCarIndex;
    std::memcpy(&mRivalsToShow[miNumberOfCars].mPlayerName, lpPlayerName,
                CgsNetwork::PlayerName::KI_USERNAME_LENGTH);
    ++miNumberOfCars;
}

// X360 0x82357070. Attach a localised string-id message (+ optional parameter) to the most recently
// added rival (index miNumberOfCars-1). Guards (verbatim baked file/line): at least one car added,
// not over capacity, the message id fits KI_MAX_MESSAGE_ID_BUFFER, the per-rival message slot is
// free (< KI_MAX_MESSAGES), and -- when a parameter is supplied -- it fits KI_USERNAME_LENGTH and
// the per-message parameter count stays <= KI_MAX_PARAMETERS. The two over-length asserts stream
// their text into the global assert buffer (ARTIST 0x8235712C.., 0x823572F8..: BeginAssert, a
// StrStream over gpcMessageBuffer, FireAssert), the macro form CGS_ASSERT_STREAM_AT writes; the
// two CgsStringUtils.h:55 asserts are CgsCore::StrnCpy's own inlined bounds check. Returns void
// (the X360 `return result` is a calling-convention artifact).
void FlybyData::AddMessage(const char* lpcMessage, const char* lpcParameter)
{
    CGS_ASSERT_AT(miNumberOfCars > 0, "miNumberOfCars > 0", CGS_ARTIST_FILE, 267);
    CGS_ASSERT_AT(miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY, "miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY", CGS_ARTIST_FILE, 268);
    CGS_ASSERT_STREAM_AT(std::strlen(lpcMessage) < static_cast<u32>(FlybyRivalData::KI_MAX_MESSAGE_ID_BUFFER),
                         "String ID " << lpcMessage << " too long\n", CGS_ARTIST_FILE, 269);

    // The array element is indexed at every use, as the assert text at :287 spells it (ARTIST computes
    // idx * 0xC4 once, 0x823571D0, and adds the member offsets to it at each use).
    const s32 liFlybyCarIndex = miNumberOfCars - 1;
    const s32 liCurrentMessageIndex = mRivalsToShow[liFlybyCarIndex].miNumberOfMessages;

    CGS_ASSERT_AT(liCurrentMessageIndex < FlybyRivalData::KI_MAX_MESSAGES, "liCurrentMessageIndex < GameStateModuleIO::FlybyRivalData::KI_MAX_MESSAGES", CGS_ARTIST_FILE, 273);

    CgsCore::StrnCpy(mRivalsToShow[liFlybyCarIndex].maacMessageIDs[liCurrentMessageIndex], lpcMessage,
                     FlybyRivalData::KI_MAX_MESSAGE_ID_BUFFER);

    if (lpcParameter)
    {
        CGS_ASSERT_STREAM_AT(std::strlen(lpcParameter) < static_cast<u32>(FlybyRivalData::KI_MAX_PARAMTER_LENGTH),
                             "Param " << lpcParameter << " too long \n", CGS_ARTIST_FILE, 279);
        CgsCore::StrnCpy(mRivalsToShow[liFlybyCarIndex].maacMessageParameter[liCurrentMessageIndex], lpcParameter,
                         FlybyRivalData::KI_MAX_PARAMTER_LENGTH);

        ++mRivalsToShow[liFlybyCarIndex].maiNumberOfParameters[liCurrentMessageIndex];
        CGS_ASSERT_AT(mRivalsToShow[liFlybyCarIndex].maiNumberOfParameters[liCurrentMessageIndex] <= FlybyRivalData::KI_MAX_PARAMETERS, "mRivalsToShow[liFlybyCarIndex].maiNumberOfParameters[liCurrentMessageIndex] <= GameStateModuleIO::FlybyRivalData::KI_MAX_PARAMETERS", CGS_ARTIST_FILE, 287);
    }

    ++mRivalsToShow[liFlybyCarIndex].miNumberOfMessages;
}

// The style of the car added last. The asserts name this file (string 0x8202C360).
void FlybyData::SetMessageStyle(FlybyRivalData::EMessageStyle leMessageStyle)
{
    CGS_ASSERT_AT(miNumberOfCars > 0, "miNumberOfCars > 0", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateSharedIO.cpp", 305);
    CGS_ASSERT_AT(miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY, "miNumberOfCars <= FlybyRivalData::KI_MAX_CARS_IN_FLYBY",
                  "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../GameState/BrnGameStateSharedIO.cpp", 306);
    mRivalsToShow[miNumberOfCars - 1].meMessageStyle = leMessageStyle;
}


// IsOnlineFreeBurnLobby (X360 0x821F2B08) is header-inline: see BrnGameStateSharedIO.h.

// OnlineGameResults::operator= (X360 0x82311C30) moved to its DWARF home BrnGameActions.cpp
// (re-homed onto typed members). It is no longer defined here.

// ===== CarScoreData =====


// X360 0x821F2B28 resets only the named fields below, preserving the rest of the score record.
// (The +0x5C sentinel is now the named miOnlineStandingsPosition, carved out for the online scorers;
// ClearData still seeds it to -1, matching the X360 stw r11,0x5C with r11 == -1.)
void CarScoreData::ClearData()
{
    muCompletedLaps = 0;
    muRacePosition = 8;
    mbRacePositionImproved = false;
    muFinishPosition = 9;
    muHighestPosition = 9;
    miTakedowns = 0;
    miTakedownsAgainst = 0;
    miTraitorousTakedownsFor = 0;
    miTraitorousTakedownsAgainst = 0;
    miMarkedManTakedownsFor = 0;
    miOnlineFinishPositionScore = 0;
    miOnlineStandingsPosition = -1;
    meEliminatorRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_INVALID;
    miNumEliminations = 0;
    mbTimedOut = false;
    mbHasFinished = false;
    mbEliminated = false;

    mTotalTime = CgsSystem::Time(0.0f);
    mfDistanceToFinishLive = 0.0f;
    mbCompletedBurningHomeRun = false;
    mfDistanceToPlayer = 0.0f;
    muOnlinePostEventValueC0 = 0;
    mfDistanceToNextCheckpointLive = 0.0f;
    miCumulativeCheckpoints = 0;
    mfDistanceToFinish = 0.0f;
    mStuntMultiplierInfo.muMultiplierStuntTypes = 0;
    mfDistanceAccumulator = 0.0f;
    mStuntMultiplierInfo.mu16FlatSpins = 0;
    mStuntMultiplierInfo.mu16BarrelRolls = 0;
    mfLongestDrift = 0.0f;
    miCurrentChainableMultiplier = 0;
    miOnlineStuntScore = 0;
    mbChainActive = 0;
    mauScoreFields100[0] = 0;
    mauScoreFields100[1] = 0;
    miMarkedManTakedownEventsFor = 0;
    miMarkedManTakedownEventsAgainst = 0;
    miPaybackTakedownsType2For = 0;
    miPaybackTakedownsType2Against = 0;
    miPaybackTakedownsType4For = 0;
    miPaybackTakedownsType4Against = 0;
    miBarrelRollCount = 0;
    mbHasNetworkResults = false;
    mTimeInFirstPlace.SetFloatVal(0.0f);
    mTimeInLastPlace.SetFloatVal(0.0f);
    mTimeBoosting.SetFloatVal(0.0f);
    // Four out-of-line SetFloatVal calls in a counted loop (ARTIST 0x821F2C44..0x821F2C64), like the three single calls above.
    for (u32 i = 0; i < 4; ++i)
        maaLapTimes[i].SetFloatVal(0.0f);
}

// Byte representation of ARTIST's field assignment, including its seven untouched gaps.
// This accepts storage that is not a live CarScoreData object.
void CarScoreData::CopyFromNativeRecord(const u8* lpRecord)
{
    u8* const lpDestination = reinterpret_cast<u8*>(this);
    for (u32 i = 0; i < 0x46; ++i) lpDestination[i] = lpRecord[i];
    for (u32 i = 0x48; i < 0xbd; ++i) lpDestination[i] = lpRecord[i];
    for (u32 i = 0xc0; i < 0xda; ++i) lpDestination[i] = lpRecord[i];
    for (u32 i = 0xdc; i < sizeof(CarScoreData); ++i) lpDestination[i] = lpRecord[i];
}

// DWARF BrnGameStateSharedIO.cpp:306. ARTIST expands it in GetModeStringForEventData (0x82366E58..0x82366EA4).
const char* GetModeDebugName(EGameModeType leGameModeType)
{
    const s32 KI_NUM_MODE_DEBUG_NAMES = sizeof(KAPC_MODE_DEBUG_NAMES) / sizeof(KAPC_MODE_DEBUG_NAMES[0]);
    if (leGameModeType >= 0 && leGameModeType < KI_NUM_MODE_DEBUG_NAMES)
    {
        return KAPC_MODE_DEBUG_NAMES[leGameModeType];
    }
    if (leGameModeType == E_MODE_NONE)
    {
        return "<none>";
    }
    return "<invalid>";
}
}
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_FILE_BRNGAMESTATESHAREDIO
#undef CGS_ARTIST_BRNGAMESTATESHAREDIO_FILE_ABSOLUTE
