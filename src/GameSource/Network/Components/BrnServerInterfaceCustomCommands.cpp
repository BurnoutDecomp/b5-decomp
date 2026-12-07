#include "GameSource/Network/Components/BrnServerInterfaceCustomCommands.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/Components/BrnServerInterfaceCustomCommands.cpp"
#include "GameSource/Network/Parameters/BrnNetworkRoadRulesData.h"  // RoadRulesUploadData / *DownloadData
#include "GameSource/GameState/BrnCgsPlayerName.h"                  // CgsNetwork::PlayerName
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"      // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h" // CgsCore::SPrintf
#include "GameShared/GameClasses/Core/CgsID.h"          // CgsIDUnCompress
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h" // CgsCore::MemSet (DWARF)
#include "GameShared/GameClasses/Network/CgsNetworkUtils.h" // NetworkEncodeUncompressedCgsID
#include "SharedClasses/StreetData/BrnChallengeData.h"      // BrnStreetData::ScoreType, operator++ (HandleIncomingMessage)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"          // CgsDev::Log::gpDebugPrint (ConvertEventScoreUploadError)
#include "GameSource/Network/Parameters/BrnNetworkEventScoreData.h" // EventScoreData::SerialiseToString (UploadEventScoreData)
#include "GameSource/GameState/BrnGameActions.h"                    // GameStateModuleIO::OnlineGameResults (UploadFreeBurnLobbyStats)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceConnection.h" // IsLoggedIn
#include "lobbyapi.h"        // DirtySDK LobbyApiRequestCB / LobbyApiRefT / LobbyApiMsgT
#include "lobbytagfield.h"   // DirtySDK TagFieldFind/Get*/Set*

#include "rw/core/stdc/util.h"  // rw::core::stdc::Min (GetRoadRulesHighScores, DWARF)
#include <xtl.h>  // XMemSet
#include <cstring>  // std::strncpy / strncat / strtok / strchr / strncmp / memset
#include <cstdlib>  // std::atoi

// ===========================================================================
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnNetwork::ServerInterfaceCustomCommands::*  (17 functions, see headers @addr)
//
// The component serialises a game-specific lobby request into the shared 2 KB
// DirtySock message buffer (mpServerInterface->GetMessageBuffer(), length
// KI_MESSAGE_BUFFER_SIZE) via the TagField* helpers, opens the action's net-stream
// log scope (StartActionCore) and posts it through LobbyApiRequestCB with
// _CustomCommandSentCallback as the completion callback. The reply is parsed in
// HandleIncomingMessage, which dispatches on the lobby message kind fourcc and then
// runs the stored CustomCommandCallback with the parsed result blob.
//
// Every store / branch / early-out below is taken store-for-store from the X360 asm.
// The numerous inlined GetMessageBuffer() null-asserts in the ARTIST build (the
// "mpacMessageBuffer" / CgsServerInterfaceDirtySock.h:719 assert) are reproduced as a
// single GetMessageBuffer() call guarded by the same precondition; folding the
// repeated inlined copies into one call per use site is a pure de-optimisation that
// preserves behaviour.
// ===========================================================================

// Asserts pass __FILE__; ARTIST's reads "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Network/Components/BrnServerInterfaceCustomCommands.cpp".

namespace BrnNetwork
{

// ---- file-scope constants (DWARF BrnServerInterfaceCustomCommands.cpp) ----------
namespace
{
    // Message-buffer length the X360 inlines as the literal 2048 at every TagField* site.
    const s32 KI_MESSAGE_BUFFER_LENGTH = CgsNetwork::KI_MESSAGE_BUFFER_SIZE;  // 2048

    // BrnServerInterfaceCustomCommands.cpp:86..94 (DWARF; file-scope without `extern`, so internal
    // linkage). The first six are the sizes ARTIST uses (SetRoadRulesForLocalPlayer 0x8258F3E0 clears
    // 0xa5 / 0x3c / 0xc3 bytes, GetRoadRulesHighScores 0x8258F900 0x78). The two friends-list sizes
    // read 23 / 2300 in the PS3 DWARF (20-character names); ARTIST's names are 16 bytes wide:
    // OverWriteServerFriendsRecord 0x825902B0 formats into 19 bytes (SPrintf 0x13) and clears 1900
    // (XMemSet 0x76c), so the X360 values are 19 / 1900.
    const s32 KI_CAR_ID_LENGTH                       = 13;
    const s32 KI_MAX_CHAR_PER_SCORE                  = 11;
    const s32 KI_MAX_CHAR_PER_RECORD_INDEX           = 4;
    const s32 KI_ROAD_RULES_SCORE_ARRAY_SIZE         = 165;
    const s32 KI_ROAD_RULES_RECORD_INDEX_ARRAY_SIZE  = 60;
    const s32 KI_ROAD_RULES_CAR_ID_ARRAY_SIZE        = 195;
    const s32 KI_ROAD_RULES_DOWNLOAD_ROADS_ARRAY_SIZE = 120;
    const s32 KI_APPEND_NAME_MAX_LENGTH              = 19;
    const s32 KI_FRIENDS_LIST_MAX_LENGTH             = 1900;

    // BrnServerInterfaceCustomCommands.cpp:46 -- per-action label, indexed by EAction; passed to
    // StartActionCore and the net-stream log. DWARF declares `const char *[N]` (non-const pointers):
    // ARTIST keeps the table in .data at 0x82F29F30 and reloads the entry at each use. Every string
    // is read from the image (the pointers at 0x82F29F30..0x82F29F58 -> 0x82086EC8..0x82086E04).
    const char* KPC_ACTION_NAMES[ServerInterfaceCustomCommands::E_ACTION_COUNT] =
    {
        "Upld RR Score",          // [0]  E_ACTION_SET_ROAD_RULES_SCORES        0x82086EC8
        "Dnld RR Scores",         // [1]  E_ACTION_GET_ROAD_RULES_SCORES        0x82086EB8
        "Dnld Local RR Scores",   // [2]  E_ACTION_GET_LOCAL_ROAD_RULES_SCORES  0x82086EA0
        "Get Friends list",       // [3]  E_ACTION_GET_FRIENDS                  0x82086E8C
        "Upld Friends list",      // [4]  E_ACTION_UPLOAD_FRIENDS               0x82086E78
        "Upld FreeBrn Stat",      // [5]  E_ACTION_UPLOAD_FREEBURN_LOBBY_STATS  0x82086E64
        "Upld Offline Prog",      // [6]  E_ACTION_UPLOAD_OFFLINE_PROGRESSION   0x82086E50
        "Upld Rivals Data",       // [7]  E_ACTION_UPLOAD_RIVAL_DATA            0x82086E3C
        "Upld Event Score Data",  // [8]  E_ACTION_UPLOAD_EVENT_SCORE_DATA      0x82086E24
        "Get Debug ELO",          // [9]  E_ACTION_GET_ELO                      0x82086E14
        "Set Debug ELO"           // [10] E_ACTION_SET_ELO                      0x82086E04
    };

    // The per-action lobby message-kind fourcc, indexed by EAction (read from the image).
    const s32 KI_ACTIONS_TO_MESSAGE_CODES[ServerInterfaceCustomCommands::E_ACTION_COUNT] =
    {
        0x72727570,  // [0]  SET_ROAD_RULES_SCORES
        0x72726774,  // [1]  GET_ROAD_RULES_SCORES
        0x72726C63,  // [2]  GET_LOCAL_ROAD_RULES_SCORES
        0x66676574,  // [3]  GET_FRIENDS
        0x66757064,  // [4]  UPLOAD_FRIENDS
        0x66627374,  // [5]  UPLOAD_FREEBURN_LOBBY_STATS
        0x6F707570,  // [6]  UPLOAD_OFFLINE_PROGRESSION
        0x72767570,  // [7]  UPLOAD_RIVAL_DATA
        0x65767570,  // [8]  UPLOAD_EVENT_SCORE_DATA
        0x67656C6F,  // [9]  GET_ELO
        0x73656C6F   // [10] SET_ELO
    };

