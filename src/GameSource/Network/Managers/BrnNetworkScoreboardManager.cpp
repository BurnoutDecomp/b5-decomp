// ---- GameSource/Network/Managers/BrnNetworkScoreboardManager.cpp ----
// BrnNetwork::ScoreboardManager -- reconstructed from the BURNOUT_X360_ARTIST.XEX ARTIST exports
// (the per-function X360 addresses are cited inline). The bodies recovered in this pass are the 13
// ARTIST-attested functions; the remaining declared methods (
// HandleScoreboardEvent / ProcessEventQueue / Copy* / Page* / Destruct / DirtySockColumnTypeToEDataType
// / AddNumberBeforeAndAfter) have only DWARF variable hints in this slice -- no recovered pseudocode --
// so they are intentionally left declared-only (their bodies land in a follow-up pass). Their call
// sites here are satisfied by the declarations under the cl /c gate.
//
// Source-of-truth: the X360 pseudocode/asm is the spine; the DecFIGS DWARF supplied the declaration
// shapes; member access is BY NAME against the reconstructed header.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkScoreboardManager.cpp"
#include "GameSource/Network/Managers/BrnNetworkScoreboardManager.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/CgsServerInterfaceDirtySock.h" // mNetStreamLogChannelOutput (0x82F335C8)

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"                              // CgsDev::StrStream (download asserts)
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterfaceErrors.h"       // E_SERVER_INTERFACE_RANKINGS_ERROR_START
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                                    // CgsCore::SPrintf (variation heading formatter)
#include "GameShared/GameClasses/Network/ServerInterface/CgsServerInterface.h"
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfaceRankings.h"
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"                          // VariableEventQueue<14000,16>::AddEvent
#include "GameSource/Network/BrnNetworkOutEventTypeDefs.h"                                // NetworkOutScoreboardEvent / NetworkOutDldChallengeableEvent
#include "GameSource/Resource/BrnDLCManager.h"                                            // g_DLCFeatureAvailability (heading view)
#include "GameSource/Network/BrnServerInterface.h"                                        // GetPlayerInfoComponent
#include "GameSource/Network/Managers/X360/BrnNetworkBuddyManagerX360.h"                 // GetAllBuddyNames (friends scoreboards)
#include "GameSource/Network/Parameters/BrnNetworkPlayerInfoData.h"                      // PlayerInfoData (the local player's name)
#include "GameShared/GameClasses/Network/ServerInterface/DirtySock/Components/CgsServerInterfacePlayerInfo.h" // GetLocalPlayerInfo
#include "GameSource/GameState/StreetData/BrnGameStateStreetManager.h"                    // BrnGameState::GameStateModuleIO::KI_SAVE_GAME_CHALLENGE_INDEX_ROAD_ID_MAPPING (per-road headings)
#include "GameSource/Network/BrnNetworkModule.h"                                          // GetNetworkManager / GetNetworkEventQueue
#include "GameSource/Network/BrnNetworkManager.h"                                         // GetLocalUserControllerPort / GetGamerCardManager
#include "GameSource/Network/Managers/X360/BrnNetworkGamerCardManagerX360.h"             // NetworkGamerCardManagerX360::GetXuidForPlayer
#include "GameSource/Network/Parameters/BrnNetworkEventScoreData.h"                      // KAU64_*_SCOREBOARD_EVENT_IDS / KI_NUM_*_EVENT_SCOREBOARDS
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                              // CgsDev::Log::gpDebugPrint

#include "rw/core/stdc/util.h"                                                      // rw::core::stdc::Min / Max (DWARF OffsetScoreboard)
#include <cstdlib>   // atoi, qsort
#include "types.hpp"   // uintptr_t (this <-> s32 user-data round-trip)

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Network/Managers/BrnNetworkScoreboardManager.cpp".

namespace BrnNetwork
{
    // ---- file-scope rankings column-type codes the scoreboard recognises -------------------
    // The "points/score" and "rank" column-type tags the scoreboard sorts on (the two literal
    // DirtySock four-CC type codes compared in the X360 bodies of AddColumnInfoToScoreboard /
    // AddSortedRowDataToScoreboard / GetColumnIndexOfType).
    static const s32 KI_COLUMN_TYPE_POINTS = 2121299059;   // sort key (AddColumnInfo skips this column)
    static const s32 KI_COLUMN_TYPE_RANK   = 2121428587;   // synthesised rank column

    // The DirtySock "ScoreboardHasParam" parameter slots the bodies probe (the raw small ints
    // passed to ScoreboardHasParam in the X360 asm). Named from their scoreboard-build use.
    static const s32 KI_SCOREBOARD_PARAM_FRIENDS_ONLY = 0;
    static const s32 KI_SCOREBOARD_PARAM_PERCENT      = 1;
    static const s32 KI_SCOREBOARD_PARAM_SORTED       = 2;   // route to AddSortedRowDataToScoreboard
    static const s32 KI_SCOREBOARD_PARAM_GROUP        = 6;

    // The X360 cell-buffer width every Get*Cell read uses (char[31], the ScoreboardRow cell width).
    static const s32 KI_CELL_BUFFER_SIZE = 31;

    // The scoreboard-headings network event the Copy* builders broadcast: event-type 0x34 (52),
    // payload 0x808 (2056) == sizeof(NetworkOutScoreboardHeadingList). Used by CopyCategories /
    // CopyIndexes (and CopyVariations) on AddEvent.
    static const s32 KI_NETEVENT_SCOREBOARD_HEADINGS     = 0x34;   // 52  (AddEvent event-type)
    static const s32 KI_SCOREBOARD_HEADINGS_PAYLOAD_SIZE = 0x808;  // 2056 == sizeof(NetworkOutScoreboardHeadingList)

    // The DirtySock scoreboard-param slots CopyVariations probes to pick each variation's heading
    // format. Params 4/5 are named from the range asserts CopyVariations fires (the stunt-run and
    // burn-route event scoreboards); param 3 selects the qword_82029FA0 heading format table. Each
    // slot routes to a per-mode file-scope format-string table (all three un-recovered; see the
    // FLAGGED note on CopyVariations).
    static const s32 KI_SCOREBOARD_PARAM_VARIATION_FMT = 3;   // -> qword_82029FA0 format table
    static const s32 KI_SCOREBOARD_PARAM_STUNT_RUN     = 4;   // -> qword_8207C440 format table
    static const s32 KI_SCOREBOARD_PARAM_BURN_ROUTE    = 5;   // -> qword_8207C4B0 format table

    // The rank views the headings download asks for: the base one and the one carrying the
    // downloadable-content leaderboards. FLAG: identifiers are ours; the strings are the image's.
    static const s32 KI_RANK_VIEW_BASE = 0;
    static const s32 KI_RANK_VIEW_DLC  = 1;
    // ARTIST reads the entries from .data (0x82F2F8FC: lwz r4,-0x6704(r11) / 4(r11)), so the pointers are not const.
    static const char* KAPC_RANK_VIEWS[] = { "PS2", "DLC" };

    // The rankings user type of a friends-only scoreboard ('budd'), and the room for its user
    // list: every buddy plus the local player.
    static const s32 KI_USER_TYPE_BUDDIES     = 0x62756464;
    static const s32 KI_MAX_USER_LIST_NAMES   = 101;

