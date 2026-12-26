#include "GameSource/Gui/Flow/Screen/States/BrnScreenLoading.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnScreenLoading.cpp"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface / GuiEventPlayAptMovie
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N> / GuiEventQueueSmall
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStreamBase (unexpected-event log)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log::gpDebugPrint / Message::gxMessageFilterFlags
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache (GetOptionsDataProfile)
#include "GameSource/Gui/BrnGuiOptionsDataProfile.h"                      // BrnGui::OptionsDataProfile

#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventControllerSettings, GuiOptionsBrightnessContrast
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventAudioSettings, GuiEventDirectorSettings, GuiEventNetworkSettingsUpdate

// BrnGui::ScreenLoading -- reconstructed from BURNOUT_X360_ARTIST.XEX:
//   OnEnter @0x824D0CA8   OnLeave @0x824B8FD0   Update @0x824DA770
//   ApplyOptionsDataProfileSettings @0x824D0DC0
//   GetResourcesToLoad = vtable @0x82074130 slot +0x20 -> 0x825011B0 (ICF fold with
//                        BrnGui::Video::GetResourcesToLoad)
// Class shape from the DecFIGS DWARF (BrnScreenLoading.h:42). The SCREEN flow's
// loading state: posted after the intro hand-off, it drops any lingering apt movies,
// waits for the world-load-complete feedback (event 137), replays the loaded options
// profile's settings to the rest of the game, and hands the flow to online play /
// the game room / the in-game state.
namespace BrnGui
{
    namespace
    {
        // ---- observed-event ids (the 2-entry registered table below) ----------------
        const s32 KI_EVENT_WORLD_LOAD_COMPLETE = 137;  // world loading finished


        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;
    }

    // @ 0x820666FC (.rdata, read from the image): the two observed ids, in table order.
    const s32 ScreenLoading::maiEventToObserve[2] =
        { KI_EVENT_WORLD_LOAD_COMPLETE, KI_EVENT_GUI_CACHE };
    const s32 ScreenLoading::miNumEventsObserved = 2;   // @ 0x82066704

    // @ 0x824D0CA8 -- register the observed pair, post the loading-entry command (135),
    // the view command (214), and drop any apt movie still owning display levels 3 and 1
    // (the empty-name unload sentinel on the view channel), then reset the per-visit
    // members.
    void ScreenLoading::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // DWARF locals cpp:59 / :62, then two inlined StateInterface::PlayAptMovie calls
        // that clear apt levels 3 and 1.
        GuiEventStreamingComplete lEvent;
        mpStateInterface->OutputGuiEvent(lEvent);

        GuiEventShowHideBoostBar lShowHideBoostBar;
        lShowHideBoostBar.mbShow = false;
        mpStateInterface->OutputViewState(lShowHideBoostBar);

        mpStateInterface->PlayAptMovie("", 3);
        mpStateInterface->PlayAptMovie("", 1);