    // --- ConvertError special-case codes (read off the X360 cmpw immediates) ----------
    const s32 KI_CODE_NOT_RECOGNISED = 0x62616463;  // 0x62616463 -> 140
    const s32 KI_CODE_TIMEOUT        = 0x74696D65;  // 0x74696D65 -> 5
    const s32 KI_CODE_IN_PROGRESS    = 0x69706572;  // 0x69706572 -> 6

    // 'nost' (0x6E6F7374) -- the set-elo "local player has no stats" sub-error code.
    const s32 KI_CODE_NO_STATS       = 0x6E6F7374;

    // CustomCommandErrorMapping (BrnServerInterfaceCustomCommands.cpp:105) -- the generic
    // {kind, code} -> server-interface error table consulted by ConvertError when the code
    // is not one of the three special cases above. 14 rows (KI_NUMBER_OF_ERROR_MAPPINGS).
    struct CustomCommandErrorMapping
    {
        s32 liMessageKind;            // BrnServerInterfaceCustomCommands.cpp:107
        s32 liMessageCode;            // BrnServerInterfaceCustomCommands.cpp:108
        s32 liServerInterfaceErrorCode; // BrnServerInterfaceCustomCommands.cpp:109
    };

    // The 14 {kind, code, error} rows ConvertError scans (read from the image).
    const s32 KI_NUMBER_OF_ERROR_MAPPINGS = 14;

