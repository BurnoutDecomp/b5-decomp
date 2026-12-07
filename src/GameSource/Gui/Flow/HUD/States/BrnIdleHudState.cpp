#include "GameSource/Gui/Flow/HUD/States/BrnIdleHudState.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface::RegisterForEvents
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"          // the in-queue walked by Update
#include "GameShared/GameClasses/Containers/CgsHash.h"                    // CgsHash::CalculateHash (the expected component's name hash)
#include "GameSource/Gui/BrnGuiCache.h"                                   // GuiCache (Update's cache calls) + GuiEventCache
#include "GameSource/Gui/BrnGuiShared.h"                                  // gGuiResourceIdentifier / E_GUI_RESOURCEID_APT_HUD_IDLE
#include "GameSource/Gui/BrnGuiProvisionalConstants.h"                    // KI_EVENT_GUI_CACHE
#include <cstring>                                                        // strlen (the name length: the XDK expands it to the console's walk)

// Reconstructed from BURNOUT_X360_ARTIST.XEX. The idle HUD state's entry wiring.
//
//   OnEnter @0x824759C0 -- mpStateInterface->RegisterForEvents(maiEventToObserve, 1), then
//                          reset the load bookkeeping (meCurrentState = E_IDLE_HUD_RESOURCES,
//                          mpGuiCache = 0, mbIsLoaded = false) and construct the embedded text
//                          field against the "text_txt" apt component on this state's interface.
//                          The X360 reaches mTextField at this+0x3C and dispatches its first
//                          virtual (TextField::Construct) with (name, mpStateInterface, 0); here
//                          we call Construct by name. The trailing argument is the parent-name
//                          pointer (NULL: this field has no parent clip).
//
// The observed-event id table (maiEventToObserve) and the static resource table both live in
// .data. The IDA export set is function-only, so neither carries a value there -- both were read
// out of the XEX image instead, and each is bounded by an independent check. See the two banners
// below.

