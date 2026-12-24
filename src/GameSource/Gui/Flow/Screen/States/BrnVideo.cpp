// ===================================================================================
// BrnGui::Video -- the screen "video" flow state (FMV_VIDEO).
//   b5-decomp/src/GameSource/Gui/Flow/Screen/States/BrnVideo.cpp
//
//   OnEnter / Update / OnLeave, and the controller handler Update inlines.
// ===================================================================================
#include "GameSource/Gui/Flow/Screen/States/BrnVideo.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"               // GuiEventControllerInputPressed
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // VariableEventQueue<18432,16> (the in-queue view)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"         // CgsResource::ID::HashString
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"              // CgsSound::Playback::Name::MakeHash
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // GuiEventActivateCrashNav
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"                     // GuiEventShowHideHud (id 148)
#include "GameSource/Gui/BrnGuiVideoEvents.h"                             // GuiEventPlayVideo / GuiEventStopVideo
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Input/GameInputActions.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnVideo.cpp"

namespace BrnGui
{
namespace
{
    // The state IN-queue is an 18KB variable event queue (VariableEventQueue<18432,16>).
    typedef CgsModule::VariableEventQueue<18432, 16> VideoInQueue;


    // The two input events this state handles.
    const s32 KI_EVENT_CONTROLLER_ACTION = 6;

    // The controller action (payload word +4 of event 6) that skips the movie.

    // OnLeave unbinds the apt movie by re-issuing PlayAptMovie with the empty name.

    // { 1, 533, 12 }: the "front-end screen closed" record. The console leaves the payload
    // word unwritten.
    struct GuiEventScreenClosed_Video : public CgsGui::GuiEvent<533>
    {

        GuiEventScreenClosed_Video() {}
    };
}

const s32 Video::maiEventToObserve[2] = { KI_EVENT_CONTROLLER_ACTION, KI_EVENT_VIDEO_FINISHED };
const s32 Video::miNumEventsObserved   = 2;

// Listen for controller actions and the video-finished event, start in ENTERED, hide the HUD
// (channel 42) and stand the crash nav down (channel 40).
void Video::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    meSubState = E_SUBSTATE_ENTERED;

    GuiEventShowHideHud lShowHideHud;
    lShowHideHud.mbShow = false;
    mpStateInterface->OutputInternalState(lShowHideHud);

    GuiEventActivateCrashNav lActivateCrashNav;
    lActivateCrashNav.muActivate = 0u;
    lActivateCrashNav.muParam = 0;
    mpStateInterface->OutputGuiEvent(lActivateCrashNav);
}

// ENTERED: start the movie and move to VIDEO_PLAYING. Then, in either state, drain the
// in-queue: a controller action may skip the movie (the handler is inline in ARTIST, DWARF :117
// lpControllerEvent / :123 lStopVideoEvent); when it finishes, re-activate the crash nav,
// post screen-closed and go back. Any other sub-state asserts and only clears the queue.
void Video::Update()
{
    // DWARF BrnVideo.cpp:87 lpEvent, :88 liEventSize, :89 liEventId.
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;

    switch (meSubState)
    {
        case E_SUBSTATE_ENTERED:
        {
            GuiEventPlayVideo lPlayMovieEvent;   // DWARF :96
            lPlayMovieEvent.mVideo.Prepare();
            lPlayMovieEvent.mVideo.mVideoResourceId.Construct("Criterion");
            lPlayMovieEvent.mVideo.mSoundStreamName = CgsSound::Playback::Name("Criterion");
            lPlayMovieEvent.mVideo.mbKeepMemoryWhenFinished = false;
            mpStateInterface->OutputGuiEvent<GuiEventPlayVideo>(lPlayMovieEvent);
            meSubState = E_SUBSTATE_VIDEO_PLAYING;
        }
        // Falls through: the frame that starts the movie also drains the queue (ARTIST 0x824D0168).

        case E_SUBSTATE_VIDEO_PLAYING:
            liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
            while (lpEvent != 0)
            {
                switch (liEventId)
                {
                case KI_EVENT_CONTROLLER_ACTION:
                {
                    const CgsGui::GuiEventControllerInputPressed* lpControllerEvent =   // DWARF :117
                        reinterpret_cast<const CgsGui::GuiEventControllerInputPressed*>(lpEvent);
                    if (lpControllerEvent->miButtonId == E_GAMEINPUTACTIONS_GUI_SELECT)
                    {
                        GuiEventStopVideo lStopVideoEvent;
                        lStopVideoEvent.mVideo.Prepare();
                        mpStateInterface->OutputGuiEvent<GuiEventStopVideo>(lStopVideoEvent);
                    }
                    break;
                }
                case KI_EVENT_VIDEO_FINISHED:
                {
                    GuiEventActivateCrashNav lActivateCrashNav;   // DWARF :138
                    lActivateCrashNav.muActivate = 1u;
                    lActivateCrashNav.muParam = 0;
                    mpStateInterface->OutputGuiEvent(lActivateCrashNav);

                    GuiEventScreenClosed_Video lScreenClosed;
                    mpStateInterface->OutputGuiEvent(lScreenClosed);

                    SendStateEvent("GO_BACK");
                    break;
                }
                default:
                    // ARTIST streams the file and line it fails at (DWARF :150).
                    CGS_FAIL_STREAM_AT("Unexpected event received : " << liEventId << " in " << CGS_ARTIST_FILE
                                       << " at line " << 154 << "\n", CGS_ARTIST_FILE, 154);
                    break;
                }

                liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
            }
            break;

        default:
            CGS_FAIL_STREAM_AT("Unhandled state " << meSubState << " in Video::Update",
                               CGS_ARTIST_FILE, 167);   // PS3 cpp:163, after the event loop
            break;
    }

    mpInGuiEventQueue->Clear();
}

// Unbind the apt movie (PlayAptMovie with the empty name, level 3) and stop listening.
void Video::OnLeave()
{
    mpStateInterface->PlayAptMovie("", KI_MOVIE_LEVEL);
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
}
}
