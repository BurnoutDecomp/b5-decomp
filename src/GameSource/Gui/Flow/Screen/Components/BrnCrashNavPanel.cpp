// ===================================================================================
// BrnGui::CrashNavPanel  -- implementation
//   class:BrnGui::CrashNavPanel
//
// The crash-nav map's data panel: a two-row MenuToggleGroupVarSize<3> filter header over
// five mutually-exclusive sub-panels (event / drive-thru / road-rule / rival / generic
// text). Row 0 picks the top-level filter (which sub-panel), row 1 the per-panel
// second-level filter (which game mode, which road rule), and row 2 is the in-event
// single-row variant. Every typed accessor guards its read with a CGS_ASSERT that
// mePanelType (+0x90) is the matching sub-panel.
//
// ⭐ WAVE F1 (main-menu wave, 2026-08-29). This TU used to carry FOUR of the class's
// twenty-five X360 methods; the S2 census measured fourteen link holes against it, the
// single biggest owner in the whole crash-nav family. All twenty-five are bodied here now.
//
// X360 ARTIST addresses (all attested in scratch/func_index.tsv):
//   CrashNavPanel (default ctor)     @ 0x82500FD0     Construct                @ 0x82425C60
//   AppendExpectedAptComponents      @ 0x82425EC8     SetupComponent           @ 0x82440378
//   RestoreSettings                  @ 0x82440258     StoreSettings            @ 0x82418708
//   Update                           @ 0x82418810     ChangeVisiblePanelState  @ 0x8243A548
//   RecEvent                         @ 0x82441F58     ShowBlank                @ 0x8243A820
//   SetEventPanelData                @ 0x8243A878     SetDrivethruPanelData    @ 0x8243A8F0
//   SetRoadPanelData                 @ 0x8243A978     ToggleRoadPanelScores    @ 0x8243AA38
//   SetRivalPanelData()              @ 0x8243AAC8     SetRivalPanelData(CgsID) @ 0x8243AB68
//   SetRivalPanelData(name,id)       @ 0x8243ABF0     HandleAptEvents          @ 0x82418828
//   HandleControllerInput            @ 0x824408E0     RefreshSecondLevelFilter @ 0x8243AC60
//   UpdateDataPanel                  @ 0x8242D410     TriggerSound             @ 0x8243AF30
//   IsRoadRuleFriendSelected         @ 0x824188B0     GetRoadRuleFriendSelectedName @ 0x82418938
//   GetPanelActiveGameModeType       @ 0x824BAE58     GetPanelActiveRoadRuleType    @ 0x824185C8
//   GetRoadPanelScoreMode            @ 0x82418668
// The one DWARF method with NO X360 symbol -- SetAnimState (DWARF cpp:499) -- is declared
// in the header with a blocked-reason comment and deliberately has no body here.
//
// Enum/member spellings are DWARF-supplied and corroborated by the X360 assert literals
// ("E_PANEL_EVENT == mePanelType", "mePrepareStage == E_PREPARESTAGE_CONSTRUCTED",
// "E_FILTER_LEVEL_SECOND == liCurrentlySelectedFilter", ...), which are reproduced verbatim.
// ===================================================================================
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCrashNavPanel.cpp"
#define CGS_ARTIST_BRNCRASHNAVPANEL_H_REL_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCrashNavPanel.h"
#include "GameSource/Gui/Flow/Screen/Components/BrnCrashNavPanel.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // ([cnav-diag])
#include <cstdlib>   // ([cnav-diag])
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                              // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"                       // CgsGui::GuiEventControllerInputPressed
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"          // CgsGui::StateInterface (OutputGuiEvent)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"      // CgsGui::GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"                   // CgsLanguage::LanguageManager::FindString
#include "GameSource/Gui/BrnGuiCache.h"                                           // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiWorldDataController.h"                             // BrnGui::WorldDataController
#include "GameSource/Gui/Events/BrnGuiEventRankProgressResponse.h"                // BrnGui::GuiEventRankProgressResponse
#include "GameSource/GameState/BrnCgsPlayerName.h"                                // CgsNetwork::PlayerName
#include "SharedClasses/Progression/BrnProgressionData.h"                         // BrnProgression::ProgressionData
#define CGS_ARTIST_BRNCRASHNAVPANEL_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\gui\\flow\\screen\\components\\BrnCrashNavPanel.h"
#include <cstring>   // std::strstr / std::strcmp
#include "GameSource/Input/GameInputActions.h"

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/Screen/Components/BrnCrashNavPanel.cpp".

namespace BrnGui
{
    // ---------------------------------------------------------------------------------
    // FILE-STATIC DATA (DWARF BrnCrashNavPanel.cpp:25..:64). Every string below is X360
    // rodata read straight off the asm's string comments; array LENGTHS are the DWARF's.
    // ---------------------------------------------------------------------------------

    // DWARF cpp:41..:48 -- the apt component names Construct wires. Each declared length
    // matches its literal exactly (13/14/18/13/14/16/9/9 incl. the terminator), which is
    // what corroborates the strings the X360 asm comments give.
    const char CrashNavPanel::KAC_OPTION_NAME[13] = "filterToggle";
    const char CrashNavPanel::KAC_EVENT_INFO_PANEL_NAME[14] = "eventPanel_mc";
    const char CrashNavPanel::KAC_DRIVETHRU_PANEL_NAME[18] = "drivethruPanel_mc";
    const char CrashNavPanel::KAC_ROAD_RULE_PANEL_NAME[13] = "roadPanel_mc";
    const char CrashNavPanel::KAC_RIVAL_PANEL_NAME[14] = "rivalPanel_mc";
    const char CrashNavPanel::KAC_GENERIC_PANEL_NAME[16] = "genericPanel_mc";
    const char CrashNavPanel::KAC_GENERIC_PANEL_TEXT_1_NAME[9] = "Generic1";
    const char CrashNavPanel::KAC_GENERIC_PANEL_TEXT_2_NAME[9] = "Generic2";

    // DWARF cpp:58 -- the apt variable the panel drives its animation phase through
    // (`AddOutputAptViewState("apt_label", ...)` @0x824408A8; char[10] == 9 + terminator).
    const char CrashNavPanel::macAnimationVarName[10] = "apt_label";

    // DWARF cpp:25 -- the two toggle-row captions (X360 off_82F251E0, 3 pointers).
    // RECOVERED 2026-09-10 from the .rdata pointer table @0x82F251E0 (tools/re/x360rd.py): entries [0] and [1] were attested (the asm comments them as
    // "$CN_PANEL_FILTER" @0x824403F4 and "$CN_PANEL_TYPE" @0x824405A8); entry [2]'s pointer
    // (0x820046A7) is the image's shared empty string, so the third caption is "".
    const char* CrashNavPanel::KAPC_OPTION_HEADINGS[3] =
    {
        "$CN_PANEL_FILTER",   // [0] @0x82F251E0
        "$CN_PANEL_TYPE",     // [1] @0x82F251E4
        "",                   // [2] @0x82F251E8 -> 0x820046A7, the shared empty string (read from the image 2026-09-10)
    };