namespace BrnGui
{

// =======================================================================
//  The observed-event table @0x8205B224 (count @0x8205B228)
// =======================================================================
// RECOVERED (was a `{ 0 }` placeholder). The IDA export set carries no data symbols, so the
// word was read out of the XEX image. It is 64 -- the per-frame GuiCache hand-off -- and four
// independent checks agree:
//   * OnEnter's asm passes the width literally: `li r5, 1` @0x824759D8, and OnLeave repeats it
//     (`UnRegisterForEvents(&unk_8205B224, 1)`).
//   * the word immediately after the run, @0x8205B228, is itself 1 -- miNumEventsObserved, the
//     same {table}{count} adjacency CrashedStuntHudState's 12-entry table has.
//   * the run is bounded on BOTH sides by unrelated data: ASCII "...iplierScore_mc" + a 2.0f
//     before it, and the assert string "NULL != mpFlaptManag..." right after the count.
//   * SEMANTICS referee: Update @0x8247E070 dispatches exactly ONE id, `if (FirstEvent == 64)`,
//     and that arm is the only writer of mpGuiCache (+0x164). A state that observes one event
//     and handles one event must observe the one it handles.
// The old placeholder was not inert: registering for a never-posted id 0 meant event 64 never
// arrived, so mpGuiCache stayed NULL, EnsureResourcesAreLoaded was never reached, and the whole
// state was dead on entry.
const s32 IdleHudState::maiEventToObserve[1] = { 64 };
const s32 IdleHudState::miNumEventsObserved = 1;

// =======================================================================
//  The static resource table @0x82F264BC (count @0x82F264CC)
// =======================================================================
// RECOVERED (was an empty 1-entry table with count 0 -- a stub that compiled, linked, ran, and
// loaded nothing). Read out of the XEX image; GetResourcesToLoad's asm @0x82508530 pins both
// addresses (`lis/addi unk_82F264BC` -> *r4, `lwz dword_82F264CC` -> *r5), and the extent is
// self-confirming: 0x82F264CC - 0x82F264BC == 0x10 == exactly two 8-byte tuples, and the count
// word reads 2. The words after the count (0x7F7FFFFF, 0xFFFF0000, ...) are float/mask
// constants, not a third tuple. Each id is named via off_82F278E0[id] from the same image --
// the name table the RaceMainHudState 21-entry recovery used, re-checked here against its
// published names (192 -> "B5RaceHud", 32 -> "Timer", 24 -> "B5CompassComponent",
// 199 -> "SatNavMap", 90 -> "B5VersionTextComponent" all reproduce).
// Both are type 7 == E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE, and the pair matches what this state
// actually is: its own movie plus the TextField import behind OnEnter's "text_txt" Construct.
CgsGui::sResourceTuple       IdleHudState::maResourcesToLoad[] =
{
    { 195u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // B5IdleHud
    {  29u, CgsGui::E_GUI_RESOURCETYPE_FLAPT_HD_BUNDLE },   // TextField
};
u32 IdleHudState::muNumResourcesToLoad = 2;

// @ 0x824759C0
void IdleHudState::OnEnter()
{
    mpStateInterface->RegisterForEvents(maiEventToObserve, miNumEventsObserved);

    // ARTIST stores these in this order (+0x164, +0x168, +0x38 @0x82475A08..0x82475A10).
    mpGuiCache     = 0;                       // this+0x164 = 0
    mbIsLoaded     = false;                   // this+0x168 = 0
    meCurrentState = E_IDLE_HUD_RESOURCES;   // this+0x38 = 0

    mTextField.Construct("text_txt", mpStateInterface, 0);
}

// @ 0x8247E070 -- the DWARF locals are lpEvent / liEventSize / liEventId (cpp:81..:83), lpCacheEvent (:95) and luIter (:109).
// ARTIST holds no assert in this body (the PS3 dump's two StrStream blocks are absent from the console's code).
void IdleHudState::Update()
{
    const CgsModule::Event* lpEvent;
    s32 liEventSize;
    s32 liEventId;

    for (liEventId = mpInGuiEventQueue->GetFirstEvent(&lpEvent, &liEventSize);
         lpEvent != 0;
         liEventId = mpInGuiEventQueue->GetNextEvent(lpEvent, &lpEvent, &liEventSize))
    {
        if (liEventId == KI_EVENT_GUI_CACHE)
        {
            const GuiEventCache* lpCacheEvent = reinterpret_cast<const GuiEventCache*>(lpEvent);
            if (mpGuiCache == 0)
            {
                mpGuiCache = lpCacheEvent->mpCachePointer;
            }

            if (meCurrentState == E_IDLE_HUD_RESOURCES)
            {
                if (mpGuiCache->EnsureResourcesAreLoaded(maResourcesToLoad, muNumResourcesToLoad))
                {
                    // 0x8247E114..0x8247E148: the id-18 record, the movie name read from gGuiResourceIdentifier[195].
                    mpStateInterface->PlayAptMovie(gGuiResourceIdentifier[E_GUI_RESOURCEID_APT_HUD_IDLE], 1);

                    // 0x8247E14C..0x8247E1C4: the expected-component list is cleared, then holds the text field's name hash.
                    muNumExpectedComponents = 0;
                    mpGuiCache->ClearExpectedAptComponentList(E_GUIFLOW_HUD);
                    for (u32 luIter = 0; luIter < KU_MAX_IDLEHUD_COMPONENTS_NUM; ++luIter)
                    {
                        mauExpectedComponentIds[luIter] = 0;
                    }
                    const char* lpacName = mTextField.GetName();
                    mauExpectedComponentIds[muNumExpectedComponents] = CgsContainers::CgsHash::CalculateHash(
                        const_cast<char*>(lpacName), static_cast<int>(strlen(lpacName)));
                    ++muNumExpectedComponents;
                    mpGuiCache->SetExpectedAptComponentList(E_GUIFLOW_HUD, mauExpectedComponentIds, muNumExpectedComponents);
                    meCurrentState = E_IDLE_HUD_COMPONENTS;
                }
            }

            if (meCurrentState == E_IDLE_HUD_COMPONENTS)
            {
                if (mpGuiCache->AreAllAptComponentsInitialised(E_GUIFLOW_HUD))
                {
                    meCurrentState = E_IDLE_HUD_LOADED;
                    mTextField.SetText(" ");   // 0x82004094
                }
            }
        }
    }

    mpInGuiEventQueue->Clear();
}

// @ 0x8247E230 (DWARF cpp:165): UnRegisterForEvents(unk_8205B224, 1), then the inlined StateInterface::PlayAptMovie("", 1)
// (the id-18 record { 8, 18, 12, "" (0x820046A7), 1 } at 0x8247E26C..0x8247E2A0).
void IdleHudState::OnLeave()
{
    mpStateInterface->UnRegisterForEvents(maiEventToObserve, miNumEventsObserved);
    mpStateInterface->PlayAptMovie("", 1);
}

} // namespace BrnGui
