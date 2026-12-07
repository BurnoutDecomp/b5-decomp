#include "GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionTable.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnPlayerPositionTable.cpp"
#define CGS_ARTIST_TABLE_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/Components/BrnPlayerPositionTable.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"    // CgsDev::StrStream (SetupGameMode's streamed assert)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"      // CgsDev::Log (the [p0-postable] witness)
#include "lobbyname.h"                                           // LobbyNameCmp
#include "GameSource/Gui/BrnGuiCache.h"                         // BrnGui::GuiCache (GetFreeburnChallengeManager / GetGameMode)

// includes folded in from the BrnPlayerPositionTable_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface::OutputGuiEvent
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiAudioTriggerEvent
#include "GameSource/Gui/Flapt/BrnFlaptMovieClipRef.h"                    // MovieClipRef::FindChildMovieClipOnFrame / FindChildTextField
#include "GameSource/Gui/Flapt/BrnFlaptTextFieldRef.h"                    // TextFieldRef::SetText
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                   // CgsCore::SnPrintf (the row names)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // Start/StopMonitor (UpdatePositionDetails)
#include "GameSource/Gui/BrnGuiPerfmons.h"                                // GuiPerfmons::miPlayerPosTableUpdate
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventRaceDistanceRemaining (GUI 239)
#include "GameSource/Gui/BrnGuiFreeburnChallengeManager.h"                // FreeburnChallengeManager (state / targets / contributions)
#include "GameSource/Gui/BrnGuiBurnoutSkillsManager.h"                    // BurnoutSkillsManager (the skill page)
#include "GameSource/Network/SharedIO/BrnNetworkModuleInGamePlayerStatusInterface.h" // InGamePlayerStatusData (the cached records)
#include "SharedClasses/DataLists/ChallengeListEntry.h"                    // ChallengeListEntryAction (the coop type)
#include <cstdlib>   // qsort
// BrnGui::PlayerPositionTableComponent -- reconstructed from BURNOUT_X360_ARTIST.XEX.
// Six asm-attested functions land here so far (ClearStoredData / AddInvisibleTeamLine /
// FunctionSortTeamHighToLow / SetCache / SetupGameMode, plus the compiler-inlined
// SetValuesDirty that SetupGameMode restores as a call); the rest of the declared
// surface is bodied by later slices.