    // The incoming GUI "challenge this event score" event handed to HandleEvScoreTargetEvent.
    // Forward-declared in the header (BrnNetwork::EvScoreTargetEvent); defined here. The leading
    // bytes are the challenged player's name string (fed to UniquePlayerIDX360::Construct); the
    // trailing fields are read at the X360-attested offsets. Total size is not attested (a
    // queue-payload span), so no closing member is modelled.
    struct EvScoreTargetEvent
    {
        u8  macOpaqueName[0x10];   // +0x00  player-name string span (Construct source)
        u32 muScoreValue;          // +0x10
        s32 miCategory;            // +0x14
        s32 miIndex;               // +0x18
        s32 miVariation;           // +0x1C
        u8  muChallengeType;       // +0x20
    };

    // ---- score-target challenge event protocol (private to this manager) ----------------------
    namespace
    {
        // The concrete network-event queue behind BrnNetworkModuleIO::NetworkEventQueue (same
        // 14000/16 instantiation the sibling BrnEventScoresManager.cpp re-casts to).
        typedef CgsModule::VariableEventQueue<14000, 16> NetworkEventQueueConcrete;

        inline NetworkEventQueueConcrete* AsConcreteQueue(BrnNetworkModuleIO::NetworkEventQueue* lpQueue)
        {
            return reinterpret_cast<NetworkEventQueueConcrete*>(lpQueue);
        }

        // The outgoing "score-target challenge" network event (type 0x35 == 53, 40-byte payload).
        // Layout X360-attested from the HandleEvScoreTargetEvent / RequestXUIDForPlayerCallback
        // payload builds: the challenged player's id (UniquePlayerIDX360, 24B) then the scoreboard
        // slot, the challenge value and the challenge-type byte.
        struct ScoreTargetChallengeEvent
        {
            CgsNetwork::UniquePlayerIDX360 mPlayerID;         // +0x00  (24B)
            u64                            mScoreboardSlot;   // +0x18
            s32                            miValue;           // +0x20
            u8                             muChallengeType;   // +0x24
        };

        // The outgoing network-event type code (X360 AddEvent(queue, payload, 0x35, 0x28)).
        const s32 KI_NETEVENT_SCORE_TARGET     = 0x35;   // 53
        const s32 KI_SCORE_TARGET_PAYLOAD_SIZE = 0x28;   // 40 == sizeof(ScoreTargetChallengeEvent)

        // The scoreboard params HandleEvScoreTargetEvent probes to pick the per-param slot table.
        const s32 KI_SCORE_TARGET_PARAM_A = 4;
        const s32 KI_SCORE_TARGET_PARAM_B = 5;
    } // anonymous namespace

    // -------------------------------------------------------------------------------------------
    // Construct  @ 0x8255A408  [EXECUTED in goal trace]
    // Bring the manager to its empty, pre-Prepare state and construct the embedded sub-objects.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::Construct()
    {
        mpNetworkModule     = 0;
        mpRankings          = 0;
        mpServerInterface   = 0;
        miCurrentViewOffset = 0;

        mScoreboardEventQueue.Construct();
        // ARTIST 0x8255A430..0x8255A43C also clears the score-target working state.
        mScoreTargetScoreboard = 0;
        miScoreTargetValue     = 0;
        mScoreTargetPlayerID.Clear();
        mDebugComponent.Construct(this);
    }

    // -------------------------------------------------------------------------------------------
    // Prepare  @ 0x825471B0
    // Wire up the module + server-interface back-pointers, cache the rankings component, reset the
    // current Category/Index/Variation selection to "none", and prepare the debug component.
    // -------------------------------------------------------------------------------------------
    bool ScoreboardManager::Prepare(CgsNetwork::ServerInterface* lpServerInterface,
                                    BrnNetwork::BrnNetworkModule* lpModule)
    {
        CGS_ASSERT_AT(lpModule != 0,
            "lpModule", CGS_ARTIST_FILE, 128 /* ARTIST 0x825471E0 */);
        mpNetworkModule   = lpModule;
        mpServerInterface = lpServerInterface;
        CGS_ASSERT_AT(lpServerInterface != 0,
            "mpServerInterface", CGS_ARTIST_FILE, 132 /* ARTIST 0x8254720C */);

        // X360: mpRankings = mpServerInterface->maComponents[E_COMPONENTS_RANKINGS].mpComponent.
        mpRankings = reinterpret_cast<CgsNetwork::ServerInterfaceRankings*>(
            lpServerInterface->GetRankingsComponent());
        CGS_ASSERT_AT(mpRankings != 0,
            "mpRankings", CGS_ARTIST_FILE, 135 /* ARTIST 0x82547238 */);

        miCurrentView      = KI_INVALID_HEADING;
        miCurrentVariation = KI_INVALID_HEADING;
        miCurrentCategory  = KI_INVALID_HEADING;
        miCurrentIndex     = KI_INVALID_HEADING;
        meCurrentState     = E_STATE_IDLE;
        miCurrentViewOffset = 0;

        mDebugComponent.Prepare();
        return true;
    }

    // -------------------------------------------------------------------------------------------
    // Release  @ 0x82552EF0
    // Tear back down to the unprepared state (drop back-pointers, reset selection + offset/state).
    // -------------------------------------------------------------------------------------------
    bool ScoreboardManager::Release()
    {
        mpNetworkModule     = 0;
        mpRankings          = 0;
        mpServerInterface   = 0;
        miCurrentViewOffset = 0;

        miCurrentView      = KI_INVALID_HEADING;
        miCurrentVariation = KI_INVALID_HEADING;
        miCurrentCategory  = KI_INVALID_HEADING;
        miCurrentIndex     = KI_INVALID_HEADING;
        meCurrentState     = E_STATE_IDLE;

        // X360 zeroes a1[9..11] -- the embedded select-event queue cursors (read/write/length).
        mScoreboardEventQueue.Clear();

        mDebugComponent.Release();
        return true;
    }

    // -------------------------------------------------------------------------------------------
    // Disconnected  @ 0x82553270
    // On losing the connection: cancel any in-flight rankings request, invalidate the scoreboard,
    // reset the download state and drop the queue cursors.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::Disconnected()
    {
        mpRankings->CancelCurrentActionAndInvalidateScoreboard();
        meCurrentState = E_STATE_IDLE;   // a1[14] = 0

        // a1[9..11] = 0 -- the select-event queue cursors (read/write/length): empty the queue.
        mScoreboardEventQueue.Clear();
    }

    // -------------------------------------------------------------------------------------------
    // SetViewAndDownloadHeaders  @ 0x82547280
    // Kick off a headings download and advance into the GETTING_HEADINGS state. The rank view is
    // the downloadable-content one when both event leaderboards are available, the base one
    // otherwise.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::SetViewAndDownloadHeaders()
    {
        CGS_ASSERT_AT(mpRankings->IsBusy() == false,
            "mpRankings->IsBusy() == false",
            CGS_ARTIST_FILE, 751 /* ARTIST 0x825472BC */);

        // ARTIST branches between the two table entries (0x82547308 / 0x82547318) instead of indexing.
        const char* lpcView;
        if (BrnResource::g_DLCFeatureAvailability.IsFeatureAvailable(BrnResource::E_DLC_FEATURE_LEADERBOARDS_BURNING_ROUTE)
            && BrnResource::g_DLCFeatureAvailability.IsFeatureAvailable(BrnResource::E_DLC_FEATURE_LEADERBOARDS_STUNT_RUN))
        {
            lpcView = KAPC_RANK_VIEWS[KI_RANK_VIEW_DLC];
        }
        else
        {
            lpcView = KAPC_RANK_VIEWS[KI_RANK_VIEW_BASE];
        }

        mpRankings->DownloadHeadings(lpcView);
        meCurrentState = E_STATE_GETTING_HEADINGS;
    }