        mpGuiCache                    = 0;
        mbInviteInProgress            = false;
        mbStartingGameDueToPlayerJoin = false;
    }

    // @ 0x824B8FD0 -- on leaving the loading screen the state unregisters from the two
    // GUI events it observed while active.
    void ScreenLoading::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    }

    // ⭐ RE-ANCHORED 2026-08-16 (boot audit F-P8b-14). This cited the ICF fold @0x824B5A20
    // and reproduced THAT body -- two "Invalid pointer" asserts and a null tuple store.
    // Wrong slot by one: 0x824B5A20 is the end of the PREVIOUS vtable. ScreenLoading's
    // vtable @0x82074130 slot +0x20 is 0x825011B0 (== BrnGui::Video::GetResourcesToLoad,
    // itself an ICF fold), and it is three instructions with no asserts and no tuple store:
    //     li r11, 0 ; stw r11, 0(r5) ; blr
    // i.e. it writes the COUNT only and leaves the caller's tuple pointer untouched. The
    // two asserts were invented; so was the *lppResourceTuples = 0.
    void ScreenLoading::GetResourcesToLoad(const CgsGui::sResourceTuple** /*lppResourceTuples*/,
                                           u32* lpuNumberOfResources) const
    {
        *lpuNumberOfResources = 0;
    }

    // @ 0x824DA770 -- two-pass in-queue drain: latch the cache pointer (64) and mirror
    // its invite / player-join flags (once each), then consume the world-load-complete
    // feedback (137): replay the options profile's settings and hand the flow on.
    void ScreenLoading::Update()
    {

        // DWARF BrnScreenLoading.cpp:93..:95 (lpEvent, liEventSize, liEventId) and :105 (lpCacheEvent); the PS3
        // table shows two loops, the first an `if` on the cache event (:101), the second a switch (:136).
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId;

        // ---- pass 1: the cache pointer -----------------------------------------------
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 106);   // cpp:106
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        // Mirror the cache's online bookkeeping into the state (latched -- once set they
        // stay set for this visit). ARTIST tests the cache pointer before each of the two reads (0x824DA808,
        // 0x824DA820).
        if (mpGuiCache != 0 && !mbInviteInProgress)
            mbInviteInProgress = mpGuiCache->IsPerformInviteReceived();
        if (mpGuiCache != 0 && !mbStartingGameDueToPlayerJoin)
            mbStartingGameDueToPlayerJoin = mpGuiCache->IsStartingGameDueToPlayerJoin();

        // ---- pass 2: the load-complete hand-off ---------------------------------------
        liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
                break;   // consumed by pass 1

            case KI_EVENT_WORLD_LOAD_COMPLETE:
            {
                ApplyOptionsDataProfileSettings();

                if (mbInviteInProgress)
                    SendStateEvent("TO_ON_PLAY");
                else if (mbStartingGameDueToPlayerJoin)
                    SendStateEvent("TO_GAME_ROOM");
                else
                    SendStateEvent("ENTER_GAME");
                break;
            }

            default:
                if (CgsDev::Message::gxMessageFilterFlags & 1)
                {
                    // The X360 streams the diagnostic through the debug print (cpp:169).
                    *CgsDev::Log::gpDebugPrint
                        << "Unexpected event received : " << liEventId
                        << " in "
                        << "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnScreenLoading.cpp"
                        << " at line " << 169 << "\n";
                }
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mpInGuiEventQueue->Clear();
    }

    // @ 0x824D0DC0 -- ask the loaded options profile to publish its "other modules"
    // settings into a local queue, then re-post each record onto the GUI out channel
    // (the wire shapes of the X360 OutputGuiEvent instantiations), closing with the
    // brightness/contrast hand-off (545).
    void ScreenLoading::ApplyOptionsDataProfileSettings()
    {
        const CgsModule::Event* lpOptionDataEvent;      // DWARF cpp:196
        s32 liOptionDataEventSize;                      // :197
        s32 liOptionDataEventId;                        // :198
        CgsGui::GuiEventQueueSmall lOptionDataEventQueue;   // :199

        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 201);

        lOptionDataEventQueue.Construct();
        mpGuiCache->GetMenuOptionsData()->NotifyOtherModulesLoadComplete(&lOptionDataEventQueue);

        liOptionDataEventId = lOptionDataEventQueue.GetFirstEvent(&lpOptionDataEvent, &liOptionDataEventSize);
        while (lpOptionDataEvent != 0)
        {
            switch (liOptionDataEventId)
            {
            case 458:
            {
                const GuiEventAudioTraxUpdate* lpTraxEvent = reinterpret_cast<const GuiEventAudioTraxUpdate*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpTraxEvent != 0, "lpTraxEvent", CGS_ARTIST_FILE, 216);
                GuiEventAudioTraxUpdate lTraxEvent = *lpTraxEvent;
                mpStateInterface->OutputGuiEvent(lTraxEvent);
                break;
            }
            case 459:
            {
                const GuiEventAudioTraxLastPlayedIndexes* lpTraxEvent = reinterpret_cast<const GuiEventAudioTraxLastPlayedIndexes*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpTraxEvent != 0, "lpTraxEvent", CGS_ARTIST_FILE, 224);
                GuiEventAudioTraxLastPlayedIndexes lTraxEvent = *lpTraxEvent;
                mpStateInterface->OutputGuiEvent(lTraxEvent);
                break;
            }
            case 463:
            {
                const GuiEventAudioSettings* lpSettingsEvent = reinterpret_cast<const GuiEventAudioSettings*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpSettingsEvent != 0, "lpSettingsEvent", CGS_ARTIST_FILE, 232);
                GuiEventAudioSettings lSettingsEvent = *lpSettingsEvent;
                mpStateInterface->OutputGuiEvent(lSettingsEvent);
                break;
            }
            case 462:
            {
                const GuiEventAudioTraxPlayOrder* lpPlayOrderEvent = reinterpret_cast<const GuiEventAudioTraxPlayOrder*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpPlayOrderEvent != 0, "lpPlayOrderEvent", CGS_ARTIST_FILE, 240);
                GuiEventAudioTraxPlayOrder lPlayOrderEvent = *lpPlayOrderEvent;
                mpStateInterface->OutputGuiEvent(lPlayOrderEvent);
                break;
            }
            case 475:
            {
                const GuiEventDirectorSettings* lpSettingsEvent = reinterpret_cast<const GuiEventDirectorSettings*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpSettingsEvent != 0, "lpSettingsEvent", CGS_ARTIST_FILE, 248);
                GuiEventDirectorSettings lSettingsEvent = *lpSettingsEvent;
                mpStateInterface->OutputGuiEvent(lSettingsEvent);
                break;
            }
            case 472:
            {
                const GuiEventControllerSettings* lpControllerSettingsEvent = reinterpret_cast<const GuiEventControllerSettings*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpControllerSettingsEvent != 0, "lpControllerSettingsEvent", CGS_ARTIST_FILE, 256);
                GuiEventControllerSettings lControllerSettingsEvent = *lpControllerSettingsEvent;
                mpStateInterface->OutputGuiEvent(lControllerSettingsEvent);
                break;
            }
            case 473:
            {
                const GuiEventGameOptionsSettings* lpGameOptionsSettingsEvent = reinterpret_cast<const GuiEventGameOptionsSettings*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpGameOptionsSettingsEvent != 0, "lpGameOptionsSettingsEvent", CGS_ARTIST_FILE, 264);
                GuiEventGameOptionsSettings lGameOptionsSettingsEvent = *lpGameOptionsSettingsEvent;
                mpStateInterface->OutputGuiEvent(lGameOptionsSettingsEvent);
                break;
            }
            case 278:
            {
                const GuiEventNetworkSettingsUpdate* lpNetworkUpdate = reinterpret_cast<const GuiEventNetworkSettingsUpdate*>(lpOptionDataEvent);
                CGS_ASSERT_AT(lpNetworkUpdate != 0, "lpNetworkUpdate", CGS_ARTIST_FILE, 272);
                GuiEventNetworkSettingsUpdate lNetworkUpdate = *lpNetworkUpdate;
                mpStateInterface->OutputGuiEvent(lNetworkUpdate);
                break;
            }
            default:
                break;
            }

            liOptionDataEventId = lOptionDataEventQueue.GetNextEvent(lpOptionDataEvent, &lpOptionDataEvent, &liOptionDataEventSize);
        }

        GuiOptionsBrightnessContrast lBrightnessContrastUpdate;   // :283
        lBrightnessContrastUpdate.mBrightness = mpGuiCache->GetMenuOptionsData()->GetBrightness();
        lBrightnessContrastUpdate.mContrast   = mpGuiCache->GetMenuOptionsData()->GetContrast();
        mpStateInterface->OutputGuiEvent(lBrightnessContrastUpdate);
    }
}
