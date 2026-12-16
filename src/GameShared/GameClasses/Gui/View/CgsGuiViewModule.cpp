#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderer.h"
#include "GameShared/GameClasses/Graphics/ImmediateMode/ImRenderBuffer/CgsIm3dRenderBuffer.h"
#include "GameShared/GameClasses/Gui/View/ParticleSystem2d/CgsBillboardRenderer.h"
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModule.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptCommunicator.h"   // AptCommunicator::SetCircleButtonAsSelect (view event 32)
#include "GameShared/GameClasses/Gui/CgsGuiEventAddLocalisedTextPointer.h"
#include "GameShared/GameClasses/Gui/CgsGuiEventTypeDefs.h"
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"   // GuiEventPlayAptMovie (DWARF CgsGuiViewModule.cpp:399)
#include "GameShared/GameClasses/Gui/CgsGuiEventLocalisedTextPointerRemoved.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiViewModule.h"
#include <cstring>
#define CGS_ARTIST_FILE_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/CgsGuiViewModule.cpp"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                    // CgsCore::SPrintf (the playing-movie record)
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // CgsDev::PerfMonCpu (the Update phase brackets)
#include "GameShared/GameClasses/Gui/View/CgsGuiViewModuleIO.h"            // ViewIO::InputBuffer / OutputBuffer (Update IO)
#include "GameShared/GameClasses/Gui/Model/Resources/CgsGuiResourceModuleIO.h" // GuiEventLoadNotification (the load-notification record)
#include "GameShared/GameClasses/Language/Resources/CgsLanguageResourceType.h" // CgsResource::LanguageResource (the string-table load)
#include "GameShared/GameClasses/Fonts/CgsFont.h"                          // CgsResource::Font (the loaded-font trace)
#include "rw/rwcore_structs.h"                                                // ResourceAllocatorRegistry
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // gpDebugPrint / gxMessageFilterFlags (the font trace)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm2dTransform.h" // Im2dTransform::GetDefault (ARTIST 0x830112D0)
#include "GameShared/GameClasses/Graphics/VertexDescriptors/CgsBasic2dColouredTexturedVertex.h" // the clear-quad vertices

// DWARF's file-scope `static KF_NUM_MILLISECONDS_PER_TIMER_TIME` (no `extern` in the dump: internal linkage); the 1000.0f
// literal ARTIST's Update loads at 0x828607A4 (.rdata 0x820E07DC).
static const f32 KF_NUM_MILLISECONDS_PER_TIMER_TIME = 1000.0f;

namespace CgsGui
{
    // ⛔ `struct CustomRendererManagerWiring` DELETED (2026-08-16).
    //
    // It was a locally-invented, declaration-only interface with three PURE VIRTUALS of
    // guessed signatures -- SetTextRenderer(void*), SetLanguageManager(void*),
    // SetExtraWiring(int) -- that SetCustomRendererManager reinterpret_cast the real
    // manager to before dispatching. That is a fabricated vtable laid over a live object:
    // the moment a real manager was installed it would have called slots 0/1/2 of an
    // interface that does not exist on it (slot 0 of a polymorphic class is the virtual
    // destructor), i.e. delete-then-two-wild-jumps. It only ever looked safe because
    // mpCustomRendererManager was hard-wired to 0 and the code never ran.
    //
    // The real base -- CgsGui::CustomRendererManager -- now lives in its DWARF home
    // (GameShared/.../CustomRenderer/CgsCustomRenderer.h), so the three wiring calls are
    // ordinary virtual calls on the real type with the real signatures:
    //   +0x38 SetTextRenderer(CgsGraphics::TextRenderer*)
    //   +0x3C SetLanguageManager(CgsLanguage::LanguageManager*)
    //   +0x40 SetReplaySerialiser(void*)

    namespace
    {
        // The view-state payload BODIES (the AddViewState writers queue the event body
        // -- the fields after the GuiEvent<N> 12-byte header; the X360 dispatch reads
        // the first payload field at +0). Local views of the CgsGuiStateInterface.h
        // GuiEvent bodies.
        struct ClearScreenBody  { s32 miMode; f32 mfAlpha; };
    }

    // ARTIST 0x827E2728 runs only the members' own constructors (the two base-module blocks at +0x10 / +0x118,
    // LanguageManager, the output queue's constructed flag at +0xDDC0, AptRenderHandler); every plain member is
    // seeded by Construct (0x828605A0), so no initialiser list names them.
    // ViewModule::ViewModule is implicit: DWARF CgsGuiViewModule.h:67 lists no declaration line.

