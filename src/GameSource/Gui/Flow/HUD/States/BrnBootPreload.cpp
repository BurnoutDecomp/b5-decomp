#include "GameSource/Gui/Flow/HUD/States/BrnBootPreload.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::VariableEventQueue (the in-queue)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/BrnGuiCache.h"                                   // GuiCache::EnsureResourcesAreLoaded (the stage gates)
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier / E_GUI_RESOURCEID_APT_MAIN
#define CGS_ARTIST_BRNBOOTPRELOAD_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnBootPreload.cpp"
// BrnGui::BootPreload -- reconstructed from BURNOUT_X360_ARTIST.XEX
//   (OnEnter @0x82473A10, OnLeave @0x82473A60, Update @0x82477F28,
//    GetResourcesToLoad @0x82508070 -- inline in the header).
//
// BF_PRELOAD is the FIRST HUD-flow state: it waits for the GUI cache's preload
// resource set, plays the AS FRAMEWORK movie "main" at display level 0 (the movie
// whose frame-0 DoAction runs `new AptCommunicator` + the Object.registerClass
// bootstrap -- the asm string xref @0x82478110 pins the name), raises the loading
// screen, and signals phase-complete: command 70 on the GUI-out channel (40) --
// the game main flow's generic "GUI phase done" -- plus the preload-done command
// 72 on channels 42 and 40.
namespace BrnGui
{
    namespace
    {
        const s32 KI_EVENT_GUI_CACHE = 64;   // the per-frame cache event (GuiCache* payload)
    }

    // The one event this state observes (X360 .rdata table the OnEnter registration
    // points at; the Update body dispatches only 64).
    const s32 BootPreload::maiEventToObserve[] = { KI_EVENT_GUI_CACHE };
    const s32 BootPreload::miNumEventsObserved = 1;