    // DWARF cpp:33 -- the four TOP-LEVEL filter option labels (X360 off_82F251EC, 4
    // pointers), one per PanelType in E_PANEL_EVENT..E_PANEL_RIVALS order.
    // RECOVERED 2026-09-10 from the .rdata pointer table @0x82F251EC: [0] was attested ("$CN_PANEL_EVENTS" @0x824403E8). The array
    // is passed WHOLE to SetupToggle; the other three pointers (0x82049300 / 0x820492E8 /
    // 0x820492D4) resolve to the string ids below -- until they were read the drive-thru /
    // road-rule / rival captions rendered EMPTY on the crash-nav filter row.
    const char* CrashNavPanel::KAPC_TOP_LEVEL_OPTION_LABELS[4] =
    {
        "$CN_PANEL_EVENTS",   // [0] @0x82F251EC  (E_PANEL_EVENT)
        "$CN_PANEL_DRIVETHRUS", // [1] @0x82F251F0 -> 0x82049300 (E_PANEL_DRIVETHRU) -- read from the image 2026-09-10
        "$CN_PANEL_ROAD_RULES", // [2] @0x82F251F4 -> 0x820492E8 (E_PANEL_ROADSIGN)
        "$CN_PANEL_RIVALS",     // [3] @0x82F251F8 -> 0x820492D4 (E_PANEL_RIVALS)
    };

    // DWARF cpp:50 -- the apt view-state names indexed by CrashNavPanel::AnimState
    // (X360 off_82F251FC, 4 pointers).
    // RECOVERED 2026-09-10 from the .rdata pointer table @0x82F251FC: [0] "Invisible" and [1] "transIn" are attested by the asm comment
    // pair at 0x824408B0/0x824408B4; [2] (IDLE) and [3] (TRANS_OUT) have no reader in any
    // recovered body -- SetAnimState, their only consumer, has no X360 symbol at all.
    const char* CrashNavPanel::mpacAnimationStrings[CrashNavPanel::E_ANIMSTATE_COUNT] =
    {
        "Invisible",   // [0] E_ANIMSTATE_INVISIBLE @0x82F251FC
        "transIn",     // [1] E_ANIMSTATE_TRANS_IN  @0x82F25200
        "idle",        // [2] E_ANIMSTATE_IDLE      @0x82F25204 -> 0x8204AE94 (read from the image 2026-09-10)
        "transOut",    // [3] E_ANIMSTATE_TRANS_OUT @0x82F25208 -> 0x8204A75C
    };

    // DWARF cpp:61..:64 -- the defaults StoreSettings(true) writes (X360 immediates
    // @0x82418724..0x82418734: 0, 5, 0) and the online override RestoreSettings applies
    // (`if (onlineStart && mePanelType == 0) mePanelType = 3` @0x824402F8).
    const BrnGui::CrashNavPanel::PanelType CrashNavPanel::K_DEFAULT_PANELTYPE = CrashNavPanel::E_PANEL_EVENT;   // 0
    const BrnGui::CrashNavPanel::PanelType CrashNavPanel::K_DEFAULT_PANELTYPE_ONLINE = CrashNavPanel::E_PANEL_RIVALS;   // 3
    const BrnGui::EventPanel::EEventType CrashNavPanel::K_DEFAULT_EVENTMODE = EventPanel::E_EVENT_TYPE_ALL;   // 5
    const BrnStreetData::ScoreType CrashNavPanel::K_DEFAULT_RR_SCORETYPE = static_cast<BrnStreetData::ScoreType>(0);

    // ---------------------------------------------------------------------------------
    // FILE-LOCAL CONSTANTS recovered from the X360 immediates. The action ids this panel
    // reads are EGameInputActions enumerators (GameSource/Input/GameInputActions.h, DWARF
    // references/DecFIGS/dwarfdump/GameSource/Input/GameInputActions.h:24), used by name.
    // ---------------------------------------------------------------------------------
    // TriggerSound's second sound bucket also covers GUI_UP / DOWN / LEFT / RIGHT (the
    // analogue-stick menu family), which never reach this panel's own switch but do reach
    // its sound helper.

    // The two toggle rows' indices inside mFilterToggles, and the in-event single row.
    static const s32 KI_TOGGLE_TOP_LEVEL   = 0;
    static const s32 KI_TOGGLE_SECOND_LEVEL = 1;
    static const s32 KI_TOGGLE_IN_EVENT    = 2;
    static const s32 KI_NUM_FILTER_TOGGLES = 3;   // `li r6, 3` @0x82425E44 / SetupGroup(3, 1)

    // Which toggle row HandleControllerInput's D-pad-left/right arms are stepping, read off
    // mFilterToggles.miHighlightedIndex. E_FILTER_LEVEL_SECOND is X360-attested verbatim by
    // the assert literal at cpp:894 / cpp:920; E_FILTER_LEVEL_FIRST is the 0 the same
    // compares test against -- FLAG: that spelling is inferred from its sibling.
    static const s32 KI_FILTER_LEVEL_FIRST  = 0;
    static const s32 KI_FILTER_LEVEL_SECOND = 1;


    // The build's shared empty string literal (X360 `&unk_820046A7`).

    // The "not in an event" GsmIO::EGameModeType values SetupComponent and
    // RefreshSecondLevelFilter both branch on (`cmpwi -1` / `cmpwi 15`).
    // FLAG: the enumerator SPELLINGS are not recovered -- no assert literal names them --
    // so the two immediates are carried as measured constants.
    static const s32 KI_GAME_MODE_TYPE_NONE      = -1;
    static const s32 KI_GAME_MODE_TYPE_FREEBURN  = 15;

    // ARTIST RecEvent @0x82442008..0x82442024 posts the one-byte
    // rank-progress request as {1,437,12} on GUI-output channel 40.
    // The payload is an unused signal byte, as in CrashNavDriverDetails.
    struct RankProgressRequestPayload437
    {
        u8 muReserved;
        s32 GetEventType() const { return 437; }
    };

    // ---------------------------------------------------------------------------------
    // @ 0x82500FD0 -- the compiler-synthesised default ctor (the PS3 DWARF carries the
    // synthesised `CrashNavPanel()`; the one caller is CrashNavMap::CrashNavMap
    // @0x825114B8, constructing the by-value mCrashNavPanel at state+0x6E0). The X360
    // body is exactly:
    //   * its own single-slot vtable install (off_82074814 -> Construct @0x82425C60),
    //   * `bl` MenuToggleGroupVarSize<3>::MenuToggleGroupVarSize (@0x82500DB8) on
    //     mFilterToggles (this+0xA0) -- the only member ctor the compiler left
    //     out-of-line, and
    //   * 33 inlined sub-object vtable installs at the DWARF member offsets of the
    //     by-value panels / text fields / icon components.
    // It stores NO data members (mePrepareStage/mePanelType/... are written later by
    // Construct / StoreSettings). All of the above is what C++ emits IMPLICITLY for this
    // member list, so the faithful reconstruction is an empty body -- the same reading
    // the committed MenuToggleGroupVarSize<N> and TextSelection ctors carry.
    // (The mRoadPanel carve that used to be the one documented divergence here is gone:
    //  BrnRoadPanel.h now carries its DWARF member run.)
    // CrashNavPanel::CrashNavPanel is implicit: DWARF BrnCrashNavPanel.h:66 lists no declaration line.