    // Construct @0x828605A0 -- store order follows the guest body.
    void ViewModule::Construct(const char* lpcName, int liArg2, f32 lfAspectRatio,
                               const RGBA* lpAlternateTextColours, int liNumAlternateColours)
    {
        (void)lpcName;
        (void)liArg2;

        // ARTIST 0x828605A0 stores mePrepareStage / meReleaseStage here
        // (0x828606B8 `stwx r29,r31,r9` with r9 = +0xDED0, 0x828606C8 `stwx r7,r31,r8` = 5 at +0xDED4); it never
        // stores mpcLoadingMovieName or miLoadingScreenLevel, so the two parameters naming them are unused.
        CgsModule::ModuleSingleBuffered::Construct();
        mLanguageManager.Construct();

        // ARTIST 0x828605D0..5F4 inlines ImRendererSet::Construct before
        // AptAux retains its address: real camera defaults, null slots 0/2/3/4,
        // and the original untouched slot 1.
        mImRenderers.Construct();
        mTextRenderer.Construct();

        // The inlined FontCollection::Construct (the guest seeds the three slot pairs
        // from the default-handle sentinel dword_8305F174/_8305F178).
        mFonts.Construct();

        mAptAux.Construct(
            &mImRenderers,
            &mTextRenderer,
            &mLanguageManager,
            &mFonts,
            lfAspectRatio,
            lpAlternateTextColours,
            liNumAlternateColours);

        // Clear the custom-renderer mirror the render handler holds (guest +58596 ==
        // mRenderHandler+0xB4).
        mAptAux.mRenderHandler.SetCustomRendererManager(0);

        // Statement order from the PS3 line table (CgsGuiViewModule.cpp lines 95 / 96 / 98 / 100 / 102..107 / 109 /
        // 110 / 120..122): the two stage stores, the manager, the flash flag, the six timers, the clear-screen pair,
        // then the loop over the playing-movie names (DWARF local liMovie, CgsGuiViewModule.cpp:59).
        mePrepareStage = E_PREPARESTAGE_START;
        meReleaseStage = E_RELEASESTAGE_DONE;
        mpCustomRendererManager = 0;
        mbUpdateFlash = true;
        mfHack_LastValidTimeStep = 0.0f;
        mfCurrentTime = 0.0f;
        mfLastUpdateTime = 0.0f;
        mfLastRenderTime = 0.0f;
        mfUpdateTimeDelta = 0.0f;
        mfRenderTimeDelta = 0.0f;
        mbClearScreenEnabled = true;
        mfClearScreenAlpha = 1.0f;
        for (s32 liMovie = 0; liMovie < KI_NUM_MOVIE_LEVELS; liMovie++)
        {
            std::memset(macCurrentlyPlayingMovies[liMovie], 0, sizeof(macCurrentlyPlayingMovies[liMovie]));
        }
        mOutputEventQueue.Construct();
        // The guest tail store `*(this+4) = 1` is CgsModule::mbIsNewModule = true --
        // NOT the prepare stage (the base's stage stores go to +8: ARTIST
        // ModuleSingleBuffered::Prepare @0x8286E824 `li r11,2; stw r11,8(r31)`), so
        // +4 is the bool right after the vptr. The ViewModule is a NEW-module type:
        // its IO buffers arrive as Update/Render ARGUMENTS from the owner (GuiModule),
        // so the base Prepare skips every owned-buffer stage (each is gated on
        // !mbIsNewModule) and falls straight through to DONE. Without this store the
        // base Prepare dead-ends in CreateInputDataStructure's null placeholder and
        // ViewModule::Prepare can never complete.
        mbIsNewModule = true;
    }

