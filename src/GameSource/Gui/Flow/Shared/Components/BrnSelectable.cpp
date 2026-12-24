// ===================================================================================
// BrnGui::Selectable -- implementation
//   class:BrnGui::Selectable
//
// The highlight/select item base every menu-ish component mixes in. Reconstructed from the
// X360 ARTIST build: the four state-flag setters return whether the flag changed and raise
// the dirty bit (0x10) on a change; Update toggles the dirty bit; Construct seeds the id +
// clears the flags (the GuiComponent identity is constructed by the derived class).
// ===================================================================================
#include "GameSource/Gui/Flow/Shared/Components/BrnSelectable.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_FAIL_STREAM_AT

#define CGS_ARTIST_BRNSELECTABLE_H_FILE "..\\..\\..\\GameSource\\Gui/Flow/Shared/Components/BrnSelectable.h"

namespace BrnGui
{
    // @0x824E30F0 -- mId = id (r7), mxFlags = 0. name/si/parentName feed the derived class's
    // GuiComponent::Construct, not this base.
    void Selectable::Construct(const char* /*lpacName*/, CgsGui::StateInterface* /*lpStateInterface*/,
                               const char* /*lpacParentName*/, u64 luId)
    {
        mId     = luId;
        mxFlags = 0;
    }

    // ARTIST 0x824E56E0: set or clear the Active bit; a change also marks the item dirty.
    bool Selectable::SetActive(bool lbActive)
    {
        if (lbActive != IsActive())
        {
            if (lbActive)
            {
                SetFlag(E_FLAG_ACTIVE);
            }
            else
            {
                ClearFlag(E_FLAG_ACTIVE);
            }

            SetDirty();
            return true;
        }

        return false;
    }

    // ARTIST 0x824E5730: set or clear the Highlightable bit; a change also marks the item dirty.
    bool Selectable::SetHighlightable(bool lbHighlightable)
    {
        if (lbHighlightable != IsHighlightable())
        {
            if (lbHighlightable)
            {
                SetFlag(E_FLAG_HIGHLIGHTABLE);
            }
            else
            {
                ClearFlag(E_FLAG_HIGHLIGHTABLE);
            }

            SetDirty();
            return true;
        }

        return false;
    }

    // ARTIST 0x824E5780: set or clear the Selectable bit; a change also marks the item dirty.
    bool Selectable::SetSelectable(bool lbSelectable)
    {
        if (lbSelectable != IsSelectable())
        {
            if (lbSelectable)
            {
                SetFlag(E_FLAG_SELECTABLE);
            }
            else
            {
                ClearFlag(E_FLAG_SELECTABLE);
            }

            SetDirty();
            return true;
        }

        return false;
    }

    // @0x824E57D0 -- set/clear the Highlighted bit (asserting a highlightable item); dirty.
    bool Selectable::SetHighlighted(bool lbHighlighted)
    {
        if (lbHighlighted != IsHighlighted())
        {
            CGS_ASSERT_STREAM_AT(IsHighlightable() || !lbHighlighted,
                "Setting unhighlightable item to highlighted!", CGS_ARTIST_BRNSELECTABLE_H_FILE, 395);
            if (lbHighlighted)
                SetFlag(E_FLAG_HIGHLIGHTED);
            else
                ClearFlag(E_FLAG_HIGHLIGHTED);
            SetDirty();
            return true;
        }
        return false;
    }

    // @0x8240FC88 -- the base per-frame update just toggles the dirty bit (MenuItem overrides
    // this to push its apt state).
    void Selectable::Update()
    {
        mxFlags = static_cast<u8>(mxFlags ^ E_FLAG_DIRTY);
    }

    // The base "select" action is a no-op (no out-of-line X360 body -- it is inlined/empty on
    // the base and overridden by the concrete selectables that act on selection, e.g.
    // ImageGallerySelectable::Select). MenuItem uses this base default (vtable slot 4).
    void Selectable::Select()
    {
    }
}