    const CustomCommandErrorMapping
        KA_CUSTOM_COMMAND_ERROR_MAPPING[KI_NUMBER_OF_ERROR_MAPPINGS] =
    {
        { 0x72727570, 0x696E7670, 3 },
        { 0x72727570, 0x69736B79, 3 },
        { 0x72727570, 0x74696D65, 5 },
        { 0x72726774, 0x6E6F6672, 0 },
        { 0x72726774, 0x696E7670, 3 },
        { 0x72726774, 0x74696D65, 5 },
        { 0x72726C63, 0x74696D65, 5 },
        { 0x72726C63, 0x696E7670, 3 },
        { 0x66676574, 0x6D617574, 4 },
        { 0x66676574, 0x6D697373, 2 },
        { 0x66676574, 0x696E7670, 3 },
        { 0x66757064, 0x6D617574, 4 },
        { 0x66757064, 0x6D697373, 2 },
        { 0x73656C6F, 0x6E6F7374, 0 },
    };
}

// ---------------------------------------------------------------------------
// Construct @ 0x82583720 -- chain to the component base then null/idle the Brn members.
void ServerInterfaceCustomCommands::Construct()
{
    CgsNetwork::ServerInterfaceComponent::Construct();

    mpServerInterface    = 0;   // a1[4]
    mpCallback           = 0;   // a1[9]
    mpCallbackData       = 0;   // a1[10]
    mpiRaceElo           = 0;   // a1[5]
    mpiRoadRageElo       = 0;   // a1[6]
    mpiBurningHomeRunElo = 0;   // a1[7]
    meCurrentAction      = E_ACTION_COUNT;  // a1[8] = 11
}

// Prepare @ 0x82583770 -- run the custom-commands base Prepare gate, then latch the server
// interface and idle. (Hex-Rays mis-symbolised the base Prepare call as a vtable-slot-
// colliding CgsSound::Playback::Content::DoOnPostLoad; the real callee is the interposed
// CgsNetwork::ServerInterfaceCustomCommands::Prepare(), which returns the gating bool.)
bool ServerInterfaceCustomCommands::Prepare(CgsNetwork::ServerInterfaceDirtySock* lpServerInterface)
{
    if (!CgsNetwork::ServerInterfaceCustomCommands::Prepare())
        return false;

    CGS_ASSERT_AT(lpServerInterface != 0,
        "lpServerInterface", CGS_ARTIST_FILE, 209 /* ARTIST 0x825837B4 */);

    mpServerInterface    = lpServerInterface;  // a1[4]
    mpCallback           = 0;            // a1[9]
    mpCallbackData       = 0;            // a1[10]
    mpiRaceElo           = 0;            // a1[5]
    mpiRoadRageElo       = 0;            // a1[6]
    mpiBurningHomeRunElo = 0;            // a1[7]
    meCurrentAction      = E_ACTION_COUNT;      // a1[8] = 11
    return true;
}

// Release @ 0x82583810 -- run the custom-commands base Release gate, then clear the server
// interface and idle. (Same vtable-slot mis-symbolisation as Prepare; real callee is the
// interposed CgsNetwork::ServerInterfaceCustomCommands::Release().)
bool ServerInterfaceCustomCommands::Release()
{
    if (!CgsNetwork::ServerInterfaceCustomCommands::Release())
        return false;

    mpServerInterface    = 0;   // a1[4]
    mpCallback           = 0;   // a1[9]
    mpCallbackData       = 0;   // a1[10]
    mpiRaceElo           = 0;   // a1[5]
    mpiRoadRageElo       = 0;   // a1[6]
    mpiBurningHomeRunElo = 0;   // a1[7]
    meCurrentAction      = E_ACTION_COUNT;  // a1[8] = 11
    return true;
}

// Destruct -- no standalone console body; recovered from its inlined copy in
// BrnServerInterfaceBase::Destruct: null / idle the members, then the base Destruct. The member
// order is the inlined copy's store order (ARTIST 0x82589C10..0x82589C28: +0x10, +0x24, +0x28, +0x14,
// +0x18, +0x1C, then +0x20 = 11).
void ServerInterfaceCustomCommands::Destruct()
{
    mpServerInterface    = 0;
    mpCallback           = 0;
    mpCallbackData       = 0;
    mpiRaceElo           = 0;
    mpiRoadRageElo       = 0;
    mpiBurningHomeRunElo = 0;
    meCurrentAction      = E_ACTION_COUNT;

    CgsNetwork::ServerInterfaceCustomCommands::Destruct();
}

// Update -- no standalone console body; BrnServerInterfaceBase::Update brackets it with its
// perf monitor and the bracket is empty.
void ServerInterfaceCustomCommands::Update()
{
}

// ---------------------------------------------------------------------------
// SendCustomCommand @ 0x8258F028 -- shared request tail: stamp the action, open its log
// scope (StartActionCore), assert the payload, and post via LobbyApiRequestCB.
void ServerInterfaceCustomCommands::SendCustomCommand(EAction leNewAction,
                                                      const char* lpcMessageData)
{
    CGS_ASSERT_AT(leNewAction != E_ACTION_COUNT,
        "meNewAction != E_ACTION_COUNT",
        CGS_ARTIST_FILE, 571 /* ARTIST 0x8258F064 */);

    meCurrentAction = leNewAction;                       // a1[8] = leNewAction
    StartActionCore(KPC_ACTION_NAMES[leNewAction]);      // (*(vtable+12))(this, off_82F29F30[a2])

    CGS_ASSERT_AT(lpcMessageData != 0,
        "lpcMessageData",
        CGS_ARTIST_FILE, 578 /* ARTIST 0x8258F0B0 */);

    LobbyApiRequestCB(mpServerInterface->GetLobbyAPIRef(),         // *(a1[4]+120)
                      KI_ACTIONS_TO_MESSAGE_CODES[meCurrentAction], // dword_820872A4[a1[8]]
                      lpcMessageData,
                      &ServerInterfaceCustomCommands::_CustomCommandSentCallback,
                      this);
}

// ---------------------------------------------------------------------------
// GetEloOfLocalPlayer @ 0x8258F0F0 -- stash the out-pointers + callback, then send 'get elo'.
//
// Parameter order is taken store-for-store from the X360 asm and is INTENTIONALLY
// (race, burning-home-run, road-rage) -- the reverse of SetEloOfLocalPlayer:
//   a2 -> assert "lpRaceElo"          (cpp:601) -> stw r29, 0x14(this)  -> mpiRaceElo          (a1[5])
//   a3 -> assert "lpBurningHomeRunElo"(cpp:603) -> stw r28, 0x1C(this)  -> mpiBurningHomeRunElo(a1[7])
//   a4 -> assert "lpRoadRageElo"      (cpp:602) -> stw r27, 0x18(this)  -> mpiRoadRageElo      (a1[6])
// The asserts fire in (race, road-rage, burning-home-run) source-line order (601/602/603);
// the stores route each parameter to its correctly-named member regardless.
void ServerInterfaceCustomCommands::GetEloOfLocalPlayer(s32* lpiRaceElo, s32* lpiBurningHomeRunElo,
                                                        s32* lpiRoadRageElo,
                                                        CustomCommandCallback lCallback, void* lpData)
{
    CGS_ASSERT_AT(lpiRaceElo != 0,
        "lpRaceElo", CGS_ARTIST_FILE, 601 /* ARTIST 0x8258F12C */);            // a2, cpp:601
    CGS_ASSERT_AT(lpiRoadRageElo != 0,
        "lpRoadRageElo", CGS_ARTIST_FILE, 602 /* ARTIST 0x8258F150 */);    // a4, cpp:602
    CGS_ASSERT_AT(lpiBurningHomeRunElo != 0,
        "lpBurningHomeRunElo", CGS_ARTIST_FILE, 603 /* ARTIST 0x8258F174 */); // a3, cpp:603
    CGS_ASSERT_AT(lCallback != 0,
        "lCallback", CGS_ARTIST_FILE, 604 /* ARTIST 0x8258F198 */);            // a5, cpp:604
    CGS_ASSERT_AT(lpData != 0,
        "lpData", CGS_ARTIST_FILE, 605 /* ARTIST 0x8258F1BC */);                  // a6, cpp:605

    mpCallbackData       = lpData;                 // a1[10] -- stw r25, 0x28
    mpCallback           = lCallback;              // a1[9]  -- stw r26, 0x24
    mpiRaceElo           = lpiRaceElo;             // a1[5]  -- stw r29, 0x14
    mpiRoadRageElo       = lpiRoadRageElo;         // a1[6]  -- stw r27, 0x18
    mpiBurningHomeRunElo = lpiBurningHomeRunElo;   // a1[7]  -- stw r28, 0x1C

    // The X360 passes &unk_820046A7 (an empty/no-payload marker) as the message data.
    SendCustomCommand(E_ACTION_GET_ELO, "");
}

// SetEloOfLocalPlayer @ 0x8258F200 -- write RACE/ROADRAGE/BURNINGHOMERUN fields, then 'set elo'.
void ServerInterfaceCustomCommands::SetEloOfLocalPlayer(s32 liRaceElo, s32 liRoadRageElo,
                                                        s32 liBurningHomeRunElo,
                                                        CustomCommandCallback lCallback, void* lpData)
{
    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    // Every buffer use goes through GetMessageBuffer, each field written inside its assert as the
    // assert texts quote them (ARTIST 0x8258F228..0x8258F3BC, lines 638..640).
    mpServerInterface->GetMessageBuffer()[0] = 0;  // empty the record
    CGS_ASSERT_AT(TagFieldSetNumber(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "RACE", liRaceElo),
                  "CgsNetwork::DirtySock::TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"RACE\", liRaceElo)",
                  CGS_ARTIST_FILE, 638);
    CGS_ASSERT_AT(TagFieldSetNumber(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "ROADRAGE", liRoadRageElo),
                  "CgsNetwork::DirtySock::TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"ROADRAGE\", liRoadRageElo)",
                  CGS_ARTIST_FILE, 639);
    CGS_ASSERT_AT(TagFieldSetNumber(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "BURNINGHOMERUN",
                                    liBurningHomeRunElo),
                  "CgsNetwork::DirtySock::TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"BURNINGHOMERUN\", liBurningHomeRunElo)",
                  CGS_ARTIST_FILE, 640);

    SendCustomCommand(E_ACTION_SET_ELO, mpServerInterface->GetMessageBuffer());
}

// GetFriendsListFromServer @ 0x8258FD18 -- write the "TAG=F" filter, then send 'get friends'.
void ServerInterfaceCustomCommands::GetFriendsListFromServer(CustomCommandCallback lCallback, void* lpData)
{
    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    // Every buffer use goes through GetMessageBuffer (DWARF lists four calls; ARTIST 0x8258FD34..
    // 0x8258FE60), the field write inside its assert, as the assert text quotes it.
    CGS_ASSERT_AT(mpServerInterface->GetMessageBuffer(), "mpServerInterface->GetMessageBuffer()",
                  CGS_ARTIST_FILE, 851);
    mpServerInterface->GetMessageBuffer()[0] = 0;
    CGS_ASSERT_AT(TagFieldSetString(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "TAG", "F"),
                  "CgsNetwork::DirtySock::TagFieldSetString( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"TAG\", \"F\" )",
                  CGS_ARTIST_FILE, 861);

    SendCustomCommand(E_ACTION_GET_FRIENDS, mpServerInterface->GetMessageBuffer());
}

// GetLocalRoadRulesHighScores @ 0x8258FB10 -- write SKEY/NUM/IDX, then send 'get local rr'.
void ServerInterfaceCustomCommands::GetLocalRoadRulesHighScores(s32 liNumScoresToDownload,
                                                                s32 liNextRoadIndexToDownload,
                                                                const char* lpcRoadRulesServerKey,
                                                                CustomCommandCallback lCallback, void* lpData)
{
    CGS_ASSERT_AT(liNumScoresToDownload != 0, "liNumScoresToDownload", CGS_ARTIST_FILE, 808);

    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    // ARTIST 0x8258FB98..0x8258FCF8: GetMessageBuffer at each use, the fields inside their asserts.
    mpServerInterface->GetMessageBuffer()[0] = 0;
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "SKEY", lpcRoadRulesServerKey),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"SKEY\", lpcRoadRulesServerKey )",
                  CGS_ARTIST_FILE, 820);
    CGS_ASSERT_AT(TagFieldSetNumber(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "NUM", liNumScoresToDownload),
                  "CgsNetwork::DirtySock::TagFieldSetNumber( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"NUM\", liNumScoresToDownload )",
                  CGS_ARTIST_FILE, 826);
    CGS_ASSERT_AT(TagFieldSetNumber(mpServerInterface->GetMessageBuffer(),
                                    mpServerInterface->GetMessageBufferLength(), "IDX", liNextRoadIndexToDownload),
                  "CgsNetwork::DirtySock::TagFieldSetNumber( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"IDX\", liNextRoadIndexToDownload )",
                  CGS_ARTIST_FILE, 830);

    SendCustomCommand(E_ACTION_GET_LOCAL_ROAD_RULES_SCORES, mpServerInterface->GetMessageBuffer());
}

