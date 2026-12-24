// ===================================================================================
// BrnGui::OnlineMarkMan  -- the online "mark man" screen state (expected-component slice)
//   class:BrnGui::OnlineMarkMan
//
//   SetExpectedComponent   @ 0x82483AC0
//   ClearExpectedComponent @ 0x82483BA8
// Reconstructed store-for-store from the X360 asm; byte-identical twin of
// BrnGui::RaceMainHudState::SetExpectedComponent.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/BrnOnlineMarkMan.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineMarkMan.cpp"
#define CGS_ARTIST_ONLINEMARKMAN_H "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineMarkMan.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT
#include "GameShared/GameClasses/Containers/CgsHash.h"    // CgsContainers::CgsHash::CalculateHash
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                         // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                        // CgsGui::GuiAccessPointers::GetGuiCache
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"    // StateInterface
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"            // VariableEventQueue<18432,16> (the in-queue view)
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                       // GuiEventNetworkSplashEvent
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                             // GuiOverlayRequest
#include "GameSource/Gui/BrnGuiShared.h"                                    // gGuiResourceIdentifier
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                            // GuiEventCachePointer (event 64)

#include <cstring>   // strcmp
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
namespace BrnGui
{
namespace
{
    // The state IN-queue is an 18KB variable event queue (VariableEventQueue<18432,16>).
    typedef CgsModule::VariableEventQueue<18432, 16> MarkManInQueue;


    // The input events this state handles (the screen listens on these five).
    const s32 KI_EVENT_CONTROLLER_ACTION    = 6;
    const s32 KI_EVENT_CONNECTION_LOST      = 44;
    const s32 KI_EVENT_ONLINE_SCREEN_ADVANCE = 269;

    // The screen's apt package (its resource id; the movie name is that id's identifier).
    const u32 KU_MARK_MAN_RESOURCE_ID = 184;

    // The console's game-mode count (the waiting-text table has one row per mode); the
    // tree's GameStateModuleIO::E_MODE_COUNT is one short of it.
    const s32 KI_NUM_GAME_MODES = 18;
    const s32 KI_GAME_MODE_NONE = -1;

    // The waiting text per game mode: the stunt-run modes (12, 14, 17) have their own line.
    const char* const KAPC_MARK_MAN_WAITING_TEXT[KI_NUM_GAME_MODES] =
    {
        "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING",
        "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING",
        "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING",
        "$MARK_MAN_WAITING_STUNT_RUN", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING_STUNT_RUN",
        "$MARK_MAN_WAITING", "$MARK_MAN_WAITING", "$MARK_MAN_WAITING_STUNT_RUN",
    };

    // DWARF BrnGuiEventTypeDefs.h:5571 `GuiEventNetworkMarkedManLoadedEvent : GuiEvent<280> {}`
    // (PS3 280 -> X360 282): posted once the screen's movie is up; empty, no constructor.
    struct GuiEventNetworkMarkedManLoadedEvent : public CgsGui::GuiEvent<282>
    {
    };


}

const CgsGui::sResourceTuple OnlineMarkMan::maResourcesToLoad[1] =
    { { KU_MARK_MAN_RESOURCE_ID, CgsGui::E_GUI_RESOURCETYPE_APT } };
const u32 OnlineMarkMan::muNumResourcesToLoad = 1;
const s32 OnlineMarkMan::maiEventToObserve[5] =
    { KI_EVENT_CONTROLLER_ACTION, KI_EVENT_CONNECTION_LOST, KI_EVENT_APT_TRIGGER,
      KI_EVENT_GUI_CACHE, KI_EVENT_ONLINE_SCREEN_ADVANCE };
const s32 OnlineMarkMan::miNumEventsObserved = 5;
    // ---- SetExpectedComponent @ 0x82483AC0 -------------------------------------
    // Append the hash of an expected APT-component name to the table. Asserts there
    // is room (count < 9), inline-strlens the name (length EXCLUDES the NUL terminator,
    // the byte count CgsHash::CalculateHash expects), stores the hash at
    // mauExpectedComponentIds[count] (X360 +0x40 + count*4), and increments the count.
    // The X360 returns the computed hash in r3 (twin RaceMainHudState::SetExpectedComponent
    // is homed u32; DWARF declares void, the sole caller ignores the return).
    u32 OnlineMarkMan::SetExpectedComponent(const char* lpcName)
    {
        CGS_ASSERT_STREAM_AT(muNumExpectedComponents < KU_MAX_INIT_COMPONENTS_NUM,
                   "No space for new expected component", CGS_ARTIST_ONLINEMARKMAN_H, 170);

        // strlen: the XDK expands it to the console's while(*p++) walk (length excludes the NUL).
        // ARTIST 0x82483B58..0x82483B7C; the assert is the streamed form on the header's line 170.
        u32 luHash = CgsContainers::CgsHash::CalculateHash(
            const_cast<char*>(lpcName), static_cast<int>(strlen(lpcName)));

        mauExpectedComponentIds[muNumExpectedComponents] = luHash;
        ++muNumExpectedComponents;
        return luHash;
    }