namespace BrnGui
{
    // ------------------------------------------------ AddInvisibleTeamLine @ 0x82413BC8
    // Find the first free slot in maPlayerSingleData (mePlayerType still
    // E_PLAYERTYPES_INVISIBLE) and park an invisible "Invisible" blue-team line there
    // (used by SortData to pad the team table). No free slot -> no-op.
    void PlayerPositionTableComponent::AddInvisibleTeamLine()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            if (maPlayerSingleData[liIndex].mePlayerType == E_PLAYERTYPES_INVISIBLE)
            {
                maPlayerSingleData[liIndex].mPlayerName.Construct("Invisible");
                maPlayerSingleData[liIndex].mfTableValue         = -1.0f;
                maPlayerSingleData[liIndex].meTeam               = BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM;
                maPlayerSingleData[liIndex].meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(8);
                return;
            }
        }
    }

    // ------------------------------------------------ ClearStoredData @ 0x8241EEF0
    // Reset every row of maPlayerSingleData to the invisible default and clear the
    // used-bar count. (9x inlined PlayerPositionSingleData::Clear().)
    void PlayerPositionTableComponent::ClearStoredData()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            PlayerPositionSingleData& lData = maPlayerSingleData[liIndex];
            lData.mPlayerName.Clear();
            lData.meNameType           = 0;
            lData.mfTableValue         = 0.0f;
            lData.mePlayerType         = E_PLAYERTYPES_INVISIBLE;
            lData.meActiveRaceCarIndex = static_cast<EActiveRaceCarIndex>(-1);
            lData.meHeadsetStatus      = E_HEADSETSTATUS_INVISIBLE;
            lData.meRevengeStatus      = E_REVENGESTATUS_INVISIBLE;
            lData.meAwardState         = E_AWARDSTATUS_NONE;
            lData.meTeam               = BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE;
            // E_GUI_PLAYER_COLOURS_NONE == 0 (DWARF BrnGuiShared.h). mePlayerColour is a raw
            // s32 in the committed record (EGuiPlayerColours enum not yet committed); store the
            // literal 0 -- store-for-store faithful until the enum lands.
            lData.mePlayerColour       = 0;
            lData.miHoldingSlot        = -1;
        }

        miCurrentBarsUsed = 0;
    }

    // ------------------------------------------------ FunctionSortTeamHighToLow @ 0x82413A20
    // qsort() comparator: order the team table high-to-low. Empty rows sink; disconnected
    // rows tie-break alphabetically with LobbyNameCmp. Within a team, higher
    // mfTableValue first; across teams, the blue team (2) sorts after the red.
    s32 PlayerPositionTableComponent::FunctionSortTeamHighToLow(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 =
            static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 =
            static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;

        // E_GUI_PLAYER_COLOURS_DISCONNECTED == 11 (DWARF BrnGuiShared.h). mePlayerColour
        // is a raw s32 in the committed record; compare against the literal until the
        // EGuiPlayerColours enum is committed to src.
        if (lpPlayer1->mePlayerColour == 11)
        {
            if (lpPlayer2->mePlayerColour == 11)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == 11)
            return -1;

        if (lpPlayer1->meTeam != lpPlayer2->meTeam)
        {
            if (lpPlayer1->meTeam == BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
                return -1;
            return 1;
        }

        if (lpPlayer1->mfTableValue > lpPlayer2->mfTableValue)
            return -1;
        return lpPlayer1->mfTableValue < lpPlayer2->mfTableValue;
    }

    // ------------------------------------------------ SetCache @ 0x82473458
    // Latch the GuiCache into the table and every row component, then cache the freeburn
    // challenge manager pointer out of it.
    void PlayerPositionTableComponent::SetCache(GuiCache* lpCache)
    {
        // ARTIST 0x82473470: the assert's file is BrnPlayerPositionTable.h, line 306 (a header-inline member in
        // DWARF, h:123); the row SetCache below is the header-inline of BrnPlayerPositionSingle.h:316.
        CGS_ASSERT_AT(lpCache != NULL, "lpCache != NULL", CGS_ARTIST_TABLE_H_FILE, 306);
        mpCache = lpCache;

        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            maPlayerComponents[liIndex].SetCache(lpCache);
        }

        mpChallengeManager = mpCache->GetFreeburnChallengeManager();
    }

    // ------------------------------------------------ SetValuesDirty (compiler-inlined)
    // DWARF BrnPlayerPositionTable.cpp:1334 / h:158. No X360 symbol -- every call site
    // inlined it -- but SetupGameMode emits the loop verbatim twice, so it is restored
    // here as a real call per the house rule on inlined callees:
    //     addi r10, r31, 0xCC ; li r11, 9 ; li r9, 1
    //     stb r9, 0(r10) ; addi r10, r10, 0xCC   (@0x8243E7A8 and @0x8243E818)
    // -- r31+0xCC == maPlayerComponents[0] (+0x0C) + 0xC0 == mbValueChanged, stride
    // 0xCC == sizeof(PlayerPositionSingleComponent), nine rows.
    void PlayerPositionTableComponent::SetValuesDirty()
    {
        for (s32 liIndex = 0; liIndex < KI_MAX_BARS_NEEDED; ++liIndex)
        {
            maPlayerComponents[liIndex].SetValueChanged();
        }
    }

    // ------------------------------------------------ SetupGameMode @ 0x8243E6F8
    // Point the table's three clips at the frames the current game mode wants, blank the
    // title/skills text and mark every row's value dirty so the next DisplayData re-renders
    // it. ONLY the online modes (E_MODE_ONLINE_MODE_START 10 .. E_MODE_ONLINE_MODE_END 17)
    // have a table layout: the console tests `(u32)(meGameMode - 10) > 7` and, for anything
    // else, plays "invisible" on the component's own clip instead of "event" and then fires
    // the streamed "not setup for this game mode" assert (X360 cpp:260) AFTER doing the same
    // blanking work. Both arms are otherwise identical, store for store.
    //
    // NOTE the mode gate is on meGameMode, which this function latches FIRST from the cache
    // (`lwzx r11, mpCache, 0x9E58` == GuiCache::GetGameMode) -- the member is written on
    // every path, including the asserting one, and the assert streams the freshly-stored
    // value. Do not hoist the store below the test.
    void PlayerPositionTableComponent::SetupGameMode()
    {
        CGS_ASSERT_AT(mpCache != NULL, "mpCache", CGS_ARTIST_FILE, 196);   // X360 cpp:196 (non-gating: the load below follows regardless)

        meGameMode = static_cast<BrnGameState::GameStateModuleIO::EGameModeType>(mpCache->GetGameMode());

        // ARTIST lays the function out as a switch with two arms, each carrying the whole sequence
        // (the online modes 0x8243E75C..0x8243E7CC, the default 0x8243E7D0..0x8243E8D4).
        switch (meGameMode)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            mAptRef.GotoAndPlayLabel("event");
            mTitleBarMCR.GotoAndPlayLabel("invisible");
            mPageIconMCR.GotoAndPlayLabel("invisible");
            SetTitleText("");
            SetSkillsText("");
            SetValuesDirty();
            break;

        default:
            mAptRef.GotoAndPlayLabel("invisible");
            mTitleBarMCR.GotoAndPlayLabel("invisible");
            mPageIconMCR.GotoAndPlayLabel("invisible");
            SetTitleText("");
            SetSkillsText("");
            SetValuesDirty();
            // cpp:260 (the stream block opens at cpp:250)
            CGS_FAIL_STREAM_AT("Position table is not setup for this game mode : " << meGameMode << "\nContact a gui programmer.", CGS_ARTIST_FILE, 260);
            break;
        }
    }
}

// ============================================================================
// FOLDED FROM BrnPlayerPositionTable_wP0_01.cpp (wave P0) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================

// ============================================================================
// GameSource/Gui/Flow/HUD/Components/BrnPlayerPositionTable_wP0_01.cpp
//
// PlayerPositionTableComponent -- the two title-bar text setters, split out of
// the base TU so the base stays the reviewed 17/17 slice. Both are called from
// the base TU's SetupGameMode (and SetSkillsText additionally from
// ProcessOnlineFreeburnTable), which is why they are the mount's class-A holes.
//
// Both do the same thing: re-resolve a named child clip of mTitleBarMCR on its
// CURRENT frame, take the named text field inside it, latch that ref into the
// component's own member, then push the caller's string through it. The re-lookup
// is not redundant on console -- the title bar's frame changes with the game mode,
// so the field handle is only valid for the frame that is playing now.
// ============================================================================