    // @ 0x82425C60 -- CgsGui::GuiComponent virtual, vtable slot 0.
    void CrashNavPanel::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                 const char* lpacParentName)
    {
        CGS_ASSERT_STREAM_AT(lpacName != 0,
    "Invalid name sent to CrashNavPanel::Construct", CGS_ARTIST_FILE, 91);              // cpp:91
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0,
    "Invalid state interface sent to CrashNavPanel::Construct", CGS_ARTIST_FILE, 92);   // cpp:92

        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        mePrepareStage = E_PREPARESTAGE_CONSTRUCTED;   // stw 0 -> +0x8C
        mpGuiCache     = 0;                            // stw 0 -> +0x98
        mePanelType    = E_PANEL_COUNT;                // stw 5 -> +0x90
        meVisiblePanel = E_PANEL_COUNT;                // stw 5 -> +0x94

        // `li r8, -1` -- the "no apt id" sentinel the group forwards to each row.
        mFilterToggles.Construct(KAC_OPTION_NAME, lpStateInterface, KI_NUM_FILTER_TOGGLES,
                                 GetName(), SelectableGroup::KU64_NO_ID);
        mFilterToggles.SetupGroup(KI_NUM_FILTER_TOGGLES, 1);

        // The four sub-panels are constructed through their own vtable slot 0 on the
        // console (`(**(this + N))(this + N, ...)`); by name here.
        mEventPanel.Construct(KAC_EVENT_INFO_PANEL_NAME, lpStateInterface, GetName());
        mDrivethruPanel.Construct(KAC_DRIVETHRU_PANEL_NAME, lpStateInterface, GetName());
        mRoadPanel.Construct(KAC_ROAD_RULE_PANEL_NAME, lpStateInterface, GetName());
        mRivalPanel.Construct(KAC_RIVAL_PANEL_NAME, lpStateInterface, GetName());

        // The generic panel carries no state-identifier table (`li r6, 0` @0x82425F60);
        // its two text fields are parented on the generic panel's own component name
        // (`addi r6, r31, 0x4FDC` == mGenericPanel.macName).
        mGenericPanel.Construct(KAC_GENERIC_PANEL_NAME, lpStateInterface, 0, GetName());
        mGenericPanelText1.Construct(KAC_GENERIC_PANEL_TEXT_1_NAME, lpStateInterface,
                                     mGenericPanel.GetName());
        mGenericPanelText2.Construct(KAC_GENERIC_PANEL_TEXT_2_NAME, lpStateInterface,
                                     mGenericPanel.GetName());
    }

    // @ 0x82425EC8
    void CrashNavPanel::AppendExpectedAptComponents(GuiFlow leFlow, GuiCache* lpGuiCache)
    {
        CGS_ASSERT_AT(lpGuiCache != 0,
            "lpGuiCache", CGS_ARTIST_FILE, 250 /* ARTIST 0x82425EF0 */);   // cpp:250

        mFilterToggles.AppendExpectedAptComponent(leFlow, lpGuiCache, true);   // `li r6, 1`
        mEventPanel.AppendExpectedAptComponents(leFlow, lpGuiCache);
        mDrivethruPanel.AppendExpectedAptComponents(leFlow, lpGuiCache);
        mRoadPanel.AppendExpectedAptComponents(leFlow, lpGuiCache);
        mRivalPanel.AppendExpectedAptComponents(leFlow, lpGuiCache);
    }

    // @ 0x82440378 -- the one-shot component set-up, run once the GuiCache has arrived.
    void CrashNavPanel::SetupComponent()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 270 /* ARTIST 0x824403B0 */);                                  // cpp:270
        CGS_ASSERT_AT(mePrepareStage == E_PREPARESTAGE_CONSTRUCTED,
                   "mePrepareStage == E_PREPARESTAGE_CONSTRUCTED", CGS_ARTIST_FILE, 271 /* ARTIST 0x824403D8 */);                 // cpp:271

        // Row 0: the four top-level filters. Row 2: the empty in-event row, disabled
        // straight away (it is only switched on further down, in the in-event branch).
        mFilterToggles.SetupToggle(KI_TOGGLE_TOP_LEVEL, E_PANEL_SELECTABLE_COUNT, true,
                                   KAPC_OPTION_HEADINGS[0], KAPC_TOP_LEVEL_OPTION_LABELS, 0);
        RestoreSettings();
        mFilterToggles.SetupToggle(KI_TOGGLE_IN_EVENT, 0, true, 0, 0, 0);

        MenuToggle* lpInEventRow = mFilterToggles.GetSelectable(KI_TOGGLE_IN_EVENT);
        lpInEventRow->SetActive(false);          // vtable slot 0
        lpInEventRow->SetHighlightable(false);   // vtable slot 1
        lpInEventRow->SetSelectable(false);      // vtable slot 2

        if (mpGuiCache->IsOnlineStartInProgress())   // lbz mpGuiCache+0x4B4C
        {
            // Online: the offline-only filters (events, drive-thrus) are struck out.
            Selectable* lpOption = mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                                   ->mItemText.GetSelectable(E_PANEL_EVENT);
            lpOption->SetActive(false);
            lpOption->SetSelectable(false);

            lpOption = mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                           ->mItemText.GetSelectable(E_PANEL_DRIVETHRU);
            lpOption->SetActive(false);
            lpOption->SetSelectable(false);
        }
        else
        {
            // Offline: the rivals filter is struck out.
            Selectable* lpOption = mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                                   ->mItemText.GetSelectable(E_PANEL_RIVALS);
            lpOption->SetActive(false);
            lpOption->SetSelectable(false);

            const s32 leGameModeType = mpGuiCache->GetGameMode();   // +0x9E58
            const bool lbOutOfEvent  = (leGameModeType == KI_GAME_MODE_TYPE_NONE)
                                    || (leGameModeType == KI_GAME_MODE_TYPE_FREEBURN);
            if (!lbOutOfEvent)
            {
                // IN AN EVENT. The panel collapses to the single in-event row: both real
                // filter rows are populated, locked to one entry, then deactivated, and row
                // 2 becomes the highlighted one.
                mFilterToggles.SetupToggle(KI_TOGGLE_SECOND_LEVEL, 6, true,
                                           KAPC_OPTION_HEADINGS[1],
                                           EventPanel::KAPC_EVENT_FILTER_OPTIONS, 0);

                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                    ->mItemText.GetSelectable(E_PANEL_ROADSIGN)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                    ->mItemText.GetSelectable(E_PANEL_DRIVETHRU)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)
                    ->mItemText.GetSelectable(E_PANEL_EVENT)->SetSelectable(true);
                mFilterToggles.HighlightItem(KI_TOGGLE_TOP_LEVEL, E_PANEL_EVENT);

                // Row 1: everything but option 5 (E_EVENT_TYPE_ALL) is struck out.
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_RACE)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_ROAD_RAGE)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_SURVIVOR)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_STUNT_ATTACK)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_BURNING_ROUTE)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)
                    ->mItemText.GetSelectable(EventPanel::E_EVENT_TYPE_ALL)->SetSelectable(true);
                mFilterToggles.HighlightItem(KI_TOGGLE_SECOND_LEVEL, EventPanel::E_EVENT_TYPE_ALL);

                lpInEventRow->SetActive(true);
                lpInEventRow->SetHighlightable(true);
                lpInEventRow->SetSelectable(true);
                lpInEventRow->SetHighlighted(true);

                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)->SetSelectable(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)->SetHighlighted(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)->SetActive(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->SetSelectable(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->SetHighlighted(false);
                mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->SetActive(false);

                mePanelType = E_PANEL_EVENT;   // stw 0 -> +0x90
            }
        }

        AddOutputAptViewState(macAnimationVarName,
                              mpacAnimationStrings[E_ANIMSTATE_TRANS_IN], false);
        ChangeVisiblePanelState(mePanelType, RivalMapPanel::E_RIVAL_TYPE_COUNT);
        mePrepareStage = E_PREPARESTAGE_DONE;   // stw 1 -> +0x8C
    }

    // @ 0x82440258 -- re-apply the saved triple over a freshly-built top-level row.
    void CrashNavPanel::RestoreSettings()
    {
        CGS_ASSERT_AT(mpGuiCache != 0,
            "mpGuiCache", CGS_ARTIST_FILE, 190 /* ARTIST 0x8244027C */);   // cpp:190

        // The live road rule decides which of the two score types the panel comes back on:
        // rules 1/2 map to score type 0, rules 3/4 to score type 1. Any other value leaves
        // meSavedRRScoreType untouched (the console falls straight through).
        const s32 leActiveRoadRule = mpGuiCache->GetActiveRoadRule();   // +0xAC3C
        if (leActiveRoadRule == 1 || leActiveRoadRule == 2)
        {
            meSavedRRScoreType = static_cast<BrnStreetData::ScoreType>(0);
        }
        else if (leActiveRoadRule == 3 || leActiveRoadRule == 4)
        {
            meSavedRRScoreType = static_cast<BrnStreetData::ScoreType>(1);
        }

        // The console reads meSavedEventMode BEFORE it overwrites mePanelType; kept.
        const EventPanel::EEventType leSavedEventMode = meSavedEventMode;
        mePanelType = meSavedPanelType;

        mEventPanel.SetCurrentGameMode(leSavedEventMode);
        mRoadPanel.SetCurrentRule(static_cast<s32>(meSavedRRScoreType));

        if (mpGuiCache->IsOnlineStartInProgress() && mePanelType == E_PANEL_EVENT)
        {
            mePanelType = K_DEFAULT_PANELTYPE_ONLINE;
        }

        // Re-highlight the top-level option for the restored panel; dirty the row when the
        // highlight actually moved (`*(row + 0xC) |= 0x10` == Selectable::SetDirty).
        const PanelType leSelected = mePanelType;
        MenuToggle* const lpTopRow = static_cast<MenuToggle*>(mFilterToggles.SelectableGroup::GetSelectable(KI_TOGGLE_TOP_LEVEL));
        if (lpTopRow->mItemText.HighlightIndex(leSelected))
        {
            lpTopRow->SetDirty();
        }

        RefreshSecondLevelFilter(meSavedEventMode,
                                 static_cast<s32>(meSavedRRScoreType), true);
    }

    // @ 0x82418708
    void CrashNavPanel::StoreSettings(bool lbResetToDefaults)
    {
        if (lbResetToDefaults)
        {
            // MEASURED: with the flag TRUE nothing is captured -- the defaults are written
            // straight in (@0x82418724..0x82418734). CrashNavMap::Construct passes true.
            meSavedPanelType   = K_DEFAULT_PANELTYPE;
            meSavedEventMode   = K_DEFAULT_EVENTMODE;
            meSavedRRScoreType = K_DEFAULT_RR_SCORETYPE;
        }
        else if (mePrepareStage == E_PREPARESTAGE_DONE)
        {
            meSavedPanelType = mePanelType;

            switch (meSavedPanelType)
            {
            case E_PANEL_EVENT:
                meSavedEventMode = mEventPanel.meCurrentGameMode;   // +0x2EA8 + 0x8AC
                break;

            case E_PANEL_DRIVETHRU:
                // Neither panel carries a second-level selection worth saving.
                break;

            case E_PANEL_RIVALS:
                break;

            case E_PANEL_ROADSIGN:
                meSavedRRScoreType =
                    static_cast<BrnStreetData::ScoreType>(GetPanelActiveRoadRuleType());
                break;

            default:
                // Console: StrStream << "Unhandled panel type " << meSavedPanelType << ".\n"
                // (BrnCrashNavPanel.cpp:173).
                CGS_FAIL_STREAM_AT("Unhandled panel type " << meSavedPanelType << ".\n", CGS_ARTIST_FILE, 173);
                break;
            }
        }
    }

    // @ 0x82418810 -- six instructions: a tail call through the toggle group's component
    // vtable slot 5 (SelectableGroup::Update).
    void CrashNavPanel::Update()
    {
        mFilterToggles.Update();
    }

    // @ 0x8243A548
    void CrashNavPanel::ChangeVisiblePanelState(PanelType leNextPanel,
                                                RivalMapPanel::ERivalType leRivalType)
    {
        // ---- transition the currently-visible panel OUT (skipped when it is already the
        //      requested one) ----------------------------------------------------------
        const PanelType leVisible = meVisiblePanel;
        if (leVisible != leNextPanel)
        {
            switch (leVisible)
            {
            case E_PANEL_EVENT:      mEventPanel.TransitionOut();     break;
            case E_PANEL_DRIVETHRU:
                // The console INLINES DriveThruMapPanel::TransitionOut here: the icon's
                // "transOut" state push plus `mbActive = false` (@0x8243A5C4 / +0x3A78).
                mDrivethruPanel.TransitionOut();
                break;
            case E_PANEL_ROADSIGN:   mRoadPanel.TransitionOut();      break;
            case E_PANEL_RIVALS:     mRivalPanel.TransitionOut();     break;
            case E_PANEL_GENERIC:    mGenericPanel.SetState("transOut"); break;
            case E_PANEL_COUNT:      break;   // nothing was showing yet
            default:
                CGS_FAIL_STREAM_AT("Unhandled next panel type " << leNextPanel << ".\n",
                                   CGS_ARTIST_FILE, 430);   // ARTIST 0x8243A670
                break;
            }
        }

        // ---- transition the requested panel IN --------------------------------------
        // The early-out fires only when the panel is ALREADY visible and the caller asked
        // for no rival transition.
        if (meVisiblePanel == leNextPanel && leRivalType == RivalMapPanel::E_RIVAL_TYPE_COUNT)
        {
            meVisiblePanel = leNextPanel;
            return;
        }

        switch (leNextPanel)
        {
        case E_PANEL_EVENT:
            mEventPanel.TransitionIn();
            meVisiblePanel = leNextPanel;
            break;

        case E_PANEL_DRIVETHRU:
            // Inlined DriveThruMapPanel::TransitionIn ("transIn" + mbActive = true).
            mDrivethruPanel.TransitionIn();
            meVisiblePanel = leNextPanel;
            break;

        case E_PANEL_ROADSIGN:
            mRoadPanel.TransitionIn();
            meVisiblePanel = leNextPanel;
            break;

        case E_PANEL_RIVALS:
            if (leRivalType != RivalMapPanel::E_RIVAL_TYPE_COUNT)
            {
                mRivalPanel.TransitionIn(leRivalType);
                meVisiblePanel = leNextPanel;
                break;
            }
            // "No rival type given" -- re-show the OFFLINE RIVAL panel, unless it is
            // already up as that type. The console inlines this arm as three direct stores
            // into the rival panel (see the friend note in BrnRivalMapPanel.h):
            //   lbz  rival+0x7A1  (mbActive)   /  lwz rival+0x5D8 (meCurrentRivalType)
            //   sub_824E2B90(rival, "transInRival") ; stw 1 ; stb 1
            if (mRivalPanel.mbActive &&
                mRivalPanel.meCurrentRivalType == RivalMapPanel::E_RIVAL_TYPE_OFFLINE_RIVAL)
            {
                meVisiblePanel = leNextPanel;
                break;
            }
            mRivalPanel.SetState("transInRival");
            mRivalPanel.meCurrentRivalType = RivalMapPanel::E_RIVAL_TYPE_OFFLINE_RIVAL;
            mRivalPanel.mbActive           = true;
            meVisiblePanel                 = leNextPanel;
            break;

        case E_PANEL_GENERIC:
            mGenericPanel.SetState("transIn");
            meVisiblePanel = leNextPanel;
            break;

        default:
            // The console still commits the store on this arm.
            CGS_FAIL_STREAM_AT("Unhandled next panel type " << leNextPanel << ".\n",
                               CGS_ARTIST_FILE, 481);   // ARTIST 0x8243A7FC
            meVisiblePanel = leNextPanel;
            break;
        }
    }

    // @ 0x8243A820
    void CrashNavPanel::ShowBlank()
    {
        ChangeVisiblePanelState(E_PANEL_GENERIC, RivalMapPanel::E_RIVAL_TYPE_COUNT);

        mGenericPanelText1.ClearText();       // stb 0 -> +0x5110 (TextField::macText[0])
        mGenericPanelText2.ClearText();       // stb 0 -> +0x5238
    }

    // @ 0x8243A878
    void CrashNavPanel::SetEventPanelData(u32 luEventId, const ChallengedEventScore* lpScores,
                                          bool lbShowPanel)
    {
        CGS_ASSERT_AT(mePanelType == E_PANEL_EVENT,
            "E_PANEL_EVENT == mePanelType", CGS_ARTIST_FILE, 637 /* ARTIST 0x8243A8A8 */);   // cpp:637


        ChangeVisiblePanelState(E_PANEL_EVENT, RivalMapPanel::E_RIVAL_TYPE_COUNT);
        mEventPanel.SetEventData(luEventId, lpScores, mpGuiCache, lbShowPanel);
    }

    // @ 0x8243A8F0
    void CrashNavPanel::SetDrivethruPanelData(CgsID lDriveThruId)
    {
        CGS_ASSERT_AT(E_PANEL_DRIVETHRU == mePanelType || E_PANEL_EVENT == mePanelType,
                      "(E_PANEL_DRIVETHRU == mePanelType) || (E_PANEL_EVENT == mePanelType)",
                      CGS_ARTIST_FILE, 657);

        ChangeVisiblePanelState(E_PANEL_DRIVETHRU, RivalMapPanel::E_RIVAL_TYPE_COUNT);
        mDrivethruPanel.SetDriveThruData(lDriveThruId);
    }

    // @ 0x8243A978
    void CrashNavPanel::SetRoadPanelData(const char* lpacRoadName, RoadPanelData& lrData)
    {
        CGS_ASSERT_AT(mePanelType == E_PANEL_ROADSIGN, "E_PANEL_ROADSIGN == mePanelType", CGS_ARTIST_FILE, 678); // cpp:678
        CGS_ASSERT_AT(lpacRoadName != 0, "NULL != lpRoadName", CGS_ARTIST_FILE, 679);                            // cpp:679

        // The console INLINES RoadPanel::SetRoadPanelData (DWARF BrnRoadPanel.cpp:203) here:
        //   RoadSignIcon::FindRoadFromName(mRoadPanel.mRoadSign, lpacRoadName)
        //   IconComponent::SetState(mRoadPanel.mRoadSign, <that road>, 0)
        //   memcpy(mRoadPanel.mRoadPanelData, lrData, 0x144)
        //   RoadPanel::UpdateVisibleScores(mRoadPanel)
        // -- all four on the embedded panel, so the reconstruction calls the method the
        // DWARF says owns them rather than reaching into RoadPanel's privates.
        mRoadPanel.SetRoadPanelData(lpacRoadName, lrData);

        ChangeVisiblePanelState(E_PANEL_ROADSIGN, RivalMapPanel::E_RIVAL_TYPE_COUNT);
    }

    // @ 0x8243AA38
    bool CrashNavPanel::ToggleRoadPanelScores()
    {
        // DWARF locals lbScoresSwitched / lbIsCursorScrollingOnRoadRules / lbIsPlayerSelectedOnRoadRules.
        // ARTIST 0x8243AA4C..: the gate is on meVisiblePanel (+0x94), with mePanelType (+0x90)
        // only qualifying the two "panel is up but showing something else" cases.
        bool lbScoresSwitched = false;
        // DWARF declares lbIsPlayerSelectedOnRoadRules (:699) before lbIsCursorScrollingOnRoadRules (:700);
        // ARTIST tests the RIVALS pairing first, so the first-declared local holds it.
        bool lbIsPlayerSelectedOnRoadRules =
            (meVisiblePanel == E_PANEL_RIVALS)  && (mePanelType == E_PANEL_ROADSIGN);
        bool lbIsCursorScrollingOnRoadRules =
            (meVisiblePanel == E_PANEL_GENERIC) && (mePanelType == E_PANEL_ROADSIGN);

        if (meVisiblePanel == E_PANEL_ROADSIGN || lbIsPlayerSelectedOnRoadRules || lbIsCursorScrollingOnRoadRules)
        {
            mRoadPanel.SwitchScoreMode();
            lbScoresSwitched = true;
        }
        return lbScoresSwitched;
    }

    // @ 0x8243AAC8 -- the no-argument overload: show the LOCAL player's own rival row.
    void CrashNavPanel::SetRivalPanelData()
    {
        if (!mpGuiCache->IsOnlineStartInProgress())
        {
            ChangeVisiblePanelState(E_PANEL_RIVALS, RivalMapPanel::E_RIVAL_TYPE_OFFLINE_PLAYER);
            mRivalPanel.SetPlayerData(mpGuiCache);
            return;
        }

        ChangeVisiblePanelState(E_PANEL_RIVALS, RivalMapPanel::E_RIVAL_TYPE_ONLINE_RIVAL);

        // The console localises the cached player name and wraps it in a stack PlayerName
        // before handing it to the panel (@0x8243AB14..0x8243AB4C).
        const char* const lpacPlayerNameKey = mpGuiCache->GetPlayerName();
        // X360: `lwz r3, 0x88(this)` (mpStateInterface) -> StateInterface::GetLanguageManager
        // -> LanguageManager::FindString (@0x8243AB20..0x8243AB2C), NOT the GuiComponent
        // convenience wrapper (which has no body anywhere in the tree).
        const char* const lpacLocalisedName = reinterpret_cast<const char*>(
            mpStateInterface->GetLanguageManager()->FindString(lpacPlayerNameKey));

        CgsNetwork::PlayerName lPlayerName;
        lPlayerName.Construct(lpacLocalisedName);

        mRivalPanel.SetRivalData(&lPlayerName, mpGuiCache->GetLocalPlayerCarId(), mpGuiCache);
    }

    // @ 0x8243AB68 (unnamed sub_8243AB68 in the export; identified by its assert literal at
    // BrnCrashNavPanel.cpp:760, the DWARF's own line for this overload).
    void CrashNavPanel::SetRivalPanelData(CgsID lRivalId)
    {
        CGS_ASSERT_AT(mePanelType == E_PANEL_RIVALS, "E_PANEL_RIVALS == mePanelType", CGS_ARTIST_FILE, 760);

        // A null id is a no-op (the console skips the whole tail on `cmpldi r4, 0`).
        if (lRivalId != 0)
        {
            ChangeVisiblePanelState(E_PANEL_RIVALS, RivalMapPanel::E_RIVAL_TYPE_OFFLINE_RIVAL);
            mRivalPanel.SetRivalData(lRivalId);
        }
    }

    // @ 0x8243ABF0 (unnamed sub_8243ABF0; assert at BrnCrashNavPanel.cpp:787).
    void CrashNavPanel::SetRivalPanelData(const CgsNetwork::PlayerName* lpName, CgsID lRivalId)
    {
        CGS_ASSERT_AT(mePanelType == E_PANEL_RIVALS, "E_PANEL_RIVALS == mePanelType", CGS_ARTIST_FILE, 787);

        ChangeVisiblePanelState(E_PANEL_RIVALS, RivalMapPanel::E_RIVAL_TYPE_ONLINE_RIVAL);
        mRivalPanel.SetRivalData(lpName, lRivalId, mpGuiCache);
    }

    // @ 0x82441F58 -- the panel's GUI-event sink.
    bool CrashNavPanel::RecEvent(const CgsModule::Event* lpEvent, s32 liEventId, s32 liEventSize)
    {
        // liEventSize is X360-real (the call site loads it, `lwz r6, var_DC(r1)`
        // @0x824DDA9C) but this build's body never reads it.
        (void)liEventSize;

        if (liEventId > 64)
        {
            if (liEventId == 436)   // GuiEventStatsResponse
            {
                mRivalPanel.StorePlayerInfo(lpEvent);
                return false;
            }
            if (liEventId != 438)   // GuiEventRankProgressResponse
            {
                return false;
            }

            const GuiEventRankProgressResponse* const lpRanks =
                reinterpret_cast<const GuiEventRankProgressResponse*>(lpEvent);

            s32 liPlayerRank;
            if (lpRanks->GetCurrentRankRaw() == KI_PLAYER_HAS_FINISHED_LAST_RANK)
            {
                // The player has dropped out of the last rank: fall back to the progression
                // table's own length (the console reads `*(progressionData + 20) - 1`).
                GuiCache* const lpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
                CGS_ASSERT_AT(lpGuiCache != 0, "lpGuiCache", CGS_ARTIST_FILE, 563);                                    // cpp:563
                CGS_ASSERT_AT(lpGuiCache->GetWorldDataController() != 0,
                           "lpGuiCache->GetWorldDataController()", CGS_ARTIST_FILE, 564);                           // cpp:564
                CGS_ASSERT_AT(lpGuiCache->GetWorldDataController()->GetProgressionData() != 0,
                           "lpGuiCache->GetWorldDataController()->GetProgressionData()", CGS_ARTIST_FILE, 565);     // cpp:565

                liPlayerRank = static_cast<s32>(
                    lpGuiCache->GetWorldDataController()->GetProgressionData()
                        ->GetProgressionRankCount()) - 1;
            }
            else
            {
                liPlayerRank = lpRanks->GetPlayerRank();
            }

            mEventPanel.SetPlayerRank(liPlayerRank);
            mEventPanel.SetModeRanks(lpRanks->GetRaceRank(), lpRanks->GetRoadRageRank(),
                                     lpRanks->GetStuntAttackRank(), lpRanks->GetMarkedManRank());
            // The console inlines SetModeRankWins as four stores to +0x8C8..+0x8D4.
            mEventPanel.SetModeRankWins(lpRanks->GetRaceRankWins(), lpRanks->GetRoadRageRankWins(),
                                        lpRanks->GetStuntAttackRankWins(),
                                        lpRanks->GetMarkedManRankWins());
            return false;
        }

        if (liEventId != 64)   // 64 == the GuiCache bind
        {
            if (liEventId == 6)    // GuiEventControllerInputPressed
            {
                return HandleControllerInput(
                    reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent));
            }
            if (liEventId == 21)   // GuiEventAptTrigger
            {
                HandleAptEvents(
                    reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent));
                return false;
            }
            return false;
        }

        // ---- event 64: the GuiCache pointer arrives in the record's leading field ------
        if (mpGuiCache != 0)
        {
            return false;   // already bound; the console drops the repeat
        }
        mpGuiCache = *reinterpret_cast<GuiCache* const*>(lpEvent);
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 532);   // cpp:532

        // The wrapper's template parameter is the output channel, not the wire
        // event id. The assembly itself fixes id437 and payload size1. Its reply
        // travels through the existing game event80/action181 -> GUI438 path.
        RankProgressRequestPayload437 lRankRequest = {};
        mpStateInterface->OutputGuiEvent(lRankRequest);
        return false;
    }

    // @ 0x82418828
    void CrashNavPanel::HandleAptEvents(const CgsGui::GuiEventAptTriggerPayload* lpAptEvent)
    {
        CGS_ASSERT_AT(lpAptEvent != 0,
            "lpAptEvent", CGS_ARTIST_FILE, 807 /* ARTIST 0x82418854 */);   // cpp:807

        if (lpAptEvent->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
        {
            // `strstr(trigger->mpacComponentName, this + 0xBC)`; this+0xBC is
            // mFilterToggles' GuiComponent::macName (group +0x18 + 0x04).
            if (std::strstr(lpAptEvent->mpacComponentName, mFilterToggles.GetName()) != 0)
            {
                // `*(this + 0xAC) |= 0x10` -- the group head IS a Selectable, and +0xAC is
                // mFilterToggles' Selectable::mxFlags: an inlined SetDirty().
                mFilterToggles.SetDirty();
            }
        }
    }

    // @ 0x824408E0
    bool CrashNavPanel::HandleControllerInput(
        const CgsGui::GuiEventControllerInputPressed* lpControllerEvent)
    {
        CGS_ASSERT_AT(lpControllerEvent != 0, "lpControllerEvent", CGS_ARTIST_FILE, 849);   // cpp:849

        if (mePrepareStage != E_PREPARESTAGE_DONE)
        {
            return false;
        }

        // The record on the state's input queue is HEADER-STRIPPED: {miPadId, miButtonId} at
        // +0 / +4 (X360 `lwz r11, 4(r4)` here @0x824408E0, the same word CrashNavMapMain::
        // HandleCrashNavInputPressed reads). CgsGui::GuiEventControllerInputPressed as modelled
        // in the tree carries the 12-byte GuiEvent<6> wrapper in front, so `->miButtonId` read
        // 12 bytes too far (the word after the payload -- 199 on every press, 2026-09-10) and
        // no D-pad press ever reached the filter toggles. Read the payload word by offset, as
        // BrnCarSelectLivery_Input / BrnCarSelectUnlock / BrnBootProfile already do.
        bool lbFilterChanged = false;   // DWARF cpp:856 (ARTIST li r30,0 at 0x8244093C)
        const EGameInputActions leButtonId =
            static_cast<EGameInputActions>(reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(lpControllerEvent) + 4)[0]);

        // ARTIST lays the four arms out in this order (jump table 0x82440964) and keeps one copy of the filter
        // handling per horizontal arm: the LEFT arm's liCurrentlySelectedFilter is DWARF cpp:884 (assert line 894,
        // 0x82440A28), the RIGHT arm's cpp:910 (assert line 920, 0x82440A84).
        switch (leButtonId)
        {
        case E_GAMEINPUTACTIONS_GUI_DPAD_UP:      // 37 -- group vtable slot 11
            if (mFilterToggles.HighlightPrevious(false))
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:    // 38 -- group vtable slot 10
            if (mFilterToggles.HighlightNext(false))
            {
                TriggerSound(leButtonId);
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_LEFT:    // 39 -- group vtable slot 14
            if (mFilterToggles.HighlightPreviousItem())
            {
                const s32 liCurrentlySelectedFilter = mFilterToggles.GetHighlightedIndex();
                if (liCurrentlySelectedFilter == KI_FILTER_LEVEL_FIRST)
                {
                    RefreshSecondLevelFilter(meSavedEventMode,
                                             static_cast<s32>(meSavedRRScoreType), false);
                }
                else
                {
                    CGS_ASSERT_AT(liCurrentlySelectedFilter == KI_FILTER_LEVEL_SECOND,
                               "E_FILTER_LEVEL_SECOND == liCurrentlySelectedFilter", CGS_ARTIST_FILE, 894);
                    UpdateDataPanel();
                }
                TriggerSound(leButtonId);
                lbFilterChanged = true;
            }
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT:   // 40 -- group vtable slot 13
            if (mFilterToggles.HighlightNextItem())
            {
                const s32 liCurrentlySelectedFilter = mFilterToggles.GetHighlightedIndex();
                if (liCurrentlySelectedFilter == KI_FILTER_LEVEL_FIRST)
                {
                    RefreshSecondLevelFilter(meSavedEventMode,
                                             static_cast<s32>(meSavedRRScoreType), false);
                }
                else
                {
                    CGS_ASSERT_AT(liCurrentlySelectedFilter == KI_FILTER_LEVEL_SECOND,
                               "E_FILTER_LEVEL_SECOND == liCurrentlySelectedFilter", CGS_ARTIST_FILE, 920);
                    UpdateDataPanel();
                }
                TriggerSound(leButtonId);
                lbFilterChanged = true;
            }
            break;

        default:
            break;
        }

        return lbFilterChanged;
    }

    // @ 0x8243AC60
    void CrashNavPanel::RefreshSecondLevelFilter(EventPanel::EEventType leEventMode,
                                                 s32 leRRScoreType, bool lbForceRefresh)
    {
        // DWARF BrnCrashNavPanel.cpp:966 lists liCurrentlySelectedItem only. The body runs only out of an
        // event (IsInFreeburn: no game mode, or the online free-burn lobby) or while an online start is in
        // progress; ARTIST tests the online-start byte first (0x8243AC7C, +0x4B4C).
        if (!(mpGuiCache->IsOnlineStartInProgress() || mpGuiCache->IsInFreeburn()))
        {
            return;
        }

        // The second-level row is highlightable again whatever happens next.
        mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->SetHighlightable(true);

        s32 liCurrentlySelectedItem =
            mFilterToggles.GetSelectable(KI_TOGGLE_TOP_LEVEL)->mItemText.miHighlightedIndex;

        if (liCurrentlySelectedItem == mePanelType && !lbForceRefresh)
        {
            return;
        }

        ChangeVisiblePanelState(static_cast<PanelType>(liCurrentlySelectedItem), RivalMapPanel::E_RIVAL_TYPE_COUNT);

        switch (liCurrentlySelectedItem)
        {
        case E_PANEL_EVENT:
            mFilterToggles.SetupToggle(KI_TOGGLE_SECOND_LEVEL, 6, true, KAPC_OPTION_HEADINGS[1],
                                       EventPanel::KAPC_EVENT_FILTER_OPTIONS, 0);
            mFilterToggles.HighlightItem(KI_TOGGLE_SECOND_LEVEL, leEventMode);
            break;

        case E_PANEL_DRIVETHRU:
            mFilterToggles.SetupToggle(KI_TOGGLE_SECOND_LEVEL, 1, true, KAPC_OPTION_HEADINGS[1],
                                       DriveThruMapPanel::KAPC_DRIVETHRU_FILTER_OPTIONS, 0);
            // The single drive-thru option is not a real choice, so the row is locked.
            mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->SetHighlightable(false);
            break;

        case E_PANEL_ROADSIGN:
            mFilterToggles.SetupToggle(KI_TOGGLE_SECOND_LEVEL, 2, true, KAPC_OPTION_HEADINGS[1],
                                       RoadPanel::KAPC_RR_FILTER_OPTIONS, 0);
            mFilterToggles.HighlightItem(KI_TOGGLE_SECOND_LEVEL, leRRScoreType);
            break;

        case E_PANEL_RIVALS:
            mFilterToggles.SetupToggle(KI_TOGGLE_SECOND_LEVEL, 0, true, 0, 0, 0);
            break;

        default:
            // Console: "No filters set up for panel view of type" << type << "\n" (cpp:1030).
            // NOTE the console still runs the common tail on this arm.
            CGS_FAIL_STREAM_AT("No filters set up for panel view of type" << liCurrentlySelectedItem << "\n", CGS_ARTIST_FILE, 1030);
            break;
        }

        mePanelType = static_cast<PanelType>(liCurrentlySelectedItem);
        UpdateDataPanel();
    }

    // @ 0x8242D410
    void CrashNavPanel::UpdateDataPanel()
    {
        const s32 liSelectedOption =
            mFilterToggles.GetSelectable(KI_TOGGLE_SECOND_LEVEL)->mItemText.miHighlightedIndex;

        switch (mePanelType)
        {
        // The arms sit in ARTIST's layout order (jump table 0x8242D458: ROADSIGN at 0x8242D468, EVENT at 0x8242D478,
        // the default's streamed fail at 0x8242D488; DRIVETHRU and RIVALS both reach the exit 0x8242D524).
        case E_PANEL_ROADSIGN:
            mRoadPanel.SetCurrentRule(liSelectedOption);
            break;

        case E_PANEL_EVENT:
            mEventPanel.SetCurrentGameMode(static_cast<EventPanel::EEventType>(liSelectedOption));
            break;

        case E_PANEL_DRIVETHRU:
        case E_PANEL_RIVALS:
            // No second-level data on either panel.
            break;

        default:
            // Console: "No filters set up for panel of type " << mePanelType << "\n" (cpp:1086).
            CGS_FAIL_STREAM_AT("No filters set up for panel of type " << mePanelType << "\n", CGS_ARTIST_FILE, 1086);
            break;
        }
    }

    // @ 0x8243AF30
    void CrashNavPanel::TriggerSound(s32 leAction)
    {
        // The audio labels (X360 rodata @0x8243AF7C / @0x8243AF94) are literals at the site, and the GuiAudioTriggerEvent
        // action id is 7 (`li r4, 7` @0x8243AFB4), as in CrashNavOptions::TriggerSound.
        GuiAudioTriggerEvent lAudioTrigger;
        const char* lpcLabel = 0;

        switch (leAction)
        {
        case E_GAMEINPUTACTIONS_GUI_DPAD_UP:      // 37
        case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:    // 38
        case E_GAMEINPUTACTIONS_GUI_UP:           // 41
        case E_GAMEINPUTACTIONS_GUI_DOWN:         // 42
            lpcLabel = "MenuToggleDefault";
            break;

        case E_GAMEINPUTACTIONS_GUI_DPAD_LEFT:    // 39
        case E_GAMEINPUTACTIONS_GUI_DPAD_RIGHT:   // 40
        case E_GAMEINPUTACTIONS_GUI_LEFT:         // 43
        case E_GAMEINPUTACTIONS_GUI_RIGHT:        // 44
            lpcLabel = "MenuItemToggleDefault";
            break;

        default:
            CGS_FAIL_AT("lpcLabel", CGS_ARTIST_FILE, 1136);   // cpp:1136
            break;
        }

        // The console builds the 100-byte GuiAudioTriggerEvent on its stack and queues it as
        // X360 id 457 onto `mpStateInterface + 12` (@0x8243AFC8..0x8243AFF4). The committed
        // OutputGuiEvent<GuiAudioTriggerEvent> instantiation (@0x82436890) IS that path.
        // FLAG: the committed record is `CgsGui::GuiEvent<201>` -- the DWARF id -- while the
        // X360 wire id is 457; that DWARF-vs-X360 id delta is the tree-wide convention (see
        // the "GuiEvent<450>; X360 id 455" note in BrnGuiEventTypeDefs.h), not a defect here.
        lAudioTrigger.Construct(7, "", lpcLabel, "");
        mpStateInterface->OutputGuiEvent(lAudioTrigger);
    }

    // @ 0x824188B0
    bool CrashNavPanel::IsRoadRuleFriendSelected() const
    {
        if (GetRoadPanelScoreMode() != RoadPanel::KI_ROAD_PANEL_MODE_ONLINE)
        {
            return false;
        }

        // Inlined strcmp against "-" (@0x824188EC..0x82418918): the placeholder row.
        return std::strcmp(mRoadPanel.GetSelectedFriendName(), "-") != 0;
    }

    // @ 0x82418938 -- the console INLINES RoadPanel::GetSelectedFriendName here, assert
    // included (the assert's file/line are BrnRoadPanel.h:231, which is what proves the
    // inline). Expressed as the call the DWARF says it is.
    const char* CrashNavPanel::GetRoadRuleFriendSelectedName() const
    {
        return mRoadPanel.GetSelectedFriendName();
    }

    // @ 0x824BAE58
    BrnProgression::RaceEventData::EModeType CrashNavPanel::GetPanelActiveGameModeType()
    {
        CGS_ASSERT_STREAM_AT(mePanelType == E_PANEL_EVENT,
                   "Cannot get active game mode type if not showing events",
                   CGS_ARTIST_BRNCRASHNAVPANEL_H_REL_FILE, 332);   // @0x824BAE58 (beq on +0x90==0)

        return mEventPanel.GetCurrentProgressionGameMode();
    }

    // @ 0x824185C8
    s32 CrashNavPanel::GetPanelActiveRoadRuleType() const
    {
        CGS_ASSERT_STREAM_AT(mePanelType == E_PANEL_ROADSIGN, "Cannot get active road rules type if not showing road rules", CGS_ARTIST_BRNCRASHNAVPANEL_FILE, 349);
   // @0x824185C8 (beq on +0x90==2)

        // Inlined RoadPanel::GetCurrentRule() -- a bare `lwz` at mRoadPanel +0xD9C.
        return mRoadPanel.GetCurrentRule();
    }

    // @ 0x82418668
    s32 CrashNavPanel::GetRoadPanelScoreMode() const
    {
        CGS_ASSERT_STREAM_AT(mePanelType == E_PANEL_ROADSIGN, "Cannot get active road rules scoring mode if not showing road rules", CGS_ARTIST_BRNCRASHNAVPANEL_FILE, 366);
   // @0x82418668 (beq on +0x90==2)

        // Inlined RoadPanel::GetScoringMode() -- a bare `lwz` at mRoadPanel +0xDA0.
        return mRoadPanel.GetScoringMode();
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_BRNCRASHNAVPANEL_FILE
