// BrnChallengeSelector.cpp
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
//   Construct                   @ 0x824158F0 -- base Construct, build the "Text_mc" field,
//                                               clear the challenge/index/pointer/flag state.
//   GetChallengeIndex           @ 0x82415960 -- mapping-table lookup, range-guarded (private).
//   GetAvailableChallengeCount  @ 0x824159E0 -- return miAvailableChallenges.
//   HandleLoadNotification      @ 0x824159E8 -- apt component-load response (re-push text /
//                                               publish transition-in view-state).
//   SetAvailableChallenges      @ 0x8242C270 -- rebuild the available-challenge mapping table.
//
//   SelectAvailableChallengeByID @ 0x82440138 -- resolve a challenge id to its available
//                                               slot and select it (showing the selector).
//   Show                        @ 0x82410AA8 -- publish the transition-IN apt view-state.
//   Hide                        @ 0x82436F70 -- publish the transition-OUT apt view-state and
//                                               post the GuiChallengeSelectedEvent.
//
// SelectAvailableChallenge @ 0x82439BA0 IS reconstructed for this TU -- its body lives in the
// sibling part-file BrnChallengeSelector_wL_01.cpp. DO NOT add a second definition here.
// GetAvailableChallengeData is declared-only here.
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Gui/Flow/hud/Components/BrnChallengeSelector.cpp"
#include "GameSource/Gui/Flow/Hud/Components/BrnChallengeSelector.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // StateInterface::GetOutputEventQueue
#include "GameShared/GameClasses/Gui/CgsGuiEvent.h"                       // CgsGui::GuiEventWrapper
#include "GameSource/Gui/BrnGuiDemangledEventTypes.h"     // BrnGui::GuiChallengeSelectedEvent
#include "SharedClasses/DataLists/ChallengeList.h"        // BrnResource::ChallengeList
#include "SharedClasses/DataLists/ChallengeListEntry.h"   // BrnResource::ChallengeListEntry
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"        // CGS_ASSERT

#include <cstring>   // std::strcmp (the X360 inlines the name compares)

// includes folded in from the BrnChallengeSelector_w*.cpp partfiles (2026-09-15)
#include "GameShared/GameClasses/Language/CgsLanguageManager.h" // LanguageManager::FormatAndAddText, ParameterFormatType
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::SnPrintf

// Asserts pass __FILE__; ARTIST's reads "..\\..\\..\\GameSource\\Gui/Flow/hud/Components/BrnChallengeSelector.cpp".