    // -------------------------------------------------------------------------------------------
    // OffsetScoreboard  @ 0x82547348
    // Scroll the visible scoreboard window by liNumberOfRows, clamped to [0, rows - 9], and flag the
    // view as needing a re-render (E_STATE_GETTING_SCOREBOARD).
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::OffsetScoreboard(s32 liNumberOfRows)
    {
        // DWARF :628 liLastRow; its call list is rw::core::stdc::Max / Min / Max. ARTIST clamps the
        // last row with a plain `< 0` test (a Max call compiles to the other compare polarity), keeps
        // the unclamped `+=` store, then Min / Max (0 as the first operand: `bge`, not `bgt`).
        s32 liLastRow = mpRankings->GetNumberOfRows() - 9;
        if (liLastRow < 0)
        {
            liLastRow = 0;
        }

        miCurrentViewOffset += liNumberOfRows;
        miCurrentViewOffset = rw::core::stdc::Max(0, rw::core::stdc::Min(miCurrentViewOffset, liLastRow));
        meCurrentState      = E_STATE_GETTING_SCOREBOARD;   // rebuild the page at the new offset
    }

    // -------------------------------------------------------------------------------------------
    // GetColumnIndexOfType  @ 0x82547490
    // Linear-scan the rankings columns for the first column whose type matches liType; -1 if none.
    // -------------------------------------------------------------------------------------------
    s32 ScoreboardManager::GetColumnIndexOfType(s32 liType)
    {
        // DWARF :978 declares only liColumnIndex: the column count is read in the loop condition.
        for (s32 liColumnIndex = 0; liColumnIndex < mpRankings->GetNumberOfColumns(); ++liColumnIndex)
        {
            if (mpRankings->GetColumnType(liColumnIndex) == liType)
            {
                return liColumnIndex;
            }
        }
        return -1;
    }

    // -------------------------------------------------------------------------------------------
    // DirtySockColumnTypeToEDataType  @ 0x825474F8 (DWARF :1027)
    // Map a server column type tag ('~num', '~rnk', '~pts', '~pct', '~nam', '~str', '~cid') to the
    // scoreboard's data type through the seven-entry table at 0x8207C69C (type, EDataType) pairs; an
    // unknown tag fires the streamed assert (cpp:1216, "Bad dirtysock data type " << type) and
    // answers KI_DATATYPE_NONE (9).
    // -------------------------------------------------------------------------------------------
    namespace
    {
        struct DirtySockColumnTypeEntry
        {
            s32                         miDirtySockType;
            ScoreboardColumn::EDataType meDataType;
        };

        // ARTIST .rdata 0x8207C69C..0x8207C6D4, in this order. The values 0x7E6E756D .. 0x7E636964 are the
        // four-character tags '~num', '~rnk', '~pts', '~pct', '~nam', '~str', '~cid'; '~rnk' maps to 8.
        const DirtySockColumnTypeEntry KA_DIRTYSOCK_COLUMN_TYPES[7] =
        {
            { 0x7E6E756D, ScoreboardColumn::E_DATATYPE_NUMBER     },
            { 0x7E726E6B, ScoreboardColumn::E_DATATYPE_COUNT      },
            { 0x7E707473, ScoreboardColumn::E_DATATYPE_NUMBER     },
            { 0x7E706374, ScoreboardColumn::E_DATATYPE_PERCENT    },
            { 0x7E6E616D, ScoreboardColumn::E_DATATYPE_NAME       },
            { 0x7E737472, ScoreboardColumn::E_DATATYPE_STRING     },
            { 0x7E636964, ScoreboardColumn::E_DATATYPE_CAR_CGS_ID },
        };
    }

    ScoreboardColumn::EDataType ScoreboardManager::DirtySockColumnTypeToEDataType(s32 liDSType)
    {
        for (s32 liLoopCounter = 0; liLoopCounter < 7; ++liLoopCounter)
        {
            if (liDSType == KA_DIRTYSOCK_COLUMN_TYPES[liLoopCounter].miDirtySockType)
            {
                return KA_DIRTYSOCK_COLUMN_TYPES[liLoopCounter].meDataType;
            }
        }

        CGS_FAIL_STREAM_AT("Bad dirtysock data type" << liDSType << "\n", CGS_ARTIST_FILE, 1216);
        return static_cast<ScoreboardColumn::EDataType>(ScoreboardColumn::KI_DATATYPE_NONE);
    }

    // -------------------------------------------------------------------------------------------
    // PostProcessColumnData  @ 0x825531F8
    // After a cell is read, fix up its text: for car-CgsID columns the server uses '?' (63) as a
    // padding/placeholder char which is rewritten to space (32) across the 13-char id field. Returns
    // the column's logical data type.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::PostProcessColumnData(char* lpcData, s32 liColumnIndex)
    {
        s32 liColumnType = mpRankings->GetColumnType(liColumnIndex);
        ScoreboardColumn::EDataType leDataType = DirtySockColumnTypeToEDataType(liColumnType);

        if (leDataType == ScoreboardColumn::E_DATATYPE_CAR_CGS_ID)
        {
            for (s32 i = 0; i < 13; ++i)
            {
                if (lpcData[i] == '?')
                {
                    lpcData[i] = ' ';
                }
            }
        }
    }

    // -------------------------------------------------------------------------------------------
    // _ScoreboardSortData  @ 0x82547640  (static qsort comparator)
    // Order two rows by miScore (descending by default); negate the result for ascending sorts. Both
    // operands must agree on the sort direction.
    // -------------------------------------------------------------------------------------------
    int ScoreboardManager::_ScoreboardSortData(const void* lpData1, const void* lpData2)
    {
        const ScoreboardRowSortData* lpSortData1 =
            static_cast<const ScoreboardRowSortData*>(lpData1);
        const ScoreboardRowSortData* lpSortData2 =
            static_cast<const ScoreboardRowSortData*>(lpData2);

        CGS_ASSERT_AT(lpSortData1 != 0,
            "lpSortData1", CGS_ARTIST_FILE, 1236 /* ARTIST 0x8254766C */);
        CGS_ASSERT_AT(lpSortData2 != 0,
            "lpSortData2", CGS_ARTIST_FILE, 1237 /* ARTIST 0x82547690 */);
        CGS_ASSERT_AT(lpSortData1->mbAscending == lpSortData2->mbAscending,
            "lpSortData1->mbAscending == lpSortData2->mbAscending",
                CGS_ARTIST_FILE, 1238 /* ARTIST 0x825476BC */);


        int liRetVal;
        if (lpSortData1->miScore > lpSortData2->miScore)
        {
            liRetVal = -1;
        }
        else
        {
            liRetVal = (lpSortData1->miScore < lpSortData2->miScore) ? 1 : 0;
        }

        if (lpSortData1->mbAscending)
        {
            liRetVal = -liRetVal;
        }
        return liRetVal;
    }

