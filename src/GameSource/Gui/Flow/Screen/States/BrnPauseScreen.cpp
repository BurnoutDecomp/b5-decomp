#include "GameSource/Gui/Flow/Screen/States/BrnPauseScreen.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h"  // StateInterface / GuiEventNetworkSuspension / PlayAptMovie
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEvent<N>
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the state in-queue
#include "GameShared/GameClasses/Core/CgsAssert.h"                        // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"              // CgsDev::StrStreamBase (unexpected-event log)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                // CgsDev::Log::gpDebugPrint / Message::gxMessageFilterFlags
#include "GameSource/Gui/BrnGuiCache.h"                                   // BrnGui::GuiCache (resource pins + apt-component watch)
#include "GameSource/Gui/BrnGuiEventTypeDefs.h"                           // BrnGui::GuiEventActivateCrashNav / GuiFlow
#include "GameSource/Input/GameInputActions.h"                       // EGameInputActions (the controller action vocabulary)
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier
#define CGS_ARTIST_BRNPAUSESCREEN_FILE "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnPauseScreen.cpp"
// BrnGui::PauseScreen -- reconstructed from BURNOUT_X360_ARTIST.XEX:
//   OnEnter               @0x824CFCE0
//   OnLeave               @0x824CFDF0
//   Update                @0x824DA0C0
//   HandleControllerInput @0x824CFE78  (this TU's 1 ledger function)
//   GetResourcesToLoad    = the ICF fold @0x825011B0 (== BrnGui::Video::
//                           GetResourcesToLoad; the PauseScreen vtable slot @0x82074298)
//   (the ctor is the vtable-establishing default, inlined into BrnScreenFlow::Prepare
//    @0x82523E50 -- no standalone X360 export; the PC implicit default matches.)
//
// The SCREEN flow's in-game pause state ("PAUSED"), entered off InGame's pause path.
// OnEnter shuts the HUD components down, parks the CrashNav (front-end map) flow and
// registers the leaving-game overlay wait-finish handshake; Update then walks the
// LOADING -> INITIALISING -> PROMPT ladder off the per-frame cache event: pin the
// BRNGENERALPAUSE apt (resource 153) + the shared B5MenuItem flapt (36), play the
// "BrnGeneralPause" movie on level 3, wait for the menu row's apt component, bring the
// one-option menu up. HandleControllerInput backs the prompt out into the game
// (GO_BACK) or hands off to the colour-calibration screen (TO_COLOUR).
//
// HandleControllerInput X360 asm walk: gate on meSubState == E_SUBSTATE_PROMPT
// (this+0x38 == 2), then switch on the controller-action sub-id (payload word +4 of
// the action event; jump table base 38, 13 cases):
//   38            -> SendStateEvent("TO_COLOUR")   (the colour-calibration screen hand-off)
//   45 / 49 / 50  -> the "resume game" path: assert the highlighted pause option is the
//                    single valid one (lbz this+0xE5 == mPauseOptions.miHighlightedIndex;
//                    the pause menu has exactly one option -- KAPC_PAUSE_OPTION_STRING_IDS
//                    is a 1-entry table -- so a non-zero index is "Invalid pause option
//                    selected", cpp:277), then:
//                      OutputGuiEvent<GuiEventActivateCrashNav>({ 1, 0 })   (@0x82493938)
//                      OutputGuiEvent<GuiEventNetworkSuspension>({ 0 })     (@0x82493A88)
//                      AddEvent(out-queue, GuiEvent<533>{ 1, 533, 12 }, channel 40, 16)
//                      SendStateEvent("GO_BACK")
//   anything else -> ignored.

namespace BrnGui
{
namespace
{
    // ---- observed-event ids (the 2-entry registered table below) ----------------------


    // ---- Controller action sub-ids (payload word +4 of the action event). Named from the
    //      DWARF vocabulary (GameSource/Input/GameInputActions.h). ⚠️ ALL THREE OF THE
    //      RESUME IDS USED TO BE MISNAMED HERE, each one shifted onto its neighbour's
    //      meaning: 45 was called "BACK", 49 "STOP" and 50 "START". 45 is GUI_START, 49 is
    //      GUI_SELECT and 50 is GUI_CANCEL. Nothing about the switch changes -- all three
    //      resume -- but the names are no longer evidence for the wrong PC binding. ------

    typedef CgsModule::VariableEventQueue<18432, 16> StateInputQueue;

    // The event-64 payload view (the queue delivers the header-stripped payload; the
    // member name is the X360 assert's: "lpCacheEvent->mpCachePointer").

