// ===================================================================================
// BrnGui::MenuToggle -- implementation
//   class:BrnGui::MenuToggle
//
// Reconstructed store-for-store from the X360 ARTIST build:
//   Construct                  @ 0x824E8938   Update            @ 0x824E8AB0
//   SetupMenuToggle            @ 0x824EA0A0   Unloaded          @ 0x824E55D0
//   Clear                      @ 0x824E55E0   Select            @ 0x824E55F8
//   AppendExpectedAptComponent @ 0x824E5610   GetHighlightedId  @ 0x82489080
//   HighlightNext              @ 0x82482860   HighlightPrevious @ 0x824828D8
//
// 2026-08-02: the three cursor methods used to reach the row's option group through a raw
// `*(void***)this` flat vtable. Nothing in this tree ever writes a vtable word into a
// modelled component head, so that dispatch would have jumped through an uninitialised
// pointer the first time it ran. The class is now re-homed onto BrnGui::Selectable (see
// the header) and every call below is by name.
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnMenuToggle.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameSource/Gui/BrnGuiCache.h"              // BrnGui::GuiCache
#define CGS_ARTIST_BRNMENUTOGGLE_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnMenuToggle.cpp"
namespace BrnGui
{
    // off_82F27460 -- the toggle's per-state apt view-state names.
    //
    // ⭐⭐ ALL FIVE ENTRIES ARE NOW READ OUT OF THE IMAGE (2026-09-07, issue #3). The table
    // used to carry GUESSED strings for [3]/[4] ("Unhighlighted"/"Highlighted") on the stated
    // grounds that only the ladder was binary-attested. THEY WERE WRONG, and they are the
    // reason the CS_LIVERY screen's livery / paint-finish rows never drew:
    //   0x82F27460 -> 0x8204B13C "Invisible"    0x82F27464 -> 0x8204B13C "Invisible"
    //   0x82F27468 -> 0x8206B5A0 "Disabled"     0x82F2746C -> 0x8206B594 "Unselected"
    //   0x82F27470 -> 0x8206B588 "Selected"
    // (Update @0x824E8AB0 indexes exactly this block: `lis r11, off_82F27460@ha /
    //  slwi r9, r10, 2 / lwzx r5, r9, r11` with r10 in 1..4.)
    //
    // ⛔ WHY A WRONG STRING HERE IS INVISIBLE AND FATAL. The value is pushed as the component's
    // "apt_state" and the movie's AS hands it straight to gotoAndPlay(). B5MENUTOGGLE.bundle's
    // frame labels are `selected` / `unselected` / `disabled` / `invisible`; the label hash is
    // case-folding (EAStringC::CalculateHashValue lowercases, HashFindKey uses EqualNoCaseHash),
    // so "Selected" resolves and "Highlighted" resolves to NOTHING -- AptLabelToFrame returns -1,
    // the caller's `>= 0` gate skips the seek, and the clip stays on the frame Initialize left it
    // on, which is `invisible`. No assert, no log line, no drawn row. The sibling
    // BrnGui::MenuItem table (@0x82F27430) and BrnGui::TableRow (@0x82F27444) already carried the
    // right vocabulary, which is exactly why every other menu row on this build draws.
    const char* MenuToggle::KAC_STATE_NAMES[MenuToggle::E_MENUTOGGLESTATES_COUNT] =
    {
        "Invisible",     // [0] E_MENUTOGGLESTATES_UNUSED (aliases INVISIBLE's string)
        "Invisible",     // [1] E_MENUTOGGLESTATES_INVISIBLE
        "Disabled",      // [2] E_MENUTOGGLESTATES_DISABLED
        "Unselected",    // [3] E_MENUTOGGLESTATES_UNHIGHLIGHTED
        "Selected",      // [4] E_MENUTOGGLESTATES_HIGHLIGHTED
    };

