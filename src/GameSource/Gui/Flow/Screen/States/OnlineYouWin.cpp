// BrnGui::OnlineYouWin -- the online "you win" flow state.
//   class:BrnGui::OnlineYouWin
//
// Wait on the cached online post-event record (WF_WIN_RESULT): the local player's finisher
// row can advance the screen at once. Otherwise load the screen's movie, wait for its
// components, run the camera count-down (TAKING, the photo "Click" at the end) and hold the
// result (SHOWING) before advancing. Every frame a timed-out player ends the screen early.

#include "GameSource/Gui/Flow/Screen/States/OnlineYouWin.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/OnlineYouWin.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                          // CgsGui::GuiEventWrapper
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"     // StateInterface
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload
#include "GameShared/GameClasses/Language/CgsLanguageManager.h"              // ParameterFormatType
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"             // VariableEventQueue<18432,16>
#include "GameSource/Gui/BrnGuiCache.h"                                      // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                              // GuiRequestOnlinePhotoFinishEvent, E_GUIFLOW_SCREEN
#include "GameSource/Gui/BrnGuiShared.h"                                     // gGuiResourceIdentifier
#include "GameSource/Gui/Events/BrnGuiEventOnlinePostEvent.h"                // GuiEventOnlinePostEvent
#include "GameSource/Gui/SatNav/BrnGuiTracker.h"                             // GuiEventCachePointer (event 64)

#include <cmath>     // ceil
#include <cstring>   // strcmp
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
namespace BrnGui
{
namespace
{
    // The state in-queue is an 18KB variable event queue.
    typedef CgsModule::VariableEventQueue<18432, 16> YouWinInQueue;


    const u32 KU_YOU_WIN_RESOURCE_ID = 171;   // "ON_YOU_WIN"

    // The online stunt-run game modes (the three the mark-man screen gives its stunt-run
    // waiting line); this screen has nothing to show for them. Spelled as values because the
    // tree's GameStateModuleIO::EGameModeType is one mode short of the console's.
    bool IsStuntRunGameMode(s32 liGameMode)
    {
        return liGameMode == 14 || liGameMode == 12 || liGameMode == 17;
    }
}

const s32 OnlineYouWin::maiEventToObserve[2] = { KI_EVENT_APT_TRIGGER, KI_EVENT_GUI_CACHE };
const s32 OnlineYouWin::miNumEventsObserved  = 2;
const CgsGui::sResourceTuple OnlineYouWin::maResourcesToLoad[1] =
    { { KU_YOU_WIN_RESOURCE_ID, CgsGui::E_GUI_RESOURCETYPE_APT } };
const u32 OnlineYouWin::muNumResourcesToLoad = 1;
const f32 OnlineYouWin::KF_WIN_CHECK_DURATION = 2.0f;
const f32 OnlineYouWin::KF_POSING_DURATION    = 5.0f;
const f32 OnlineYouWin::KF_SHOWING_DURATION   = 2.0f;
const char OnlineYouWin::KAC_TIME_UNTILL_CLICK_TEXTFIELD_NAME[13] = "PhotoTime_mc";
const char OnlineYouWin::KAC_PHOTO_COMPONENT_NAME[18]             = "PhotoAnimation_mc";
const char OnlineYouWin::KAC_MODE_ANIMATOR[11]                    = "Pages_anim";
const char OnlineYouWin::KAC_TICK_ANIMATOR_NAME[15]               = "PhotoTime_anim";

// ---- OnEnter -------------------------------------------------------------------
// Listen on the two input events, forget the cache (UpdateGetCache latches it from event 64),
// zero both timers and build the count-down field, the photo icon and the two animators.
void OnlineYouWin::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    mpGuiCache    = 0;
    mfCurrentTime = 0.0f;
    mfTickTime    = 0.0f;
    mTimeUntillClickTextfield.Construct(KAC_TIME_UNTILL_CLICK_TEXTFIELD_NAME, mpStateInterface,
                                        KAC_PHOTO_COMPONENT_NAME);
    mPhotoComponent.Construct(KAC_PHOTO_COMPONENT_NAME, mpStateInterface, 0, 0);
    mModeAnimator.Construct(KAC_MODE_ANIMATOR, mpStateInterface, 0);
    mTickAnimator.Construct(KAC_TICK_ANIMATOR_NAME, mpStateInterface, KAC_PHOTO_COMPONENT_NAME);

    meInternalState = E_INTERNALSTATE_GETCACHE;
    mbUseCamera     = false;
}

// ---- OnLeave -------------------------------------------------------------------
// Stop listening, unbind the screen's movie (the empty name at level 3) and go inert.
void OnlineYouWin::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", KI_MOVIE_LEVEL);
    meInternalState = E_INTERNALSTATE_LEFT;
    mbUseCamera     = false;
}