    // -------------------------------------------------------------------------------------------
    // BuildDownloadedScoreboard  @ 0x8255F948
    // Validate the current selection against the rankings counts, then (when valid) fill lpScoreboard
    // with the column headers and the row data -- sorted or raw per the scoreboard's SORTED param.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::BuildDownloadedScoreboard(Scoreboard* lpScoreboard)
    {
        CGS_ASSERT_AT(lpScoreboard != 0,
            "lpScoreboard",
            CGS_ARTIST_FILE, 833 /* ARTIST 0x8255F980 */);
        CGS_ASSERT_AT(miCurrentCategory >= 0,
            "miCurrentCategory >= 0",
            CGS_ARTIST_FILE, 836 /* ARTIST 0x8255F9A8 */);
        CGS_ASSERT_AT(miCurrentIndex >= 0,
            "miCurrentIndex >= 0",
            CGS_ARTIST_FILE, 837 /* ARTIST 0x8255F9D0 */);
        CGS_ASSERT_AT(miCurrentVariation >= 0,
            "miCurrentVariation >= 0",
            CGS_ARTIST_FILE, 838 /* ARTIST 0x8255F9F8 */);

        // ARTIST evaluates all three counts and ands the compares into a bool that starts true
        // (0x8255FA10..0x8255FA74: the first partial is masked to one bit), not a short-circuit chain.
        bool lbAreCategoryIndexAndVariationValid = true;
        lbAreCategoryIndexAndVariationValid &= (miCurrentCategory < mpRankings->GetNumberOfCategories());
        lbAreCategoryIndexAndVariationValid &= (miCurrentIndex < mpRankings->GetNumberOfIndexes(miCurrentCategory));
        lbAreCategoryIndexAndVariationValid &= (miCurrentVariation < mpRankings->GetNumberOfVariations(miCurrentCategory,
                                                                                                        miCurrentIndex));

        if (lbAreCategoryIndexAndVariationValid)
        {
            AddColumnInfoToScoreboard(lpScoreboard);
            if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_SORTED))
            {
                AddSortedRowDataToScoreboard(lpScoreboard);
            }
            else
            {
                AddRowDataToScoreboard(lpScoreboard);
            }
        }
    }

    // -------------------------------------------------------------------------------------------
    // AddColumnInfoToScoreboard  @ 0x82553010
    // Copy each rankings column heading into the scoreboard as a typed ScoreboardColumn. The "points"
    // column is given a synthesised data type from the scoreboard params; every other column maps its
    // DirtySock type code through DirtySockColumnTypeToEDataType.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::AddColumnInfoToScoreboard(Scoreboard* lpScoreboard)
    {
        CGS_ASSERT_AT(mpRankings->GetNumberOfColumns() < KI_MAX_SCOREBOARD_COLUMNS,
                   "mpRankings->GetNumberOfColumns() < KI_MAX_SCOREBOARD_COLUMNS", CGS_ARTIST_FILE, 875);

        for (s32 liColumnCounter = 0; liColumnCounter < KI_MAX_SCOREBOARD_COLUMNS; ++liColumnCounter)
        {
            if (liColumnCounter >= mpRankings->GetNumberOfColumns())
            {
                break;
            }

            ScoreboardColumn::EDataType leDataType;
            if (mpRankings->GetColumnType(liColumnCounter) == KI_COLUMN_TYPE_POINTS)
            {
                // The synthesised "points" column type depends on which scoreboard params are set.
                if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_FRIENDS_ONLY) ||
                    mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_GROUP))
                {
                    leDataType = ScoreboardColumn::E_DATATYPE_TIME;
                }
                else if (!mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_PERCENT))
                {
                    leDataType = ScoreboardColumn::E_DATATYPE_NUMBER;
                }
                else
                {
                    leDataType = ScoreboardColumn::E_DATATYPE_CURRENCY;
                }
            }
            else
            {
                s32 liColumnTypeCode = mpRankings->GetColumnType(liColumnCounter);
                leDataType = DirtySockColumnTypeToEDataType(liColumnTypeCode);
                // X360 tests the DirtySock->EDataType mapping against the literal 9 (the
                // out-of-enum "unknown" sentinel DirtySockColumnTypeToEDataType returns);
                // there is no E_DATATYPE value == 9, so don't use E_DATATYPE_COUNT (==8).
                if (static_cast<s32>(leDataType) == 9)
                {
                    CGS_FAIL_STREAM_AT("Unknown scoreboard datatype recieved from server", CGS_ARTIST_FILE, 923);
                    leDataType = ScoreboardColumn::E_DATATYPE_STRING;
                }
            }

            ScoreboardColumn lColumn;
            lColumn.Construct();
            lColumn.Prepare(mpRankings->GetColumnTitle(liColumnCounter),
                            mpRankings->GetColumnWidth(liColumnCounter),
                            mpRankings->GetColumnStyle(liColumnCounter),
                            leDataType);
            lpScoreboard->AddColumn(&lColumn);
        }
    }

    // -------------------------------------------------------------------------------------------
    // AddRowDataToScoreboard  @ 0x8255A448
    // Fill the scoreboard with up to 8 rows starting at the current view offset, reading each cell
    // from the rankings component and post-processing it. The first call recenters the view on the
    // local user's row (offset = max(localUserRow - 4, 0)).
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::AddRowDataToScoreboard(Scoreboard* lpScoreboard)
    {
        // Locals as DWARF BrnNetworkScoreboardManager.cpp:775-776; the view offset is re-read in the
        // loop condition (ARTIST 0x8255A5A0).
        s32 liColumnCounter;
        s32 liRowCounter;

        if (miCurrentViewOffset == KI_INVALID_HEADING)
        {
            s32 liLocalPlayerIndex = mpRankings->GetRowThatContainsLocalUser();
            if (liLocalPlayerIndex >= 0)
            {
                miCurrentViewOffset = liLocalPlayerIndex - 4;
                miCurrentViewOffset = rw::core::stdc::Max(0, miCurrentViewOffset);
            }
            else
            {
                miCurrentViewOffset = 0;
            }
        }

        for (liRowCounter = miCurrentViewOffset; liRowCounter < miCurrentViewOffset + KI_MAX_SCOREBOARD_ROWS; ++liRowCounter)
        {
            if (liRowCounter >= mpRankings->GetNumberOfRows())
            {
                break;
            }

            ScoreboardRow lRow;
            lRow.Clear();

            for (liColumnCounter = 0;
                 liColumnCounter < lpScoreboard->GetNumberOfColumns();
                 ++liColumnCounter)
            {
                char lacBuffer[KI_CELL_BUFFER_SIZE];
                mpRankings->GetCell(liColumnCounter, liRowCounter, lacBuffer, KI_CELL_BUFFER_SIZE);
                PostProcessColumnData(lacBuffer, liColumnCounter);
                lRow.AddCell(lacBuffer);
            }

            lpScoreboard->AddRow(&lRow);
        }

        AddNumberBeforeAndAfter(lpScoreboard,
                                static_cast<s8>(mpRankings->GetNumberOfRows()));
    }

    // -------------------------------------------------------------------------------------------
    // AddSortedRowDataToScoreboard  @ 0x8255A5D0
    // Build a re-sorted scoreboard: gather every row's score (skipping zero-score rows), qsort them,
    // then emit the top 8 rows from the current offset -- synthesising the rank column from the sort
    // position and reading the other cells from the rankings component.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::AddSortedRowDataToScoreboard(Scoreboard* lpScoreboard)
    {
        CGS_ASSERT_AT(mpRankings->GetNumberOfRows() < 101,
                   "mpRankings->GetNumberOfRows() < CgsNetwork::KI_MAX_BUDDIES + 1", CGS_ARTIST_FILE, 1032);

        // Locals as DWARF BrnNetworkScoreboardManager.cpp:847-852; the view offset is re-read in the
        // loop condition and the score lands in its slot before it is tested (ARTIST 0x8255A6CC).
        ScoreboardRowSortData lacSortData[101];
        s32 liPointsColumnIndex = GetColumnIndexOfType(KI_COLUMN_TYPE_POINTS);
        s32 liRankColumnIndex   = GetColumnIndexOfType(KI_COLUMN_TYPE_RANK);
        s32 liRowCount;
        s32 liRowIndex;
        s32 liColumnIndex;
        CGS_ASSERT_AT(liPointsColumnIndex != -1, "liPointsColumnIndex != -1", CGS_ARTIST_FILE, 1039);
        CGS_ASSERT_AT(liRankColumnIndex   != -1, "liRankColumnIndex != -1", CGS_ARTIST_FILE, 1040);

        liRowCount = 0;
        for (liRowIndex = 0; liRowIndex < mpRankings->GetNumberOfRows(); ++liRowIndex)
        {
            char lacBuffer[KI_CELL_BUFFER_SIZE];
            mpRankings->GetCell(liPointsColumnIndex, liRowIndex, lacBuffer, KI_CELL_BUFFER_SIZE);
            lacSortData[liRowCount].miScore = atoi(lacBuffer);

            if (lacSortData[liRowCount].miScore > 0)
            {
                lacSortData[liRowCount].mbAscending = mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_FRIENDS_ONLY) ||
                                                      mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_GROUP);
                lacSortData[liRowCount].miRowIndex  = liRowIndex;
                ++liRowCount;
            }
        }

        qsort(lacSortData, liRowCount, sizeof(ScoreboardRowSortData), _ScoreboardSortData);

        if (miCurrentViewOffset == KI_INVALID_HEADING)
        {
            miCurrentViewOffset = 0;
        }

        for (s32 liViewRow = miCurrentViewOffset; liViewRow < miCurrentViewOffset + KI_MAX_SCOREBOARD_ROWS; ++liViewRow)
        {
            ScoreboardRow lScoreboardRow;
            lScoreboardRow.Clear();

            if (liViewRow >= liRowCount)
            {
                break;
            }

            for (liColumnIndex = 0;
                 liColumnIndex < mpRankings->GetNumberOfColumns();
                 ++liColumnIndex)
            {
                char lacBuffer[KI_CELL_BUFFER_SIZE];
                if (liColumnIndex != liRankColumnIndex)
                {
                    mpRankings->GetCell(liColumnIndex, lacSortData[liViewRow].miRowIndex,
                                        lacBuffer, KI_CELL_BUFFER_SIZE);
                }
                else
                {
                    // The rank column is synthesised from the (1-based) sorted position.
                    CgsCore::SPrintf(lacBuffer, KI_CELL_BUFFER_SIZE, "%d", liViewRow + 1);
                }
                PostProcessColumnData(lacBuffer, liColumnIndex);
                lScoreboardRow.AddCell(lacBuffer);
            }

            lpScoreboard->AddRow(&lScoreboardRow);
        }

        AddNumberBeforeAndAfter(lpScoreboard, static_cast<s8>(liRowCount));
    }

    // -------------------------------------------------------------------------------------------
    // HandleEvScoreTargetEvent  @ 0x82568960
    // Handle a GUI "challenge this event score" request: point the rankings component at the target
    // scoreboard, resolve which per-param scoreboard-slot table applies, and build the outgoing
    // score-target challenge network event. When the challenged player's XUID already travels in
    // the event (challenge-type byte set) the event is queued immediately; otherwise the XUID is
    // resolved by-name through the gamer-card manager and the event is queued from
    // RequestXUIDForPlayerCallback once it arrives.
    //
    // The target scoreboard is the event id of the selected variation, read from the stunt-run
    // (param 4) or burn-route (param 5) event table.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::HandleEvScoreTargetEvent(const EvScoreTargetEvent* lpScoreTargetEvent)
    {
        CGS_ASSERT_AT(lpScoreTargetEvent != 0, "lpScoreboardScoreTargetEvent", CGS_ARTIST_FILE, 365);

        mpRankings->SelectScoreboard(lpScoreTargetEvent->miCategory,
                                     lpScoreTargetEvent->miIndex,
                                     lpScoreTargetEvent->miVariation);

        // Resolve which event table applies (ARTIST merges the two arms' table reads, 0x825689FC).
        if (mpRankings->ScoreboardHasParam(KI_SCORE_TARGET_PARAM_A))
        {
            mScoreTargetScoreboard = KAU64_STUNT_RUN_SCOREBOARD_EVENT_IDS[lpScoreTargetEvent->miVariation];
        }
        else if (mpRankings->ScoreboardHasParam(KI_SCORE_TARGET_PARAM_B))
        {
            mScoreTargetScoreboard = KAU64_BURN_ROUTE_SCOREBOARD_EVENT_IDS[lpScoreTargetEvent->miVariation];
        }
        else
        {
            CGS_FAIL_STREAM_AT("Trying to challenge event score for event without a leaderboard\n", CGS_ARTIST_FILE, 382);
            return;
        }

        miScoreTargetValue     = static_cast<s32>(lpScoreTargetEvent->muScoreValue);

        if (lpScoreTargetEvent->muChallengeType != 0)
        {
            // The challenged player's identity travels in the event: build the challenge and queue it.
            mScoreTargetPlayerID.Construct(reinterpret_cast<const char*>(lpScoreTargetEvent), 0);

            ScoreTargetChallengeEvent lChallengeEvent;
            lChallengeEvent.mPlayerID       = mScoreTargetPlayerID;
            lChallengeEvent.mScoreboardSlot = mScoreTargetScoreboard;
            lChallengeEvent.miValue         = miScoreTargetValue;
            lChallengeEvent.muChallengeType = lpScoreTargetEvent->muChallengeType;

            CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 406);
            AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lChallengeEvent),
                KI_NETEVENT_SCORE_TARGET, KI_SCORE_TARGET_PAYLOAD_SIZE);
        }
        else
        {
            // The challenged player's XUID is not yet known: seed the name-only id, then ask the
            // gamer-card manager to resolve the XUID and re-enter through the callback.
            mScoreTargetPlayerID.Construct(reinterpret_cast<const char*>(lpScoreTargetEvent), 0);

            CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 415);
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager() != 0,
                       "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 416);
            CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetGamerCardManager() != 0,
                       "mpNetworkModule->GetNetworkManager()->GetGamerCardManager()", CGS_ARTIST_FILE, 417);

            // ARTIST 0x82568B44..0x82568B74 reads the controller port and the gamer-card manager through
            // two separate GetNetworkManager() calls: no network-manager local.
            // The X360 passes `this` through the s32 user-data slot (32-bit pointers). On the
            // x64 gate the pointer is widened; round-trip it through uintptr_t so the recovered
            // callback can restore it (no information is lost within a single process image).
            if (!mpNetworkModule->GetNetworkManager()->GetGamerCardManager()->GetXuidForPlayer(
                    static_cast<u32>(mpNetworkModule->GetNetworkManager()->GetLocalUserControllerPort()),
                    reinterpret_cast<const PlayerName*>(lpScoreTargetEvent),
                    &ScoreboardManager::RequestXUIDForPlayerCallback,
                    static_cast<s32>(reinterpret_cast<uintptr_t>(this))))
            {
                // Request did not start: clear the pending challenge state.
                mScoreTargetScoreboard          = 0;
                miScoreTargetValue              = 0;
                mScoreTargetPlayerID.Clear();
            }
        }
    }

    // -------------------------------------------------------------------------------------------
    // RequestXUIDForPlayerCallback  @ 0x82562E50  (static gamer-card-manager completion callback)
    // Fired by NetworkGamerCardManagerX360::GetXuidForPlayer once a challenged player's XUID has
    // been resolved by-name. Stamp the resolved XUID onto the pending player id and queue the same
    // score-target challenge network event HandleEvScoreTargetEvent would have queued directly.
    // (Register order: r3 lbSuccess, r4 lqRequestedXuid, r5 the ScoreboardManager `this`.)
    // -------------------------------------------------------------------------------------------
    bool ScoreboardManager::RequestXUIDForPlayerCallback(bool lbSuccess, u64 lqRequestedXuid,
                                                        s32 liUserData)
    {
        bool lbResult = lbSuccess;
        if (lbSuccess)
        {
            ScoreboardManager* lpScoreboardManager =
                reinterpret_cast<ScoreboardManager*>(static_cast<uintptr_t>(static_cast<u32>(liUserData)));
            CGS_ASSERT_AT(lpScoreboardManager != 0,
                "lpScoreboardManager",
                CGS_ARTIST_FILE, 1284 /* ARTIST 0x82562E94 */);
            CGS_ASSERT_AT(lqRequestedXuid != 0,
                "lRequestedXuid != 0",
                CGS_ARTIST_FILE, 1287 /* ARTIST 0x82562EB8 */);

            // Re-build the pending id from its own (already-copied) name, now carrying the XUID.
            lpScoreboardManager->mScoreTargetPlayerID.Construct(
                lpScoreboardManager->mScoreTargetPlayerID.macName, lqRequestedXuid);

            ScoreTargetChallengeEvent lChallengeEvent;
            lChallengeEvent.mPlayerID       = lpScoreboardManager->mScoreTargetPlayerID;
            lChallengeEvent.mScoreboardSlot = lpScoreboardManager->mScoreTargetScoreboard;
            lChallengeEvent.miValue         = lpScoreboardManager->miScoreTargetValue;
            lChallengeEvent.muChallengeType = 0;

            CGS_ASSERT_AT(lpScoreboardManager->mpNetworkModule != 0,
                "lpScoreboardManager->mpNetworkModule",
                CGS_ARTIST_FILE, 1298 /* ARTIST 0x82562F28 */);
            CGS_ASSERT_AT(lpScoreboardManager->mpNetworkModule->GetNetworkEventQueue() != 0,
                "lpScoreboardManager->mpNetworkModule->GetNetworkEventQueue()",
                CGS_ARTIST_FILE, 1299 /* ARTIST 0x82562F54 */);
            lbResult = AsConcreteQueue(
                lpScoreboardManager->mpNetworkModule->GetNetworkEventQueue())->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lChallengeEvent),
                    KI_NETEVENT_SCORE_TARGET, KI_SCORE_TARGET_PAYLOAD_SIZE);
        }
        return lbResult;
    }

    // -------------------------------------------------------------------------------------------
    // CopyCategories  @ 0x82562590
    // Build a category heading list from the rankings component, broadcast it on the network output
    // queue (event-type 0x34, 2056 bytes) and hand it to the debug component to (re)render.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::CopyCategories()
    {
        BrnNetworkModuleIO::NetworkOutScoreboardHeadingList lHeadingList;
        lHeadingList.Clear();
        lHeadingList.SetHeadingType(BrnNetworkModuleIO::E_HEADING_CATEGORY);
        lHeadingList.SetPerRoad(false);

        for (s32 liCategoryCounter = 0;
             liCategoryCounter < mpRankings->GetNumberOfCategories();
             ++liCategoryCounter)
        {
            lHeadingList.AddHeading(mpRankings->GetCategoryName(liCategoryCounter));
        }

        AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lHeadingList),
            KI_NETEVENT_SCOREBOARD_HEADINGS, KI_SCOREBOARD_HEADINGS_PAYLOAD_SIZE);

        mDebugComponent.HandleScoreboardHeadingEvent(&lHeadingList);
    }

    // -------------------------------------------------------------------------------------------
    // CopyIndexes  @ 0x82562638
    // Build an index heading list for liCategory, broadcast it (event-type 0x34, 2056 bytes) and
    // hand it to the debug component to (re)render.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::CopyIndexes(s32 liCategory)
    {
        BrnNetworkModuleIO::NetworkOutScoreboardHeadingList lHeadingList;
        lHeadingList.Clear();
        lHeadingList.SetHeadingType(BrnNetworkModuleIO::E_HEADING_INDEX);
        lHeadingList.SetPerRoad(false);

        for (s32 liIndexCounter = 0;
             liIndexCounter < mpRankings->GetNumberOfIndexes(liCategory);
             ++liIndexCounter)
        {
            lHeadingList.AddHeading(mpRankings->GetIndexName(liCategory, liIndexCounter));
        }

        AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lHeadingList),
            KI_NETEVENT_SCOREBOARD_HEADINGS, KI_SCOREBOARD_HEADINGS_PAYLOAD_SIZE);

        mDebugComponent.HandleScoreboardHeadingEvent(&lHeadingList);
    }

    // -------------------------------------------------------------------------------------------
    // CopyVariations  @ 0x825626D8
    // Build a variation heading list for (liCategory, liIndex), broadcast it (event-type 0x34,
    // 2056 bytes) and hand it to the debug component to (re)render. Most variations take their name
    // straight from the rankings component (GetVariationName); the stunt-run / burn-route event
    // scoreboards instead synthesise their heading through a per-mode format-string table and flag
    // the list via the two trailing flag bytes.
    //
    // The SPrintf FORMAT strings are recovered rodata literals ("$%d" for param 3, "$EV_%06u" for
    // the param-4 stunt-run and param-5 burn-route branches -- asm r5 == aD_11 / aEv06u_0). Their
    // vararg VALUE is loaded (asm `ldx r6`) from a per-mode numeric table indexed by the loop
    // counter: the stunt-run / burn-route event-id tables (BrnNetworkEventScoreData.h) and, for
    // param 3, the 64-entry per-road id table.
    //
    // The per-road table is the street manager's save-game challenge road-id table (also read by
    // the online scoreboards screen).
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::CopyVariations(s32 liCategory, s32 liIndex)
    {
        BrnNetworkModuleIO::NetworkOutScoreboardHeadingList lHeadingList;
        lHeadingList.Clear();
        lHeadingList.SetHeadingType(BrnNetworkModuleIO::E_HEADING_VARIATION);

        // The X360 body tracks the format-table index in its own register (r31) alongside the
        // variation counter (r30); both start at 0 and step together, so they stay equal.
        s32 liTableIndex = 0;
        for (s32 liVariationCounter = 0;
             liVariationCounter < mpRankings->GetNumberOfVariations(liCategory, liIndex);
             ++liVariationCounter)
        {
            mpRankings->SelectScoreboard(liCategory, liIndex, liVariationCounter);

            if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_VARIATION_FMT))
            {
                char lacHeading[32];
                CgsCore::SPrintf(lacHeading, KI_CELL_BUFFER_SIZE, "$%d",
                                 static_cast<s32>(BrnGameState::GameStateModuleIO::KI_SAVE_GAME_CHALLENGE_INDEX_ROAD_ID_MAPPING[liTableIndex]));
                lHeadingList.AddHeading(lacHeading);
                lHeadingList.mbIsPerRoad             = true;
            }
            else if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_STUNT_RUN))
            {
                CGS_ASSERT_AT(liVariationCounter < KI_NUM_STUNT_RUN_EVENT_SCOREBOARDS,
                    "liVariationLoopCounter < KI_NUM_STUNT_RUN_EVENT_SCOREBOARDS",
                    CGS_ARTIST_FILE, 542 /* ARTIST 0x825627E0 */);
                char lacHeading[32];
                CgsCore::SPrintf(lacHeading, KI_CELL_BUFFER_SIZE, "$EV_%06u",
                                 static_cast<u32>(KAU64_STUNT_RUN_SCOREBOARD_EVENT_IDS[liTableIndex]));
                lHeadingList.AddHeading(lacHeading);
                lHeadingList.mbIsPerRoad             = false;
                lHeadingList.mb807                   = true;
            }
            else if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_BURN_ROUTE))
            {
                CGS_ASSERT_AT(liVariationCounter < KI_NUM_BURN_ROUTE_EVENT_SCOREBOARDS,
                    "liVariationLoopCounter < KI_NUM_BURN_ROUTE_EVENT_SCOREBOARDS",
                    CGS_ARTIST_FILE, 552 /* ARTIST 0x82562848 */);
                char lacHeading[32];
                CgsCore::SPrintf(lacHeading, KI_CELL_BUFFER_SIZE, "$EV_%06u",
                                 static_cast<u32>(KAU64_BURN_ROUTE_SCOREBOARD_EVENT_IDS[liTableIndex]));
                lHeadingList.AddHeading(lacHeading);
                lHeadingList.mbIsPerRoad             = false;
                lHeadingList.mb807                   = true;
            }
            else
            {
                lHeadingList.mbIsPerRoad             = false;
                lHeadingList.AddHeading(
                    mpRankings->GetVariationName(liCategory, liIndex, liVariationCounter));
            }

            ++liTableIndex;
        }

        AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lHeadingList),
            KI_NETEVENT_SCOREBOARD_HEADINGS, KI_SCOREBOARD_HEADINGS_PAYLOAD_SIZE);

        mDebugComponent.HandleScoreboardHeadingEvent(&lHeadingList);
    }
    // -------------------------------------------------------------------------------------------
    // ProcessBeforeSimulation
    // Step the download state machine. While waiting, drain the GUI select events; a finished
    // heading download returns to waiting; a finished scoreboard download is built, posted to the
    // game (out-event 51) together with the matching challengeable event id for the stunt-run /
    // burn-route boards (out-event 54), and handed to the debug component.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::ProcessBeforeSimulation(
        BrnNetwork::BrnNetworkModuleIO::OutputBuffer* /*lpOutputBuffer*/)
    {
        // ARTIST 0x82568624 dispatches the state through a four-entry jump table (0..3, entry 0 the
        // shared break) and the rankings status through a second switch (0x8256868C: busy breaks,
        // error and idle have their arms, anything else is the bad-state assert at 318). Each
        // challengeable-event arm builds and posts its own event (asserts 278/282/283, 291/295/296).
        // The table's entry 0 is the shared exit: the idle state is a fourth case. An empty `case: break;`
        // is merged into the default before the XDK picks a lowering (three cases stay a compare
        // chain), a `return` keeps the label, so the table is emitted as in ARTIST.
        switch (meCurrentState)
        {
        case E_STATE_IDLE:
            return;

        case E_STATE_WAITING_FOR_EVENTS:
            ProcessEventQueue();
            break;

        case E_STATE_GETTING_HEADINGS:
            if (mpRankings->GetStatus() == CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE)
            {
                meCurrentState = E_STATE_WAITING_FOR_EVENTS;
            }
            break;

        case E_STATE_GETTING_SCOREBOARD:
            switch (mpRankings->GetStatus())
            {
            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_BUSY:
                break;

            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_IDLE:
            {
                BrnNetworkModuleIO::NetworkOutScoreboardEvent lScoreboardEvent;
                lScoreboardEvent.Construct();
                BuildDownloadedScoreboard(lScoreboardEvent.GetScoreboard());
                AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lScoreboardEvent),
                    lScoreboardEvent.GetEventType(), sizeof(lScoreboardEvent));

                if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_STUNT_RUN))
                {
                    CGS_ASSERT_AT(miCurrentVariation < KI_NUM_STUNT_RUN_EVENT_SCOREBOARDS,
                               "miCurrentVariation < KI_NUM_STUNT_RUN_EVENT_SCOREBOARDS", CGS_ARTIST_FILE, 278);
                    BrnNetworkModuleIO::NetworkOutDldChallengeableEvent lChallengeableEvent;
                    lChallengeableEvent.mID = KAU64_STUNT_RUN_SCOREBOARD_EVENT_IDS[miCurrentVariation];
                    CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 282);
                    CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue() != 0,
                               "mpNetworkModule->GetNetworkEventQueue()", CGS_ARTIST_FILE, 283);
                    AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lChallengeableEvent),
                        lChallengeableEvent.GetEventType(), sizeof(lChallengeableEvent));
                }
                else if (mpRankings->ScoreboardHasParam(KI_SCOREBOARD_PARAM_BURN_ROUTE))
                {
                    CGS_ASSERT_AT(miCurrentVariation < KI_NUM_BURN_ROUTE_EVENT_SCOREBOARDS,
                               "miCurrentVariation < KI_NUM_BURN_ROUTE_EVENT_SCOREBOARDS", CGS_ARTIST_FILE, 291);
                    BrnNetworkModuleIO::NetworkOutDldChallengeableEvent lChallengeableEvent;
                    lChallengeableEvent.mID = KAU64_BURN_ROUTE_SCOREBOARD_EVENT_IDS[miCurrentVariation];
                    CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 295);
                    CGS_ASSERT_AT(mpNetworkModule->GetNetworkEventQueue() != 0,
                               "mpNetworkModule->GetNetworkEventQueue()", CGS_ARTIST_FILE, 296);
                    AsConcreteQueue(mpNetworkModule->GetNetworkEventQueue())->AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lChallengeableEvent),
                        lChallengeableEvent.GetEventType(), sizeof(lChallengeableEvent));
                }

                meCurrentState = E_STATE_WAITING_FOR_EVENTS;
                mDebugComponent.HandleScoreboardEvent(lScoreboardEvent.GetScoreboard());
                break;
            }

            case CgsNetwork::ServerInterfaceDirtySock::E_STATUS_ERROR:
                CGS_FAIL_STREAM_AT("Downloading of scoreboard failed: " << mpRankings->GetLastError()
                                   << " note E_SERVER_INTERFACE_RANKINGS_ERROR_START="
                                   << static_cast<s32>(CgsNetwork::E_SERVER_INTERFACE_RANKINGS_ERROR_START) << "\n",
                                   CGS_ARTIST_FILE, 310);
                meCurrentState = E_STATE_WAITING_FOR_EVENTS;
                mpRankings->ClearLastError();
                break;

            default:
                CGS_FAIL_STREAM_AT("Rankings component in bad state: " << mpRankings->GetStatus(), CGS_ARTIST_FILE, 318);
                break;
            }
            break;

        default:
            break;
        }
    }

    // -------------------------------------------------------------------------------------------
    // ProcessEventQueue
    // Drain the GUI select requests. A heading request (category / index / variation list or a
    // scoreboard) cancels the rankings action in flight and returns to waiting first. A scoreboard
    // request selects it and downloads its rows -- for a friends scoreboard with every buddy plus
    // the local player as the user list -- then waits for that download, centred on the local
    // player. Page up / down move the visible window by a page.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::ProcessEventQueue()
    {
        BrnNetworkModuleIO::NetworkInSelectScoreboardEvent lEvent;
        lEvent.Prepare();

        while (mScoreboardEventQueue.GetLength() > 0)
        {
            mScoreboardEventQueue.Pop(&lEvent);

            const BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::EScoreboardEventType leType =
                lEvent.GetScoreboardEventType();
            if (leType > BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_NONE
                && leType <= BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_GET_SCOREBOARD)
            {
                mpRankings->CancelCurrentActionAndInvalidateScoreboard();
                meCurrentState = E_STATE_WAITING_FOR_EVENTS;
            }

            switch (leType)
            {
            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_GET_CATEGORY:
                CopyCategories();
                miCurrentCategory  = KI_INVALID_HEADING;
                miCurrentIndex     = KI_INVALID_HEADING;
                miCurrentVariation = KI_INVALID_HEADING;
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_GET_INDEX:
                miCurrentCategory = lEvent.GetChosenCategory();
                CopyIndexes(miCurrentCategory);
                miCurrentIndex     = KI_INVALID_HEADING;
                miCurrentVariation = KI_INVALID_HEADING;
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_GET_VARIATION:
                CGS_ASSERT_AT(miCurrentCategory != KI_INVALID_HEADING, "miCurrentCategory != KI_INVALID_HEADING", CGS_ARTIST_FILE, 641);
                miCurrentIndex = lEvent.GetChosenIndex();
                CopyVariations(miCurrentCategory, miCurrentIndex);
                miCurrentVariation = KI_INVALID_HEADING;
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_PAGE_UP:
                OffsetScoreboard(-KI_MAX_SCOREBOARD_ROWS);
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_PAGE_DOWN:
                OffsetScoreboard(KI_MAX_SCOREBOARD_ROWS);
                break;

            default:
                CGS_FAIL_STREAM_AT("Unknown scoreboard event", CGS_ARTIST_FILE, 734);
                break;

            case BrnNetworkModuleIO::NetworkInSelectScoreboardEvent::E_TYPE_GET_SCOREBOARD:
            {
                PlayerInfoData lPlayerInfo;

                CGS_ASSERT_AT(mpRankings != 0, "mpRankings", CGS_ARTIST_FILE, 659);
                CGS_ASSERT_AT(miCurrentCategory != KI_INVALID_HEADING, "miCurrentCategory != KI_INVALID_HEADING", CGS_ARTIST_FILE, 661);
                CGS_ASSERT_AT(miCurrentIndex != KI_INVALID_HEADING, "miCurrentIndex != KI_INVALID_HEADING", CGS_ARTIST_FILE, 662);

                miCurrentVariation = lEvent.GetChosenVariation();
                mpRankings->SelectScoreboard(miCurrentCategory, miCurrentIndex, miCurrentVariation);
                miCurrentViewOffset = 0;

                const char* lapcUserListNames[KI_MAX_USER_LIST_NAMES];
                s32         liUserListCount = 0;
                const s32   liUserType      = mpRankings->GetUserType();
                if (liUserType != 0)
                {
                    if (liUserType != KI_USER_TYPE_BUDDIES)
                    {
                        CGS_FAIL_STREAM_AT("User type for C" << miCurrentCategory << " I" << miCurrentIndex
                                           << " V" << miCurrentVariation << " is invalid :" << liUserType << "\n",
                                           CGS_ARTIST_FILE, 704);
                    }
                    else
                    {
                        CGS_ASSERT_AT(mpNetworkModule != 0, "mpNetworkModule", CGS_ARTIST_FILE, 686);
                        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager() != 0, "mpNetworkModule->GetNetworkManager()", CGS_ARTIST_FILE, 687);
                        BuddyManagerX360* lpBuddyManager = mpNetworkModule->GetNetworkManager()->GetBuddyManager();
                        CGS_ASSERT_AT(lpBuddyManager != 0, "lpBuddyManager", CGS_ARTIST_FILE, 690);
                        liUserListCount = lpBuddyManager->GetAllBuddyNames(lapcUserListNames);

                        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetServerInterface() != 0,
                                   "mpNetworkModule->GetNetworkManager()->GetServerInterface()", CGS_ARTIST_FILE, 695);
                        CGS_ASSERT_AT(mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetPlayerInfoComponent() != 0,
                                   "mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetPlayerInfoComponent()", CGS_ARTIST_FILE, 696);
                        mpNetworkModule->GetNetworkManager()->GetServerInterface()->GetPlayerInfoComponent()
                            ->GetLocalPlayerInfo(&lPlayerInfo);
                        lapcUserListNames[liUserListCount] = lPlayerInfo.GetName();
                        ++liUserListCount;
                    }
                }

                mpRankings->DownloadScoreboardData(lapcUserListNames, liUserListCount);
                miCurrentViewOffset = KI_INVALID_HEADING;   // centre the first page on the local player
                meCurrentState      = E_STATE_GETTING_SCOREBOARD;
                // ARTIST 0x82562E38..0x82562E48: the arm ends in the function epilogue, there is no
                // loop test after it; the rest of the queue waits for the next call.
                return;
            }
            }
        }
    }

    // -------------------------------------------------------------------------------------------
    // HandleScoreboardEvent
    // A GUI "select scoreboard" request. The first request after a reset also starts the heading
    // download; the queue holds only the newest request.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::HandleScoreboardEvent(
        const BrnNetwork::BrnNetworkModuleIO::NetworkInSelectScoreboardEvent* lpSelectScoreboardEvent)
    {
        if (meCurrentState == E_STATE_IDLE)
        {
            SetViewAndDownloadHeaders();
        }

        mScoreboardEventQueue.Clear();
        mScoreboardEventQueue.Push(lpSelectScoreboardEvent);
    }

    // -------------------------------------------------------------------------------------------
    // AddNumberBeforeAndAfter
    // Record how many rankings rows sit above the visible window (the view offset) and below it
    // (clamped at 0), logging both.
    // -------------------------------------------------------------------------------------------
    void ScoreboardManager::AddNumberBeforeAndAfter(Scoreboard* lpScoreboard, s8 liCurrentRows)
    {
        s8 liAfter = static_cast<s8>(liCurrentRows - miCurrentViewOffset - 9);

        CgsNetwork::ServerInterfaceDirtySock::mNetStreamLogChannelOutput << "RG\nBefore : " << miCurrentViewOffset
                                   << "\nAfter : " << static_cast<s32>(liAfter) << "\n";

        // One Scoreboard::AddNumberBeforeAndAfter per arm: ARTIST hoists the shared "before"
        // store (0x8254746C) and gives each arm its own "after" store and epilogue.
        if (liAfter > 0)
        {
            lpScoreboard->AddNumberBeforeAndAfter(static_cast<s8>(miCurrentViewOffset), liAfter);
        }
        else
        {
            lpScoreboard->AddNumberBeforeAndAfter(static_cast<s8>(miCurrentViewOffset), 0);
        }
    }
}

#undef CGS_ARTIST_FILE