    // ---- ClearExpectedComponent @ 0x82483BA8 -----------------------------------
    // Reset the expected-APT-component table: zero all nine hash slots
    // (mauExpectedComponentIds, X360 +0x40) and the live count
    // (muNumExpectedComponents, +0x64), then hand the (now empty) list to the cache's
    // apt-component watcher (flow 0, E_GUIFLOW_SCREEN). The X360 clears the array +
    // count BEFORE asserting the cache handle, so that order is preserved.
    void OnlineMarkMan::ClearExpectedComponent()
    {
        for (u32 luSlot = 0; luSlot < KU_MAX_INIT_COMPONENTS_NUM; ++luSlot)
        {
            mauExpectedComponentIds[luSlot] = 0;
        }
        muNumExpectedComponents = 0;

        CGS_ASSERT_AT(mpGuiCache != 0,
            "mpGuiCache",
                "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlineMarkMan.h", 196 /* ARTIST 0x82483BF0 */);


        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
    }

    // ---- OnEnter ---------------------------------------------------------------
    // Listen on the five input events, forget the cache (UpdateGetCache latches it from event
    // 64), build the countdown icon and its text field, and show the game mode's waiting text
    // (read through the access pointers' cache). The sub-state machine starts at GETCACHE.
    void OnlineMarkMan::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache = 0;
        mTimeFieldIcon.Construct("TimeCounterIcon_mc", mpStateInterface, 0, 0);
        mTimeField.Construct("TimeCounter_mc", mpStateInterface, mTimeFieldIcon.GetName());

        GuiCache* lpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();
        CGS_ASSERT_AT(lpGuiCache, "lpGuiCache", CGS_ARTIST_FILE, 102);
        CGS_ASSERT_AT(lpGuiCache->GetGameMode() != KI_GAME_MODE_NONE,
                      "lpGuiCache->GetGameMode() != GsmIO::E_MODE_NONE", CGS_ARTIST_FILE, 103);
        CGS_ASSERT_AT(lpGuiCache->GetGameMode() != KI_NUM_GAME_MODES,
                      "lpGuiCache->GetGameMode() != GsmIO::E_MODE_COUNT", CGS_ARTIST_FILE, 104);
        mTimeField.SetText(KAPC_MARK_MAN_WAITING_TEXT[lpGuiCache->GetGameMode()]);