namespace BrnGui
{
    // ------------------------------------------------ SetTitleText
    // Rebind mTitleText from mTitleBarMCR's "TitleText" child clip ("titleText_txt"
    // inside it), fire the "CodeTodaysBestFlips" GUI audio trigger, then set the text.
    //
    // The audio post is the compiler-inlined StateInterface::OutputGuiEvent<
    // GuiAudioTriggerEvent> (the console stack-builds the 112-byte record
    // {100, 457, 12} + the 100-byte payload and hands it to the out queue's AddEvent
    // on channel 40 -- exactly what the committed template emits for this type).
    // The component/movie names are the shared empty string in .rdata; the action
    // byte is 7, the same value every GuiAudioTriggerEvent::Construct site uses.
    void PlayerPositionTableComponent::SetTitleText(const char* lpcText)
    {
        BrnFlapt::MovieClipRef lTextFieldParent;                                         // cpp:1284
        lTextFieldParent = mTitleBarMCR.FindChildMovieClipOnFrame("TitleText");

        mTitleText = lTextFieldParent.FindChildTextField("titleText_txt");

        GuiAudioTriggerEvent lAudioTrigger;                                              // cpp:1290
        lAudioTrigger.Construct(7, "", "CodeTodaysBestFlips", "");
        mpStateInterface->OutputGuiEvent<GuiAudioTriggerEvent>(lAudioTrigger);

        mTitleText.SetText(lpcText, false);
    }

    // ------------------------------------------------ SetSkillsText
    // The same rebind against mTitleBarMCR's "SkillzText" child clip ("skillz_txt"
    // inside it) into mSkillzText, then set the text. No audio trigger on this one.
    void PlayerPositionTableComponent::SetSkillsText(const char* lpcText)
    {
        BrnFlapt::MovieClipRef lTextFieldParent;                                         // cpp:1314
        lTextFieldParent = mTitleBarMCR.FindChildMovieClipOnFrame("SkillzText");

        mSkillzText = lTextFieldParent.FindChildTextField("skillz_txt");

        mSkillzText.SetText(lpcText, false);
    }
}

// ============================================================================
// PlayerPositionTableComponent::Construct / ::Prepare -- the table's lifecycle pair, called
// unconditionally by RaceMainHudState's set-up (the component is only ticked on the online modes).
// ============================================================================
namespace BrnGui
{
    // Construct: the flapt base's inline Construct (the "lpStateInterface" tripwire, the channel,
    // the clip cleared), then the table's own resets in the console's order -- no cache, no
    // challenge manager, game mode NONE, skill state 14, challenge not running, challenge data 0 /
    // type 24, the four clip/text refs cleared -- the nine rows' Construct (no name, the same
    // channel, no parent), and ClearStoredData.
    void PlayerPositionTableComponent::Construct(const char* /*lacName*/,
                                                 CgsGui::StateInterface* lpStateInterface,
                                                 const char* /*lacParentName*/)
    {
        BrnFlaptComponent::Construct(lpStateInterface);

        mpCache                        = NULL;
        mpChallengeManager             = NULL;
        meGameMode                     = BrnGameState::GameStateModuleIO::E_MODE_NONE;
        meLastFrameSkillState          = 14;
        mbFreeburnChallengeRunning     = false;
        meCurrentChallengeDataType     = 24;
        miFreeburnChallengeCurrentData = 0;
        mTitleBarMCR.SetInvalid();
        mTitleText.SetInvalid();
        mSkillzText.SetInvalid();
        mPageIconMCR.SetInvalid();

        for (s32 liBar = 0; liBar < KI_MAX_BARS_NEEDED; ++liBar)
        {
            maPlayerComponents[liBar].Construct(NULL, lpStateInterface, NULL);
        }

        ClearStoredData();
    }

    // Prepare: bind the table's own clip (the flapt base's resolve / assert / timeline reset,
    // inlined by the console with no parent prefix), prepare the nine rows as
    // "<name>_Position_<i>" (128-byte buffer), then latch the page-icon and title-bar child clips.
    void PlayerPositionTableComponent::Prepare(const char* lacName, const BrnFlapt::FileRef& lFile)
    {
        BrnFlaptComponent::Prepare(lacName, lFile, NULL);

        for (s32 liBar = 0; liBar < KI_MAX_BARS_NEEDED; ++liBar)
        {
            char lacRowName[128];
            CgsCore::SnPrintf(lacRowName, sizeof(lacRowName), "%s_Position_%d", lacName, liBar);
            maPlayerComponents[liBar].Prepare(lacRowName, lFile);
        }

        mPageIconMCR = mAptRef.FindChildMovieClip("pageIcon_mc");
        mTitleBarMCR = mAptRef.FindChildMovieClip("TitleBar_mc");
    }
}