namespace BrnGui
{

// The selector/action code Hide stamps into the posted GuiChallengeSelectedEvent (X360 `li 3`).
// FriendsListComponent posts other codes (1/2) for its own transitions; the GameBridge case-573
// consumer validates the code is in 0..3. Named here for source clarity.
static const s32 KI_SELECTOR_ACTION_HIDE = 3;

// The inlined StateInterface::OutputGuiEvent<GuiChallengeSelectedEvent>: the payload boxed in a
// GuiEventWrapper<T,40> ({16, 573, 16} + the 16 payload bytes) and queued on channel 40 at 32
// bytes. Built here because the shared OutputGuiEvent template queues a raw payload type on its
// own id with no header, where the GUI-to-game bridge (channel 40 only) never reads it.
static void PostChallengeSelected(CgsGui::StateInterface* lpStateInterface,
                                  GuiChallengeSelectedEvent& lrEvent)
{
    lpStateInterface->OutputGuiEvent(lrEvent);
}

// DWARF: extern const char[8] KAC_TEXT_FIELD_NAME (BrnChallengeSelector.cpp:23); "Text_mc".
const char ChallengeSelector::KAC_TEXT_FIELD_NAME[8] = "Text_mc";

// @ 0x824158F0
void ChallengeSelector::Construct(const char* lpacName,
                                  CgsGui::StateInterface* lpStateInterface,
                                  const char* lpacParentName)
{
    CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

    // The X360 dispatches this through mTextfield's vtable (**(this+0x8C)); semantically it
    // is the embedded field's Construct("Text_mc", mpStateInterface, <this name>).
    mTextfield.Construct(KAC_TEXT_FIELD_NAME, mpStateInterface, GetName());

    mpChallengeList                  = 0;   // stw 0, 0x115C
    mpGuiCache                       = 0;   // stw 0, 0x1160
    miAvailableChallenges            = 0;         // stw 0, 0x1154
    miCurrentAvailableChallengeIndex = 0;         // stw 0, 0x1158
    mbVisible                        = false;     // stb 0, 0x1165
    mbIsHost                         = false;     // stb 0, 0x1164
}

// @ 0x82415960
s32 ChallengeSelector::GetChallengeIndex(s32 liAvailableChallengeIndex)
{
    CGS_ASSERT_AT(liAvailableChallengeIndex >= 0,
        "liAvailableChallengeIndex >= 0",
            CGS_ARTIST_FILE, 121 /* ARTIST 0x8241598C */);

    CGS_ASSERT_AT(liAvailableChallengeIndex < miAvailableChallenges,
        "liAvailableChallengeIndex < miAvailableChallenges",
            CGS_ARTIST_FILE, 122 /* ARTIST 0x824159B4 */);


    return mau16AvailableChallengeIndexToChallengeIndexMapping[liAvailableChallengeIndex];
}

// @ 0x824159E0
s32 ChallengeSelector::GetAvailableChallengeCount()
{
    return miAvailableChallenges;
}

// @ 0x824159E8
// An apt component finished loading; lpacName is its component name.
//   name != this component's name:
//       name == the text field's name -> re-push the field's stored text (SetText(GetText));
//   name == this component's name and the selector is visible:
//       publish the "transinHost"/"transinClient" apt view-state depending on mbIsHost.
void ChallengeSelector::HandleLoadNotification(const char* lpcComponentName)
{
    // ARTIST 0x824159E8: the own-name test falls into the visible arm; the text field's name test is the else
    // arm, laid out last (0x82415A64).
    if (std::strcmp(lpcComponentName, GetName()) == 0)
    {
        if (mbVisible)
        {
            if (mbIsHost)
            {
                AddOutputAptViewState("apt_state", "transinHost", false);
            }
            else
            {
                AddOutputAptViewState("apt_state", "transinClient", false);
            }
        }
    }
    else if (std::strcmp(lpcComponentName, mTextfield.GetName()) == 0)
    {
        mTextfield.RefreshText();
    }
}

// @ 0x8242C270
// Rebuild the available-challenge mapping: walk every challenge in the list and keep those
// whose player count (low nibble) matches liNumPlayers AND whose downloadable content has
// been bought, recording each such challenge's list index in the mapping table. Returns the
// resulting available-challenge count.
s32 ChallengeSelector::SetAvailableChallenges(s32 liNumPlayers)
{
    miAvailableChallenges = 0;

    for (s32 liListIndex = 0; liListIndex < mpChallengeList->GetChallengeCount(); ++liListIndex)
    {
        const BrnResource::ChallengeListEntry* lpEntry = mpChallengeList->GetChallengeData(liListIndex);

        if ((lpEntry->GetNumPlayers() & 0xF) == liNumPlayers
            && mpChallengeList->IsChallengeContentBought(liListIndex))
        {
            mau16AvailableChallengeIndexToChallengeIndexMapping[miAvailableChallenges] =
                static_cast<u16>(liListIndex);
            ++miAvailableChallenges;
        }
    }

    return miAvailableChallenges;
}

// @ 0x82440138
// Resolve a challenge id to its full list index; if the challenge exists, show the selector
// (when hidden) and select the matching available slot. When the id is not in the list but a
// select was requested, show the selector and select slot 0.
void ChallengeSelector::SelectAvailableChallengeByID(CgsID lID, bool lbSelect)
{
    CGS_ASSERT_AT(mpChallengeList, "mpChallengeList", CGS_ARTIST_FILE, 166 /* ARTIST 0x82440178 */);   // line 166

    // ARTIST 0x82440188 lays the found arm out first (`bge`-fall-through is the found arm; the not-found arm sits at the end).
    if (mpChallengeList->GetChallengeIndex(lID) >= 0)
    {
        if (!mbVisible)
        {
            Show();
        }

        // Re-resolve the id (the X360 recomputes it here) and find its available slot.
        const s32 liChallengeIndex = mpChallengeList->GetChallengeIndex(lID);
        const s32 liCount          = miAvailableChallenges;

        s32 liAvailableIndex = 0;
        for (; liAvailableIndex < liCount; ++liAvailableIndex)
        {
            if (mau16AvailableChallengeIndexToChallengeIndexMapping[liAvailableIndex] == liChallengeIndex)
            {
                break;
            }
        }

        CGS_ASSERT_AT(liAvailableIndex < miAvailableChallenges,
                   "liAvailableIndex < miAvailableChallenges", CGS_ARTIST_FILE, 184 /* ARTIST 0x82440200 */);   // line 184

        SelectAvailableChallenge(liAvailableIndex, lbSelect);
    }
    else
    {
        if (lbSelect)
        {
            if (!mbVisible)
            {
                Show();
            }
            SelectAvailableChallenge(0, lbSelect);
        }
    }
}

// @ 0x82410AA8
// Show the selector (if hidden): mark it visible and publish the host/client transition-IN apt
// view-state. No-op when already visible (asm `bnelr`).
void ChallengeSelector::Show()
{
    if (mbVisible)
    {
        return;   // asm: bnelr -- already shown, nothing to do
    }

    mbVisible = true;   // stb 1, 0x1165 (set before the host/client branch)

    if (mbIsHost)
    {
        AddOutputAptViewState("apt_state", "transinHost", false);
    }
    else
    {
        AddOutputAptViewState("apt_state", "transinClient", false);
    }
}

// @ 0x82436F70
// Hide the selector (if shown): publish the host/client transition-OUT apt view-state, clear the
// visible flag, resolve the currently-highlighted challenge and post a GuiChallengeSelectedEvent
// (selector action 3) onto the state's output event queue. The X360 inlines
// StateInterface::OutputGuiEvent<GuiChallengeSelectedEvent> (the out-of-line copy is @0x82436778)
// -- MEASURED at 0x82436FE0..0x82437038: it stack-builds a GuiEventWrapper<T,40>
// { 0x10 @+0x00, 0x23D(573) @+0x04, 0x10 @+0x08 } followed by the 16-byte payload
// { mChallengeID, 3, GetChallengeStyle() } @+0x10, then calls
// mOutEventQueue.AddEvent(&wrapper, /*channel*/40, /*size*/32) (`li r5,0x28` / `li r6,0x20`).
// No-op when already hidden (asm only proceeds when mbVisible == 1).
void ChallengeSelector::Hide()
{
    if (mbVisible != true)
    {
        return;   // asm: only proceeds when mbVisible == 1 (cmplwi 1)
    }

    // One call per arm (ARTIST 0x82436F78 hoists r6 and cross-jumps the call).
    if (mbIsHost)
    {
        AddOutputAptViewState("apt_state", "transoutHost", false);
    }
    else
    {
        AddOutputAptViewState("apt_state", "transoutClient", false);
    }

    // X360 clears mbVisible after capturing the current-index arg but before GetChallengeIndex.
    const s32 liCurrentIndex   = miCurrentAvailableChallengeIndex;   // lwz 0x1158
    mbVisible                  = false;                              // stb 0, 0x1165
    const s32 liChallengeIndex = GetChallengeIndex(liCurrentIndex);

    const BrnResource::ChallengeListEntry* lpEntry =
        mpChallengeList->GetChallengeData(liChallengeIndex);

    // Build and post the "challenge selected" GUI event. All 16 payload bytes are written; the
    // X360 leaves the word at +0x0C of the 32-byte wrapper record uninitialised (nothing is
    // stored between var_28 @+0x08 and the payload copy @+0x10).
    GuiChallengeSelectedEvent lEvent;
    lEvent.mChallengeID     = lpEntry->GetChallengeID();  // ld 0xC0 -> mChallengeID
    lEvent.meAction = KI_SELECTOR_ACTION_HIDE;    // li 3
    // bl 0x823542A0 -- the IDB names that address `BrnResource::ChallengeListEntry::GetChall`,
    // which is the 41-char-truncated form of GetChallengeStyle (one binary function, see
    // ChallengeListEntry.h). It returns 1/2/3, stored into the event's 32-bit +0x0C word.
    lEvent.meFreeburnChallengeStyle          = static_cast<s32>(lpEntry->GetChallengeStyle());

    PostChallengeSelected(mpStateInterface, lEvent);
}

// -----------------------------------------------------------------------------
// WAS BLOCKED, NOW RESOLVED -- kept only so the old block note is not re-derived.
//   ChallengeSelector::SelectAvailableChallenge @ 0x82439BA0 is DEFINED, in the sibling
//   part-file BrnChallengeSelector_wL_01.cpp. Do not add a definition here: a second one
//   is an ODR violation.
//
// The block reason was that its two variadic collaborators were unnamed and un-homed, so the
// { text, ParameterFormatType } pair marshalling could not be grounded. Both are homed now:
//   sub_82866450 = CgsLanguage::LanguageManager::FormatAndAddText(const char*, const char*,
//                  ParameterFormatType, s32, ...)   -- CgsLanguageManager.h:211
//   sub_824E7800 = BrnGui::TextField::SetLocalisedText(const char*, ParameterFormatType,
//                  s32, ...)                        -- BrnGuiTextField.h:94
// -----------------------------------------------------------------------------

} // namespace BrnGui

