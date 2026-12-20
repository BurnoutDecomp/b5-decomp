#include "GameSource/Gui/Flow/HUD/States/BrnBootVideos.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface (OutputGuiEvent/RegisterForEvents)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::VariableEventQueue (the in-queue)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"         // CgsResource::ID::HashString (resId = name hash)
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h" // GuiEventAptTriggerPayload (event 21)
#include "GameSource/Gui/BrnGuiVideoEvents.h"                             // BrnGui::GuiEventPlayVideo (508)
#include "GameSource/Gui/BrnGuiCache.h"                                    // GuiCache::GetTime (the EA-logo dwell)
#include "GameSource/Gui/BrnGuiShared.h"                                   // gGuiResourceIdentifier (the marketing screen name)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"                     // KI_EVENT_GUI_CACHE / KI_EVENT_VIDEO_FINISHED
#include "GameSource/Game/BrnGameModule.hpp"                          // gpBurnoutGame (soft-reboot query)
#include "GameShared/GameClasses/Core/CgsAssert.h"                     // CGS_ASSERT
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"               // CgsSound::Playback::Name::MakeHash (the video sound name)
#include <cstring>                                                         // strcmp (the Criterion sub-name match)
#define CGS_ARTIST_BRNBOOTVIDEOS_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnBootVideos.cpp"

// BrnGui::BootVideos -- reconstructed from ARTIST (Construct 0x824744B8 / OnEnter 0x824786B8 /
// Update 0x82478778 / OnLeave 0x82478D38). Plays the boot branding logos in sequence by asking the GUI
// StateInterface to play each video (the X360 emits OutputGuiEvent<BrnGui::GuiEventPlayVideo> with a
// VideoDefinition whose id = CgsResource::ID::HashString(name); StateInterface::PlayVideo is the wrapper)
// and advancing on the video-finished feedback (event 510).
//
// [SCOPED] The faithful-core sequence is reconstructed (LOADING -> EA logo -> Criterion -> DONE). The X360
// refinements are marked follow-ons: the soft-reboot skip (HasGameBeenSoftRebooted), the per-tick stop
// (event 6 + sub-id 49 -> StopVideo) + the minimum EA-logo dwell (GuiCache::GetTime >= start + 4.5s), the
// HD-vs-SD first-movie choice, and the Criterion sub-name ("EA_Criterion_Logo") match. The in-queue is a
// VariableEventQueue<18432,16> per the X360 (CgsGui::State stores it as the opaque InputBuffer::GuiEventQueue).

namespace BrnGui
{
    namespace
    {
        typedef CgsModule::VariableEventQueue<18432, 16> BootInQueue;


        // The boot GUI sub-ids/channels the X360 uses (BootVideos::Update @0x82478778).
        const s32 KI_EVENT_VIDEO_TICK     = 6;     // per-tick video notification (sub-id 49 = skip request)
        const s32 KI_VIDEO_TICK_SKIP_SUB  = 49;    // payload+4 == 49 -> the player asked to stop
        // DWARF BrnBootVideos.cpp:45..:47 lists three file constants (KF_HD_VIDEO_TIME_LENGTH, KF_LOGO_VIDEO_TIME_LENGTH,
        // KF_SKIP_TIME_LENGTH); ARTIST's .rdata holds the one this body reads, 4.5f at 0x8205ABF4 (after the observed-event
        // table), and the skip gate is the one that waits this long after the logo starts. The other two are unreferenced.
        const f32 KF_SKIP_TIME_LENGTH     = 4.5f;

        // The X360 payload of a GuiEventPlayVideo carries THREE things (boot audit F-P8b-5): the 64-bit
        // ID::HashString at +0x10, the Playback::Name::MakeHash SOUND name at +0x18, and the keep-memory byte
        // at +0x25 -- 1 for EAFranchise and 0 for Criterion, which is why the console does NOT tear the movie
        // allocator down between the two logos. ID::HashString ends `clrldi r3,r11,32`, so the id is
        // zero-extended (EAFranchise, 0xF4DE3E5C, has bit 31 set). Update builds each event in line, as DWARF does.
    }