    // The GuiEvent<533> command the pause screen posts on its out-queue when the pause
    // menu closes back into the game (the sibling of the GuiEvent<532> record
    // BrnPausedHudState posts on enter). The X360 fills { muHeader0 = 1, muEventType = 533,
    // muHeader2 = 12 } and pushes a 16-byte record on channel 40; the trailing word is
    // left uninitialised.
    struct GuiEventPauseScreenClosed : public CgsGui::GuiEvent<533>
    {

    };

}

// ---- statics (the DWARF cpp:26-51 block; values read from the decrypted XEX) ----------

// @ 0x82066660 (.rdata): the 2 observed event ids, in table order.
const s32 PauseScreen::maiEventToObserve[2] =
{
    KI_EVENT_CONTROLLER_INPUT_PRESSED,   // 6
    KI_EVENT_GUI_CACHE,    // 64
};
const s32 PauseScreen::miNumEventsObserved = 2;   // @ 0x82066668

// @ 0x82F2728C (.data) / count @ 0x82F2729C: the pause movie's apt bundle (id 153 ==
// "BrnGeneralPause" in the GUI resource-name table @0x82F278E0) + the shared menu-item
// widget flapt (id 36 == "B5MenuItem"). Update pins these through the GuiCache; the
// GetResourcesToLoad virtual deliberately reports none (the X360 fold below).
CgsGui::sResourceTuple       PauseScreen::maResourcesToLoad[2] =
{
    { 153, CgsGui::E_GUI_RESOURCETYPE_APT },
    {  36, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },
};
u32       PauseScreen::muNumResourcesToLoad = 2;   // @ 0x82F2729C

// @ 0x8206666C (.rdata): the menu component's base name (rows are "<base>_<i>").
const char PauseScreen::KAC_OPTION_CPT_NAME_BASE[7] = "Option";

// @ 0x82F272A0 (.data): the single pause option's localisation key.
const char* PauseScreen::KAPC_PAUSE_OPTION_STRING_IDS[1] =
{
    "$ONLINE_PAUSE_OPTION_CONTINUE",   // -> the string @0x8205CB90
};

// @ 0x824CFCE0 -- register the 2-event table, reset the substate ladder, shut the HUD
// components down, park the CrashNav flow behind the menu, register the leaving-game
// overlay wait-finish handshake and build the one-row pause-options menu.
void PauseScreen::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);
    meSubState = E_SUBSTATE_LOADING;

    // DWARF locals cpp:81 / :86 / :91. The HUD goes down on the internal channel (the
    // mbShow = true twin is InGame::OnEnter's bring-up).
    GuiEventShowHideHud lShowHideHud;
    lShowHideHud.mbShow = false;
    mpStateInterface->OutputInternalState(lShowHideHud);

    // Deactivate the CrashNav (front-end map) flow while the pause menu owns the screen
    // (HandleControllerInput re-activates it on resume).
    GuiEventActivateCrashNav lActivateCrashNav;
    lActivateCrashNav.muActivate = 0u;
    lActivateCrashNav.muParam = 0;
    mpStateInterface->OutputGuiEvent(lActivateCrashNav);

    // Hold the flow until the leaving-game overlay fully hides.
    GuiOverlayWaitFinishRequest lFinishOverlayRequest;
    lFinishOverlayRequest.Construct("CNOnlLvgGame");
    mpStateInterface->OutputGuiEvent(lFinishOverlayRequest);

    // The Apt id goes in as the 32-bit 0xFFFFFFFF zero-extended to the u64 parameter
    // (ARTIST @0x824CFDCC: `li r8, -1` + `clrldi r8, r8, 32`).
    mPauseOptions.Construct(KAC_OPTION_CPT_NAME_BASE, mpStateInterface, 1, 0, 0xFFFFFFFFu);
}

// @ 0x824CFDF0 -- drop the pause movie (the X360 inlines StateInterface::PlayAptMovie's
// { 8, 18, 12, "", 3 } channel-41 record) and unregister the event table.
void PauseScreen::OnLeave()
{
    mpStateInterface->PlayAptMovie("", 3);
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
}