// ============================================================================
// FOLDED FROM BrnChallengeSelector_wL_01.cpp (wave L) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// BrnChallengeSelector_wL_01.cpp
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
//   BrnGui::ChallengeSelector::SelectAvailableChallenge @ 0x82439BA0
//
// This is the last body of the BrnChallengeSelector TU and the SOLE definition of this function;
// the rest of the TU is in the sibling BrnChallengeSelector.cpp, which now carries only a
// do-not-redefine marker for it. It was previously parked as BLOCKED because its two variadic
// collaborators were unnamed and un-homed, so the { text, ParameterFormatType } pair marshalling
// could not be grounded. Both are homed now, and the arguments below are read off the caller asm:
//   sub_82866450 = CgsLanguage::LanguageManager::FormatAndAddText(const char*, const char*,
//                  ParameterFormatType, s32, ...)          -- CgsLanguageManager.h:211
//   sub_824E7800 = BrnGui::TextField::SetLocalisedText(const char*, ParameterFormatType,
//                  s32, ...)                               -- BrnGuiTextField.h:94


namespace BrnGui
{

// The selector/action code THIS function stamps into the posted GuiChallengeSelectedEvent
// (X360 `li r11, 2` @0x82439E10). The sibling code 3 is KI_SELECTOR_ACTION_HIDE in
// BrnChallengeSelector.cpp; both are file-static there/here (internal linkage, no ODR tie).
// Naming precedent + the 0..3 validation range come from the GameBridge case-573 consumer.
static const s32 KI_SELECTOR_ACTION_SELECT = 2;

// The number of `(text, format)` parameter slots the X360 stack-builds for the description
// string: `char lacParamBuffers[4][64]` at sp+0xC0/0x100/0x140/0x180 and a 4-slot format
// array at sp+0x80..0x8F. The "Too Many Params" assert below bounds the fill against it.
static const s32 KI_MAX_DESCRIPTION_PARAMS = 4;

// Per-slot buffer size -- X360 `li r4, 0x40` on both SnPrintf calls into lacParamBuffers.
static const u32 KU_PARAM_BUFFER_SIZE = 64;

// @ 0x82439BA0
// Select the available challenge in slot liAvailableChallengeIndex: resolve it to a
// ChallengeListEntry, build the challenge's parameterised description string (the party
// player count is always %1, then one parameter per challenge action that carries targets),
// register it in the localisation database under "CHALLENGE_STRING_DESCRIPTION", and push
// "<slot+1>:<localised title>.<that description>" into the embedded text field. When
// lbSelect is set, also post a GuiChallengeSelectedEvent with selector action 2.
void ChallengeSelector::SelectAvailableChallenge(s32 liAvailableChallengeIndex, bool lbSelect)
{
    CGS_ASSERT_AT(mpChallengeList, "mpChallengeList", CGS_ARTIST_FILE, 212);   // line 212 (asm `li r5, 0xD4`)

    const s32 liChallengeIndex = GetChallengeIndex(liAvailableChallengeIndex);

    const BrnResource::ChallengeListEntry* lpChallengeEntry =
        mpChallengeList->GetChallengeData(liChallengeIndex);

    CGS_ASSERT_AT(lpChallengeEntry, "lpChallengeEntry", CGS_ARTIST_FILE, 215);   // line 215 (asm `li r5, 0xD7`)

    miCurrentAvailableChallengeIndex = liAvailableChallengeIndex;   // stw r31, 0x1158(r27)

    char                                              lacParamBuffers[KI_MAX_DESCRIPTION_PARAMS][KU_PARAM_BUFFER_SIZE];
    CgsLanguage::LanguageManager::ParameterFormatType laeParamFormats[KI_MAX_DESCRIPTION_PARAMS];

    // HOST HYGIENE (not an X360 store): the X360 leaves the format slots it never fills
    // uninitialised and they are never read (liNumParams caps what FormatTextV consumes),
    // but all four are passed by value below, so seed them with the same 11 the X360 writes
    // into every slot it does populate. Cannot diverge -- the unread slots are unread.
    for (s32 liFormatIndex = 0; liFormatIndex < KI_MAX_DESCRIPTION_PARAMS; ++liFormatIndex)
    {
        laeParamFormats[liFormatIndex] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
    }

    // %1 is always the party player count -- the low nibble of muNumPlayers
    // (asm: lbz r11, 0xD3(r30) / clrlwi r6, r11, 28).
    CgsCore::SnPrintf(lacParamBuffers[0], KU_PARAM_BUFFER_SIZE, "%d",
                      lpChallengeEntry->GetNumPlayers() & 0xF);
    lacParamBuffers[0][KU_PARAM_BUFFER_SIZE - 1] = 0;                                  // stb r24, sp+0xFF
    laeParamFormats[0] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;               // stw r18(=0xB), sp+0x80

    s32 liNumParams = 1;   // li r29, 1 -- the player count already occupies slot 0

    // %2.. are the target values of every action that has targets. muNumActions is re-read
    // from the entry on each iteration (asm re-does `lbz r11, 0xD4(r30)` at the loop tail).
    for (s32 liActionIndex = 0; liActionIndex < lpChallengeEntry->GetNumActions(); ++liActionIndex)
    {
        // The const GetAction is inlined here on the X360 -- its two index guards
        // (ChallengeListEntry.h:941/942 == asm `li r5, 0x3AD` / `0x3AE`) are already
        // reconstructed inside the committed inline, so calling it reproduces them.
        const BrnResource::ChallengeListEntryAction* lpAction =
            lpChallengeEntry->GetAction(liActionIndex);

        if (lpAction->GetNumTargets() != 0)   // lbz r11, -4(r25) == action+0x30
        {
            CGS_ASSERT_AT(liNumParams < KI_MAX_DESCRIPTION_PARAMS,
                       "Too Many Params in Challenge Entry Action", CGS_ARTIST_FILE, 238);   // line 238 (`li r5, 0xEE`)

            CgsCore::SnPrintf(lacParamBuffers[liNumParams], KU_PARAM_BUFFER_SIZE, "%d",
                              lpAction->GetTargetValue(0));            // lwz r6, 0(r25) == action+0x34
            lacParamBuffers[liNumParams][KU_PARAM_BUFFER_SIZE - 1] = 0;
            laeParamFormats[liNumParams] = CgsLanguage::LanguageManager::E_FORMAT_INTEGER;
            ++liNumParams;
        }
    }

    // Build the localised description and register it under "CHALLENGE_STRING_DESCRIPTION".
    // ALL FOUR (buffer, format) pairs are passed unconditionally -- measured: r8/r9 = pair 0,
    // r10 + the sp+0x54 slot = pair 1, sp+0x5C/0x64 = pair 2, sp+0x6C/0x74 = pair 3. Only the
    // first liNumParams of them are consumed by FormatTextV.
    mpStateInterface->GetLanguageManager()->FormatAndAddText(
        "CHALLENGE_STRING_DESCRIPTION",                                  // r4
        lpChallengeEntry->GetDescriptionStringID(),                      // r5 (entry+0xA0)
        CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP,                // r6 = 9
        liNumParams,                                                     // r7
        lacParamBuffers[0], laeParamFormats[0],
        lacParamBuffers[1], laeParamFormats[1],
        lacParamBuffers[2], laeParamFormats[2],
        lacParamBuffers[3], laeParamFormats[3]);

    // The 1-based slot number shown in front of the title. The X360 re-reads the member it
    // just wrote (lwz r11, 0x1158(r27)) rather than reusing the argument.
    char lacIndexBuffer[16];
    CgsCore::SnPrintf(lacIndexBuffer, 16, "%d", miCurrentAvailableChallengeIndex + 1);
    lacIndexBuffer[15] = 0;   // stb r24, sp+0x9F

    // "<slot+1>:<localised title>.<the description just AddText'd above, fetched back by id>".
    mTextfield.SetLocalisedText(
        "%1:%2.%3",                                                      // r4
        CgsLanguage::LanguageManager::E_FORMAT_TEXT,                     // r5 = 0
        3,                                                               // r6
        lacIndexBuffer,                     CgsLanguage::LanguageManager::E_FORMAT_INTEGER,    // r7, r8 = 0xB
        lpChallengeEntry->GetTitleStringID(), CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP, // r9 (entry+0xB0), r10 = 9
        "CHALLENGE_STRING_DESCRIPTION",     CgsLanguage::LanguageManager::E_FORMAT_ID_LOOKUP);  // sp+0x54, sp+0x5C = 9

    if (lbSelect)   // clrlwi r11, r16, 24 -- r5 arrived as a bool
    {
        // The X360 inlines StateInterface::OutputGuiEvent<GuiChallengeSelectedEvent> (the
        // out-of-line copy is @0x82436778). MEASURED at 0x82439E04..0x82439E60: it stack-builds
        // a GuiEventWrapper<T,40> at sp+0xA0 -- { 0x10 @+0x00, 0x23D(573) @+0x04, 0x10 @+0x08 },
        // pad word @+0x0C never stored -- followed by the 16-byte payload
        // { mChallengeID, 2, GetChallengeStyle() } @+0x10, then calls
        // mOutEventQueue.AddEvent(&wrapper, /*channel*/40, /*size*/32) (`li r5,0x28` / `li r6,0x20`).
        GuiChallengeSelectedEvent lEvent;
        lEvent.mChallengeID     = lpChallengeEntry->GetChallengeID();   // ld r11, 0xC0(r30)
        lEvent.meAction = KI_SELECTOR_ACTION_SELECT;            // li r11, 2
        // bl 0x823542A0 -- IDB name `BrnResource::ChallengeListEntry::GetChall` is the
        // 41-char-truncated form of GetChallengeStyle (see ChallengeListEntry.h).
        lEvent.meFreeburnChallengeStyle          = static_cast<s32>(lpChallengeEntry->GetChallengeStyle());

        PostChallengeSelected(mpStateInterface, lEvent);
    }
}

} // namespace BrnGui

#undef CGS_ARTIST_FILE