// UploadOfflineProgress @ 0x82590908 -- pack the OFFPROG structure + FBURNCHALL count, send.
void ServerInterfaceCustomCommands::UploadOfflineProgress(
    const NetworkInOfflineProgression::OfflineProgressionT* lpOfflineProgression,
    s32 liFreeburnChallengeSuccessCount)
{
    CGS_ASSERT_AT(lpOfflineProgression != 0, "lpOfflineProgression", CGS_ARTIST_FILE, 1317);
    CGS_ASSERT_AT(mpServerInterface != 0, "mpServerInterface", CGS_ARTIST_FILE, 1318);

    // DWARF: no locals, three GetMessageBuffer calls (ARTIST 0x825909AC / 0x825909BC: the clear
    // and the OFFPROG field each read the buffer through it).
    mpServerInterface->GetMessageBuffer()[0] = 0;

    // The OFFPROG field packs the offline-progression record with the X360 byte pattern.
    TagFieldSetStructure(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "OFFPROG",
                         lpOfflineProgression, 64, "lllwwwbbb13s13s13sb");
    TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH,
                      "FBURNCHALL", liFreeburnChallengeSuccessCount);

    SendCustomCommand(E_ACTION_UPLOAD_OFFLINE_PROGRESSION, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// GetRoadRulesHighScores @ 0x8258F900 -- build a comma-separated "R" road list [start, end)
// (capped at 64 roads), set it, then post the request inline (StartActionCore + LobbyApiRequestCB).
void ServerInterfaceCustomCommands::GetRoadRulesHighScores(u32 luTimeStampOfLastDownload,
                                                           s32 liNumScoresToDownload,
                                                           s32 liNextRoadIndexToDownload,
                                                           CustomCommandCallback lCallback, void* lpData)
{
    (void)luTimeStampOfLastDownload;  // unused: the request names only the road list

    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    mpServerInterface->GetMessageBuffer()[0] = 0;

    // DWARF BrnServerInterfaceCustomCommands.cpp:722..725. ARTIST passes the table size 120 as the
    // SPrintf / strncat bound for both buffers (0x8258F9B4 / 0x8258F9C0).
    char lacRoadIndex[KI_MAX_CHAR_PER_RECORD_INDEX];
    char lacRoadsToGetScoresFor[KI_ROAD_RULES_DOWNLOAD_ROADS_ARRAY_SIZE];
    s32 liIndex;
    s32 liEndRoadIndex;
    CgsCore::MemSet(lacRoadIndex, 0, sizeof(lacRoadIndex));
    CgsCore::MemSet(lacRoadsToGetScoresFor, 0, sizeof(lacRoadsToGetScoresFor));

    liEndRoadIndex = rw::core::stdc::Min(liNextRoadIndexToDownload + liNumScoresToDownload, 64);

    for (liIndex = liNextRoadIndexToDownload; liIndex < liEndRoadIndex; ++liIndex)
    {
        CgsCore::SPrintf(lacRoadIndex, KI_ROAD_RULES_DOWNLOAD_ROADS_ARRAY_SIZE, "%d", liIndex);
        std::strncat(lacRoadsToGetScoresFor, lacRoadIndex, KI_ROAD_RULES_DOWNLOAD_ROADS_ARRAY_SIZE);
        if (liIndex + 1 != liEndRoadIndex)
        {
            std::strncat(lacRoadsToGetScoresFor, ",", KI_ROAD_RULES_DOWNLOAD_ROADS_ARRAY_SIZE);
        }
    }

    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "R", lacRoadsToGetScoresFor),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"R\", lacRoadsToGetScoresFor )",
                  CGS_ARTIST_FILE, 787);

    SendCustomCommand(E_ACTION_GET_ROAD_RULES_SCORES, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// SetRoadRulesForLocalPlayer @ 0x8258F3E0 -- serialise the upload table into comma-separated
// "V" (scores), "R" (record indices) and "C" (car ids) fields, plus SKEY and the 64-bit "U"
// unique id, then send. DWARF (_compile/BrnNetworkUnity.cpp, cpp:626) lists seven function-scope
// locals, four CgsCore::MemSet calls (the three tables and lacCarID), GetScoreValue / GetRecordIndex /
// GetCarID and NetworkEncodeUncompressedCgsID, and six GetMessageBuffer calls (the clear, the five
// tag writes); the seventh is SendCustomCommand's argument.
void ServerInterfaceCustomCommands::SetRoadRulesForLocalPlayer(RoadRulesUploadData* lpRoadRulesData,
                                                               const char* lpcRoadRulesServerKey,
                                                               CustomCommandCallback lCallback, void* lpData)
{
    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    CGS_ASSERT_AT(lpRoadRulesData != 0, "lpRoadRulesData", CGS_ARTIST_FILE, 671);
    CGS_ASSERT_AT(lpRoadRulesData->GetNumScores() > 0, "lpRoadRulesData->GetNumScores() > 0", CGS_ARTIST_FILE, 672);

    mpServerInterface->GetMessageBuffer()[0] = 0;

    char lacRecordValues[KI_ROAD_RULES_SCORE_ARRAY_SIZE];
    char lacRecordIndices[KI_ROAD_RULES_RECORD_INDEX_ARRAY_SIZE];
    char lacRecordCarIDs[KI_ROAD_RULES_CAR_ID_ARRAY_SIZE];
    char lacRecordValue[KI_MAX_CHAR_PER_SCORE];
    char lacRecordIndex[KI_MAX_CHAR_PER_RECORD_INDEX];
    char lacCarID[KI_CAR_ID_LENGTH];
    s32 liIndex;

    CgsCore::MemSet(lacRecordValues, 0, sizeof(lacRecordValues));
    CgsCore::MemSet(lacRecordIndices, 0, sizeof(lacRecordIndices));
    CgsCore::MemSet(lacRecordCarIDs, 0, sizeof(lacRecordCarIDs));

    for (liIndex = 0; liIndex < lpRoadRulesData->GetNumScores(); ++liIndex)
    {
        CgsCore::MemSet(lacCarID, 0, sizeof(lacCarID));
        CgsCore::SPrintf(lacRecordValue, KI_MAX_CHAR_PER_SCORE, "%d", lpRoadRulesData->GetScoreValue(liIndex));
        CgsCore::SPrintf(lacRecordIndex, KI_MAX_CHAR_PER_RECORD_INDEX, "%d", lpRoadRulesData->GetRecordIndex(liIndex));
        CgsIDUnCompress(lpRoadRulesData->GetCarID(liIndex), lacCarID);
        CgsNetwork::NetworkEncodeUncompressedCgsID(lacCarID);

        std::strncat(lacRecordValues, lacRecordValue, KI_ROAD_RULES_SCORE_ARRAY_SIZE);
        std::strncat(lacRecordIndices, lacRecordIndex, KI_ROAD_RULES_RECORD_INDEX_ARRAY_SIZE);
        std::strncat(lacRecordCarIDs, lacCarID, KI_ROAD_RULES_CAR_ID_ARRAY_SIZE);
        if (liIndex + 1 != lpRoadRulesData->GetNumScores())
        {
            std::strncat(lacRecordValues, ",", KI_ROAD_RULES_SCORE_ARRAY_SIZE);
            std::strncat(lacRecordIndices, ",", KI_ROAD_RULES_RECORD_INDEX_ARRAY_SIZE);
            std::strncat(lacRecordCarIDs, ",", KI_ROAD_RULES_CAR_ID_ARRAY_SIZE);
        }
    }

    // The assert texts quote each call (read from the image: ARTIST 0x8208A778 / 0x8208A6E0 /
    // 0x8208A648 / 0x8208A5B0 / 0x8208A508), lines 712 / 718 / 723 / 728 / 733.
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "SKEY", lpcRoadRulesServerKey),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"SKEY\", lpcRoadRulesServerKey )",
                  CGS_ARTIST_FILE, 712);
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "R", lacRecordIndices),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"R\", lacRecordIndices )",
                  CGS_ARTIST_FILE, 718);
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "V", lacRecordValues),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"V\", lacRecordValues )",
                  CGS_ARTIST_FILE, 723);
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "C", lacRecordCarIDs),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"C\", lacRecordCarIDs )",
                  CGS_ARTIST_FILE, 728);
    CGS_ASSERT_AT(TagFieldSetNumber64(mpServerInterface->GetMessageBuffer(),
                                      mpServerInterface->GetMessageBufferLength(), "U",
                                      lpRoadRulesData->GetUniqueID()),
                  "CgsNetwork::DirtySock::TagFieldSetNumber64( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"U\", lpRoadRulesData->GetUniqueID() )",
                  CGS_ARTIST_FILE, 733);

    SendCustomCommand(E_ACTION_SET_ROAD_RULES_SCORES, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// OverWriteServerFriendsRecord @ 0x825902B0 -- build a comma-separated quoted-name "SET" list
// (TAG=F), then post the 'upload friends' request inline.
void ServerInterfaceCustomCommands::OverWriteServerFriendsRecord(
    const CgsNetwork::PlayerName* lpaFriendsNames, s32 liNumBuddies)
{
    CGS_ASSERT_AT(liNumBuddies > 0, "liNumBuddies > 0", CGS_ARTIST_FILE, 998);
    CGS_ASSERT_AT(!lpaFriendsNames[0].IsEmpty(), "!lpaFriendsNames[0].IsEmpty()", CGS_ARTIST_FILE, 999);

    mpCallbackData = 0;  // a1[10]
    mpCallback     = 0;  // a1[9]

    // ARTIST 0x8259032C..0x82590594: GetMessageBuffer at each use, the fields inside their asserts
    // (texts quoted from the image), SendCustomCommand inlined after the loop (its line 578).
    CGS_ASSERT_AT(mpServerInterface->GetMessageBuffer(), "mpServerInterface->GetMessageBuffer()",
                  CGS_ARTIST_FILE, 1004);
    mpServerInterface->GetMessageBuffer()[0] = 0;
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "TAG", "F"),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"TAG\", \"F\" )",
                  CGS_ARTIST_FILE, 1014);

    if (liNumBuddies > 0)
    {
        // DWARF BrnServerInterfaceCustomCommands.cpp:961..963 (PS3 sizes 2300 / 23; ARTIST's are the 1900
        // it clears and appends to and the 19 it formats into: frame 0x840, list at +0x70). The clear is
        // CgsCore::MemSet in DWARF (XMemSet in ARTIST, 0x82590434).
        char lacFriendsList[KI_FRIENDS_LIST_MAX_LENGTH];
        char lacAppendPlayerName[KI_APPEND_NAME_MAX_LENGTH];
        s32 liFriendIndex;
        CgsCore::MemSet(lacFriendsList, 0, sizeof(lacFriendsList));

        for (liFriendIndex = 0; liFriendIndex < liNumBuddies; ++liFriendIndex)
        {
            // Names with embedded spaces are quoted; others are written bare.
            if (std::strchr(lpaFriendsNames[liFriendIndex].GetPlayerName(), ' ') != 0)
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "\"%s\"",
                                 lpaFriendsNames[liFriendIndex].GetPlayerName());
            }
            else
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "%s",
                                 lpaFriendsNames[liFriendIndex].GetPlayerName());
            }
            std::strncat(lacFriendsList, lacAppendPlayerName, KI_FRIENDS_LIST_MAX_LENGTH);
            if (liFriendIndex + 1 != liNumBuddies)
            {
                std::strncat(lacFriendsList, ",", KI_FRIENDS_LIST_MAX_LENGTH);
            }
        }

        CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                     mpServerInterface->GetMessageBufferLength(), "SET", lacFriendsList),
                      "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                      "mpServerInterface->GetMessageBufferLength(), \"SET\", lacFriendsList )",
                      CGS_ARTIST_FILE, 1048);
    }

    SendCustomCommand(E_ACTION_UPLOAD_FRIENDS, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// UpdateServerFriendsRecord @ 0x8258FE78 -- build TAG=F plus an "ADD" and/or "DELETE"
// comma-separated quoted-name list, then send the 'upload friends' request. DWARF (cpp:849) lists
// the three function-scope locals once: the one list and name buffer serve both lists (ARTIST
// clears the same stack list, r1+0x70, for each).
void ServerInterfaceCustomCommands::UpdateServerFriendsRecord(
    const CgsNetwork::PlayerName* lpaPlayerNamesToAdd,
    const CgsNetwork::PlayerName* lpaPlayerNamesToRemove,
    s32 liNumPlayersToAdd, s32 liNumPlayersToRemove,
    CustomCommandCallback lCallback, void* lpData)
{
    CGS_ASSERT_AT((liNumPlayersToAdd > 0) || (liNumPlayersToRemove > 0),
                  "( liNumPlayersToAdd > 0 ) || ( liNumPlayersToRemove > 0 )", CGS_ARTIST_FILE, 888);
    CGS_ASSERT_AT((!lpaPlayerNamesToAdd[0].IsEmpty()) || (!lpaPlayerNamesToRemove[0].IsEmpty()),
                  "( !lpaPlayerNamesToAdd[0].IsEmpty() ) || ( !lpaPlayerNamesToRemove[0].IsEmpty() )",
                  CGS_ARTIST_FILE, 890);

    mpCallbackData = lpData;     // a1[10]
    mpCallback     = lCallback;  // a1[9]

    // ARTIST 0x8258FF14..0x8258FFE4: GetMessageBuffer at each use, the fields inside their asserts.
    CGS_ASSERT_AT(mpServerInterface->GetMessageBuffer(), "mpServerInterface->GetMessageBuffer()",
                  CGS_ARTIST_FILE, 895);
    mpServerInterface->GetMessageBuffer()[0] = 0;
    CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                 mpServerInterface->GetMessageBufferLength(), "TAG", "F"),
                  "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                  "mpServerInterface->GetMessageBufferLength(), \"TAG\", \"F\" )",
                  CGS_ARTIST_FILE, 905);

    char lacFriendsList[KI_FRIENDS_LIST_MAX_LENGTH];
    char lacAppendPlayerName[KI_APPEND_NAME_MAX_LENGTH];
    s32 liFriendIndex;

    if (liNumPlayersToAdd > 0)
    {
        CgsCore::MemSet(lacFriendsList, 0, sizeof(lacFriendsList));

        for (liFriendIndex = 0; liFriendIndex < liNumPlayersToAdd; ++liFriendIndex)
        {
            // Names with embedded spaces are quoted; others are written bare.
            if (std::strchr(lpaPlayerNamesToAdd[liFriendIndex].GetPlayerName(), ' ') != 0)
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "\"%s\"",
                                 lpaPlayerNamesToAdd[liFriendIndex].GetPlayerName());
            }
            else
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "%s",
                                 lpaPlayerNamesToAdd[liFriendIndex].GetPlayerName());
            }
            std::strncat(lacFriendsList, lacAppendPlayerName, KI_FRIENDS_LIST_MAX_LENGTH);
            if (liFriendIndex + 1 != liNumPlayersToAdd)
            {
                std::strncat(lacFriendsList, ",", KI_FRIENDS_LIST_MAX_LENGTH);
            }
        }

        CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                     mpServerInterface->GetMessageBufferLength(), "ADD", lacFriendsList),
                      "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                      "mpServerInterface->GetMessageBufferLength(), \"ADD\", lacFriendsList )",
                      CGS_ARTIST_FILE, 938);
    }

    if (liNumPlayersToRemove > 0)
    {
        CgsCore::MemSet(lacFriendsList, 0, sizeof(lacFriendsList));

        for (liFriendIndex = 0; liFriendIndex < liNumPlayersToRemove; ++liFriendIndex)
        {
            if (std::strchr(lpaPlayerNamesToRemove[liFriendIndex].GetPlayerName(), ' ') != 0)
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "\"%s\"",
                                 lpaPlayerNamesToRemove[liFriendIndex].GetPlayerName());
            }
            else
            {
                CgsCore::SPrintf(lacAppendPlayerName, KI_APPEND_NAME_MAX_LENGTH, "%s",
                                 lpaPlayerNamesToRemove[liFriendIndex].GetPlayerName());
            }
            std::strncat(lacFriendsList, lacAppendPlayerName, KI_FRIENDS_LIST_MAX_LENGTH);
            if (liFriendIndex + 1 != liNumPlayersToRemove)
            {
                std::strncat(lacFriendsList, ",", KI_FRIENDS_LIST_MAX_LENGTH);
            }
        }

        CGS_ASSERT_AT(TagFieldSetRaw(mpServerInterface->GetMessageBuffer(),
                                     mpServerInterface->GetMessageBufferLength(), "DELETE", lacFriendsList),
                      "CgsNetwork::DirtySock::TagFieldSetRaw( mpServerInterface->GetMessageBuffer(), "
                      "mpServerInterface->GetMessageBufferLength(), \"DELETE\", lacFriendsList )",
                      CGS_ARTIST_FILE, 972);
    }

    SendCustomCommand(E_ACTION_UPLOAD_FRIENDS, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// UploadLiveRevengeData @ 0x82590A88 -- pack each rival as a RIVAL%i structure field, then
// post the 'upload rivals' request inline. No-op when liNumberToUpload == 0.
void ServerInterfaceCustomCommands::UploadLiveRevengeData(const ServerGeneratedTypes::RivalDataT* lpRivalData,
                                                          const s32* lpiRivalIDs,
                                                          s32 liNumberToUpload)
{
    CGS_ASSERT_AT(lpRivalData != 0, "lpRivalData", CGS_ARTIST_FILE, 1352);
    CGS_ASSERT_AT(liNumberToUpload >= 0, "liNumberToUpload >= 0", CGS_ARTIST_FILE, 1353);

    if (liNumberToUpload > 0)
    {
        mpServerInterface->GetMessageBuffer()[0] = 0;

        // One 64-byte rival record per row; lpiRivalIDs supplies each row's id. DWARF locals
        // liRivalIndex and the loop's char lacBuffer[7].
        for (s32 liRivalIndex = 0; liRivalIndex < liNumberToUpload; ++liRivalIndex)
        {
            char lacBuffer[7];
            CgsCore::SPrintf(lacBuffer, 7, "RIVAL%i", lpiRivalIDs[liRivalIndex]);
            TagFieldSetStructure(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH,
                                 lacBuffer, &lpRivalData[liRivalIndex],
                                 static_cast<s32>(sizeof(ServerGeneratedTypes::RivalDataT)),
                                 "llllllllllll16s");
        }

        // ARTIST inlines SendCustomCommand here (its lpcMessageData assert, line 578 at
        // 0x82590C28); the action-count assert folds away for the constant action.
        SendCustomCommand(E_ACTION_UPLOAD_RIVAL_DATA, mpServerInterface->GetMessageBuffer());
    }
}

// ---------------------------------------------------------------------------
// UploadFreeBurnLobbyStats -- the finished free-burn lobby game's takedowns, crashes, completed
// challenges (each only when positive), distance, time and rival count. Without a login the
// stats are dropped with a log line.
void ServerInterfaceCustomCommands::UploadFreeBurnLobbyStats(
    const BrnGameState::GameStateModuleIO::OnlineGameResults* lpResults,
    s32 liNumberOfRivals, s32 liNumberOfChallengesCompleted)
{
    // The logged-in arm first, the warning in the else (ARTIST 0x825906D8 branches to the warning
    // placed at the end, 0x825908E0).
    if (static_cast<CgsNetwork::ServerInterfaceConnection*>(mpServerInterface->GetConnectionComponent())->IsLoggedIn())
    {
        mpServerInterface->GetMessageBuffer()[0] = 0;

        if (lpResults->miTakedownsFor > 0)
        {
            TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "TKDNF",
                              lpResults->miTakedownsFor);
        }
        if (lpResults->miTakedownsAgainst > 0)
        {
            TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "TKDNA",
                              lpResults->miTakedownsAgainst);
        }
        if (lpResults->miMarkedManTakedownsFor > 0)
        {
            TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "CRSH",
                              lpResults->miMarkedManTakedownsFor);
        }
        if (liNumberOfChallengesCompleted > 0)
        {
            TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "FBCHAL",
                              liNumberOfChallengesCompleted);
        }

        TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "DIST",
                          static_cast<s32>(lpResults->mfMetersDriven));
        TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "TIME",
                          lpResults->mSecondsInEvent.GetSeconds());
        TagFieldSetNumber(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH, "RIVALS",
                          liNumberOfRivals);

        SendCustomCommand(E_ACTION_UPLOAD_FREEBURN_LOBBY_STATS, mpServerInterface->GetMessageBuffer());
    }
    else
    {
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
            << "WARNING: Trying to upload freeburn stats whilst not connect, these have now been lost. ";
    }
}