    // ---- Construct @ 0x824E8938 -----------------------------------------------------
    void MenuToggle::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                               const char* lpacParentName, u64 luAptId)
    {
        CGS_ASSERT_STREAM_AT(lpacName != 0, "Invalid name", CGS_ARTIST_BRNMENUTOGGLE_FILE, 59);                      // cpp:59 (streamed)
        CGS_ASSERT_STREAM_AT(lpStateInterface != 0, "Invalid state interface", CGS_ARTIST_BRNMENUTOGGLE_FILE, 60);   // cpp:60 (streamed)

        // X360: CgsGui::GuiComponent::Construct(this + 0x18, name, stateInterface, parent).
        CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);

        SetId(luAptId);   // std r19, 0x10(this)
        ClearFlags();     // stb 0,   0x0C(this)

        // Both children are parented on THIS row's own name buffer (X360 passes this + 0x1C).
        const char* lpacChildParent = GetName();

        // ARTIST 0x824E8A5C: `li r7, -1; clrldi r7, r7, 0x20` = Selectable::K_INVALID_ID (DWARF
        // BrnSelectable.h:23 `const uint64_t K_INVALID_ID = 4294967295`), not an all-ones u64.
        mItemText.Construct("ItemText", lpStateInterface, lpacChildParent,
                            K_INVALID_ID);
        mTitleText.Construct("TitleText", lpStateInterface, lpacChildParent);

        mTitleText.SetAutoSize(true);   // stb 1, 0xE8E(this) == mTitleText (+0xD68) + 0x126 mbAutosize
    }

    // ---- AppendExpectedAptComponent @ 0x824E5610 ------------------------------------
    // The X360 signature is (this, flow, cache, withTitle) and it calls
    // GuiCache::AppendExpectedAptComponent(cache, flow, <name>) three times: the row's own
    // component name (this + 0x1C), the caption field's (this + 0xD6C) when the flag is set,
    // and the option selection's (this + 0xC4).
    void MenuToggle::AppendExpectedAptComponent(GuiFlow leFlow, GuiCache* lpGuiCache,
                                                bool lbWithTitle)
    {
        lpGuiCache->AppendExpectedAptComponent(leFlow, GetName());
        if (lbWithTitle)
        {
            lpGuiCache->AppendExpectedAptComponent(leFlow, mTitleText.GetName());
        }
        lpGuiCache->AppendExpectedAptComponent(leFlow, mItemText.GetName());
    }

    // ---- SetupMenuToggle @ 0x824EA0A0 -----------------------------------------------
    // The caption goes to the title field (the pooled empty string when none is supplied),
    // the option payload straight to the selection, then the row is dirtied.
    void MenuToggle::SetupMenuToggle(s32 liNumOptions, bool lbWrapped, const char* lpacText,
                                     const char** lppacOptions, u64* lpu64Ids)
    {
        // One SetText per arm (ARTIST hoists the field address and cross-jumps the two calls,
        // 0x824EA0C4..0x824EA0DC); unk_820046A7 == "".
        if (lpacText != NULL)
        {
            mTitleText.SetText(lpacText);
        }
        else
        {
            mTitleText.SetText("");
        }
        mItemText.SetupTextSelection(liNumOptions, lbWrapped, lppacOptions, lpu64Ids);
        SetDirty();                                     // *(this+0xC) |= 0x10
    }

    // ---- Clear @ 0x824E55E0 ---------------------------------------------------------
    // Tail-call of the option selection's component clear (its slot 6).
    void MenuToggle::Clear()
    {
        mItemText.Clear();
    }

    // ---- Unloaded @ 0x824E55D0 ------------------------------------------------------
    void MenuToggle::Unloaded()
    {
        miLoadedItems = 0;   // stb 0, 0xE90(this)
    }

    // ---- Select @ 0x824E55F8 --------------------------------------------------------
    // Tail-call of the option selection's Select (its slot 4).
    void MenuToggle::Select()
    {
        mItemText.Select();
    }

    // ---- Update @ 0x824E8AB0 --------------------------------------------------------
    // Lazy apt refresh: when the dirty bit is set, clear it, resolve the view state off the
    // flag byte (bit0 active / bit2 selectable-enabled / bit3 highlighted), push it, then
    // update the option selection. When not dirty, do nothing.
    void MenuToggle::Update()
    {
        if (!IsDirty())
        {
            return;
        }

        ClearFlag(E_FLAG_DIRTY);   // X360 `xori 0x10` -- the bit was set, so xor == clear

        MenuToggleStates leState;
        if (!IsActive())
        {
            leState = E_MENUTOGGLESTATES_INVISIBLE;
        }
        else if (!IsSelectable())
        {
            leState = E_MENUTOGGLESTATES_DISABLED;
        }
        else
        {
            // X360: `((_cntlzw(flags & 8) & 0x20) == 0) + 3` -- 4 when bit 3 is set, else 3.
            leState = IsHighlighted() ? E_MENUTOGGLESTATES_HIGHLIGHTED
                                      : E_MENUTOGGLESTATES_UNHIGHLIGHTED;
        }

        // X360: CgsGui::GuiComponent::AddOutputAptViewState(this + 0x18, ...).
        AddOutputAptViewState("apt_state", KAC_STATE_NAMES[leState], false);

        mItemText.Update();
    }

    // ---- GetHighlightedId @ 0x82489080 ----------------------------------------------
    u64 MenuToggle::GetHighlightedId()
    {
        return mItemText.GetHighlightedId();
    }

    // ---- HighlightNext @ 0x82482860 -------------------------------------------------
    bool MenuToggle::HighlightNext()
    {
        if (mItemText.HighlightNext(false))   // success arm first (ARTIST beq to the li r3,0 tail)
        {
            SetDirty();
            return true;
        }
        return false;
    }

    // ---- HighlightPrevious @ 0x824828D8 ---------------------------------------------
    bool MenuToggle::HighlightPrevious()
    {
        if (mItemText.HighlightPrevious(false))   // success arm first (ARTIST beq to the li r3,0 tail)
        {
            SetDirty();
            return true;
        }
        return false;
    }
}