// ============================================================================
// The online position-table chain: RaceMainHudState's GUI 239 arm hands the per-frame
// race-distance record to UpdatePositionDetails, which (in the free-burn lobby modes) first
// re-titles the table for the challenge / Burnout Skillz page it is showing, then rebuilds
// one row per active race car, sorts the rows for the game mode, adds the challenge total row
// and pushes the rows into the nine bar components.
// ============================================================================
namespace BrnGui
{
    namespace
    {
        // The challenge target-type captions, indexed by the challenge data type (24 entries).
        const char* KAPC_FREEBURN_CHALLENGE_TYPE_STRINGS[24] =
        {
            "$BURNOUT_SKILLS_CRASHES",         "$BURNOUT_SKILLS_NEAR_MISSES",
            "$BURNOUT_SKILLS_ONCOMING",        "$BURNOUT_SKILLS_DRIFT",
            "$BURNOUT_SKILLS_TIME_IN_AIR",     "$BURNOUT_SKILLS_AIR_DISTANCE",
            "$BURNOUT_SKILLS_BARREL_ROLLS",    "$BURNOUT_SKILLS_SPINS",
            "$BURNOUT_SKILLS_CARS_LEAPT",      "$BURNOUT_SKILLS_ROAD_RULE_TIME",
            "$BURNOUT_SKILLS_ROAD_RULE_CRASH", "$BURNOUT_SKILLS_LANDINGS",
            "$BURNOUT_SKILLS_BOOST_CHAIN",     "$BURNOUT_SKILLS_POWER_PARKING",
            "$BURNOUT_SKILLS_PERCENT",         "$BURNOUT_SKILLS_MEETUP",
            "$BURNOUT_SKILLS_BILLBOARDS",      "$BURNOUT_SKILLS_BOOST_TIME",
            "$BURNOUT_SKILLS_CONVOY_POS",      "$BURNOUT_SKILLS_DISTANCE",
            "$BURNOUT_SKILLS_CHAIN",           "$BURNOUT_SKILLS_MULTIPLIER",
            "$BURNOUT_SKILLS_STUNT_SCORE",     "$BURNOUT_SKILLS_CORKSCREWS",
        };
        const s32 KI_NUM_FREEBURN_CHALLENGE_TYPE_STRINGS =
            static_cast<s32>(sizeof(KAPC_FREEBURN_CHALLENGE_TYPE_STRINGS) /
                             sizeof(KAPC_FREEBURN_CHALLENGE_TYPE_STRINGS[0]));

        // The Burnout Skillz page captions, indexed by the skill being shown (12 entries).
        const char* KAPC_BURNOUT_SKILLS_TITLE_STRINGS[12] =
        {
            "$BURNOUT_SKILLS_TIME_IN_AIR",   "$BURNOUT_SKILLS_BARREL_ROLLS",
            "$BURNOUT_SKILLS_BOOST_CHAIN",   "$BURNOUT_SKILLS_DRIFT",
            "$BURNOUT_SKILLS_SPINS",         "$BURNOUT_SKILLS_AIR_DISTANCE",
            "$BURNOUT_SKILLS_NEAR_MISSES",   "$BURNOUT_SKILLS_ONCOMING",
            "$BURNOUT_SKILLS_POWER_PARKING", "$BURNOUT_SKILLS_TAKEDOWNS",
            "$BURNOUT_SKILLS_STUNT_SCORE",   "$BURNOUT_SKILLS_TOTAL",
        };

        // E_GUI_PLAYER_COLOURS_DISCONNECTED / _ELIMINATED (the colour word is a raw s32 in
        // the committed row record).
        const s32 KI_PLAYER_COLOUR_DISCONNECTED = 11;
        const s32 KI_PLAYER_COLOUR_ELIMINATED   = 10;

        // The challenge manager page state the lobby table compares against (`cmpwi 3`; one
        // past the reference enumerators, which end at E_PAGE_STATE_SELECT == 2).
        const s32 KI_CHALLENGE_PAGE_STATE_3 = 3;
    }

    // ------------------------------------------------ UpdatePositionDetails
    void PlayerPositionTableComponent::UpdatePositionDetails(const GuiEventRaceDistanceRemaining* lpDistanceEvent)
    {
        CgsDev::PerfMonCpu::StartMonitor(GuiPerfmons::miPlayerPosTableUpdate);

        CGS_ASSERT_AT(lpDistanceEvent != NULL, "lpDistanceEvent", CGS_ARTIST_FILE, 281 /* ARTIST 0x824412A4 */);
        CGS_ASSERT_AT(mpCache != NULL, "mpCache != NULL", CGS_ARTIST_FILE, 283 /* ARTIST 0x824412CC */);

        // ARTIST tests the lobby / showtime range here (0x824412E4: `addi -15 ; cmplwi 1`, one read of the
        // mode: two adjacent case labels fold the same way; DWARF lists no mode local), not the
        // IsOnlineFreeBurnLobby helper's two equality tests (0x821F2B08).
        switch (mpCache->GetGameMode())
        {
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
            ProcessOnlineFreeburnTable();
            break;
        }

        ClearStoredData();
        FillOutInActiveRaceCarOrder(lpDistanceEvent);
        SortData();
        CountLinesAndAddTotal();
        DisplayData();

        CgsDev::PerfMonCpu::StopMonitor(GuiPerfmons::miPlayerPosTableUpdate);
    }