// ---------------------------------------------------------------------------
// ConvertError @ 0x82583888 -- map a {kind, code} fourcc pair to a server-interface error.
int ServerInterfaceCustomCommands::ConvertError(int liMessageKind, int liMessageCode)
{
    if (liMessageCode == 0)
        return 0;

    if (liMessageCode == KI_CODE_NOT_RECOGNISED)
    {
        // ARTIST 0x825838C0: the 4-byte kind fourcc is copied into a NUL-terminated char buffer
        // (XMemCpy) and streamed into the assert: "Server doesn't recongise: <kind>\n" (cpp:1126).
        char lacMessageKind[5];
        XMemCpy(lacMessageKind, &liMessageKind, 4);
        lacMessageKind[4] = 0;
        CGS_FAIL_STREAM_AT("Server doesn't recongise: " << lacMessageKind << "\n", CGS_ARTIST_FILE, 1126);
        return 140;
    }
    if (liMessageCode == KI_CODE_TIMEOUT)
        return 5;
    if (liMessageCode == KI_CODE_IN_PROGRESS)
        return 6;

    // Scan the generic mapping table for a row matching both kind and code.
    for (s32 liIndex = 0; liIndex < KI_NUMBER_OF_ERROR_MAPPINGS; ++liIndex)
    {
        if (KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liMessageKind == liMessageKind &&
            KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liMessageCode == liMessageCode)
        {
            return KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liServerInterfaceErrorCode;
        }
    }

    // Not in the table (ARTIST 0x825839E0): kind and code render as 4-char strings, both copied
    // before the stream is opened, then "Unhandled custom command message type: <kind>/<code>\n".
    char lacMessageKind[5];
    char lacMessageCode[5];
    XMemCpy(lacMessageKind, &liMessageKind, 4);
    XMemCpy(lacMessageCode, &liMessageCode, 4);
    lacMessageKind[4] = 0;
    lacMessageCode[4] = 0;
    CGS_FAIL_STREAM_AT("Unhandled custom command message type: " << lacMessageKind << "/" << lacMessageCode << "\n",
                       CGS_ARTIST_FILE, 1159);
    return 1;
}