// @ 0x824DA0C0 -- drain the in-queue: controller actions to HandleControllerInput, the
// per-frame cache event through the LOADING -> INITIALISING -> PROMPT ladder, anything
// else to the filtered debug log. Then clear the queue and tick the menu component (the
// X360 dispatches component vtable slot 5 == SelectableGroup::Update).
void PauseScreen::Update()
{

    const CgsModule::Event* lpEvent;
    s32 liEventSize;

    for (s32 liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        switch (liEventId)
        {
        case KI_EVENT_GUI_CACHE:
        {
            const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
            CGS_ASSERT_AT(lpCacheEvent->mpCachePointer != 0, "lpCacheEvent->mpCachePointer", CGS_ARTIST_BRNPAUSESCREEN_FILE, 132);   // cpp:132
            // No cache local (DWARF lists lpCacheEvent only): ARTIST reloads mpCachePointer at each use (0x824DA204.. lwz r3,0(r27)).

            switch (meSubState)
            {
            case E_SUBSTATE_LOADING:
                // Pin the pause apt + the menu-item flapt; once resident, watch the menu
                // row's apt component, start the pause movie and move the ladder on.
                if (lpCacheEvent->mpCachePointer->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
                {
                    lpCacheEvent->mpCachePointer->ClearExpectedAptComponentList(E_GUIFLOW_SCREEN);
                    lpCacheEvent->mpCachePointer->AppendExpectedAptComponent(E_GUIFLOW_SCREEN, "Option_0");
                    // The X360 reads the movie name out of the GUI resource-name table
                    // (off_82F27B44 == entry 153, "BrnGeneralPause").
                    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_GENERAL_PAUSE], 3);
                    meSubState = E_SUBSTATE_INITIALISING;
                }
                break;

            case E_SUBSTATE_INITIALISING:
                // Wait for the menu row's apt component, then bring the one-option menu
                // up ("continue") and open the prompt.
                if (lpCacheEvent->mpCachePointer->AreAllAptComponentsInitialised(E_GUIFLOW_SCREEN))
                {
                    mPauseOptions.SetupMenu(1, false);
                    mPauseOptions.SetText(0, KAPC_PAUSE_OPTION_STRING_IDS[0]);
                    meSubState = E_SUBSTATE_PROMPT;
                }
                break;

            case E_SUBSTATE_PROMPT:
                break;

            default:
                CGS_FAIL_AT("Invalid internal state in BrnPauseScreen::Update()", CGS_ARTIST_BRNPAUSESCREEN_FILE, 177);   // cpp:177
                break;
            }
        }
        break;

        case KI_EVENT_CONTROLLER_INPUT_PRESSED:
            HandleControllerInput(lpEvent);
            break;

        default:
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                // The X360 streams the diagnostic through the debug print (cpp:187).
                *CgsDev::Log::gpDebugPrint
                    << "Unexpected event received : " << liEventId
                    << " in "
                    << "..\\..\\..\\GameSource\\Gui/Flow/Screen/States/BrnPauseScreen.cpp"
                    << " at line " << 187 << "\n";
            }
            break;
        }
    }

    mpInGuiEventQueue->Clear();
    mPauseOptions.Update();
}

// @ the ICF fold 0x825011B0 (== BrnGui::Video::GetResourcesToLoad; the PauseScreen
// vtable slot @0x82074298): only the count is zeroed; the tuple out-pointer is
// deliberately left untouched. The real pause tuples (maResourcesToLoad above) go
// through GuiCache::EnsureResourcesAreLoaded in Update instead.
void PauseScreen::GetResourcesToLoad(const CgsGui::sResourceTuple** /*lppResourceTuples*/,
                                     u32* lpuNumberOfResources) const
{
    *lpuNumberOfResources = 0;
}

// @ 0x824CFE78
void PauseScreen::HandleControllerInput(const CgsModule::Event* lpEvent)
{
    if (meSubState != E_SUBSTATE_PROMPT)
        return;

    // The action sub-id rides in the event's +4 payload word (same idiom as the boot
    // states -- see BrnBootLegal.cpp's in-queue drain).
    const s32 liAction =
        *reinterpret_cast<const s32*>(reinterpret_cast<const u8*>(lpEvent) + 4);

    // The case groups follow ARTIST's code order (jump table 0x824CFEBC: the activate arm at 0x824CFEF0,
    // then TO_COLOUR at 0x824CFF94).
    switch (liAction)
    {
    case E_GAMEINPUTACTIONS_GUI_START:
    case E_GAMEINPUTACTIONS_GUI_SELECT:
    case E_GAMEINPUTACTIONS_GUI_CANCEL:
    {
        // The pause menu carries exactly one option (KAPC_PAUSE_OPTION_STRING_IDS), so any
        // non-zero highlighted index is invalid (X360 cpp:277) -- fire the assert and do
        // NOT run the resume path. ARTIST tests the byte with the assert as the fall-through
        // arm (0x824CFEF0 beq to the resume path at 0x824CFF24).
        if (mPauseOptions.miHighlightedIndex != 0)
        {
            CGS_FAIL_AT("Invalid pause option selected", CGS_ARTIST_BRNPAUSESCREEN_FILE, 277);
        }
        else
        {
            // Wake the CrashNav (front-end map) flow, lift the network suspension, post
            // the pause-closed command record, and back out of this screen.
            GuiEventActivateCrashNav lActivateCrashNav;
            lActivateCrashNav.muActivate = 1u;
            lActivateCrashNav.muParam = 0;
            mpStateInterface->OutputGuiEvent(lActivateCrashNav);

            CgsGui::GuiEventNetworkSuspension lSuspensionEvent;
            lSuspensionEvent.meSuspensionType = CgsGui::GuiEventNetworkSuspension::E_SUSPENSION_TYPE_SUSPEND;
            mpStateInterface->OutputGuiEvent(lSuspensionEvent);

            GuiEventPauseScreenClosed lPauseClosed;
            mpStateInterface->OutputGuiEvent(lPauseClosed);

            SendStateEvent("GO_BACK");
        }
        break;
    }

    case E_GAMEINPUTACTIONS_GUI_DPAD_DOWN:
        SendStateEvent("TO_COLOUR");
        break;

    default:
        break;
    }
}
}
