#include "GameSource/Gui/Flow/Screen/States/BrnReplayMain.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface (Register/GetAccessPointers)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // VariableEventQueue<18432,16> (the in-queue view)
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/Replays/BrnReplayMain.cpp"

// BrnGui::ReplayMain -- reconstructed from BURNOUT_X360_ARTIST.XEX. The running replay screen
// state; a sibling of the committed BrnGui::ReplayLoading / BrnGui::ReplayOutro.
//   OnEnter       0x824BA1C0
//   OnLeave       0x824BA2A0
//   UpdateRunning 0x824C2970
//   Update        0x824C2C88

namespace BrnGui
{
namespace
{
    // The state IN-queue is an 18KB variable event queue (X360 VariableEventQueue<18432,16>),
    // the same view Credits / ReplayLoading / ReplayOutro cast mpInGuiEventQueue to.
    typedef CgsModule::VariableEventQueue<18432, 16> ReplayInQueue;

    // The in-queue controller-accept event id UpdateRunning acts on (X360 *(event+4) == 0x32).
    const s32 KI_EVENT_ACCEPT = 50;
    // The in-queue return code that flags an event carrying an id payload (X360 result == 6): the
    // controller-input-pressed event, which is also the one event the state observes (0x82066A4C).
    const s32 KI_EVENT_RESULT_WITH_ID = 6;

}   // anonymous namespace

// ---- statics -----------------------------------------------------------------
// X360 .rdata: the single observed GUI event id (&dword_82066A4C, count 1). The image holds 6, the
// controller-input-pressed event UpdateRunning drains (KI_EVENT_RESULT_WITH_ID).
const s32 ReplayMain::KAI_OBSERVED_EVENTS[]  = { KI_EVENT_RESULT_WITH_ID };   // @0x82066A4C
const s32 ReplayMain::KI_NUM_OBSERVED_EVENTS = 1;

// ------------------------------------------------ OnEnter @ 0x824BA1C0
void ReplayMain::OnEnter()
{
    // Observe the single replay GUI event (X360 &dword_82066A4C, count 1).
    mpStateInterface->RegisterForEvents(KAI_OBSERVED_EVENTS, KI_NUM_OBSERVED_EVENTS);

    // Latch the GuiCache. Both accessors carry the X360's inlined NULL asserts
    // (CgsGuiStateInterface.h:344 "mpAccessPointers != NULL" / CgsGuiShared.h:201 "mpGuiCache").
    mpGuiCache = mpStateInterface->GetAccessPointers()->GetGuiCache();   // this+0x38

    // When the cache flags a replay HUD message banner (X360 *(mpGuiCache+0x141D5) == 1),
    // construct the embedded ReplayHudMessageComponent ("HudMessage_mc"). The X360 caller sets
    // only name + stateInterface (r4/r5); the base component parent-name arg is left unset here.
    if (mpGuiCache->GetReplayDisplayHud() == 1)
        mHudMessage.Construct("HudMessage_mc", mpStateInterface);   // this+0x40

    meState = E_STATE_ENTER;   // this+0x3C = 0
}

// ------------------------------------------------ OnLeave @ 0x824BA2A0
void ReplayMain::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(KAI_OBSERVED_EVENTS, KI_NUM_OBSERVED_EVENTS);
    meState = E_STATE_DONE;   // this+0x3C = 3
}

// ------------------------------------------------ UpdateRunning @ 0x824C2970
void ReplayMain::UpdateRunning()
{
    // No DecFIGS entry covers this function; the shape is ARTIST 0x824C2970's (a plain while loop over the
    // in-queue, `return` from inside it once the state has left RUNNING).
    // Drain the in-queue. On an id-carrying accept event (result 6, event id 50) while RUNNING,
    // send ADVANCE. If the state is no longer RUNNING, stop draining and skip the tail. When the
    // queue is empty (or the first event is null), fall through to the clock/abort/HUD tail.
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
    while (lpEvent != 0)
    {
        if (liEventId == KI_EVENT_RESULT_WITH_ID)
        {
            if (meState == E_STATE_RUNNING && *reinterpret_cast<const s32*>(
                    reinterpret_cast<const u8*>(lpEvent) + 4) == KI_EVENT_ACCEPT)
                SendStateEvent("ADVANCE");

            if (meState != E_STATE_RUNNING)
                return;
        }

        liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
    }

    // Tail (also reached directly when the queue was empty): advance when the replay clock has
    // run out or the cache abort bit is set, otherwise tick the HUD banner if one is present.
    if (mpGuiCache->GetReplayStatusInterface().GetPlaybackTimeRemaining() < 1.0f ||
        mpGuiCache->GetReplayStatusInterface().IsFull() == true)
    {
        SendStateEvent("ADVANCE");
    }
    else if (mpGuiCache->GetReplayDisplayHud() != 0)
    {
        mHudMessage.Update();   // this+0x40
    }
}

// ------------------------------------------------ Update @ 0x824C2C88
void ReplayMain::Update()
{

    switch (meState)
    {
    case E_STATE_ENTER:
        meState = E_STATE_ENTER;      // re-arm (this+0x3C = 0)
        /* fallthrough */

    case E_STATE_READY:
        meState = E_STATE_READY;      // this+0x3C = 1
        /* fallthrough */

    case E_STATE_RUNNING:
        meState = E_STATE_RUNNING;    // this+0x3C = 2
        UpdateRunning();
        break;                        // -> Clear + return

    case E_STATE_DONE:
        break;                        // -> Clear + return

    default:
        // X360 builds "Invalid internal state : " + meState + "\n" into the message buffer; the
        // de-inlined StrStream/FireAssert machinery collapses to one CGS_ASSERT with the verbatim
        // rodata prefix (id + trailing \n dropped).
        // Streamed in place, as ARTIST builds it (cpp:126).
        CGS_FAIL_STREAM_AT("Invalid internal state : " << meState << "\n",
                             CGS_ARTIST_FILE, 126);
        break;
    }

    mpInGuiEventQueue->Clear();   // shared tail: VariableEventQueue<18432,16>::Clear(mpInGuiEventQueue)
}
}   // namespace BrnGui
