#include "GameSource/Gui/Flow/HUD/States/BrnPausedHudState.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface, GetOutputEventQueue
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                      // CgsGui::GuiEvent, GuiEventWrapper
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"
#define CGS_ARTIST_BRNPAUSEDHUDSTATE_FILE "..\\..\\..\\GameSource\\Gui/Flow/HUD/States/BrnPausedHudState.cpp"
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
//   OnEnter @0x8247CBE8 -- RegisterForEvents(maiEventToObserve, 3), then post a GuiEvent<532>
//                          { muHeader0 = 1, muEventType = 532, muHeader2 = 12 } onto the state's
//                          large output queue with channel id 40 (GuiEventOut), record size 16.
//                          The X360 reaches the queue as `mpStateInterface + 0xC` (the
//                          StateInterface's mOutEventQueue); we reach it by name through
//                          GetOutputEventQueue(). The trailing word of the 16-byte record is left
//                          uninitialised by the X360 (it builds only the 12-byte event header).
//   OnLeave @0x82475390 -- UnRegisterForEvents(maiEventToObserve, 3) (tail call).

namespace BrnGui
{

// The GUI event PausedHudState publishes when it is entered, through OutputGuiEvent: the X360
// record is { 1, 532, 12 } on channel 40 (GuiEventOut), 16 bytes, so the payload is the empty
// event's one unwritten byte. Type id 532 is the X360 GuiEvent<N> template id.
struct GuiEventPausedHudEnter : public CgsGui::GuiEvent<532>
{
};

// The 3 observed event ids (dword_8205B060). The FLAG that stood here -- "the exports carry no
// values; 0 is a never-posted placeholder id until the table is recovered" -- is RETIRED, and it
// never needed .rdata to retire it: Update @0x8247CC58 dispatches on exactly these three ids and
// asserts "Unexpected event" on anything else (0x0E / 0x94 / 0x179 at 0x8247CCF8-0x8247CD08), so
// the table is pinned by the consumer that reads it. Same technique BootAttract already used to
// pin its single id from its own Update.
//   14  -- tolerated, no-op arm (no assert, no action)
//  148  -- the pause/unpause toggle from InGame::OpenMainMap / InGame::OnEnter
//  377  -- GuiPlayerCrashingStateChangeEvent (live since the GUI-377 producer landed)
const s32 PausedHudState::maiEventToObserve[3] = { 14, 148, 377 };
const s32 PausedHudState::miNumEventsObserved = 3;

// @ 0x8247CBE8
void PausedHudState::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    GuiEventPausedHudEnter lEvent;
    mpStateInterface->OutputGuiEvent(lEvent);
}

// @ 0x82475390
void PausedHudState::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
}

// =================================================================================================
//  @0x8247CC58  BrnGui::PausedHudState::Update
//
//  Drain mpInGuiEventQueue (VariableEventQueue<18432,16>), dispatch, then Clear() it -- the same
//  spine BootAttract::Update uses, with three arms instead of one:
//     id  14 -> tolerated, no-op (falls straight through to the next event; NO assert)
//     id 148 -> `lbz r11, 0(r19)` -- ONE BYTE of the payload. If non-zero: SendStateEvent("UNPAUSE")
//               and post the 40-byte record decoded below.
//     id 377 -> `lwz r11, 0(r19)` -- a WORD. 0|2 -> "START_CRASH" ; 1|3 -> "END_CRASH" ;
//               anything else -> assert "Invalid state in event : " <n>   (:128)
//     default -> assert "Unexpected event in IntroHudState::Update"       (:137)
//  ⚠️ That default string really does say IntroHudState -- it is the console's own copy-paste
//  and it is kept VERBATIM. Correcting it would silently break string-identity with the image.
//
//  The unpause cue is GuiAudioEvent (DWARF cpp:96). The ARTIST 0x8247CE10-0x8247CE64
//  record has event ID 456 and a 24-byte payload at offset 16 in GuiEventWrapper.

void PausedHudState::Update()
{
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
        case 14:
            break;

        case 148:
        {
            // ARTIST 0x8247CDF8 reads the bool at payload offset zero.
            const GuiEventShowHideHud* lpHudEvent = reinterpret_cast<const GuiEventShowHideHud*>(lpEvent);
            if (lpHudEvent->mbShow)
            {
                SendStateEvent("UNPAUSE");
                GuiAudioEvent lAudioTrigger;
                lAudioTrigger.Construct(2, 1, -1);
                mpStateInterface->OutputGuiEvent(lAudioTrigger);
            }
            break;
        }

        case 377:
        {
            // ARTIST 0x8247CD2C reads CrashBarState at payload offset zero.
            const GuiPlayerCrashingStateChangeEvent* lpPlayerCrashingStateChangeEvent =
                reinterpret_cast<const GuiPlayerCrashingStateChangeEvent*>(lpEvent);
            switch (lpPlayerCrashingStateChangeEvent->meCurrentState)
            {
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_CRASHED:
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_START_TAKEDOWN:
                SendStateEvent("START_CRASH");
                break;
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_CRASHED:
            case GuiPlayerCrashingStateChangeEvent::E_CRASHBARSTATE_LEAVE_TAKEDOWN:
                SendStateEvent("END_CRASH");
                break;
            default:
                CGS_FAIL_STREAM_AT("Invalid state in event : " << lpPlayerCrashingStateChangeEvent->meCurrentState << "\n", CGS_ARTIST_BRNPAUSEDHUDSTATE_FILE, 128);
                break;
            }
            break;
        }

        default:
            CGS_FAIL_AT("Unexpected event in IntroHudState::Update", CGS_ARTIST_BRNPAUSEDHUDSTATE_FILE, 137);
            break;
        }
    }

    mpInGuiEventQueue->Clear();
}

} // namespace BrnGui