    // ------------------------------------------------ ProcessOnlineFreeburnTable
    // The lobby table shows either the running free-burn challenge (no road rule active and
    // the challenge manager RUNNING or RESULTS) or the Burnout Skillz page the skills manager
    // is rotating through. Titles, captions and the page icon change only on a change of page.
    // The challenge arm never latches meCurrentChallengeDataType: the console re-sets the
    // caption on every frame the target type differs from the stored one.
    void PlayerPositionTableComponent::ProcessOnlineFreeburnTable()
    {
        CGS_ASSERT_AT(BrnGameState::GameStateModuleIO::IsOnlineFreeBurnLobby(mpCache->GetGameMode()) == true,
                   "GsmIO::IsOnlineFreeBurnLobby( mpCache->GetGameMode() ) == true", CGS_ARTIST_FILE, 1241);

        if (mpCache->GetActiveRoadRule() == 0 && mpChallengeManager->IsStarted())
        {
            if (!mbFreeburnChallengeRunning)
            {
                mbFreeburnChallengeRunning = true;
                const bool lbTwoTargetTitle =
                    mpChallengeManager->AreMultipleTargetsAvailable() &&
                    (static_cast<s32>(mpChallengeManager->mePageState) != KI_CHALLENGE_PAGE_STATE_3);
                mTitleBarMCR.GotoAndPlayLabel(lbTwoTargetTitle ? "skills" : "basic");
                SetTitleText("$FREEBURN_CHALLENGE");
                mPageIconMCR.GotoAndPlayLabel("invisible");
                miFreeburnChallengeCurrentData = -1;
                if (!mpChallengeManager->AreTargetsAvailable())
                    SetSkillsText(" - ");
                SetValuesDirty();
            }

            if (mpChallengeManager->AreTargetsAvailable() == true &&
                meCurrentChallengeDataType != static_cast<s32>(mpChallengeManager->GetCurrentTargetType()))
            {
                CGS_ASSERT_AT(static_cast<s32>(mpChallengeManager->GetCurrentTargetType()) < KI_NUM_FREEBURN_CHALLENGE_TYPE_STRINGS,
                           "mpChallengeManager->GetCurrentTargetType() < BrnResource::ChallengeListEntryAction::E_CHALLENGE_DATA_TYPE_COUNT", CGS_ARTIST_FILE, 1288);
                CGS_ASSERT_AT(static_cast<s32>(mpChallengeManager->GetCurrentTargetType()) >= 0,
                           "mpChallengeManager->GetCurrentTargetType() >= 0", CGS_ARTIST_FILE, 1289);
                SetSkillsText(KAPC_FREEBURN_CHALLENGE_TYPE_STRINGS[mpChallengeManager->GetCurrentTargetType()]);
                SetValuesDirty();
            }
            return;
        }

        // DWARF cpp:1197 leNewSkillzState; ARTIST reads it first (0x8243EC14), before the running-flag test.
        const BrnGameState::BurnoutSkillzData::EBurnoutSkillType leNewSkillzState = mpCache->GetCurrentSkillzSelected();
        if (mbFreeburnChallengeRunning)
        {
            meCurrentChallengeDataType = KI_NUM_FREEBURN_CHALLENGE_TYPE_STRINGS;
            mbFreeburnChallengeRunning = false;
        }
        else if (meLastFrameSkillState == leNewSkillzState)
        {
            return;
        }

        if (leNewSkillzState == BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_COUNT)
        {
            mTitleBarMCR.GotoAndPlayLabel("invisible");
            mPageIconMCR.GotoAndPlayLabel("invisible");
            SetTitleText("");
            SetSkillsText("");
            SetValuesDirty();
        }
        else if (leNewSkillzState != BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_12 &&
                 leNewSkillzState != BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_13)
        {
            char lacBuffer[16];
            CgsCore::SnPrintf(lacBuffer, sizeof(lacBuffer), "Skill_%d",
                              (leNewSkillzState <= BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_POWER_PARKING)
                                  ? static_cast<s32>(leNewSkillzState)
                                  : static_cast<s32>(BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_POWER_PARKING));
            mTitleBarMCR.GotoAndPlayLabel("skills");
            mPageIconMCR.GotoAndPlayLabel(lacBuffer);
            SetTitleText("$BURNOUT_SKILLS_TITLE");
            SetSkillsText(KAPC_BURNOUT_SKILLS_TITLE_STRINGS[leNewSkillzState]);
            SetValuesDirty();
        }
        else
        {
            mTitleBarMCR.GotoAndPlayLabel("skillsRR");
            mPageIconMCR.GotoAndPlayLabel("invisible");
            SetTitleText("$BURNOUT_SKILLS_TITLE_ON_ROAD");
            SetSkillsText("");
            SetValuesDirty();
        }
        meLastFrameSkillState = leNewSkillzState;
    }

    // ------------------------------------------------ FillOutInActiveRaceCarOrder
    // Online only (the cache's online byte): one row per active race-car lane, in lane order.
    void PlayerPositionTableComponent::FillOutInActiveRaceCarOrder(const GuiEventRaceDistanceRemaining* lpDistanceEvent)
    {
        if (!mpCache->IsOnline())
            return;

        for (EActiveRaceCarIndex leCar = E_ACTIVE_RACE_CAR_INDEX_0;
             leCar < E_ACTIVE_RACE_CAR_INDEX_COUNT;
             leCar++)
        {
            FillOutOnlineData(leCar);
            FillOutOnlineValueData(leCar, lpDistanceEvent);
        }
    }