    bool ViewModule::Prepare(CgsMemory::HeapMalloc* lpHeap,
                             rw::IResourceAllocator* lpResAlloc,
                             CgsMemory::HeapMalloc* lpLanguageHeap,
                             CgsMemory::LinearMalloc* lpLinear)
    {
        (void)lpResAlloc;
        (void)lpLinear;

        // The engine's stage idiom (ARTIST 0x82858448): every arm stores its own stage first, then does its work and
        // falls through; the jump table sends stage 3 (E_PREPARESTAGE_MOVIE, release-side only in this build) to the
        // "Unknown prepare stage" assert (0x82858538).
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage = E_PREPARESTAGE_START;
            mOutputEventQueue.Prepare();
            // fall through
        case E_PREPARESTAGE_MANAGER:
            mePrepareStage = E_PREPARESTAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;
            // fall through
        case E_PREPARESTAGE_LANGUAGE:
            mePrepareStage = E_PREPARESTAGE_LANGUAGE;
            if (!mLanguageManager.Prepare(lpLanguageHeap))
                return false;
            // fall through
        case E_PREPARESTAGE_APT:
            mePrepareStage = E_PREPARESTAGE_APT;
            if (!mAptAux.Prepare(lpHeap))
                return false;
            // fall through
        case E_PREPARESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_DONE;
            meReleaseStage = E_RELEASESTAGE_START;
            return true;
        default:
            CGS_FAIL_AT("Unknown prepare stage", CGS_ARTIST_FILE_CPP, 203);
            return false;
        }
    }

    bool ViewModule::Release()
    {
        // The stage idiom (ARTIST 0x82858568): each arm stores its own stage first; LANGUAGE advances with the
        // post-increment helper 0x828474A0 (0x8285861C), the others store the next stage by falling through.
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
            meReleaseStage = E_RELEASESTAGE_START;
            mOutputEventQueue.Release();
            // fall through
        case E_RELEASESTAGE_APT:
            meReleaseStage = E_RELEASESTAGE_APT;
            if (!mAptAux.Release())
                return false;
            // fall through
        case E_RELEASESTAGE_MOVIE:
            meReleaseStage = E_RELEASESTAGE_MOVIE;
            // fall through
        case E_RELEASESTAGE_LANGUAGE:
            meReleaseStage = E_RELEASESTAGE_LANGUAGE;
            if (!mLanguageManager.Release())
                return false;
            meReleaseStage++;
            // fall through
        case E_RELEASESTAGE_MANAGER:
            meReleaseStage = E_RELEASESTAGE_MANAGER;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_RELEASESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_DONE;
            mePrepareStage = E_PREPARESTAGE_START;
            return true;
        default:
            CGS_FAIL_AT("Unknown release stage", CGS_ARTIST_FILE_CPP, 287);
            return false;
        }
    }

    // ARTIST 0x828474A0: the release-stage post-increment (CgsGuiViewModule.h:340), asserting it never runs past DONE.
    ViewModule::EReleaseStage operator++(ViewModule::EReleaseStage& lreStage, int)
    {
        const ViewModule::EReleaseStage lePrevious = lreStage;
        lreStage = static_cast<ViewModule::EReleaseStage>(lreStage + 1);
        CGS_ASSERT_AT(lreStage <= ViewModule::E_RELEASESTAGE_DONE,
                      "leEnumIndex <= ViewModule::E_RELEASESTAGE_DONE", CGS_ARTIST_FILE, 340);
        return lePrevious;
    }

    // Destruct @0x82858688.
    void ViewModule::Destruct()
    {
        mLanguageManager.Destruct();
        mOutputEventQueue.Release();
        // AptAux::Destruct (DWARF CgsAptAux.cpp:397) clears the singleton and AptDataHandler::Destruct
        // (CgsAptDataHandler.cpp:91) its allocator, AptAux +0x410 == ViewModule +0xE420 (0x828586C4 / 0x828586C8).
        mAptAux.Destruct();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // Update @0x82860708 -- the per-frame view drive: clear the output event queue,
    // dispatch the incoming view-state events under the input read lock, advance the
    // update-time bookkeeping, then (when the flash update is enabled) tick the Apt
    // host by the elapsed milliseconds. The IO buffer stacks ride the module
    // scheduler signature; the X360 body never touches them.
    void ViewModule::Update(ViewIO::IOBufferStack* lpInStack,
                            ViewIO::IOBufferStack* lpOutStack,
                            const ViewIO::InputBuffer* lpInput,
                            ViewIO::OutputBuffer* lpOutput)
    {
        (void)lpInStack;
        (void)lpOutStack;

        mOutputEventQueue.CgsModule::VariableEventQueue<256, 16>::Clear();

        lpInput->LockForRead();
        lpOutput->LockForWrite();

        CgsDev::PerfMonCpu::StartMonitor(miViewProcessIncomingEventsPM);
        ProcessIncomingViewEvents(lpInput->GetViewStateQueue(), lpOutput);
        CgsDev::PerfMonCpu::StopMonitor(miViewProcessIncomingEventsPM);

        lpInput->UnlockForRead();

        // DWARF's one local is luElapsedTime (CgsGuiViewModule.cpp:353), unsigned: ARTIST converts the delta with
        // fctidz / stfiwx (0x828607AC) and hands the word to AptAux::Update.
        mfCurrentTime += mfHack_LastValidTimeStep;
        mfUpdateTimeDelta = mfCurrentTime - mfLastUpdateTime;
        mfLastUpdateTime = mfCurrentTime;
        const u32 luElapsedTime = static_cast<u32>(mfUpdateTimeDelta * KF_NUM_MILLISECONDS_PER_TIMER_TIME);

        CgsDev::PerfMonCpu::StartMonitor(miAptAuxUpdatePM);
        if (mbUpdateFlash)
            mAptAux.Update(luElapsedTime);
        CgsDev::PerfMonCpu::StopMonitor(miAptAuxUpdatePM);

        lpOutput->UnlockForWrite();
    }

    // ProcessIncomingViewEvents @0x8285FCE8 -- route each queued view-state event by
    // id. Unhandled ids fall through silently (the X360 default case is empty).
    void ViewModule::ProcessIncomingViewEvents(const GuiEventQueueBase<65536, 16>* lpEvents,
                                               ViewIO::OutputBuffer* lpOutput)
    {
        // DWARF CgsGuiViewModule.cpp:476 lpEvent, :477 liSize, :478 liId: all three are filled by GetFirstEvent /
        // GetNextEvent, ARTIST stores nothing before the first call (0x8285FD10).
        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liEventId =
            lpEvents->CgsModule::VariableEventQueue<65536, 16>::GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent != 0)
        {
            switch (liEventId)
            {
            // The case groups follow ARTIST's code order (0x8285FE70 Apt events, 0x8285FE88 clear screen, 0x8285FED4
            // language, 0x8285FEF0 / 0x8285FF18 the font debug keys, 0x8285FF44 load, 0x8285FF60 unload, 0x8285FF70 time
            // step, 0x8285FF84 the global flag).
            case 17:
            case 18:
            case 19:
            case 20:
                ProcessIncomingAptEvent(lpEvent, liSize, liEventId);
                break;

            case 25:
            {
                const ClearScreenBody* lpBody =
                    reinterpret_cast<const ClearScreenBody*>(lpEvent);
                if (lpBody->miMode == 0)
                {
                    mbClearScreenEnabled = true;
                    SetClearScreenAlpha(lpBody->mfAlpha);
                }
                else if (lpBody->miMode == 1)
                {
                    mbClearScreenEnabled = false;
                }
                else
                {
                    CGS_FAIL_AT("Unhandled enum", CGS_ARTIST_FILE_CPP, 517);
                }
                break;
            }

            case 10:
            case 11:
            case 12:
                ProcessIncomingLanguageEvent(lpEvent, liSize, liEventId, lpOutput);
                break;

            case 61:
                mAptAux.DebugRotateToNextFontEffect();
                break;

            case 62:
            {
                const f32* lpSpacingEvent = reinterpret_cast<const f32*>(lpEvent);
                CGS_ASSERT_AT(lpSpacingEvent != 0, "lpSpacingEvent", CGS_ARTIST_FILE_CPP, 545);
                mAptAux.DebugChangeFontSpacing(*lpSpacingEvent);
                break;
            }

            case 14:
                // The load notification routes through the virtual (guest vtbl slot
                // +0x50), so the BrnGui::ViewModule override handles a FLAPT load.
                // ⭐ [hud F4 2026-09-06] the explicit custom-renderer forward that used to
                // sit here is GONE -- it is subsumed by the console's own per-event tail
                // forward at the bottom of this loop, which is now restored. Keeping both
                // would deliver every case-14 notification to the manager TWICE.
                ProcessIncomingLoadNotification(lpEvent);
                break;

            case 15:
                ProcessIncomingUnloadRequestNotification(lpEvent);
                break;

            case 26:
            {
                const f32 lfTimeStep = *reinterpret_cast<const f32*>(lpEvent);
                if (lfTimeStep > 0.0f)
                    mfHack_LastValidTimeStep = lfTimeStep;
                break;
            }

            case 32:
                // ARTIST 0x8285FF84 raises the byte 0x8305A6DC (AptCommunicator::mbCircleButtonAsSelect, which
                // sMethod_GetCircleButtonAsSelect 0x82849960 reads) through DWARF's SetCircleButtonAsSelect.
                mAptAux.GetAptCommunicatorInstance()->SetCircleButtonAsSelect(true);
                break;

            // ⭐ [hud F4 2026-09-06] the 204/212/213/214/215/223 case block that stood here
            // is GONE, and its absence is the console's shape: ProcessIncomingViewEvents
            // @0x8285FCE8 has NO case label for any of them (its switch is 10/11/12, 14, 15,
            // 17-20, 25, 26, 32, 61, 62 and nothing else). They reach
            // BrnGui::CustomRendererManager::RecvEvent through the per-event TAIL FORWARD
            // below, which every view event rides -- so a bring-up case list here was both
            // redundant with the restored tail and, worse, the reason a record type that
            // lacked a label never reached the renderer even after GuiModule bridged it.

            default:
                break;
            }

            // ⭐⭐ [hud F4 2026-09-06] THE CONSOLE'S PER-EVENT MANAGER FORWARD, RESTORED.
            // Guest tail of the loop body @0x8285FCE8, three instructions after the switch:
            //     if ( *v10 ) (*(**v10 + 16))(*v10, v8, v9);   // v10 == view + 57352
            // i.e. EVERY view event, whatever its id and whether or not the switch above
            // handled it, is handed to the installed custom-renderer manager's virtual
            // RecvEvent(event, id). This is the ONLY path by which a GUI state's channel-41
            // view-state record reaches a HUD render component, and it had been replaced by
            // a hand-maintained case list (deleted above).
            // ⚠️ NO DOUBLE DELIVERY with the module-pump forward in
            // BrnGui::GuiModule::DispatchInboundGuiEvents (the PC seat deviation flagged
            // below): the two queues are disjoint streams. The module inbound queue carries
            // the game-side GUI events (537 the ticker, 64 the cache bind, 571 ...); this
            // view queue carries the resource notifications (14/15), the direct 18/26 posts
            // and the channel-41 bridge output. Nothing rides both.
            if (mpCustomRendererManager != 0)
            {
                mpCustomRendererManager->RecvEvent(lpEvent, liEventId);
            }

            liEventId = lpEvents->CgsModule::VariableEventQueue<65536, 16>::GetNextEvent(
                lpEvent, &lpEvent, &liSize);
        }
    }

    // ProcessIncomingAptEvent @0x8285EAE8 -- the apt view events.
    // DWARF CgsGuiViewModule.cpp:393.. `ProcessIncomingAptEvent(const CgsModule::Event* lpEvent, int32_t liSize, int32_t liId)`:
    // ARTIST reads the id from r6, so liSize (r5) is a real parameter that the body never uses.
    void ViewModule::ProcessIncomingAptEvent(const void* lpEvent, s32 liSize, s32 liEventId)
    {
        (void)liSize;
        switch (liEventId)
        {
        case 17:
            CGS_FAIL_AT(
                "This should never happen - we have a message for Apt View, seriously that's mental!", CGS_ARTIST_FILE_CPP, 393);
            break;

        case 18:
        {
            // DWARF CgsGuiViewModule.cpp:399 lpPlayMovieEvent, :400 lStrStream (the streamed assert).
            const GuiEventPlayAptMovie* lpPlayMovieEvent =
                static_cast<const GuiEventPlayAptMovie*>(lpEvent);

            CGS_ASSERT_STREAM_AT(lpPlayMovieEvent->mpacMovieName != 0,
                       "Invalid movie to play in ViewModule::ProcessIncomingAptEvent", CGS_ARTIST_FILE_CPP, 400);
            CGS_ASSERT_AT(lpPlayMovieEvent->miLevelNum >= 0 && lpPlayMovieEvent->miLevelNum < KI_NUM_MOVIE_LEVELS,
                       "lpPlayMovieEvent->miLevelNum >= 0 && lpPlayMovieEvent->miLevelNum < KI_NUM_MOVIE_LEVELS", CGS_ARTIST_FILE_CPP, 403);
            CGS_ASSERT_AT(std::strlen(lpPlayMovieEvent->mpacMovieName) < 31,
                       "strlen( lpPlayMovieEvent->mpacMovieName ) < KI_MOVIE_NAME_LEN-1", CGS_ARTIST_FILE_CPP, 405);

            // Record the movie now playing on the level (GetMovieNameByLevel reads it).
            if (std::strlen(lpPlayMovieEvent->mpacMovieName) > 1)
            {
                // ARTIST 0x8285EC68 passes the movie name itself as SPrintf's format (r5 still holds
                // mpacMovieName from the strlen at 0x8285EC24; no "%s" literal is loaded).
                CgsCore::SPrintf(macCurrentlyPlayingMovies[lpPlayMovieEvent->miLevelNum], 32,
                                 lpPlayMovieEvent->mpacMovieName);
            }

            mAptAux.LoadFlashAnimation(lpPlayMovieEvent->mpacMovieName, lpPlayMovieEvent->miLevelNum);
            break;
        }

        case 19:
        {
            // DWARF CgsGuiViewModule.cpp:429: post the loading-screen state (type 33) onto the output queue.
            GuiEventLoadingScreenState lLoadingScreenState;
            lLoadingScreenState.mbIsVisible = true;
            mOutputEventQueue.AddGuiEvent(lLoadingScreenState);
            break;
        }

        case 20:
        {
            // DWARF CgsGuiViewModule.cpp:444 (ARTIST 0x8285ECB0: its own block, the stored byte is 0).
            GuiEventLoadingScreenState lLoadingScreenState;
            lLoadingScreenState.mbIsVisible = false;
            mOutputEventQueue.AddGuiEvent(lLoadingScreenState);
            break;
        }

        default:
            CGS_FAIL_AT("Unexpected event sent to ViewModule::ProcessIncomingAptEvent", CGS_ARTIST_FILE_CPP, 453);
            break;
        }
    }

    // X360 @0x8285ED00. Event 10 formats the {Apt name, view key, format, value}
    // body at +0/+4/+8/+0xC; 11 asserts as unsupported; 12 registers or removes the
    // caller-owned text pointer and posts the typed removal notification on removal.
    void ViewModule::ProcessIncomingLanguageEvent(const void* lpEvent, s32 liSize,
                                                  s32 liEventId,
                                                  ViewIO::OutputBuffer* lpOutput)
    {
        (void)liSize;
        (void)lpOutput;

        switch (liEventId)
        {
        case 10:
        {
            // DWARF CgsGuiViewModule.cpp:628 lpLocaliseEvent / :630 lLocalisedString; ARTIST loads the
            // payload at +0 / +4 (Apt name, view key), +8 (format) and +0xC (time) of the event.
            const GuiEventUpdateLocalisedCpt* lpLocaliseEvent =
                static_cast<const GuiEventUpdateLocalisedCpt*>(lpEvent);
            CgsUnicode::CgsUtf8 lLocalisedString[GuiEventUpdateLocalisedCpt::KU_MAX_STRING_LENGTH];

            switch (lpLocaliseEvent->meFormatType)
            {
            case E_LOCALISEFORMAT_TIME_MINS_AND_SECS:
                mLanguageManager.FormatMinutesAndSecondsString(
                    lLocalisedString, lpLocaliseEvent->mfTimeInSecs, GuiEventUpdateLocalisedCpt::KU_MAX_STRING_LENGTH);
                break;
            case E_LOCALISEFORMAT_TIME_SECS:
                mLanguageManager.FormatSecondsString(
                    lLocalisedString, lpLocaliseEvent->mfTimeInSecs, GuiEventUpdateLocalisedCpt::KU_MAX_STRING_LENGTH);
                break;
            default:
                CGS_FAIL_AT("Undefined format type for localised value", CGS_ARTIST_FILE_CPP, 654);
                break;
            }

            // Cast evidence: DWARF types lLocalisedString as UnicodeBuffer::CgsUtf8[128] (CgsGuiViewModule.cpp:630,
            // CgsUtf8 = uint8_t) and AptAux::UpdateFlashComponent's third parameter as `const char *`
            // (CgsAptAux.h); the console passes the buffer's address (the buffer at r1+0x60, ARTIST 0x8285EE0C) unchanged.
            AptAux::UpdateFlashComponent(&mAptAux, lpLocaliseEvent->macName,
                                          lpLocaliseEvent->macVariable, reinterpret_cast<const char*>(lLocalisedString), false);
            break;
        }

        case 11:
            CGS_FAIL_AT("E_GUI_ADD_LOCALISED_TEXT event is no longer supported", CGS_ARTIST_FILE_CPP, 671);
            break;

        case 12:
        {
            // DWARF CgsGuiViewModule.cpp:677 lpAddLocalisedTextPointer, :687 lPointerRemovedEvent.
            const GuiEventAddLocalisedTextPointer* lpAddLocalisedTextPointer =
                static_cast<const GuiEventAddLocalisedTextPointer*>(lpEvent);

            // The native consumer maps marker 0 to add and nonzero to remove (ARTIST 0x8285ED64: the add
            // arm falls through, bne to the removal arm). The producers UpdateDownloadingTOS (0x82566320)
            // and AnswerAgreeTOS (0x82566478) provide those two values respectively.
            if (lpAddLocalisedTextPointer->miMarker == 0)
            {
                // AddStringPointer stores this caller-owned text pointer; it does not copy it.
                mLanguageManager.AddStringPointer(lpAddLocalisedTextPointer->macId,
                    lpAddLocalisedTextPointer->mpText);
            }
            else
            {
                mLanguageManager.RemoveStringPointer(lpAddLocalisedTextPointer->macId);

                GuiEventLocalisedTextPointerRemoved lPointerRemovedEvent;
                lPointerRemovedEvent.SetStringRemoved(lpAddLocalisedTextPointer->macId);
                mOutputEventQueue.CgsModule::VariableEventQueue<256, 16>::AddEvent(
                    &lPointerRemovedEvent, 13, 4);
            }
            break;
        }

        default:
            CGS_FAIL_AT("Unexpected type sent to ViewModule::ProcessIncomingLanguageEvent", CGS_ARTIST_FILE_CPP, 701);
            break;
        }
    }
    // =========================================================================
    // ⭐⭐ ProcessIncomingUnloadRequestNotification @0x828586E8 -- THE OTHER HALF of the
    // load notification above, and until this wave it was an EMPTY BODY: the notification
    // was already routed here (view dispatch case 15) and then thrown away. A silent-drop
    // stub in the exact shape this project keeps getting bitten by -- it compiled, linked,
    // ran, and lost every un-registration.
    //
    // WHAT THE DROP COST, MEASURED 2026-08-28: entering a screen that releases an apt
    // bundle and then RE-ENTERING it crashed the game. AddAptData is idempotent BY NAME
    // (it returns the already-registered header), so with nothing ever removing an entry,
    // the reload handed the Apt linker the STALE header from the freed bundle --
    // AptCharacterAnimation::IncCharacterList then walked a dead character list. The whole
    // fix is the three statements the console has and this body did not.
    //
    // The X360 body:
    //   assert(a2, "Invalid event in ViewModule::ProcessIncomingUloadNotification");  // :723 (sic)
    //   assert(a2[2], "Invalid filename sent to ViewModule::ProcessIncomingUnloadRequestNotification"); // :726
    //   if ((unsigned)(a2[0] - 4) <= 3) AptDataHandler::RemoveAptData(this + 57372, a2[2]);
    // -- i.e. the SAME request-type 4..7 apt family the load arm handles, keyed by the
    // notification's muFileNameHash (GuiResourceModule::AddToBundleLoadQueue hashes the bare
    // movie name into it with the same CgsHash::CalculateHash the header registration uses,
    // so the two keys are the same key). `this + 57372` is the embedded AptAux's data
    // handler, reached by name here.
    // =========================================================================
    void ViewModule::ProcessIncomingUnloadRequestNotification(const void* lpEvent)
    {
        // DWARF CgsGuiViewModule.cpp:723 / :726 lStrStream (streamed asserts), :725 lpUnloadNotification; ARTIST
        // 0x82858780 reads the event's words with no null guard after the :723 assert.
        CGS_ASSERT_STREAM_AT(lpEvent != 0,
                   "Invalid event in ViewModule::ProcessIncomingUloadNotification", CGS_ARTIST_FILE_CPP, 723);   // :723 (X360 spelling)

        const GuiEventUnloadRequestNotification* lpUnloadNotification =
            static_cast<const GuiEventUnloadRequestNotification*>(lpEvent);

        CGS_ASSERT_STREAM_AT(lpUnloadNotification->muFileNameHash != 0,
                   "Invalid filename sent to ViewModule::ProcessIncomingUnloadRequestNotification", CGS_ARTIST_FILE_CPP, 726);  // :726

        // ARTIST 0x828587E4..0x828587F0 tests the request type with one range compare (type - 4 <= 3): the four Apt
        // request types APT .. FLAPT_HD_BUNDLE (the load arm handles the same family).
        switch (lpUnloadNotification->meRequestType)
        {
        case E_GUI_RESOURCETYPE_APT:
        case E_GUI_RESOURCETYPE_APT_LOADING_SCREEN:
        case E_GUI_RESOURCETYPE_APT_PERSISTENT:
        case E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE:
            mAptAux.mAptDataHandler.RemoveAptData(lpUnloadNotification->muFileNameHash);
            break;
        default:
            break;
        }
    }

    // GetMovieNameByLevel @0x824EBCA8. The guest arithmetic `32*(liLevel+1783) + this`
    // is exactly &macCurrentlyPlayingMovies[liLevel] (the array sits at [c:+57056] ==
    // 32*1783, stride 32); DWARF declares the const char* return.
    const char* ViewModule::GetMovieNameByLevel(int liLevel) const
    {
        CGS_ASSERT_AT(liLevel >= 0 && liLevel < KI_NUM_MOVIE_LEVELS,
            "liLevel>=0 && liLevel < KI_NUM_MOVIE_LEVELS",
                CGS_ARTIST_FILE, 498 /* ARTIST 0x824EBCDC */);

        return macCurrentlyPlayingMovies[liLevel];
    }

    void ViewModule::SetClearScreenAlpha(f32 lfAlpha)
    {
        CGS_ASSERT_AT(lfAlpha >= 0.0f && lfAlpha <= 1.0f,
            "lfAlpha>=0.0f && lfAlpha <= 1.0f",
                CGS_ARTIST_FILE, 482 /* ARTIST 0x82847544 */);
        mfClearScreenAlpha = lfAlpha;
    }

    // SetCustomRendererManager @0x824EBBF8. Install the manager, wire the module
    // sub-systems into it (three vtable dispatches, the manager pointer re-read from
    // the member slot before each call, matching the asm `lwz r3,0(r31)`), then mirror
    // the pointer into the render handler's slot (guest +58596 == mRenderHandler+0xB4).
    void ViewModule::SetCustomRendererManager(CustomRendererManager* lpCustomRendererManager,
                                              int liArg3, void* lpReplaySerialiser)
    {
        (void)liArg3;   // guest r5: never read by the X360 body (GuiModule passes 10)

        // ARTIST 0x824EBC10..0x824EBC38: the failed assert falls through to the stores (the epilogue is
        // shared; there is no early return after EndAssert 0x824EBC34).
        CGS_ASSERT_AT(lpCustomRendererManager != 0, "lpCustomRendererManager", CGS_ARTIST_FILE, 376);

        mpCustomRendererManager = lpCustomRendererManager;

        // Guest re-reads the member slot before each call (`lwz r3, 0(r31)`), so the three
        // dispatches all go through mpCustomRendererManager, not the argument.
        mpCustomRendererManager->SetTextRenderer(&mTextRenderer);           // +0x38
        mpCustomRendererManager->SetLanguageManager(&mLanguageManager);     // +0x3C
        mpCustomRendererManager->SetReplaySerialiser(lpReplaySerialiser);   // +0x40

        // Mirror into the render handler (guest +58596 == mRenderHandler+0xB4). ⭐ THIS is
        // the store AptCallbackCustom::ControlRender reads on every custom-control draw.
        mAptAux.mRenderHandler.SetCustomRendererManager(mpCustomRendererManager);
    }

    // RenderBlackScreen @0x82858988 -- when the clear screen is enabled (+0xE000), draw
    // the alpha-modulated black clear quad through the Im2d command buffer: open a render
    // block, install the shared transform at flt_830112D0, bind the frame states from the
    // shared state library, then submit a 4-vertex triangle strip over the unit square whose
    // colour is black at mfClearScreenAlpha (+0xE004), and close the block.
    void ViewModule::RenderBlackScreen()
    {
        if (mbClearScreenEnabled)
        {
            // DWARF CgsGuiViewModule.cpp:864 `GuiGeometryMesh::Im2dVertex lWVertexList[4]`: the unit square
            // as a triangle strip, UV == position (the eight Vector2Template::Set calls of DWARF's call
            // list), colour black at mfClearScreenAlpha (RGBA8's rw::RGBA constructor).
            CgsResource::GuiGeometryMesh::Im2dVertex lWVertexList[4];

            mImRenderers.mpIm2dRenderBuffer->BeginRendering();

            // ARTIST 0x828589C0..0x828589CC passes flt_830112D0 to SetTransform.
            mImRenderers.mpIm2dRenderBuffer->SetTransform(CgsGraphics::Im2dTransform::GetDefault());

            // ARTIST frame-clear states from the shared immediate-mode state library.
            mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpTextureState_Untextured);
            mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
            mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);

            lWVertexList[0].mv2Pos.Set(0.0f, 0.0f);
            lWVertexList[0].mv2Tex0UV.Set(0.0f, 0.0f);
            lWVertexList[1].mv2Pos.Set(0.0f, 1.0f);
            lWVertexList[1].mv2Tex0UV.Set(0.0f, 1.0f);
            lWVertexList[2].mv2Pos.Set(1.0f, 0.0f);
            lWVertexList[2].mv2Tex0UV.Set(1.0f, 0.0f);
            lWVertexList[3].mv2Pos.Set(1.0f, 1.0f);
            lWVertexList[3].mv2Tex0UV.Set(1.0f, 1.0f);

            // DWARF's call list holds one rw::RGBA and one RGBA8 construction and no colour local, and the
            // PS3 line table (CgsGuiViewModule.cpp:876..879) builds the colour once and stores it four times:
            // one chained assignment. The scale is the float at ARTIST 0x82010C20 (255.0, lfs at 0x82858A54).
            lWVertexList[3].mv4Colour = lWVertexList[2].mv4Colour = lWVertexList[1].mv4Colour = lWVertexList[0].mv4Colour =
                renderengine::RGBA8(rw::RGBA(0, 0, 0, static_cast<u8>(mfClearScreenAlpha * 255.0f)));

            mImRenderers.mpIm2dRenderBuffer->Render(static_cast<renderengine::PrimitiveType>(6), lWVertexList, 4);

            mImRenderers.mpIm2dRenderBuffer->EndRendering();
        }
    }

    // RenderInternal @0x82858AF8 -- render the shared view content for one frame:
    // bracket the frame with the custom-renderer-manager render notifies (guest vtbl
    // slot +0x18, phase 1 open / phase 2 close -- the handoff that publishes the
    // filled renderer set to the console's render-side consumer), open the Im2d (and
    // MenusAndHud Im3d) command buffers, bind the frame-default states, run the Apt
    // render walk with the render-side elapsed milliseconds, then close the buffers.
    void ViewModule::RenderInternal(const ViewIO::InputBuffer* lpInput)
    {
        CGS_ASSERT_AT(lpInput != 0, "lpViewInput", CGS_ARTIST_FILE_CPP, 900);

        // ⭐ [tut-ticker] the custom-renderer-manager LAYER-1 render, LIVE (2026-08-24).
        // Guest @0x82858AF8: `(*(**(view+57352) + 24))(mgr, view+592, 1)` -- vtbl +0x18 IS
        // the manager base's Render(set, layer) slot (CgsCustomRenderer.h's order), so the
        // "phase notify" reading of the old FLAG was the same call by another name: draw
        // every layer-1 component BEFORE the movie, layer-2 after. The set handed over is
        // the view's own (slot 0 = the Apt Im2d command buffer the components submit into).
        // ARTIST 0x82858B44..0x82858B54 calls the manager's slot +0x18 with no null test (DWARF's
        // locals are lpViewInput and luElapsedTime only).
        mpCustomRendererManager->Render(
            reinterpret_cast<ImRendererSet*>(&mImRenderers), E_CUSTOMRENDERLAYER_1);

        // DWARF CgsGuiViewModule.cpp:903 luElapsedTime; the render time delta in milliseconds
        // (0x82858B5C..0x82858B78: lfs 0x240, the 1000.0f at 0x820E07DC, fmuls, fctidz, stfiwx).
        uint32_t luElapsedTime = static_cast<uint32_t>(mfRenderTimeDelta * 1000.0f);

        mImRenderers.mpIm2dRenderBuffer->BeginRendering();
        // ARTIST @ 0x82858B80-88 brackets the MenusAndHud Im3d buffer.
        mImRenderers.mpIm3dRenderBufferMenusAndHud->BeginRendering();

        // ARTIST 0x82858AF8: reset the movie states after layer-1 custom renderers.
        // The map tile pass leaves additive blending in the same command stream.
        mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpBlendState_Standard);
        mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpRasterizerState_CullNone);
        mImRenderers.mpIm2dRenderBuffer->SetState(CgsGraphics::ImRendererBase::GetStateLibrary().mpDepthStencilState_ZBufferOff);

        mAptAux.Render(luElapsedTime);

        // ARTIST closes both blocks before the layer-2 custom-renderer callback.
        mImRenderers.mpIm2dRenderBuffer->EndRendering();
        mImRenderers.mpIm3dRenderBufferMenusAndHud->EndRendering();

        mpCustomRendererManager->Render(
            reinterpret_cast<ImRendererSet*>(&mImRenderers), E_CUSTOMRENDERLAYER_2);
    }

    // Render @0x82858810 -- the public per-frame render entry (CgsGui::GuiModule::Render
    // @0x8285AF38 drives it with the view input buffer the GUI module owns): under the
    // input read lock, assert + copy the input buffer's renderer set into mImRenderers,
    // assign the input camera, advance the render-side time bookkeeping
    // (mfRenderTimeDelta = mfCurrentTime - mfLastRenderTime -- the milliseconds feed the
    // Apt consumed-render-tick bank), dispatch the RenderInternal virtual (guest vtbl
    // +0x4C), then re-null the copied renderer slots (slot 1 excepted: the X360 leaves
    // +0x254 untouched).
    void ViewModule::Render(const ViewIO::InputBuffer* lpViewInput)
    {
        lpViewInput->LockForRead();

        // DWARF lists no local here: ARTIST 0x82858830..0x828588F8 calls GetImRenderers (0x824F7A10) for each of the four
        // asserts (lines 826 / 830 / 831 / 832) and once more for the whole-set assignment (the five slots, then
        // Camera::operator= 0x82218ED0).
        CGS_ASSERT_AT(lpViewInput->GetImRenderers().mpIm2dRenderBuffer != 0,
                   "lpViewInput->GetImRenderers().mpIm2dRenderBuffer", CGS_ARTIST_FILE_CPP, 826);
        CGS_ASSERT_AT(lpViewInput->GetImRenderers().mpIm3dRenderBufferUntex != 0,
                   "lpViewInput->GetImRenderers().mpIm3dRenderBufferUntex", CGS_ARTIST_FILE_CPP, 830);
        CGS_ASSERT_AT(lpViewInput->GetImRenderers().mpIm3dRenderBufferRacePosition != 0,
                   "lpViewInput->GetImRenderers().mpIm3dRenderBufferRacePosition", CGS_ARTIST_FILE_CPP, 831);
        CGS_ASSERT_AT(lpViewInput->GetImRenderers().mpIm3dRenderBufferMenusAndHud != 0,
                   "lpViewInput->GetImRenderers().mpIm3dRenderBufferMenusAndHud", CGS_ARTIST_FILE_CPP, 832);

        mImRenderers = lpViewInput->GetImRenderers();

        // Render-side time bookkeeping: the delta between the update-side accumulated
        // time (mfCurrentTime, advanced by Update) and the last render's view of it.
        mfRenderTimeDelta = mfCurrentTime - mfLastRenderTime;
        mfLastRenderTime  = mfCurrentTime;

        // The RenderInternal virtual dispatch (guest vtbl slot +0x4C -- BrnGui::ViewModule
        // overrides it with the black-screen + base + Flapt chain).
        RenderInternal(lpViewInput);

        // Re-null the copied renderer slots (0/2/3/4; slot 1 is left as copied).
        mImRenderers.mpIm2dRenderBuffer             = 0;
        mImRenderers.mpIm3dRenderBufferUntex        = 0;
        mImRenderers.mpIm3dRenderBufferRacePosition = 0;
        mImRenderers.mpIm3dRenderBufferMenusAndHud  = 0;

        lpViewInput->UnlockForRead();
    }

    // ProcessIncomingLoadNotification @0x8285BD30 -- route a resource-load notification
    // by its request type: the APT-data types register the loaded header with the Apt
    // data handler (stamping the header's loaded-state field first), the localised-text
    // bundle loads the string table, and a font is validated + collected into the font
    // collection (with the debug-print trace). Unhandled types fall through silently
    // (the X360 jumptable default). The type numerics are the X360 ARTIST values --
    // the PS3 DecFIGS ResourceRequestTypes enum drifted in the merge window (see
    // BrnGuiViewModule.cpp's KE_REQUESTTYPE_FLAPT_LOAD note), so they are pinned here
    // as the raw switch values the asm attests (4..7 / 12 / 16).
    void ViewModule::ProcessIncomingLoadNotification(const CgsModule::Event* lpEvent)
    {
        // DWARF CgsGuiViewModule.cpp:759 / :771 lStrStream (streamed asserts), :761 lpLoadNotification, :767 lpFont (a
        // SafeResourceHandle<Font> built from the notification's handle), :793 lpLanguageResource.
        CGS_ASSERT_STREAM_AT(lpEvent != 0, "Invalid event in ViewModule::ProcessIncomingLoadNotification", CGS_ARTIST_FILE_CPP, 760);

        const GuiEventLoadNotification* lpLoadNotification =
            reinterpret_cast<const GuiEventLoadNotification*>(lpEvent);

        switch (static_cast<s32>(lpLoadNotification->meRequestType))
        {
        // The case bodies follow ARTIST's code order (0x8285BE24 font, 0x8285BF2C Apt data, 0x8285BF50 language), which
        // is the source order of the original.
        case 16:  // a loaded font
        {
            // The handle is copied word by word (ARTIST 0x8285BE28..0x8285BE40: two lwz / stw pairs, SafeResourceHandle's
            // assignment from a ResourceHandle, DWARF h:368) and compared against the null handle 0x8305F174.
            CgsResource::SafeResourceHandle<CgsResource::Font> lpFont;
            lpFont = lpLoadNotification->mResourceHandle;
            CGS_ASSERT_STREAM_AT(lpFont != CgsResource::NULLResourceHandle,
                       "Invalid font resource in ViewModule::ProcessIncomingLoadNotification", CGS_ARTIST_FILE_CPP, 772);

            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            {
                *CgsDev::Log::gpDebugPrint << "GuiViewModule: loaded font "
                                           << lpFont->macTypefaceFamilyName << " / "
                                           << lpFont->macTypefaceStyleName << "\n";
            }

            AddFont(lpFont);
            break;
        }

        case 4:   // the APT-data family (the X360 jumptable's 4..7 arm)
        case 5:
        case 6:
        case 7:
        {
            AptDataHeader* lpHeader = *static_cast<AptDataHeader* const*>(
                lpLoadNotification->mResourceHandle.mpResourceMemory);
            lpHeader->meCurrentState = AptDataHeader::E_APTDATASTATE_LOADED;
            mAptAux.mAptDataHandler.AddAptData(lpHeader);
            break;
        }

        case 12:  // the localised-text bundle (the language string table)
        {
            CgsResource::LanguageResource* lpLanguageResource =
                *static_cast<CgsResource::LanguageResource* const*>(
                    lpLoadNotification->mResourceHandle.mpResourceMemory);
            CGS_ASSERT_AT(lpLanguageResource != 0 && lpLanguageResource->muSize != 0,
                       "Language Resource pointer is null in ViewModule::ProcessIncomingLoadNotification", CGS_ARTIST_FILE_CPP, 798);
            mLanguageManager.LoadStringTable(*lpLanguageResource);
            break;
        }

        default:
            break;
        }
    }

    // ARTIST 0x82858C10: create the font texture state before registration.
    void ViewModule::AddFont(CgsResource::SafeResourceHandle<CgsResource::Font>& lrTypeface)
    {
        // ARTIST 0x82858CD0: the assert is streamed (DWARF CgsGuiViewModule.cpp:1099 lStrStream).
        CGS_ASSERT_STREAM_AT(lrTypeface != CgsResource::NULLResourceHandle,
                   "Invalid font pointer sent to ViewModule::AddFont", CGS_ARTIST_FILE_CPP, 1101);
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Adding font " << lrTypeface->macTypefaceFamilyName << "\n";
        rw::IResourceAllocator* lpAllocator = rw::ResourceAllocatorRegistry::GetDefaultAllocator();
        lrTypeface->CreateTextureState(lpAllocator);
        mFonts.AddFont(lrTypeface);
    }

}

#undef CGS_ARTIST_FILE

#undef CGS_ARTIST_FILE_CPP