// ---- Update --------------------------------------------------------------------
// The fall-through sub-state ladder: each rung re-stamps meInternalState and, when it
// completes, falls straight into the next in the same frame. GETCACHE always falls through.
// The permanent handler runs every frame (LEFT included) and the in-queue is cleared last.
void OnlineYouWin::Update()
{
    switch (meInternalState)
    {
        case E_INTERNALSTATE_GETCACHE:
            UpdateGetCache();
            // fall through

        case E_INTERNALSTATE_WF_WIN_RESULT:
            meInternalState = E_INTERNALSTATE_WF_WIN_RESULT;
            if (!UpdateWFWinResult())
            {
                break;
            }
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

        case E_INTERNALSTATE_TAKING:
            meInternalState = E_INTERNALSTATE_TAKING;
            if (!UpdateTaking())
            {
                break;
            }
            // fall through

        case E_INTERNALSTATE_SHOWING:
            meInternalState = E_INTERNALSTATE_SHOWING;
            UpdateShowing();
            break;

        case E_INTERNALSTATE_LEFT:
            break;

        default:
            // The console streams "Invalid internal state : " << state << "\n".
            // Streamed in place, as ARTIST builds it (cpp:166).
            CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                                 CGS_ARTIST_FILE, 166);
            break;
    }

    UpdatePermanent();
    mpInGuiEventQueue->Clear();
}

// ---- UpdateGetCache ------------------------------------------------------------
// Latch the cache from the first cache-pointer event in the in-queue. The stunt-run modes
// leave the screen as soon as the cache is known.
void OnlineYouWin::UpdateGetCache()
{
    CGS_ASSERT_AT(NULL == mpGuiCache, "NULL == mpGuiCache", CGS_ARTIST_FILE, 218);


    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        if (liEventId == KI_EVENT_GUI_CACHE)
        {
            const GuiEventCachePointer* lpCacheEvent = reinterpret_cast<const GuiEventCachePointer*>(lpEvent);
            CGS_ASSERT_AT(NULL != lpCacheEvent->mpCachePointer, "NULL != lpCacheEvent->mpCachePointer", CGS_ARTIST_FILE, 228);
            mpGuiCache = lpCacheEvent->mpCachePointer;
            if (IsStuntRunGameMode(mpGuiCache->GetGameMode()))
            {
                SendStateEvent("ADVANCE");
            }
            break;
        }
    }

    CGS_ASSERT_AT(NULL != mpGuiCache, "NULL != mpGuiCache", CGS_ARTIST_FILE, 243);
}

// ---- UpdateWFWinResult ---------------------------------------------------------
// For up to KF_WIN_CHECK_DURATION, look the local player up among the finishers of the
// cached online post-event record; a positive word +0x1C in that row advances the screen.
// When the wait runs out the screen moves on to its own resources.
bool OnlineYouWin::UpdateWFWinResult()
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 258);

    // ARTIST lays the timed body out first and the wait-over tail last (0x82487CFC): the positive test.
    if (mfCurrentTime < KF_WIN_CHECK_DURATION)
    {
        mfCurrentTime += mpGuiCache->GetTimeStep();

        s32 liIndex = 0;
        const GuiEventOnlinePostEvent* lpPostEventData = mpGuiCache->GetOnlinePostEventData();
        const EActiveRaceCarIndex lePlayerARCI = mpGuiCache->GetPlayerActiveRaceCarIndex();
        for (; liIndex < lpPostEventData->miNumPlayersFinishedEvent; ++liIndex)
        {
            if (lePlayerARCI == lpPostEventData->maRecords[liIndex].meActiveRaceCarIndex)
            {
                if (static_cast<s32>(lpPostEventData->maRecords[liIndex].miResultsTablePosition) > 0)
                {
                    SendStateEvent("ADVANCE");
                }
                break;
            }
        }

        CGS_ASSERT_AT(liIndex < lpPostEventData->miNumPlayersFinishedEvent,
                   "liIndex < lpPostEventData->miNumPlayersFinishedEvent", CGS_ARTIST_FILE, 280);
        return false;
    }

    mfCurrentTime = 0.0f;
    return true;
}

// ---- UpdateLoadResources -------------------------------------------------------
// Once the screen's package is loaded: bind its movie and wait for the mode animator and the
// photo icon to initialise.
bool OnlineYouWin::UpdateLoadResources()
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 301);

    // The loaded arm returns inside the if (ARTIST beq to the shared `return false` tail).
    if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
    {
        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[KU_YOU_WIN_RESOURCE_ID], KI_MOVIE_LEVEL);
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mModeAnimator.GetName());
        mpGuiCache->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, mPhotoComponent.GetName());
        return true;
    }
    return false;
}