    // ⭐ RECOVERED 2026-08-16 (boot audit F-P8b-11). This table was empty behind a
    // "FLAG (unrecovered .rdata)" note; the premise was wrong. It is a STATIC .data table
    // at 0x82F25D10 with its count at 0x82F25D0C (= 68), read straight out of the
    // decrypted XEX, and nothing populates it at runtime -- only GetResourcesToLoad
    // @0x82508070 and Update @0x82477F28 reference it. The names come from the id->name
    // table off_82F278E0.
    //
    // What it IS: the ENTIRE in-game HUD component / mask / FSM / pfx set, preloaded
    // BEHIND the loading screen before the title. BF_PRELOAD parks on this set: the
    // console does not signal its phase-complete volley until every one of these is
    // resident, which is why the whole HUD exists the instant gameplay starts instead of
    // being faulted in lazily.
    CgsGui::sResourceTuple BootPreload::maSecondPhaseResourcesToLoad[68] =
    {
        { 202u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // PreRaceBackgroundMask
        { 203u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // MainMapBackgroundMask
        { 204u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // Icons_EventIcon_NotAttempted_Anim
        { 205u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // Icons_EventIcon_Completed_Anim
        { 206u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // Icons_CrashNavIcon
        { 235u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // RoadSigns_0
        { 199u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // SatNavMap
        { 201u, CgsGui::E_GUI_RESOURCETYPE_LOCALISED_TEXT },   // SatNavMask
        {  31u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MultiTextField
        { 192u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5RaceHud
        { 193u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5CrashedHud
        { 194u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5CrashedStuntHud
        { 195u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5IdleHud
        {  40u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5CustomComponentTexture
        {  16u, CgsGui::E_GUI_RESOURCETYPE_PFX_BUNDLE },       // BRNEVENTFSM
        {  56u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5Triggers
        {  60u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // BoostMessage
        {  22u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ComponentUnity
        {  23u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5NorthIndicatorComponent
        {  24u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5CompassComponent
        {  27u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // CountdownIcon
        {  37u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5HudMessage
        {  38u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5CrashedHudMessages
        {  39u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5PreRaceMessageComponent
        { 200u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5SatNavComponent
        {  26u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // SatNavStatic
        {  25u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // SatNavDistance
        {  29u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // TextField
        {  32u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // Timer
        {  33u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5RoadRuleComponent
        {  62u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5PositionIndicatorComponent
        {  36u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MenuItem
        {  58u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ScrollableSelection
        {  59u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5HelpItem
        {  41u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MapCursor
        {  44u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ProgressBar
        {  45u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MugShot
        {  46u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // RoadRuleShot
        {  47u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // Ticker
        { 131u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // CrashNavTitleBar
        {  34u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MenuToggle
        {  57u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // Toggle
        {  61u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ControllerButtons
        {  63u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5HelperComponents
        {  64u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // DistrictIcon
        {  65u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // DistrictMarker
        {  69u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ColourSelector
        {  73u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5RaceEventInfo
        {  74u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5SatNavOverlay
        {  75u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5PositionTableComponent
        {  76u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5FriendList
        {  77u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5FriendListChangeIcon
        {  81u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5PaybackComponent
        {  82u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // PlayerStatsBar
        {  84u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5RoadSigns
        {  85u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5RoadRulerIcon
        {  87u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ShowTimeBar
        {  88u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5ShowtimeComponents
        {  71u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5MedalIcon
        {  89u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5JunctionInfoComponent
        {  90u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5VersionTextComponent
        {  95u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5SkipCrashPrompt
        {  96u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5AchievementIcons
        { 198u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5AlwaysAvailableContainer
        {  78u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5EATraxInGameComponent
        {  79u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5OnlineInviteComponent
        {  80u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },  // B5SaveIconComponent
        { 228u, CgsGui::E_GUI_RESOURCETYPE_PFX_COLOURCUBE_DICTIONARY },  // pfxhooks
    };
    u32 BootPreload::muSecondPhaseNumResourcesToLoad = 68;

    // DWARF BrnBootPreload.cpp:134 / :140 -- the FLAPTHUD texture {196, 10} (ARTIST .data 0x82F25F30, count 0x82F25F38).
    CgsGui::sResourceTuple BootPreload::maFlaptResourcesToLoad[1] =
    {
        { 196u, CgsGui::E_GUI_RESOURCETYPE_TEXTURE },              // FLAPTHUD
    };
    u32 BootPreload::muFlaptNumResourcesToLoad = 1;

    // DWARF cpp:149 / :155 -- the AS framework movie "main" {125, 7} (0x82F25F3C, count 0x82F25F44).
    CgsGui::sResourceTuple BootPreload::maFirstPhaseResourcesToLoad[1] =
    {
        { 125u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },      // "main" (AS framework movie)
    };
    u32 BootPreload::muFirstPhaseNumResourcesToLoad = 1;

    // DWARF cpp:158 / :165 -- the western font faces (0x82F25F48, count 0x82F25F60).
    CgsGui::sResourceTuple BootPreload::maEuropeanFontResourcesToLoad[3] =
    {
        {  17u, CgsGui::E_GUI_RESOURCETYPE_FSM_BUNDLE },           // WesternB5Header_70
        {  18u, CgsGui::E_GUI_RESOURCETYPE_FSM_BUNDLE },           // WesternB5Body_35
        {  19u, CgsGui::E_GUI_RESOURCETYPE_FSM_BUNDLE },           // WesternB5DotMat_35
    };
    u32 BootPreload::muEuropeanFontNumResourcesToLoad = 3;

    // DWARF cpp:168 / :174 -- the Japanese font faces (0x82F25F64, count 0x82F25F74).
    CgsGui::sResourceTuple BootPreload::maJapaneseFontResourcesToLoad[2] =
    {
        {  20u, CgsGui::E_GUI_RESOURCETYPE_FSM_BUNDLE },           // DFHEIC
        {  21u, CgsGui::E_GUI_RESOURCETYPE_FSM_BUNDLE },           // JAMA
    };
    u32 BootPreload::muJapaneseFontNumResourcesToLoad = 2;

    // @ 0x82473A10 -- seed the wait-cache stage, register for the cache event, clear the cache.
    void BootPreload::OnEnter()
    {
        mePreloadStage = E_PRELOADSTAGE_APT_MAIN;
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);   // unguarded @0x82473A3C
        mpGuiCache = 0;
    }

    // @ 0x82473A60 -- unregister the observed set.
    void BootPreload::OnLeave()
    {
        // ⭐ 2026-08-16 (boot audit F-P8b-12): the console's OnLeave opens by asserting the
        // cache pointer. Trivial as a line of code, not trivial as a tripwire -- leaving
        // BF_PRELOAD without a cache means the whole preload ladder above ran against
        // nothing, and this is the one place that would say so.
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnBootPreload.cpp", 386 /* ARTIST 0x82473A98 */);

        // Unguarded, as ARTIST calls it (@0x82473AB0).
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    }

    // @ 0x82477F28 -- consume the cache event, then walk the preload stages (DWARF BrnBootPreload.cpp:217).
    // The stage values ARTIST's jump table covers are 2..7; every other value (3, 8) leaves the queue to be cleared.
    // Each stage gates on GuiCache::EnsureResourcesAreLoaded(table, count) with the DWARF tables above.
    void BootPreload::Update()
    {
        const CgsModule::Event* lpEvent;   // DWARF :221
        s32 liEventSize;                   // :222
        s32 liEventId;                     // :223

        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            // ARTIST 0x82477F88..: the compare branches to the cache arm and the failing arm falls through
            // (a one-case switch with a default; the if / else form lays the blocks out the other way round).
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
                if (mpGuiCache == 0)
                {
                    const GuiEventCache* lpCacheEvent = static_cast<const GuiEventCache*>(lpEvent);   // :235
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in BrnBootPreload::Update", CGS_ARTIST_BRNBOOTPRELOAD_FILE, 236);
                    mpGuiCache = lpCacheEvent->mpCachePointer;
                }
                break;

            default:
                CGS_FAIL_AT("Unexpected event in IntroHudState::Update", CGS_ARTIST_BRNBOOTPRELOAD_FILE, 244);
                break;
            }
            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        switch (mePreloadStage)
        {
        case E_PRELOADSTAGE_APT_MAIN:
            if (mpGuiCache != 0)
            {
                CgsGui::sResourceTuple* lpFontResources;   // :262
                u32 lNumFontResources;                     // :263
                if (mpGuiCache->GetLanguage() == CgsLanguage::E_LANGUAGE_JAPANESE)
                {
                    lpFontResources  = maJapaneseFontResourcesToLoad;
                    lNumFontResources = muJapaneseFontNumResourcesToLoad;
                }
                else
                {
                    lpFontResources  = maEuropeanFontResourcesToLoad;
                    lNumFontResources = muEuropeanFontNumResourcesToLoad;
                }
                if (mpGuiCache->EnsureResourcesAreLoaded(maFirstPhaseResourcesToLoad, muFirstPhaseNumResourcesToLoad) &&
                    mpGuiCache->EnsureResourcesAreLoaded(lpFontResources, lNumFontResources))
                {
                    // ARTIST 0x82478110: the movie's name is the resource table's entry 125 (0x82F27AD4), level 0.
                    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_MAIN], 0);
                    mpGuiCache->EnsureResourcesAreLoaded(maFlaptResourcesToLoad, muFlaptNumResourcesToLoad);
                    mePreloadStage = E_PRELOADSTAGE_FLAPT;
                }
            }
            break;

        case E_PRELOADSTAGE_FLAPT:
            if (mpGuiCache->EnsureResourcesAreLoaded(maFlaptResourcesToLoad, muFlaptNumResourcesToLoad))
            {
                mpStateInterface->PlayLoadingScreen();
                mpGuiCache->EnsureResourcesAreLoaded(maSecondPhaseResourcesToLoad, muSecondPhaseNumResourcesToLoad);
                mePreloadStage = E_PRELOADSTAGE_COMPONENTS;
            }
            break;

        case E_PRELOADSTAGE_COMPONENTS:
            mePreloadStage = E_PRELOADSTAGE_FIRST_SCREENS;
            break;

        case E_PRELOADSTAGE_FIRST_SCREENS:
            if (mpGuiCache->EnsureResourcesAreLoaded(maSecondPhaseResourcesToLoad, muSecondPhaseNumResourcesToLoad))
            {
                CgsGui::GuiEvent<70> lEvent;                                          // :334
                GuiEventPreloadedResourcesLoaded lPreloadedEvent;             // :337
                mpStateInterface->OutputGuiEvent(lEvent);
                mpStateInterface->OutputInternalState(lPreloadedEvent);
                mpStateInterface->OutputGuiEvent(lPreloadedEvent);
                mePreloadStage = E_PRELOADSTAGE_CLEAR_LOADING_SCREEN;
            }
            break;

        case E_PRELOADSTAGE_CLEAR_LOADING_SCREEN:
            mePreloadStage = E_PRELOADSTAGE_DONE;
            break;

        default:
            break;
        }

        mpInGuiEventQueue->Clear();
    }
}