// ---------------------------------------------------------------------------
// ConvertEventScoreUploadError @ 0x82583B10 -- map an event-score-upload {kind, code} fourcc
// pair to a server-interface error. Structurally the same {special cases + generic table scan}
// as ConvertError, but the 'badc' ("server doesn't recognise") case logs into the debug-print
// stream (CgsDev::Log::gpDebugPrint) rather than firing an assert.
int ServerInterfaceCustomCommands::ConvertEventScoreUploadError(int liMessageKind, int liMessageCode)
{
    if (liMessageCode == 0)
        return 0;

    if (liMessageCode == KI_CODE_NOT_RECOGNISED)  // 'badc'
    {
        // The X360 renders the 4-byte kind fourcc as a NUL-terminated 4-char string and streams
        // "Server doesn't recognise: <kind>\n" into CgsDev::Log::gpDebugPrint (off_82F335C8).
        char lacKind[5];
        XMemCpy(lacKind, &liMessageKind, 4);
        lacKind[4] = 0;
        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "Server doesn't recognise: " << lacKind << "\n";
        return 140;
    }
    if (liMessageCode == KI_CODE_TIMEOUT)      // 'time'
        return 5;
    if (liMessageCode == KI_CODE_IN_PROGRESS)  // 'iper'
        return 6;

    // Scan the generic mapping table for a row matching both kind and code.
    for (s32 liIndex = 0; liIndex < KI_NUMBER_OF_ERROR_MAPPINGS; ++liIndex)
    {
        if (KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liMessageKind == liMessageKind &&
            KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liMessageCode == liMessageCode)
        {
            return KA_CUSTOM_COMMAND_ERROR_MAPPING[liIndex].liServerInterfaceErrorCode;
        }
    }

    // Not in the table (ARTIST 0x82583C14): kind and code render as 4-char strings, then
    // "Unhandled custom command message type: <kind>/<code>\n" is streamed into the assert (cpp:1224).
    char lacMessageKind[5];
    char lacMessageCode[5];
    XMemCpy(lacMessageKind, &liMessageKind, 4);
    XMemCpy(lacMessageCode, &liMessageCode, 4);
    lacMessageKind[4] = 0;
    lacMessageCode[4] = 0;
    CGS_FAIL_STREAM_AT("Unhandled custom command message type: " << lacMessageKind << "/" << lacMessageCode << "\n",
                       CGS_ARTIST_FILE, 1224);
    return 1;
}