// ---- UpdateWFInit --------------------------------------------------------------
// When the components are up: start the "OnlineRace" page, use the camera when one is
// attached and the local player is still connected (then show the photo icon), and ask for
// the photo finish.
bool OnlineYouWin::UpdateWFInit()
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/OnlineYouWin.cpp", 330 /* ARTIST 0x824A24A0 */);

    // Positive form: ARTIST's `return false` block sits last (0x824A2584), DWARF local lRequestPhoto (:340).
    if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
    {
        mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
        mModeAnimator.AddOutputAptViewState("apt_Transition", "OnlineRace", false);

        mbUseCamera = mpGuiCache->GetCamStatus() != 0 &&
                      !mpGuiCache->GetOnlinePlayerDisconnected(
                          static_cast<EActiveRaceCarIndex>(mpGuiCache->GetPlayerActiveRaceCarIndex()));
        if (mbUseCamera)
        {
            mPhotoComponent.SetState("Show");
        }

        GuiRequestOnlinePhotoFinishEvent lRequestPhoto;
        mpStateInterface->OutputGuiEvent(lRequestPhoto);
        return true;
    }
    return false;
}

// ---- UpdateTaking --------------------------------------------------------------
// The camera count-down. With the camera in use, every new whole second left ticks the
// animator and prints the number; when KF_POSING_DURATION is up the field is cleared and the
// icon goes to "Click".
bool OnlineYouWin::UpdateTaking()
{
    // DWARF's one local (lfCurrentTime): the clock, read once (ARTIST 0x82487D34) and carried
    // through the timestep add (`fadds f0,f13,f0` 0x82487D54) into the ceil argument.
    f32 lfCurrentTime = mfCurrentTime;
    // ARTIST 0x82487D40: `bge` to the elapsed arm, which sits after the counting arm.
    if (lfCurrentTime < KF_POSING_DURATION)
    {
        lfCurrentTime += mpGuiCache->GetTimeStep();
        mfCurrentTime = lfCurrentTime;
        if (mbUseCamera)
        {
            // FAKEMATCH (D20), kept as the verified baseline (recorded exact from x360 d90012aca). DWARF lists no local
            // for the ceil (lfCurrentTime is the only one), and the PS3 line table gives it no statement of its own
            // (OnlineYouWin.cpp:366 -> :369 -> :371 -> :373; the call sits at fpu/scalar.h:75). ARTIST calls ceil once
            // (0x82487D68) and reads the result three times (0x82487D74 compare, 0x82487D80 store, 0x82487DA0 fctiwz).
            // Without this temporary the XDK calls Ceil at each of the three uses and the function drops to 75.2.
            // Replace it only with a supported form that is also exact.
            const f32 lfSecondsLeft = rw::math::fpu::Ceil(KF_POSING_DURATION - lfCurrentTime);
            if (mfTickTime != lfSecondsLeft)
            {
                mfTickTime = lfSecondsLeft;
                mTickAnimator.AddOutputAptViewState("apt_Transition", "tick", false);
                mTimeUntillClickTextfield.SetLocalisedText(static_cast<s32>(lfSecondsLeft),
                                                           CgsLanguage::LanguageManager::E_FORMAT_INTEGER);
            }
        }
        return false;
    }

    mfCurrentTime = 0.0f;
    if (mbUseCamera)
    {
        mTimeUntillClickTextfield.ClearText();
        mPhotoComponent.SetState("Click");
    }
    return true;
}

// ---- UpdateShowing -------------------------------------------------------------
// Hold the result for KF_SHOWING_DURATION, then advance.
void OnlineYouWin::UpdateShowing()
{
    // The counting arm first (ARTIST 0x824AB718 bge to the advance arm).
    if (mfCurrentTime < KF_SHOWING_DURATION)
    {
        mfCurrentTime += mpGuiCache->GetTimeStep();
    }
    else
    {
        mfCurrentTime = 0.0f;
        SendStateEvent("ADVANCE");
    }
}

// ---- UpdatePermanent -----------------------------------------------------------
// Every frame: a timed-out player advances the screen. Otherwise, when the count-down
// field's movie reports loaded, re-push its stored text.
void OnlineYouWin::UpdatePermanent()
{
    CGS_ASSERT_AT(mpGuiCache, "mpGuiCache", CGS_ARTIST_FILE, 459);

    if (HasAnyoneTimedOut())
    {
        SendStateEvent("ADVANCE");
        return;
    }


    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        if (liEventId == KI_EVENT_APT_TRIGGER)
        {
            const CgsGui::GuiEventAptTriggerPayload* lpTrigger =
                reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
            if (lpTrigger->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_ONLOAD &&
                std::strcmp(lpTrigger->mpacComponentName, mTimeUntillClickTextfield.GetName()) == 0)
            {
                mTimeUntillClickTextfield.RefreshText();
                return;
            }
        }
    }
}

// ---- HasAnyoneTimedOut ---------------------------------------------------------
// True when any player in the cached online post-event record carries its timed-out flag.
bool OnlineYouWin::HasAnyoneTimedOut()
{
    // DWARF cpp:425 has only liIndex: the cache accessor is read in place (ARTIST
    // 0x82487E28 reads the count straight off the cache, 0x82487E38 the record base).
    for (s32 liIndex = 0; liIndex < mpGuiCache->GetOnlinePostEventData()->miNumPlayersInEvent; ++liIndex)
    {
        if (mpGuiCache->GetOnlinePostEventData()->maRecords[liIndex].mbHasTimedOut != 0)
        {
            return true;
        }
    }
    return false;
}
}