    // ------------------------------------------------ FillOutOnlineData
    // Fill row leCurrentActiveRaceCar from the cached in-game record of the player driving that
    // car (nothing when no player drives it): headset, name, live-revenge arrow, team,
    // challenge progress, and the row colour. DWARF cpp:408 lpPlayerStatus; the by-race-car
    // lookup is GuiCache::GetOnlinePlayerInfo(EActiveRaceCarIndex), header-inline (BrnGuiCache.h:775).
    void PlayerPositionTableComponent::FillOutOnlineData(EActiveRaceCarIndex leCurrentActiveRaceCar)
    {
        CGS_ASSERT_AT(mpCache != NULL, "mpCache", CGS_ARTIST_FILE, 416);

        const BrnNetwork::BrnNetworkModuleIO::InGamePlayerStatusData* lpPlayerStatus =
            mpCache->GetOnlinePlayerInfo(leCurrentActiveRaceCar);
        if (lpPlayerStatus != NULL)
        {
            switch (static_cast<u32>(lpPlayerStatus->meVOIPStatus))
            {
            case 0:  maPlayerSingleData[leCurrentActiveRaceCar].meHeadsetStatus = E_HEADSETSTATUS_OFF;       break;
            case 1:  maPlayerSingleData[leCurrentActiveRaceCar].meHeadsetStatus = E_HEADSETSTATUS_ON;        break;
            case 2:  maPlayerSingleData[leCurrentActiveRaceCar].meHeadsetStatus = E_HEADSETSTATUS_ACTIVE;    break;
            default: maPlayerSingleData[leCurrentActiveRaceCar].meHeadsetStatus = E_HEADSETSTATUS_INVISIBLE; break;
            }
            maPlayerSingleData[leCurrentActiveRaceCar].meAwardState = E_AWARDSTATUS_NONE;
            maPlayerSingleData[leCurrentActiveRaceCar].mPlayerName.Construct(lpPlayerStatus->mPlayerName.GetPlayerName());
            maPlayerSingleData[leCurrentActiveRaceCar].meNameType = 0;

            if (lpPlayerStatus->mbMarkedMan)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].meRevengeStatus = E_REVENGESTATUS_MARKEDMAN;
            }
            else
            {
                switch (lpPlayerStatus->mLiveRevengeRelationship.GetRelationshipStatus())
                {
                case BrnNetwork::LiveRevengeRelationship::E_RELATIONSHIP_STATUS_AHEAD:
                    maPlayerSingleData[leCurrentActiveRaceCar].meRevengeStatus = E_REVENGESTATUS_UP;
                    break;
                case BrnNetwork::LiveRevengeRelationship::E_RELATIONSHIP_STATUS_BEHIND:
                    maPlayerSingleData[leCurrentActiveRaceCar].meRevengeStatus = E_REVENGESTATUS_DOWN;
                    break;
                default:
                    maPlayerSingleData[leCurrentActiveRaceCar].meRevengeStatus = E_REVENGESTATUS_INVISIBLE;
                    break;
                }
            }

            maPlayerSingleData[leCurrentActiveRaceCar].meTeam = static_cast<BrnGameState::GameStateModuleIO::EPlayerTeam>(
                mpCache->GetCurrentOnlinePlayerTeam(leCurrentActiveRaceCar));

