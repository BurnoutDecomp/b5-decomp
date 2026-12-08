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

#include <cstring>   // memcpy (the trax repost payload copies)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"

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


        // ---- the options-profile repost records (ApplyOptionsDataProfileSettings
        //      re-publishes the profile's load-complete feedback onto the GUI out
        //      channel; record shapes from the X360 emitters) -------------------------

        // { 4, N, 12, word } (16 bytes) -- the word reposts (278 network update, 462
        // trax play order, 475 settings word).
        template <s32 N>
        struct GuiWordEvent16 : public CgsGui::GuiEvent<N>
        {
            u32 muValue;   // +0x0C
            explicit GuiWordEvent16(u32 luValue) : muValue(luValue) {}
            GuiWordEvent16() {}
        };

        template <s32 N>
        void PostWordEvent16(CgsGui::StateInterface* lpInterface, u32 luValue)
        {
            GuiWordEvent16<N> lEvent(luValue);
            lpInterface->OutputGuiEvent(lEvent);
        }

        // { 1, 473, 12, byte } (16 bytes) -- the game-options settings byte repost.
        struct GuiByteEvent16 : public CgsGui::GuiEvent<473>
        {
            u8 mu8Value;   // +0x0C
            explicit GuiByteEvent16(u8 lu8Value) : mu8Value(lu8Value)
            {}
            GuiByteEvent16() {}
        };

        // { 8, 463, 12, w0, w1 } (20 bytes) -- the settings qword repost.
        struct GuiSettingsEvent20 : public CgsGui::GuiEvent<463>
        {
            u32 muWord0;   // +0x0C
            u32 muWord1;   // +0x10
            GuiSettingsEvent20(u32 luWord0, u32 luWord1)
                : muWord0(luWord0), muWord1(luWord1) {}
            GuiSettingsEvent20() {}
        };

        // { 32, 458, 16, <pad>, 32 payload bytes } (48 bytes) -- the trax-availability
        // repost (two 128-bit trax bit sets; the OutputGuiEvent<GuiEventAudioTraxUpdate>
        // wire @0x824C30A0).
        struct CGS_ALIGN(8) GuiTraxUpdateEvent48 : public CgsGui::GuiEvent<458>
        {
            u8  maTraxBits[32];   // +0x10 (EATraxArrayType pair)
            GuiTraxUpdateEvent48() {}
        };

        // { 24, 459, 16, <pad>, 24 payload bytes } (40 bytes) -- the last-played-indexes
        // repost (the OutputGuiEvent<GuiEventAudioTraxLastPlayedIndexes> wire @0x824C3110).
        struct CGS_ALIGN(8) GuiTraxLastPlayedEvent40 : public CgsGui::GuiEvent<459>
        {
            u8  maIndexes[24];    // +0x10
            GuiTraxLastPlayedEvent40() {}
        };

        // { 3, 472, 12, 3 bytes } (16 bytes) -- the controller-settings repost (the
        // OutputGuiEvent<GuiEventControllerSettings> wire @0x82493778).
        struct GuiControllerSettingsEvent16 : public CgsGui::GuiEvent<472>
        {
            u8 maSettings[3];   // +0x0C
            explicit GuiControllerSettingsEvent16(const u8* lpau8Settings)
            {
                maSettings[0] = lpau8Settings[0];
                maSettings[1] = lpau8Settings[1];
                maSettings[2] = lpau8Settings[2];
            }
            GuiControllerSettingsEvent16() {}
        };

        // { 8, 545, 12, brightness, contrast } (20 bytes) -- the display-calibration
        // hand-off closing ApplyOptionsDataProfileSettings.
        struct GuiBrightnessContrastEvent20 : public CgsGui::GuiEvent<545>
        {
            s32 miBrightness;   // +0x0C
            s32 miContrast;     // +0x10
            GuiBrightnessContrastEvent20(s32 liBrightness, s32 liContrast)
                : miBrightness(liBrightness), miContrast(liContrast) {}
            GuiBrightnessContrastEvent20() {}
        };

        // ---- GuiCache boundary (X360 members past the committed layout tail; same
        //      FLAG'd discipline as BrnBootProfile.cpp / BrnInGame.cpp) ----------------

        bool CacheIsPerformInviteReceived(const GuiCache* lpCache)
        {
            return lpCache->IsPerformInviteReceived();
        }

        bool CacheIsStartingGameDueToPlayerJoin(const GuiCache* lpCache)
        {
            return lpCache->IsStartingGameDueToPlayerJoin();
        }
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
        for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 106);   // cpp:106
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }
        }

        // Mirror the cache's online bookkeeping into the state (latched -- once set they
        // stay set for this visit). ARTIST tests the cache pointer before each of the two reads (0x824DA808,
        // 0x824DA820).
        if (mpGuiCache != 0 && !mbInviteInProgress)
            mbInviteInProgress = CacheIsPerformInviteReceived(mpGuiCache);
        if (mpGuiCache != 0 && !mbStartingGameDueToPlayerJoin)
            mbStartingGameDueToPlayerJoin = CacheIsStartingGameDueToPlayerJoin(mpGuiCache);

        // ---- pass 2: the load-complete hand-off ---------------------------------------
        for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            switch (liEventId)
            {
            case KI_EVENT_GUI_CACHE:
                break;   // consumed by pass 1

            case KI_EVENT_WORLD_LOAD_COMPLETE:
            {
                ApplyOptionsDataProfileSettings();

                const char* lpcStateEvent;
                if (mbInviteInProgress)
                    lpcStateEvent = "TO_ON_PLAY";
                else if (mbStartingGameDueToPlayerJoin)
                    lpcStateEvent = "TO_GAME_ROOM";
                else
                    lpcStateEvent = "ENTER_GAME";
                SendStateEvent(lpcStateEvent);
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
        }

        mpInGuiEventQueue->Clear();
    }

    // @ 0x824D0DC0 -- ask the loaded options profile to publish its "other modules"
    // settings into a local queue, then re-post each record onto the GUI out channel
    // (the wire shapes of the X360 OutputGuiEvent instantiations), closing with the
    // brightness/contrast hand-off (545).
    void ScreenLoading::ApplyOptionsDataProfileSettings()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 201);   // cpp:201

        CgsGui::GuiEventQueueSmall lLoadCompleteQueue;
        lLoadCompleteQueue.Construct();

        OptionsDataProfile* lpProfile = mpGuiCache->GetMenuOptionsData();
        // BrnGuiOptionsDataProfile.h forward-declares its queue param as the (not yet
        // homed) BrnGui::GuiEventQueueSmall; the real object is the CgsGui small queue --
        // bridged here until that header adopts the CgsGui typedef.
        lpProfile->NotifyOtherModulesLoadComplete(
            reinterpret_cast<GuiEventQueueSmall*>(&lLoadCompleteQueue));

        const CgsModule::Event* lpEvent = 0;
        s32 liSize = 0;
        for (s32 liEventId = lLoadCompleteQueue.GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = lLoadCompleteQueue.GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            switch (liEventId)
            {
            case 278:   // network camera-feed update word
                CGS_ASSERT_AT(lpEvent != 0, "lpNetworkUpdate", CGS_ARTIST_FILE, 272);   // cpp:272
                PostWordEvent16<278>(mpStateInterface, *reinterpret_cast<const u32*>(lpEvent));
                break;

            case 458:   // trax availability (two 128-bit sets)
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpTraxEvent", CGS_ARTIST_FILE, 216);       // cpp:216
                GuiTraxUpdateEvent48 lTraxUpdate;
                std::memcpy(lTraxUpdate.maTraxBits, lpEvent, sizeof(lTraxUpdate.maTraxBits));
                mpStateInterface->OutputGuiEvent(lTraxUpdate);
                break;
            }

            case 459:   // trax last-played indexes
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpTraxEvent", CGS_ARTIST_FILE, 224);       // cpp:224
                GuiTraxLastPlayedEvent40 lLastPlayed;
                std::memcpy(lLastPlayed.maIndexes, lpEvent, sizeof(lLastPlayed.maIndexes));
                mpStateInterface->OutputGuiEvent(lLastPlayed);
                break;
            }

            case 462:   // trax play-order mode
                CGS_ASSERT_AT(lpEvent != 0, "lpPlayOrderEvent", CGS_ARTIST_FILE, 240);  // cpp:240
                PostWordEvent16<462>(mpStateInterface, *reinterpret_cast<const u32*>(lpEvent));
                break;

            case 463:   // settings pair
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpSettingsEvent", CGS_ARTIST_FILE, 232);   // cpp:232
                const u32* lpauWords = reinterpret_cast<const u32*>(lpEvent);
                GuiSettingsEvent20 lSettings(lpauWords[0], lpauWords[1]);
                mpStateInterface->OutputGuiEvent(lSettings);
                break;
            }

            case 472:   // controller settings (three bytes)
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpControllerSettingsEvent", CGS_ARTIST_FILE, 256);   // cpp:256
                GuiControllerSettingsEvent16 lController(reinterpret_cast<const u8*>(lpEvent));
                mpStateInterface->OutputGuiEvent(lController);
                break;
            }

            case 473:   // game-options settings byte
            {
                CGS_ASSERT_AT(lpEvent != 0, "lpGameOptionsSettingsEvent", CGS_ARTIST_FILE, 264);   // cpp:264
                GuiByteEvent16 lGameOptions(*reinterpret_cast<const u8*>(lpEvent));
                mpStateInterface->OutputGuiEvent(lGameOptions);
                break;
            }

            case 475:   // settings word
                CGS_ASSERT_AT(lpEvent != 0, "lpSettingsEvent", CGS_ARTIST_FILE, 248);   // cpp:248
                PostWordEvent16<475>(mpStateInterface, *reinterpret_cast<const u32*>(lpEvent));
                break;

            default:
                break;
            }
        }

        GuiBrightnessContrastEvent20 lCalibration(lpProfile->GetBrightness(),
                                                  lpProfile->GetContrast());
        mpStateInterface->OutputGuiEvent(lCalibration);
    }
}