// ---------------------------------------------------------------------------
// UploadEventScoreData @ 0x825905D8 -- stash the callback + user data, serialise the batch of
// event scores into the message buffer, then post the 'event score data' upload (action 8).
void ServerInterfaceCustomCommands::UploadEventScoreData(EventScoreUploadData* lpEventScoreUploadData,
                                                         CustomCommandCallback lCallback, void* lpData)
{
    mpCallbackData = lpData;     // a1[10] -- stw r6, 0x28
    mpCallback     = lCallback;  // a1[9]  -- stw r5, 0x24

    CGS_ASSERT_AT(lpEventScoreUploadData != 0, "lpEventScoreUploadData",
        CGS_ARTIST_FILE, 1071 /* ARTIST 0x82590604 */);

    lpEventScoreUploadData->SerialiseToString(mpServerInterface->GetMessageBuffer(), KI_MESSAGE_BUFFER_LENGTH);

    // void: ARTIST 0x82590698 leaves SendCustomCommand's r3 (both callers ignore the result).
    SendCustomCommand(E_ACTION_UPLOAD_EVENT_SCORE_DATA, mpServerInterface->GetMessageBuffer());
}

// ---------------------------------------------------------------------------
// ~ServerInterfaceCustomCommands (scalar deleting destructor @ 0x827DE408).
// The X360 thunk restores this leaf class's vtable (off_820CDBF8) at this+0 and conditionally
// runs operator delete (the MSVC flag-bit-0 `delete this` path). Emitting the destructor as
// virtual makes the compiler synthesise exactly that thunk; there are no owned resources to
// release (Construct only nulls the POD members), so the body is empty. Mirrors the committed
// CgsNetwork::ServerInterfaceEndGameDataBase virtual-destructor pattern.

// ---------------------------------------------------------------------------
// _CustomCommandSentCallback @ 0x8258F020 -- LobbyApiRequestCB completion trampoline:
// forwards to HandleIncomingMessage(lpUserData, lpMsg).
void ServerInterfaceCustomCommands::_CustomCommandSentCallback(::LobbyApiRefT* /*lpLobbyApi*/,
                                                               ::LobbyApiMsgT* lpMsg,
                                                               void* lpUserData)
{
    static_cast<ServerInterfaceCustomCommands*>(lpUserData)->HandleIncomingMessage(lpMsg);
}

// ---------------------------------------------------------------------------
// EndAction (DWARF cpp:1035, private, void EndAction(int32_t liMessageCode, int32_t liErrorCode); no
// ARTIST copy: inlined into HandleIncomingMessage). The reply is converted by the CURRENT action's
// converter (the event-score upload has its own, every other action uses ConvertError) and handed to
// the component's EndActionCore, which ARTIST calls directly (0x8258A754, not through the vtable). The
// converters are static members (kind in r3, code in r4, no `this`) and ARTIST 0x820872D0 holds their
// table right after KI_ACTIONS_TO_MESSAGE_CODES.
void ServerInterfaceCustomCommands::EndAction(s32 liMessageCode, s32 liErrorCode)
{
    typedef int (*ErrorConverter)(int, int);
    static const ErrorConverter KA_ACTION_ERROR_CONVERTERS[E_ACTION_COUNT] =
    {
        &ServerInterfaceCustomCommands::ConvertError,                  // [0]
        &ServerInterfaceCustomCommands::ConvertError,                  // [1]
        &ServerInterfaceCustomCommands::ConvertError,                  // [2]
        &ServerInterfaceCustomCommands::ConvertError,                  // [3]
        &ServerInterfaceCustomCommands::ConvertError,                  // [4]
        &ServerInterfaceCustomCommands::ConvertError,                  // [5]
        &ServerInterfaceCustomCommands::ConvertError,                  // [6]
        &ServerInterfaceCustomCommands::ConvertError,                  // [7]
        &ServerInterfaceCustomCommands::ConvertEventScoreUploadError,  // [8]
        &ServerInterfaceCustomCommands::ConvertError,                  // [9]
        &ServerInterfaceCustomCommands::ConvertError,                  // [10]
    };
    CgsNetwork::ServerInterfaceComponent::EndActionCore(KA_ACTION_ERROR_CONVERTERS[meCurrentAction](liMessageCode, liErrorCode));
}