    // The events this state observes (registered in OnEnter): DWARF BrnBootVideos.cpp:35 / :43. The order is the
    // image's: ARTIST .rdata 0x8205ABE0 holds { 6, 64, 510, 21 }.
    const s32 BootVideos::maiEventToObserve[4] =
        { KI_EVENT_VIDEO_TICK, KI_EVENT_GUI_CACHE, KI_EVENT_VIDEO_FINISHED, KI_EVENT_APT_TRIGGER };
    const s32 BootVideos::miNumEventsObserved = 4;

    void BootVideos::Construct(CgsID liId, CgsFsm::ScriptedFsm* lpFsm)
    {
        CgsGui::State::Construct(liId, lpFsm);
        mbIsVideoState = true;   // ARTIST 0x824744EC: stb r9(=1), 0x32(r31) -- overrides base Construct's zero
        meUpdateStage = E_UPDATE_STAGE_LOADING;
        mfHDVideoStartTime = 0.0f;
        mfLogoVideoStartTime = 0.0f;
        mpGuiCache = 0;
    }

    // @ 0x824786B8 -- register, drop the loading screen, and raise the black clear under
    // it (both posts asm-decoded; the old P8b "unresolved record" FLAG is paid off --
    // the 20-byte record is the ViewModule's case-25 ClearScreenBody, enable @ alpha 1.0,
    // NOT a string-carrying shape; the strlen concern belonged to the id-17..20 apt family).
    void BootVideos::OnEnter()
    {
        // No null guard (ARTIST calls straight through). The id-20 record is the header-inline
        // StopLoadingScreen; then the DWARF lClearScreen (cpp:100): black clear ON under the
        // loading screen's hide fade, so the logo fades in from black.
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);
        mpStateInterface->StopLoadingScreen();
        CgsGui::GuiEventClearScreenSet lClearScreen;
        lClearScreen.meClearScreen = CgsGui::GuiEventClearScreenSet::E_CLEAR_SCREEN_ACTIVE;
        lClearScreen.mfAlpha       = 1.0f;
        mpStateInterface->OutputViewState(lClearScreen);
    }

    // @ 0x82478D38 -- unregister and clear the level-1 apt movie (asm-decoded: the
    // {8, 18, 12, &"", 1} channel-41 record IS StateInterface::PlayAptMovie("", 1) --
    // the type-18 play-apt-movie record with the empty-string constant unk_820046A7 and
    // level 1; the old "unresolved -> unposted" FLAG is paid off).
    void BootVideos::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
        mpStateInterface->PlayAptMovie("", 1);   // {8,18,12,"",1} @0x82478D60-A8
    }

    void BootVideos::Update()
    {
        // DWARF BrnBootVideos.cpp:122 lpEvent, :123 liEventSize, :124 liEventId.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId;

        // @0x824787A4-C8 -- THE PRE-PASS, before the stage switch and on EVERY call: any
        // controller-pressed event carrying sub-id 49 is a skip request, and it is answered with a
        // StopVideo regardless of which stage we are in (DWARF :136 lpControllerPressedEvent, :141
        // lStopVideoEvent).
        for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
             lpEvent != 0;
             liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
        {
            if (liEventId == KI_EVENT_VIDEO_TICK)
            {
                const s32* lpiPayload = reinterpret_cast<const s32*>(lpEvent);
                if (lpiPayload[1] == KI_VIDEO_TICK_SKIP_SUB)
                {
                    BrnGui::GuiEventStopVideo lStopVideoEvent;
                    lStopVideoEvent.mVideo.Prepare();
                    mpStateInterface->OutputGuiEvent(lStopVideoEvent);
                }
            }
        }

        // ARTIST 0x824787EC: a jump table over the five stages, each with its own walk of the queue.
        switch (meUpdateStage)
        {
        case E_UPDATE_STAGE_LOADING:
        {
            // ARTIST82478824..880 checks the loading stage before reading its events.
            if (gpBurnoutGame->HasGameBeenSoftRebooted())
            {
                CgsGui::GuiEvent<70> lEvent;   // DWARF :395
                mpStateInterface->OutputGuiEvent(lEvent);
                meUpdateStage = E_UPDATE_STAGE_DONE;
                mpInGuiEventQueue->Clear();
                return;
            }
            for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
                 lpEvent != 0;
                 liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
            {
                switch (liEventId)
                {
                case KI_EVENT_VIDEO_TICK:
                case KI_EVENT_APT_TRIGGER:
                    break;
                case KI_EVENT_GUI_CACHE:
                {
                    // Boot resource/cache ready -> latch the cache (the dwell clock lives on it) and
                    // play the EA logo with the keep-memory byte set. DWARF :196 lpCacheEvent, :219
                    // lPlayMovieEvent.
                    const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
                    CGS_ASSERT_STREAM_AT(lpCacheEvent->mpCachePointer != 0, "Invalid cache in BootVideos::Update",
                        CGS_ARTIST_BRNBOOTVIDEOS_FILE, 197);
                    mpGuiCache = lpCacheEvent->mpCachePointer;
                    BrnGui::GuiEventPlayVideo lPlayMovieEvent;
                    lPlayMovieEvent.mVideo.Prepare();
                    lPlayMovieEvent.mVideo.mVideoResourceId.Construct("EAFranchise");
                    lPlayMovieEvent.mVideo.mSoundStreamName = CgsSound::Playback::Name("EAFranchise");
                    lPlayMovieEvent.mVideo.mbKeepMemoryWhenFinished = true;
                    mpStateInterface->OutputGuiEvent(lPlayMovieEvent);
                    meUpdateStage = E_UPDATE_STAGE_MAIN_EA_LOGO_MOVIE;
                    // @0x82478984 -- stamp the EA start time; the skip below is gated on it.
                    mfLogoVideoStartTime = mpGuiCache->GetTime();
                    break;
                }
                default:
                    CGS_FAIL_AT("Unhandled event id", CGS_ARTIST_BRNBOOTVIDEOS_FILE, 243);
                    break;
                }
            }
            mpInGuiEventQueue->Clear();
            return;
        }

        case E_UPDATE_STAGE_MAIN_HD_MOVIE:
        {
            for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
                 lpEvent != 0;
                 liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
            {
                switch (liEventId)
                {
                case KI_EVENT_GUI_CACHE:
                case KI_EVENT_VIDEO_TICK:
                case KI_EVENT_APT_TRIGGER:
                    break;
                case KI_EVENT_VIDEO_FINISHED:
                {
                    // DWARF :265 lPlayMovieEvent.
                    BrnGui::GuiEventPlayVideo lPlayMovieEvent;
                    lPlayMovieEvent.mVideo.Prepare();
                    lPlayMovieEvent.mVideo.mVideoResourceId.Construct("EAFranchise");
                    lPlayMovieEvent.mVideo.mSoundStreamName = CgsSound::Playback::Name("EAFranchise");
                    lPlayMovieEvent.mVideo.mbKeepMemoryWhenFinished = true;
                    mpStateInterface->OutputGuiEvent(lPlayMovieEvent);
                    mfLogoVideoStartTime = mpGuiCache->GetTime();
                    meUpdateStage = E_UPDATE_STAGE_MAIN_EA_LOGO_MOVIE;
                    break;
                }
                default:
                    CGS_FAIL_AT("Unhandled event id", CGS_ARTIST_BRNBOOTVIDEOS_FILE, 294);
                    break;
                }
            }
            mpInGuiEventQueue->Clear();
            return;
        }

        case E_UPDATE_STAGE_MAIN_EA_LOGO_MOVIE:
        {
            // Both events are live across the walk: ARTIST keeps the play event at r1+0x80 and the stop
            // event at r1+0xB0 (0x82478B70 / 0x82478B34), where the other stages' events share r1+0x80.
            BrnGui::GuiEventPlayVideo lPlayMovieEvent;
            BrnGui::GuiEventStopVideo lStopVideoEvent;
            for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
                 lpEvent != 0;
                 liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
            {
                switch (liEventId)
                {
                case KI_EVENT_GUI_CACHE:
                    break;
                case KI_EVENT_VIDEO_TICK:
                    // @0x82478B0C-48 -- the EA logo may only be skipped once it has been up for
                    // KF_SKIP_TIME_LENGTH seconds; before that the skip request is ignored.
                    if (mpGuiCache->GetTime() > mfLogoVideoStartTime + KF_SKIP_TIME_LENGTH)
                    {
                        const s32* lpiPayload = reinterpret_cast<const s32*>(lpEvent);
                        if (lpiPayload[1] == KI_VIDEO_TICK_SKIP_SUB)
                        {
                            lStopVideoEvent.mVideo.Prepare();
                            mpStateInterface->OutputGuiEvent(lStopVideoEvent);
                        }
                    }
                    break;
                case KI_EVENT_APT_TRIGGER:
                    break;
                case KI_EVENT_VIDEO_FINISHED:
                {
                    // EA-logo video finished -> the Criterion logo (keep-memory CLEAR: this is the last
                    // branding movie, so its memory is handed back). DWARF :316 lPlayMovieEvent.
                    lPlayMovieEvent.mVideo.Prepare();
                    lPlayMovieEvent.mVideo.mVideoResourceId.Construct("Criterion");
                    lPlayMovieEvent.mVideo.mSoundStreamName = CgsSound::Playback::Name("Criterion");
                    lPlayMovieEvent.mVideo.mbKeepMemoryWhenFinished = false;
                    mpStateInterface->OutputGuiEvent(lPlayMovieEvent);
                    meUpdateStage = E_UPDATE_STAGE_MAIN_CRITERION_LOGO_MOVIE;
                    break;
                }
                default:
                    CGS_FAIL_AT("Unhandled event id", CGS_ARTIST_BRNBOOTVIDEOS_FILE, 364);
                    break;
                }
            }
            mpInGuiEventQueue->Clear();
            return;
        }

        case E_UPDATE_STAGE_MAIN_CRITERION_LOGO_MOVIE:
        {
            for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
                 lpEvent != 0;
                 liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
            {
                switch (liEventId)
                {
                case KI_EVENT_GUI_CACHE:
                case KI_EVENT_VIDEO_TICK:
                    break;
                case KI_EVENT_APT_TRIGGER:
                {
                    // @0x82478C34-70 -- the event-21 transition-complete trigger for the marketing screen's
                    // component name ends the phase (DWARF :406 lpLoadNotification).
                    const CgsGui::GuiEventAptTriggerPayload* lpLoadNotification =
                        reinterpret_cast<const CgsGui::GuiEventAptTriggerPayload*>(lpEvent);
                    if (lpLoadNotification->meEventType == CgsGui::GuiEventAptTrigger::E_APT_EVENT_TRANSITION_COMPLETE
                        && std::strcmp(lpLoadNotification->mpacComponentName,
                                       gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_MARKETING_SCREEN]) == 0)
                    {
                        CgsGui::GuiEvent<70> lEvent;   // DWARF :411
                        mpStateInterface->OutputGuiEvent(lEvent);
                        meUpdateStage = E_UPDATE_STAGE_DONE;
                    }
                    break;
                }
                case KI_EVENT_VIDEO_FINISHED:
                {
                    CgsGui::GuiEvent<70> lEvent;
                    mpStateInterface->OutputGuiEvent(lEvent);
                    meUpdateStage = E_UPDATE_STAGE_DONE;
                    break;
                }
                default:
                    CGS_FAIL_AT("Unhandled event id", CGS_ARTIST_BRNBOOTVIDEOS_FILE, 430);
                    break;
                }
            }
            mpInGuiEventQueue->Clear();
            return;
        }

        case E_UPDATE_STAGE_DONE:
            break;

        default:
            CGS_FAIL_AT("Unhandled update state", CGS_ARTIST_BRNBOOTVIDEOS_FILE, 448);
            break;
        }

        mpInGuiEventQueue->Clear();
    }

    void BootVideos::GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                        u32* lpuNumberOfResources) const
    {
        // [follow-on] the X360 returns the boot-video resource tuple table; none needed for the movie path
        // (the MovieManager loads VIDEOLIST.BUNDLE itself), so the state requests no extra resources here.
        *lppResourceTuples = 0;
        *lpuNumberOfResources = 0;
    }
}