            if (mpChallengeManager->IsStarted() == true)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].meRevengeStatus = E_REVENGESTATUS_INVISIBLE;
                switch (mpChallengeManager->GetCurrentSuccessForARCI(leCurrentActiveRaceCar))
                {
                case FreeburnChallengeManager::E_FREEBURN_CHALLENGE_SUCCESS_DONE:
                    maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_FREEBURN_CHALLENGE_COMPLETE;
                    break;
                case FreeburnChallengeManager::E_FREEBURN_CHALLENGE_SUCCESS_CONTRIBUTING:
                    maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_FREEBURN_CHALLENGE_IN_PROGRESS;
                    break;
                case FreeburnChallengeManager::E_FREEBURN_CHALLENGE_SUCCESS_NONE:
                    maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_FREEBURN_CHALLENGE_OFF;
                    break;
                case FreeburnChallengeManager::E_FREEBURN_CHALLENGE_SUCCESS_NOT_IN_CHALLENGE:
                    maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_FREEBURN_CHALLENGE_NOT_ACTIVE;
                    break;
                default:
                    CGS_FAIL_STREAM_AT("Invalid type of challenge success : "
                                           << mpChallengeManager->GetCurrentSuccessForARCI(leCurrentActiveRaceCar) << "\n",
                                       CGS_ARTIST_FILE, 525);
                    maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_BASIC;
                    break;
                }
            }
            else
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mePlayerType = E_PLAYERTYPES_BASIC;
            }

            maPlayerSingleData[leCurrentActiveRaceCar].meActiveRaceCarIndex = leCurrentActiveRaceCar;

            // The race and the two free-burn lobby modes always take the lobby colour; every other
            // mode first shows disconnected / eliminated players in their own colours.
            // ARTIST compares the range `> 14 && <= 16` (0x824132C8..0x824132D4): the IsOnlineFreeBurnLobby
            // helper compiles to two equality tests (0x821F2B08), so the helper is not what this site calls.
            if (mpCache->GetGameMode() == BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE ||
                (mpCache->GetGameMode() > BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN &&
                 mpCache->GetGameMode() <= BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME))
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mePlayerColour =
                    mpCache->GetOnlinePlayerColourFromARCI(leCurrentActiveRaceCar);
            }
            else if (mpCache->GetOnlinePlayerDisconnected(leCurrentActiveRaceCar) == true)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mePlayerColour = KI_PLAYER_COLOUR_DISCONNECTED;
            }
            else if (mpCache->IsOnlinePlayerEliminated(leCurrentActiveRaceCar) == true ||
                     mpCache->GetOnlinePlayerInfo(leCurrentActiveRaceCar)->mbIsEliminated)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mePlayerColour = KI_PLAYER_COLOUR_ELIMINATED;
            }
            else
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mePlayerColour =
                    mpCache->GetOnlinePlayerColourFromARCI(leCurrentActiveRaceCar);
            }
        }
    }

    // ------------------------------------------------ FillOutOnlineValueData
    // The number a row sorts and shows, per game mode. The arms sit in ARTIST's layout order (the
    // jump table 0x824133C0..0x824133DC: lobby / showtime first, then race, road rage, home run, the
    // stunt-score group, default).
    void PlayerPositionTableComponent::FillOutOnlineValueData(EActiveRaceCarIndex leCurrentActiveRaceCar,
                                                              const GuiEventRaceDistanceRemaining* lpDistanceEvent)
    {
        switch (meGameMode)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
            if (mpCache->GetActiveRoadRule() == 0 && mpChallengeManager->IsStarted())
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                    mpChallengeManager->GetCurrentContributionForARCI(leCurrentActiveRaceCar);
            }
            else if (mpCache->GetCurrentSkillzSelected() !=
                     BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_COUNT)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                    mpCache->GetBurnoutSkill(mpCache->GetCurrentSkillzSelected(), leCurrentActiveRaceCar);
            }
            else
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                    lpDistanceEvent->mafDistanceToFinish[leCurrentActiveRaceCar];
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                lpDistanceEvent->mafDistanceToFinish[leCurrentActiveRaceCar];
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
            if (mpCache->GetCurrentOnlinePlayerTeam(leCurrentActiveRaceCar) ==
                BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                    lpDistanceEvent->mafDistanceToFinish[leCurrentActiveRaceCar];
            }
            else
            {
                maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue = 0.0f;
            }
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                static_cast<f32>(static_cast<s32>(mpCache->GetNumActiveLandmarks()) -
                                 mpCache->GetNumTargetLandmarks());
            break;

        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue =
                static_cast<f32>(lpDistanceEvent->maiOnlineStuntScore[leCurrentActiveRaceCar]);
            break;

        default:
            CGS_FAIL_STREAM_AT("Unhandled game mode : " << meGameMode << "\n", CGS_ARTIST_FILE, 627);
            maPlayerSingleData[leCurrentActiveRaceCar].mfTableValue = 0.0f;
            break;
        }
    }

    // ------------------------------------------------ SortData
    // Sort the eight car rows (the total row is added after the sort) with the game mode's
    // comparator.
    void PlayerPositionTableComponent::SortData()
    {
        switch (meGameMode)
        {
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_SHOWTIME:
            CGS_ASSERT_AT(mpCache != NULL, "mpCache", CGS_ARTIST_FILE, 668);
            if (mpCache->GetActiveRoadRule() == 0 && mpChallengeManager->IsStarted())
            {
                qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortAlphabetical);
            }
            else if (mpCache->GetCurrentSkillzSelected() ==
                     BrnGameState::BurnoutSkillzData::E_BURNOUT_SKILL_EXTRA_12)
            {
                qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortLowToHighZeroInvalid);
            }
            else
            {
                qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortHighToLow);
            }
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_RACE:
            qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortLowToHigh);
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_ROAD_RAGE:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_BURNING_HOME_RUN:
            qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortTeamLowToHigh);
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FUGITIVE:
            AddInvisibleTeamLine();
            qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortTeamHighToLow);
            break;
        default:
            CGS_FAIL_STREAM_AT("Unhandled game mode : " << meGameMode << "\n", CGS_ARTIST_FILE, 753);
            qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortHighToLow);
            break;
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN:
        case BrnGameState::GameStateModuleIO::E_MODE_ONLINE_MODE_END:
            qsort(maPlayerSingleData, 8, sizeof(PlayerPositionSingleData), FunctionSortHighToLow);
            break;
        }
    }

    // ------------------------------------------------ CountLinesAndAddTotal
    // Count the rows that carry a race car, then (free-burn lobby, no road rule, challenge
    // RUNNING or RESULTS, and a cumulative action) append the "FBC_TOTAL" row with the overall
    // contribution.
    void PlayerPositionTableComponent::CountLinesAndAddTotal()
    {
        for (s32 liRow = 0; liRow < KI_MAX_BARS_NEEDED; ++liRow)
        {
            if (maPlayerSingleData[liRow].meActiveRaceCarIndex != E_ACTIVE_RACE_CAR_INDEX_INVALID)
                ++miCurrentBarsUsed;
        }

        if (meGameMode != BrnGameState::GameStateModuleIO::E_MODE_ONLINE_FREE_BURN_LOBBY)
            return;
        if (mpCache->GetActiveRoadRule() != 0 || !mpChallengeManager->IsStarted())
            return;
        if (mpChallengeManager->GetCurrentAction()->GetCoopType() !=
            BrnResource::ChallengeListEntryAction::E_CHALLENGE_COOP_TYPE_CUMULATIVE)
            return;

        PlayerPositionSingleData& lrTotal = maPlayerSingleData[miCurrentBarsUsed];
        lrTotal.mPlayerName.Construct("FBC_TOTAL");
        lrTotal.meNameType           = 9;
        lrTotal.mfTableValue         = mpChallengeManager->GetCurrentContributionOverall();
        lrTotal.meHeadsetStatus      = E_HEADSETSTATUS_INVISIBLE;
        lrTotal.meAwardState         = E_AWARDSTATUS_NONE;
        lrTotal.meTeam               = BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE;
        lrTotal.mePlayerColour       = 9;
        lrTotal.mePlayerType         = E_PLAYERTYPES_FREEBURN_CHALLENGE_TOTAL;
        lrTotal.meActiveRaceCarIndex = E_ACTIVE_RACE_CAR_INDEX_COUNT;
        lrTotal.meRevengeStatus      = E_REVENGESTATUS_INVISIBLE;
        ++miCurrentBarsUsed;
    }

    // ------------------------------------------------ DisplayData
    // Push the used rows into the bar components (update, then re-render the value); the
    // unused bars get an invisible row.
    void PlayerPositionTableComponent::DisplayData()
    {
        s32 liBar = 0;
        for (; liBar < miCurrentBarsUsed; ++liBar)
        {
            maPlayerComponents[liBar].Update(&maPlayerSingleData[liBar]);
            maPlayerComponents[liBar].RenderValue();
        }
        for (; liBar < KI_MAX_BARS_NEEDED; ++liBar)
        {
            PlayerPositionSingleData lInvisible;
            lInvisible.mPlayerName.Clear();
            lInvisible.meNameType             = 0;
            lInvisible.mfTableValue           = 0.0f;
            lInvisible.mePlayerType           = E_PLAYERTYPES_INVISIBLE;
            lInvisible.meActiveRaceCarIndex   = E_ACTIVE_RACE_CAR_INDEX_INVALID;
            lInvisible.meHeadsetStatus        = E_HEADSETSTATUS_INVISIBLE;
            lInvisible.meRevengeStatus        = E_REVENGESTATUS_INVISIBLE;
            lInvisible.meAwardState           = E_AWARDSTATUS_NONE;
            lInvisible.meTeam                 = BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_NONE;
            lInvisible.mePlayerColour         = 0;
            lInvisible.miHoldingSlot          = -1;
            maPlayerComponents[liBar].Update(&lInvisible);
        }
    }

    // ------------------------------------------------ the qsort comparators
    // Shared lead-in: empty rows sink; two disconnected rows compare by name; a disconnected
    // row sinks below a connected one.
    s32 PlayerPositionTableComponent::FunctionSortHighToLow(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 = static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 = static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;
        if (lpPlayer1->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
        {
            if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
            return -1;

        if (lpPlayer1->mfTableValue < lpPlayer2->mfTableValue)
            return 1;
        if (lpPlayer1->mfTableValue > lpPlayer2->mfTableValue)
            return -1;
        return 0;
    }

    s32 PlayerPositionTableComponent::FunctionSortLowToHigh(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 = static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 = static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;
        if (lpPlayer1->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
        {
            if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
            return -1;

        if (lpPlayer1->mfTableValue > lpPlayer2->mfTableValue)
            return 1;
        if (lpPlayer1->mfTableValue < lpPlayer2->mfTableValue)
            return -1;
        return 0;
    }

    // Low-to-high, but a zero value (no score yet) sinks below every scored row.
    s32 PlayerPositionTableComponent::FunctionSortLowToHighZeroInvalid(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 = static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 = static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;
        if (lpPlayer1->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
        {
            if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
            return -1;

        if (lpPlayer1->mfTableValue == 0.0f)
            return 1;
        if (lpPlayer2->mfTableValue == 0.0f)
            return -1;
        if (lpPlayer1->mfTableValue > lpPlayer2->mfTableValue)
            return 1;
        if (lpPlayer1->mfTableValue < lpPlayer2->mfTableValue)
            return -1;
        return 0;
    }

    // Blue team first, then low-to-high within a team.
    s32 PlayerPositionTableComponent::FunctionSortTeamLowToHigh(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 = static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 = static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;
        if (lpPlayer1->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
        {
            if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
            return -1;

        if (lpPlayer1->meTeam != lpPlayer2->meTeam)
        {
            if (lpPlayer1->meTeam == BrnGameState::GameStateModuleIO::E_PLAYER_TEAM_BLUE_TEAM)
                return -1;
            return 1;
        }
        if (lpPlayer1->mfTableValue > lpPlayer2->mfTableValue)
            return 1;
        if (lpPlayer1->mfTableValue < lpPlayer2->mfTableValue)
            return -1;
        return 0;
    }

    // By name (the challenge page lists players alphabetically).
    s32 PlayerPositionTableComponent::FunctionSortAlphabetical(const void* lp1, const void* lp2)
    {
        const PlayerPositionSingleData* lpPlayer1 = static_cast<const PlayerPositionSingleData*>(lp1);
        const PlayerPositionSingleData* lpPlayer2 = static_cast<const PlayerPositionSingleData*>(lp2);

        if (lpPlayer1->mPlayerName.macName[0] == 0)
            return lpPlayer2->mPlayerName.macName[0] != 0;
        if (lpPlayer2->mPlayerName.macName[0] == 0)
            return -1;
        if (lpPlayer1->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
        {
            if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
                return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                                      lpPlayer2->mPlayerName.macName);
            return 1;
        }
        if (lpPlayer2->mePlayerColour == KI_PLAYER_COLOUR_DISCONNECTED)
            return -1;

        return ::LobbyNameCmp(lpPlayer1->mPlayerName.macName,
                              lpPlayer2->mPlayerName.macName);
    }

}

#undef CGS_ARTIST_FILE
