// GameSource/Gui/Flow/Screen/States/BrnOnlinePreEvent.cpp
//
// BrnGui::OnlinePreEvent -- the online pre-event screen (ON_PRE_EVENT). The seven bodies,
// read off the console asm:
//
//   OnEnter / OnLeave / Update      the lifecycle and the internal-state chain
//   UpdateGetCache                  adopt the cache from the in-queue
//   UpdateLoadResources             load ON_PRE_EVENT and play it
//   UpdateRunning                   hide the current message once its time is up
//   UpdatePermanent                 the fly-by event shows the next message; apt ONLOAD
//                                   re-pushes text; a lost connection raises its overlay;
//                                   GUI 164 advances
//
// Out-queue records are the console's own wire records, posted on channel 40 through
// GetOutputEventQueue()->AddEvent with host sizeof sizes.

#include "GameSource/Gui/Flow/Screen/States/BrnOnlinePreEvent.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnOnlinePreEvent.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue / AddEvent
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiOverlayRequest
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
namespace BrnGui
{
    // ================================================================================
    //  Class statics (values read from the image)
    // ================================================================================

    // The events the screen observes: controller press, apt ONLOAD, disconnected, gui cache,
    // advance (164) and the fly-by message (160).
    const s32 OnlinePreEvent::maiEventToObserve[6] = { 6, 21, 44, 64, 164, 160 };
    const s32 OnlinePreEvent::miNumEventsObserved  = 6;

    // The one apt package the screen loads (ON_PRE_EVENT).
    const CgsGui::sResourceTuple OnlinePreEvent::maResourcesToLoad[] =
    {
        { 185, CgsGui::E_GUI_RESOURCETYPE_APT }
    };
    const u32 OnlinePreEvent::muNumResourcesToLoad = 1;

    const char OnlinePreEvent::KAC_MESSAGES_COMPONENT_NAME[20] = "PreEventMessages_mc";

    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;   // mpInGuiEventQueue's real type


        const s32 KI_EVENT_PRE_EVENT_FLY_BY     = 160;
        const s32 KI_EVENT_PRE_EVENT_ADVANCE    = 164;

        // The movie UpdateLoadResources plays: the screen's own package.
        const u32 KU_PRE_EVENT_MOVIE_RESOURCE = 185;

        // The overlay a lost connection raises.



        // The fly-by event: how long the next message stays up.
        struct FlyByPayload : public CgsModule::Event
        {
            f32 mfDisplayTime;   // +0x00
        };


        CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventOut<GuiOverlayRequest>) == 304), "overlay request record is 304 bytes");
    }

    // ================================================================================
    //  OnEnter
    // ================================================================================
    void OnlinePreEvent::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mpGuiCache = 0;
        mMessageComponent.Construct(KAC_MESSAGES_COMPONENT_NAME, mpStateInterface, 0);

        miCurrentFlyByIndex = 0;
        meInternalState     = E_INTERNALSTATE_GETCACHE;
        mfTimeToRemove      = 0.0f;
    }

    // ================================================================================
    //  OnLeave
    // ================================================================================
    void OnlinePreEvent::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

        // The console inlines StateInterface::PlayAptMovie here: the empty name at level 3
        // clears the level.
        mpStateInterface->PlayAptMovie("", KI_APT_MOVIE_LEVEL);

        meInternalState = E_INTERNALSTATE_LEFT;
    }

    // ================================================================================
    //  Update -- each step stores its state on entry and drops into the next one once it
    //  completes; the permanent handlers then run and the in-queue is cleared.
    // ================================================================================
    void OnlinePreEvent::Update()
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
            // fall through

        case E_INTERNALSTATE_RUNNING:
            meInternalState = E_INTERNALSTATE_RUNNING;
            UpdateRunning();
            break;

        case E_INTERNALSTATE_LEFT:
            break;

        default:
            // Streamed in place, as ARTIST builds it (cpp:138).
            CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                 CGS_ARTIST_FILE, 138);
            break;
        }

        UpdatePermanent();

        mpInGuiEventQueue->Clear();
    }

    // ================================================================================
    //  UpdateGetCache -- take the cache from the first gui-cache event in the in-queue.
    // ================================================================================
    void OnlinePreEvent::UpdateGetCache()
    {
        CGS_ASSERT_AT(0 == mpGuiCache, "NULL == mpGuiCache", CGS_ARTIST_FILE, 188);



        const CgsModule::Event* lpEvent;
        s32 liSize;
        for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liSize))
        {
            if (liEventId == KI_EVENT_GUI_CACHE)
            {
                const GuiEventCache* lpCacheEvent =
                    static_cast<const GuiEventCache*>(lpEvent);
                CGS_ASSERT_AT(0 != lpCacheEvent->mpCachePointer,
                    "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 198);
                mpGuiCache = lpCacheEvent->mpCachePointer;
                break;
            }
        }

        CGS_ASSERT_AT(0 != mpGuiCache, "NULL != mpGuiCache", CGS_ARTIST_FILE, 207);
    }

    // ================================================================================
    //  UpdateLoadResources -- load the package, then play it.
    // ================================================================================
    bool OnlinePreEvent::UpdateLoadResources()
    {
        CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 222);

        // The loaded arm returns inside the if (ARTIST branches to a shared `return false` tail).
        if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
        {
            mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_PRE_EVENT_MOVIE_RESOURCE],
                                           KI_APT_MOVIE_LEVEL);
            return true;
        }
        return false;
    }

    // ================================================================================
    //  UpdateRunning -- once the shown message's time is up, hide it and move on.
    // ================================================================================
    void OnlinePreEvent::UpdateRunning()
    {
        if (mMessageComponent.IsShowing())
        {
            if (!(mfTimeToRemove > mpGuiCache->GetTime()))
            {
                mfTimeToRemove = 0.0f;
                mMessageComponent.Hide();
                ++miCurrentFlyByIndex;
            }
        }
    }

    // ================================================================================
    //  UpdatePermanent
    // ================================================================================
    void OnlinePreEvent::UpdatePermanent()
    {
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            case KI_EVENT_CONTROLLER_INPUT_PRESSED:
                HandleControllerInputPressed(lpEvent);
                break;

            case KI_EVENT_PRE_EVENT_ADVANCE:
                SendStateEvent("ADVANCE");
                break;

            case KI_EVENT_NETWORK_DISCONNECTED:
                CGS_ASSERT_AT(mpGuiCache != 0, "mpGuiCache", CGS_ARTIST_FILE, 303);
                if (mpGuiCache->IsOnline())
                {
                    GuiOverlayRequest lLostConnectionOverlayReq;
                    lLostConnectionOverlayReq.Construct("OnLostConn");
                    mpStateInterface->OutputGuiEvent(lLostConnectionOverlayReq);
                }
                break;

            case KI_EVENT_APT_TRIGGER:
                HandleAptTriggers(lpEvent);
                break;

            case KI_EVENT_PRE_EVENT_FLY_BY:
            {
                const FlyByPayload* lpTrigger = static_cast<const FlyByPayload*>(lpEvent);
                mfTimeToRemove = lpTrigger->mfDisplayTime + mpGuiCache->GetTime();
                mMessageComponent.Show(mpGuiCache->GetPreEventInfo(miCurrentFlyByIndex));
                break;
            }

            default:
                break;
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // ================================================================================
    //  HandleControllerInputPressed -- the screen takes no input (0x824A10AC sends the event
    //  to the loop tail).
    // ================================================================================
    void OnlinePreEvent::HandleControllerInputPressed(const CgsModule::Event* /*lpEvent*/)
    {
    }

    // ================================================================================
    //  HandleAptTriggers
    // ================================================================================
    void OnlinePreEvent::HandleAptTriggers(const CgsModule::Event* lpEvent)
    {
        const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
            reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
        if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD)
        {
            mMessageComponent.HandleLoadNotification(lpTrigger->mpacComponentName);
        }
    }
}
