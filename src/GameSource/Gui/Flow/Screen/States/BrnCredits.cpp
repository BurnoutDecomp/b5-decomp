#include "GameSource/Gui/Flow/Screen/States/BrnCredits.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnCredits.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface / GuiEventPlayMusicOnMenuStream
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // VariableEventQueue<18432,16> (the in-queue view)
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier / E_GUI_RESOURCEID_APT_CREDITS
#include "GameShared/GameClasses/Sound/Playback/CgsCommon.h"              // CgsSound::Playback::Name::MakeHash
#include "GameSource/Input/GameInputActions.h"

CGS_STATIC_ASSERT((sizeof(CgsGui::GuiEventWrapper<CgsGui::GuiEventPlayMusicOnMenuStream, 40>) == 20),
              "X360 channel-40 menu-music record is {8,23,12}+8");

// BrnGui::Credits -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (5 ledger functions, primary file
// GameSource/Gui/Flow/Screen/States/BrnCredits.cpp):
//   Credits::OnEnter             @0x824CFA08
//   Credits::OnLeave / Credits::Update
//   Credits::UpdateLoadResources @0x824CFBD8  (Credits::Update)
//   Credits::UpdateRunning       @0x824C1EE0  (Credits::Update)
//
// OnLeave / Update: see the per-function banners below.
//
// OnEnter (asm walk): register the two observed events (.data @0x82066648 == { 6, 21 },
// the two controller-action channels -- read from the decrypted XEX), latch the GuiCache
// through the asserting GetAccessPointers()/GetGuiCache() accessors (h:344 /
// CgsGuiShared.h:201), post the GuiEvent<587> screen-entered command record
// ({4, 587, 12}, channel 40, 16 bytes -- the same idiom as BrnPausedHudState's 532), and
// reset the internal state machine.
//
// UpdateLoadResources (asm walk): assert the cache (cpp:178), poll
// GuiCache::EnsureResourcesAreLoaded(maResourcesToLoad, 1) -- not ready -> false; ready ->
// play the credits apt movie (the inlined StateInterface::PlayAptMovie("Credits", 3) --
// the {8, 18, 12, name, level} record on channel 41) and start the credits music
// (OutputGuiEvent<GuiEventPlayMusicOnMenuStream>, hash = CgsSound::Playback::Name::
// MakeHash("Credits"), both flags clear), then true.
//
// UpdateRunning (asm walk): drain the state's in-queue (this+0x18, viewed as the 18432
// queue -- the BrnBootLegal idiom); a controller action (id 6) with sub-id 49 while
// RUNNING sends the "ADVANCE" state event.

namespace BrnGui
{
namespace
{
    // The state IN-queue is an 18KB variable event queue (X360 VariableEventQueue<18432,16>).
    typedef CgsModule::VariableEventQueue<18432, 16> CreditsInQueue;

    // The GuiEvent<587> "credits screen entered" command record (X360 {4, 587, 12, 0};
    // channel 40, 16 bytes). muHeader0 == 4 marks the trailing word as real payload and
    // the X360 explicitly zeroes it (stw of 0 @0x824CFAB4).
    struct GuiEventCreditsEnter : public CgsGui::GuiEvent<587>
    {
        u32 muPayload;   // +0x0C (the 4-byte payload; the X360 posts 0)

        GuiEventCreditsEnter() : muPayload(0) {}
    };

    // The GuiEvent<588> "credits screen left" command record ({1, 588, 12}; channel 40,
    // 16 bytes) -- the 588 counterpart of OnEnter's 587. muHeader0 == 1 is the one-byte
    // sizeof of an EMPTY payload type (the GuiEventPlayAptLoadingMovie idiom), so the
    // trailing word is pure record padding the console never writes (no member, no constructor).
    struct GuiEventCreditsLeave : public CgsGui::GuiEvent<588>
    {
    };

    // The controller action sub-id that advances the credits (payload word +4 of action
    // event 6; the same sub-id BrnBootLegal names KI_ACTION_STOP).

    // The apt movie level the running credits bind.
    const s32   KI_CREDITS_MOVIE_LEVEL = 3;

    // OnLeave re-issues the movie binding with the EMPTY literal at the same level, and posts the null
    // music name: that is how the screen unbinds the apt movie and silences the menu-music stream.
}

const s32 Credits::maiEventToObserve[] = { 6, 21 };
const s32 Credits::miNumEventsObserved = 2;

// The credits apt package (read from the image).
const CgsGui::sResourceTuple Credits::maResourcesToLoad[] =
    { { 154, CgsGui::E_GUI_RESOURCETYPE_APT } };
const u32 Credits::muNumResourcesToLoad = 1;

// @ 0x824CFA08
void Credits::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // Both accessors carry the X360's inlined NULL asserts (h:344 / CgsGuiShared.h:201).
    mpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();

    GuiEventCreditsEnter lEnterCreditsEvent;
    mpStateInterface->OutputGuiEvent(lEnterCreditsEvent);