        meInternalState = E_INTERNALSTATE_GETCACHE;
    }

    // ---- OnLeave ---------------------------------------------------------------
    // Stop listening, unbind the screen's movie (the empty name at level 3) and go inert.
    void OnlineMarkMan::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        CgsGui::GuiEventPlayAptMovie lMovie;
        lMovie.mpacMovieName = "";
        lMovie.miLevelNum = KI_MOVIE_LEVEL;
        mpStateInterface->OutputViewState(lMovie);
        meInternalState = E_INTERNALSTATE_LEFT;
    }

    // ---- Update ----------------------------------------------------------------
    // The family's fall-through sub-state ladder: each rung re-stamps meInternalState and,
    // when it completes, falls straight into the next in the same frame. GETCACHE always falls
    // through. The permanent handler runs every frame (LEFT included) and the in-queue is
    // cleared at the tail.
    void OnlineMarkMan::Update()
    {
        switch (meInternalState)
        {
            case E_INTERNALSTATE_GETCACHE:
                UpdateGetCache();
                // fall through

            case E_INTERNALSTATE_LOADRESOURCES:
                meInternalState = E_INTERNALSTATE_LOADRESOURCES;
                if (!UpdateLoadResources())
                {
                    break;
                }
                // fall through

            case E_INTERNALSTATE_WFINIT:
                meInternalState = E_INTERNALSTATE_WFINIT;
                if (!UpdateWFInit())
                {
                    break;
                }
                // fall through

            case E_INTERNALSTATE_SETUP:
                meInternalState = E_INTERNALSTATE_SETUP;
                UpdateSetup();
                // fall through

            case E_INTERNALSTATE_SYNCING:
                meInternalState = E_INTERNALSTATE_SYNCING;
                UpdateSyncing();
                break;

            case E_INTERNALSTATE_LEFT:
                break;

            default:
                // The console streams "Invalid internal state : " << state << "\n".
                // Streamed in place, as ARTIST builds it (cpp:177).
                CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                     CGS_ARTIST_FILE, 177);
                break;
        }

        UpdatePermanent();
        mpInGuiEventQueue->Clear();
    }

    // ---- UpdateGetCache --------------------------------------------------------
    // Latch the cache from the first cache-pointer event in the in-queue.
    void OnlineMarkMan::UpdateGetCache()
    {
        CGS_ASSERT_AT(mpGuiCache == 0, "NULL == mpGuiCache", CGS_ARTIST_FILE, 227);


        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCachePointer* lpCacheEvent = reinterpret_cast<const GuiEventCachePointer*>(lpEvent);
                CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 237);
                mpGuiCache = lpCacheEvent->mpCachePointer;
                break;
            }
        }

        CGS_ASSERT_AT(mpGuiCache != 0, "NULL != mpGuiCache", CGS_ARTIST_FILE, 246);
    }

    // ---- UpdateLoadResources ---------------------------------------------------
    // Once the screen's package is loaded: register the icon as the expected component, bind
    // the screen's movie and post the loaded record.
    bool OnlineMarkMan::UpdateLoadResources()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 261);

        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            SetExpectedAptComponentList();
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_MARK_MAN_RESOURCE_ID], KI_MOVIE_LEVEL);

            GuiEventNetworkMarkedManLoadedEvent lMarkedManLoadedEvent;   // DWARF local cpp:240
            mpStateInterface->OutputGuiEvent(lMarkedManLoadedEvent);
            return true;
        }

        return false;
    }

    // ---- UpdateWFInit ----------------------------------------------------------
    bool OnlineMarkMan::UpdateWFInit()
    {
        if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
        {
            ClearExpectedComponent();
            return true;
        }
        return false;
    }

    // ---- UpdateSetup -----------------------------------------------------------
    void OnlineMarkMan::UpdateSetup()
    {
        CGS_ASSERT_AT(mpGuiCache != 0,
            "mpGuiCache != NULL",
                CGS_ARTIST_FILE, 314 /* ARTIST 0x82487220 */);

        mTimeFieldIcon.SetState("idle");
    }

    // ---- UpdateSyncing ---------------------------------------------------------
    // If the local player dropped out of the session, post the advance record and advance.
    bool OnlineMarkMan::UpdateSyncing()
    {
        CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 332 /* ARTIST 0x824A0C88 */);

        if (mpGuiCache->GetOnlinePlayerDisconnected(
                static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex())))
        {
            GuiEventNetworkSplashEvent lSplashEvent;
            lSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED;
            mpStateInterface->OutputGuiEvent(lSplashEvent);
            SendStateEvent("ADVANCE");
        }
        return false;
    }

    // ---- UpdatePermanent -------------------------------------------------------
    // Every frame: when the countdown field's apt movie reports loaded, re-push its stored text;
    // a lost connection (while online) pops the "OnLostConn" overlay and advances; the advance
    // event advances.
    void OnlineMarkMan::UpdatePermanent()
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_ACTION:
                HandleControllerInputPressed(lpEvent);
                break;

            case KI_EVENT_APT_TRIGGER:
                HandleAptTriggers(lpEvent);
                break;

            case KI_EVENT_ONLINE_SCREEN_ADVANCE:
            {
                GuiEventNetworkSplashEvent lSplashEvent;   // DWARF cpp:354
                lSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED;
                mpStateInterface->OutputGuiEvent(lSplashEvent);
                SendStateEvent("ADVANCE");
                break;
            }

            case KI_EVENT_CONNECTION_LOST:
                if (mpGuiCache != 0 && mpGuiCache->IsOnline())
                {
                    GuiOverlayRequest lLostConnectionOverlayReq;   // DWARF cpp:371
                    GuiEventNetworkSplashEvent lSplashEvent;       // DWARF cpp:372
                    lLostConnectionOverlayReq.Construct("OnLostConn");
                    mpStateInterface->OutputGuiEvent(lLostConnectionOverlayReq);

                    lSplashEvent.meSplashState = GuiEventNetworkSplashEvent::E_SPLASH_STATE_FINISHED;
                    mpStateInterface->OutputGuiEvent(lSplashEvent);
                    SendStateEvent("ADVANCE");
                }
                break;

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // The screen takes no input (0x824A0D7C tests the event and goes to the loop tail).
    void OnlineMarkMan::HandleControllerInputPressed(const CgsModule::Event* /*lpEvent*/)
    {
    }

    void OnlineMarkMan::HandleAptTriggers(const CgsModule::Event* lpEvent)
    {
        const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
            reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
        if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD &&
            std::strcmp(lpTrigger->mpacComponentName, mTimeField.GetName()) == 0)
        {
            mTimeField.RefreshText();
        }
    }

    // ---- SetExpectedAptComponentList -------------------------------------------
    // The countdown icon is the one component this screen waits for.
    void OnlineMarkMan::SetExpectedAptComponentList()
    {
        ClearExpectedComponent();
        SetExpectedComponent(mTimeFieldIcon.GetName());
        CGS_ASSERT_AT(muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM,
            "muNumExpectedComponents <= KU_MAX_INIT_COMPONENTS_NUM",
                CGS_ARTIST_FILE, 503 /* ARTIST 0x82487298 */);

        mpGuiCache->SetExpectedAptComponentList(E_GUIFLOW_SCREEN, mauExpectedComponentIds,
                                                muNumExpectedComponents);
    }
}

#undef CGS_ARTIST_FILE
