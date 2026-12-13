#include "GameSource/Gui/Flow/Overlay/States/BrnInvisibleOverlayState.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/Overlay/States/BrnInvisibleOverlayState.cpp"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // CgsGui::StateInterface
#include "GameShared/GameClasses/Gui/CgsGuiShared.h"                      // CgsGui::GuiAccessPointers
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // CgsModule::VariableEventQueue<18432,16> (Update's in-queue drain)
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT (Update's unknown-overlay tripwire)
#include "GameSource/Gui/Flapt/BrnFlaptManager.h"                         // BrnFlapt::FlaptManager
#include "GameSource/Gui/Flapt/BrnFlaptFileRef.h"                         // BrnFlapt::FileRef
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiOverlayInternalRequestEvent (Update's request payload)

// BrnGui::InvisibleOverlayState -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (DWARF primary file
// GameSource/Gui/Flow/Overlay/States/BrnInvisibleOverlayState.cpp):
//   InvisibleOverlayState::OnEnter @0x824B1568
//   InvisibleOverlayState::OnLeave @0x824B1678
//   InvisibleOverlayState::Update  @0x824B2188
//   InvisibleOverlayState::GetResourcesToLoad -- no standalone X360 symbol: the
//     override's body is identical to CgsGui::State's empty default (the invisible
//     overlay pins nothing), so the linker ICF-folded it away. Reconstructed as
//     that empty list.
//
// OnEnter (asm walk): register the two observed events (.data @0x82063CAC == { 6, 185 },
// read from the decrypted XEX; 6 is the controller-action event -- see BrnBootLegal.cpp --
// and 185's producer is not yet named), construct the overlay component onto "Overlays_mc",
// fetch flapt file 0 through the asserting StateInterface::GetAccessPointers() (h:344) /
// GuiAccessPointers::GetFlaptManager() (CgsGuiShared.h:194) accessors, prepare the
// component from it, then RunOverlay("invisible") (the header-inline whose flash-id assert
// + string-keyed GotoAndPlayLabel @0x8246F3E8 the asm carries). OnLeave tail-calls the
// unregister.

namespace BrnGui
{
    const s32  InvisibleOverlayState::maiEventToObserve[]     = { 6, 185 };
    const s32  InvisibleOverlayState::miNumEventsObserved     = 2;
    const char InvisibleOverlayState::macOverlayComponentName[] = "Overlays_mc";

    // @ 0x824B1568
    void InvisibleOverlayState::OnEnter()
    {
        mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

        mOverlayComponent.Construct(macOverlayComponentName, mpStateInterface, NULL);

        // Both accessors carry the X360's inlined NULL asserts (h:344 / CgsGuiShared.h:194).
        BrnFlapt::FlaptManager* lpFlaptManager =
            mpStateInterface->GetAccessPointers()->GetFlaptManager();

        BrnFlapt::FileRef lFlaptFile = lpFlaptManager->GetFile(BrnFlapt::E_FLAPTFILE_HUD);

        mOverlayComponent.Prepare(macOverlayComponentName, lFlaptFile, NULL);
        mOverlayComponent.RunOverlay("invisible");
    }

    // @ 0x824B1678
    void InvisibleOverlayState::OnLeave()
    {
        mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    }

    // @ 0x824B2188 -- drain the in-event queue; each overlay-request event (id 185)
    // carries the requested overlay kind in its first word, and Update answers it by
    // sending the matching FSM transition event (the target overlay state's id -- see
    // BrnOverlayFlow::Prepare's CgsIDCompress table). Controller-action events (id 6,
    // also observed) are skipped. The queue is cleared once drained.
    void InvisibleOverlayState::Update()
    {
        // DWARF cpp:85..:87 lpEvent / liEventSize / liEventId; the queue is the state's own GUI in-queue.
        const CgsModule::Event* lpEvent;
        s32 liEventSize;
        s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);

        while (lpEvent != NULL)
        {
            if (liEventId == 185)   // the overlay-request event (second observed id)
            {
                // DWARF cpp:124 lpRequest: the requested overlay style is the event's first word (ARTIST reads it
                // again from the event for the streamed default, 0x824B23E4).
                const GuiOverlayInternalRequestEvent* lpRequest = reinterpret_cast<const GuiOverlayInternalRequestEvent*>(lpEvent);
                // The case groups run 6..12 then 0..5: ARTIST's string pool holds the literals in the reverse of their
                // emission order (0x82064230 IGO_ENTER_ON .. 0x82064280 CNO_OKCANCEL), which is IG_WAIT first.
                switch (lpRequest->meStyle)
                {
                case 6:  SendStateEvent("IG_WAIT");      break;
                case 7:  SendStateEvent("IG_OK");        break;
                case 8:  SendStateEvent("IG_OKCANCEL");  break;
                case 9:  SendStateEvent("IGO_WAIT");     break;
                case 10: SendStateEvent("IGO_OK");       break;
                case 11: SendStateEvent("IGO_OKCANCEL"); break;
                case 12: SendStateEvent("IGO_ENTER_ON"); break;
                case 0:  SendStateEvent("CN_WAIT");      break;
                case 1:  SendStateEvent("CN_OK");        break;
                case 2:  SendStateEvent("CN_OKCANCEL");  break;
                case 3:  SendStateEvent("CNO_WAIT");     break;
                case 4:  SendStateEvent("CNO_OK");       break;
                case 5:  SendStateEvent("CNO_OKCANCEL"); break;
                default:
                    // cpp:208 -- streamed: the text, the offending kind, "\n" (ARTIST 0x824B23A0).
                    CGS_FAIL_STREAM_AT("Invalid state requesting an overlay : " << lpRequest->meStyle << "\n", CGS_ARTIST_FILE, 208);
                    break;
                }
            }

            liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }

        mpInGuiEventQueue->Clear();
    }

    // No standalone X360 symbol (ICF-folded with CgsGui::State's empty default --
    // the invisible overlay pins no resources).
    void InvisibleOverlayState::GetResourcesToLoad(const CgsGui::sResourceTuple** lppResourceTuples,
                                                   u32* lpuNumberOfResources) const
    {
        *lppResourceTuples    = NULL;
        *lpuNumberOfResources = 0;
    }
}
#undef CGS_ARTIST_FILE