    meInternalState = E_INTERNALSTATE_LOADRESOURCES;
}

// ---- OnLeave ----------------------------------------------------------------------
// Tear the credits screen down, in the console's order: post the {1, 588, 12} "credits
// left" command record on channel 40, silence the menu-music stream (the same
// GuiEventPlayMusicOnMenuStream the running credits started, now carrying the interned
// EMPTY name -- the "no stream" hash), drop the two observed event channels, unbind the
// apt movie by re-issuing PlayAptMovie with the empty name at the same level, and latch
// LEFT so Update goes inert.
void Credits::OnLeave()
{
    GuiEventCreditsLeave lEnterCreditsEvent;
    mpStateInterface->OutputGuiEvent(lEnterCreditsEvent);

    // The console loads the null name: a dyn-initialised global whose only writer hashes the empty
    // string (CgsSound::Playback::K_NULL_NAME, DWARF CgsCommon.h:729; ARTIST 0x830082A8).
    CgsGui::GuiEventPlayMusicOnMenuStream lCreditsMusicEvent;
    lCreditsMusicEvent.mName = CgsSound::Playback::K_NULL_NAME;
    lCreditsMusicEvent.mbRewardsScreenCredits = false;
    lCreditsMusicEvent.mbOverrideCustomSoundtracks = false;
    mpStateInterface->OutputGuiEvent(lCreditsMusicEvent);   // {8, 23, 12} + 8 bytes on channel 40

    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);

    mpStateInterface->PlayAptMovie("", KI_CREDITS_MOVIE_LEVEL);

    meInternalState = E_INTERNALSTATE_LEFT;
}

// ---- Update -----------------------------------------------------------------------
// The family's fall-through sub-state ladder: each rung re-stamps meInternalState and,
// when its rung completes, falls straight into the next one in the SAME frame. The
// in-event queue is cleared unconditionally at the tail, so an event no rung consumed is
// still dropped before the next frame.
void Credits::Update()
{
    switch (meInternalState)
    {
    case E_INTERNALSTATE_LOADRESOURCES:
        meInternalState = E_INTERNALSTATE_LOADRESOURCES;
        if (!UpdateLoadResources())
        {
            break;
        }
        // fall through

    case E_INTERNALSTATE_WFINIT:
        meInternalState = E_INTERNALSTATE_WFINIT;
        // fall through -- the wait-for-init rung completes in place for this screen: the
        // console emits no call and no test here, only the re-stamp, so WFINIT is a pure
        // pass-through frame on the way to RUNNING.

    case E_INTERNALSTATE_RUNNING:
        meInternalState = E_INTERNALSTATE_RUNNING;
        UpdateRunning();
        break;

    case E_INTERNALSTATE_LEFT:
        // Inert once OnLeave has latched LEFT (no re-stamp, no rung).
        break;

    default:
        // The original streams the fixed prefix, then meInternalState, then a newline into
        // the assert message buffer and fires unconditionally; the macro carries the fixed
        // half of that text.
        // Streamed in place, as ARTIST builds it (cpp:124).
        CGS_FAIL_STREAM_AT("Invalid internal state : " << meInternalState << "\n",
                             CGS_ARTIST_FILE, 124);
        break;
    }

    mpInGuiEventQueue->Clear();
}

// @ 0x824CFBD8
bool Credits::UpdateLoadResources()
{
    CGS_ASSERT_AT(mpGuiCache != NULL, "mpGuiCache", CGS_ARTIST_FILE, 178);

    if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
    {
        // Resources are in: bind the credits apt movie (the inlined PlayAptMovie -- the
        // {8, 18, 12, name, level} channel-41 record; its name is the resource table's entry for the
        // credits movie, ARTIST 0x824CFC48..0x824CFC54 reads gGuiResourceIdentifier + 0x268) and start the
        // credits music stream under the literal "Credits" (0x8206A104).
        mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_CREDITS], KI_CREDITS_MOVIE_LEVEL);

        CgsGui::GuiEventPlayMusicOnMenuStream lCreditsMusicEvent;
        lCreditsMusicEvent.mName = CgsSound::Playback::Name("Credits");
        lCreditsMusicEvent.mbRewardsScreenCredits = false;
        lCreditsMusicEvent.mbOverrideCustomSoundtracks = false;
        mpStateInterface->OutputGuiEvent(lCreditsMusicEvent);   // {8, 23, 12} + 8 bytes on channel 40

        return true;
    }

    return false;
}

// @ 0x824C1EE0
void Credits::UpdateRunning()
{


    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != NULL)
    {
        if (liEventId == 6 && meInternalState == E_INTERNALSTATE_RUNNING)
        {
            const s32 liAction =
                *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(lpEvent) + 4);
            if (liAction == E_GAMEINPUTACTIONS_GUI_SELECT)
                SendStateEvent("ADVANCE");
        }

        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }
}
}