// ---------------------------------------------------------------------------
// HandleIncomingMessage @ 0x82589C70 -- parse the completed lobby reply: dispatch on the
// message kind fourcc, build the appropriate result blob, end the action with the converted
// error, then run the stored callback and clear it. DWARF (cpp:288, _compile/BrnNetworkUnity.cpp)
// lists the function-scope laServerPlayerNames / lbSuccess / lpParamData and one block per reply
// kind; the console's compare tree over lpMsg->kind (ARTIST 0x82589CE8) is a switch.
void ServerInterfaceCustomCommands::HandleIncomingMessage(::LobbyApiMsgT* lpMsg)
{
    char laServerPlayerNames[100][KI_ROAD_RULES_NAME_LENGTH];  // PS3 DWARF char[100][20]; ARTIST strides 16 (XMemSet 0x640)
    bool lbSuccess = false;
    void* lpParamData = 0;

    CGS_ASSERT_AT(mpServerInterface != 0, "mpServerInterface", CGS_ARTIST_FILE, 318);
    CGS_ASSERT_AT(lpMsg != 0, "lpMsg", CGS_ARTIST_FILE, 319);

    switch (lpMsg->kind)
    {
    case 'gelo':  // E_ACTION_GET_ELO
        if (lpMsg->code == 0)
        {
            CGS_ASSERT_AT(mpiRaceElo != 0, "mpiRaceElo", CGS_ARTIST_FILE, 329);
            CGS_ASSERT_AT(mpiRoadRageElo != 0, "mpiRoadRageElo", CGS_ARTIST_FILE, 330);
            CGS_ASSERT_AT(mpiBurningHomeRunElo != 0, "mpiBurningHomeRunElo", CGS_ARTIST_FILE, 331);

            *mpiRaceElo           = TagFieldGetNumber(TagFieldFind(lpMsg->pData, "RACE"), 0);
            *mpiRoadRageElo       = TagFieldGetNumber(TagFieldFind(lpMsg->pData, "ROADRAGE"), 0);
            *mpiBurningHomeRunElo = TagFieldGetNumber(TagFieldFind(lpMsg->pData, "BURNINGHOMERUN"), 0);
            lbSuccess = true;
        }
        mpiRaceElo           = 0;
        mpiRoadRageElo       = 0;
        mpiBurningHomeRunElo = 0;
        break;

    case 'rrgt':  // E_ACTION_GET_ROAD_RULES_SCORES
        if (lpMsg->code == 0)
        {
            RoadRulesDownloadData lDownloadData;
            BrnStreetData::ScoreType leScoreType;
            char lacPlayerName[KI_ROAD_RULES_NAME_LENGTH];
            char lacScoreValue[KI_MAX_CHAR_PER_SCORE];
            char* lpcToken;

            lDownloadData.Construct();
            mpServerInterface->GetMessageBuffer()[0] = 0;
            CgsCore::StrnCpy(mpServerInterface->GetMessageBuffer(), lpMsg->pData, KI_MESSAGE_BUFFER_LENGTH);

            leScoreType = BrnStreetData::E_SCORE_TYPE_START;
            lpcToken = std::strtok(mpServerInterface->GetMessageBuffer(), ",");
            while (lpcToken != 0)
            {
                CgsCore::StrnCpy(lacPlayerName, lpcToken, KI_ROAD_RULES_NAME_LENGTH);
                lpcToken = std::strtok(0, ",");
                CgsCore::StrnCpy(lacScoreValue, lpcToken, KI_MAX_CHAR_PER_SCORE);

                // A {"0","0"} name/score pair decodes to an empty record.
                if (_strnicmp(lacPlayerName, "0", KI_ROAD_RULES_NAME_LENGTH) == 0 &&
                    _strnicmp(lacScoreValue, "0", KI_ROAD_RULES_NAME_LENGTH) == 0)
                {
                    CgsCore::MemSet(lacPlayerName, 0, KI_ROAD_RULES_NAME_LENGTH);
                    CgsCore::MemSet(lacScoreValue, 0, KI_MAX_CHAR_PER_SCORE);
                }

                lDownloadData.SetDownloadedRoadRulesData(lacPlayerName, leScoreType, std::atoi(lacScoreValue));
                leScoreType++;
                if (leScoreType == BrnStreetData::E_SCORE_TYPE_COUNT)
                {
                    leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                }
                lpcToken = std::strtok(0, ",");
            }
            lpParamData = &lDownloadData;
            lbSuccess = true;
        }
        break;

    case 'rrlc':  // E_ACTION_GET_LOCAL_ROAD_RULES_SCORES
        if (lpMsg->code == 0)
        {
            RoadRulesLocalPlayerDownloadedScores lDownloadData;
            BrnStreetData::ScoreType leScoreType;
            u64 lu64UniqueID;
            u32 luUniqueIDLowBits;
            u32 luUniqueIDHighBits;
            char lacUniqueID[KI_CAR_ID_LENGTH];
            char lacScoreValue[KI_MAX_CHAR_PER_SCORE];
            char* lpcToken;

            mpServerInterface->GetMessageBuffer()[0] = 0;
            CgsCore::StrnCpy(mpServerInterface->GetMessageBuffer(), lpMsg->pData, KI_MESSAGE_BUFFER_LENGTH);

            leScoreType = BrnStreetData::E_SCORE_TYPE_START;
            lpcToken = std::strtok(mpServerInterface->GetMessageBuffer(), ",");
            CgsCore::StrnCpy(lacUniqueID, lpcToken, KI_CAR_ID_LENGTH);
            luUniqueIDLowBits = std::atoi(lacUniqueID);
            lpcToken = std::strtok(0, ",");
            CgsCore::StrnCpy(lacUniqueID, lpcToken, KI_CAR_ID_LENGTH);
            luUniqueIDHighBits = std::atoi(lacUniqueID);
            lu64UniqueID = (static_cast<u64>(luUniqueIDHighBits) << 32) + luUniqueIDLowBits;
            lDownloadData.Construct(lu64UniqueID);

            lpcToken = std::strtok(0, ",");
            while (lpcToken != 0)
            {
                CgsCore::StrnCpy(lacScoreValue, lpcToken, KI_MAX_CHAR_PER_SCORE);
                lDownloadData.SetDownloadedRoadRulesData(leScoreType, std::atoi(lacScoreValue));
                leScoreType++;
                if (leScoreType == BrnStreetData::E_SCORE_TYPE_COUNT)
                {
                    leScoreType = BrnStreetData::E_SCORE_TYPE_START;
                }
                lpcToken = std::strtok(0, ",");
            }
            lpParamData = &lDownloadData;
            lbSuccess = true;
        }
        break;

    case 'fget':  // E_ACTION_GET_FRIENDS
        if (lpMsg->code == 0)
        {
            s32 liFriendIndex;
            {
                const char* lpcFriends;

                CGS_ASSERT_AT(mpServerInterface != 0, "mpServerInterface", CGS_ARTIST_FILE, 495);
                CGS_ASSERT_AT(mpServerInterface->GetMessageBuffer(), "mpServerInterface->GetMessageBuffer()",
                              CGS_ARTIST_FILE, 496);

                lpcFriends = TagFieldFind(lpMsg->pData, "F");
                CgsCore::MemSet(laServerPlayerNames, 0, sizeof(laServerPlayerNames));

                liFriendIndex = 0;
                while (TagFieldGetDelim(lpcFriends, laServerPlayerNames[liFriendIndex],
                                        KI_ROAD_RULES_NAME_LENGTH, "", liFriendIndex, ',') > 0)
                {
                    ++liFriendIndex;
                }
            }
            lpParamData = laServerPlayerNames;
            lbSuccess = true;
        }
        break;

    case 'fupd':  // E_ACTION_UPLOAD_FRIENDS
        if (lpMsg->code == 0)
        {
            lbSuccess = true;
        }
        break;

    case 'evup':  // E_ACTION_UPLOAD_EVENT_SCORE_DATA
        if (lpMsg->code == 0)
        {
            lbSuccess = true;
        }
        break;

    case 'rrup':  // E_ACTION_SET_ROAD_RULES_SCORES
        if (lpMsg->code == 0)
        {
            lbSuccess = true;
        }
        break;

    case 'selo':  // E_ACTION_SET_ELO
        if (lpMsg->code == 0)
        {
            lbSuccess = true;
        }
        else if (lpMsg->code == KI_CODE_NO_STATS)
        {
            CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput
                << "Note: Setting of stats failed as the local player nas not stats!";
            lbSuccess = false;
        }
        break;
    }

    EndAction(lpMsg->kind, lpMsg->code);

    meCurrentAction = E_ACTION_COUNT;
    if (mpCallback)
    {
        mpCallback(mpCallbackData, lpParamData, lbSuccess);
    }
    mpCallback     = 0;
    mpCallbackData = 0;
}

}  // namespace BrnNetwork
