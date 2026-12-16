#include "GameSource/Gui/Flow/Screen/Components/BrnImageGallerySelectable.h"

#include <cstring>   // std::strcmp (the X360 inlines the compares)

// BrnGui::ImageGallerySelectable -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Bodied here (3 ledger functions, DWARF primary file
// GameSource/Gui/Flow/Screen/Components/BrnImageGallerySelectable.cpp):
//   ImageGallerySelectable::Construct               @0x82419878
//   ImageGallerySelectable::Update                  @0x82419910
//   ImageGallerySelectable::HandleLoadNotifications @0x82419998
//   ImageGallerySelectable::Select                  (empty; shares a folded body)

namespace BrnGui
{

const char ImageGallerySelectable::KAC_CATEGORY_TEXT_NAME[12]  = "Category_mc";
const char ImageGallerySelectable::KAC_COLLECTED_TEXT_NAME[13] = "Collected_mc";

// The console's override is empty.
void ImageGallerySelectable::Select()
{
}

// @ 0x82419878 -- the component subobject first (this+0x18), then the selectable,
// then the two text-field children: each Construct dispatched through the field's
// vtable slot 0 (TextField overrides the component Construct), passing this
// component's state interface (+0xA0) and its own name buffer (+0x1C) as the parent.
void ImageGallerySelectable::Construct(const char* lpacName,
                                       CgsGui::StateInterface* lpStateInterface,
                                       const char* lpacParentName, u64 luId)
{
    CgsGui::GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);
    Selectable::Construct(lpacName, lpStateInterface, lpacParentName, luId);
    mCategoryText.Construct(KAC_CATEGORY_TEXT_NAME, mpStateInterface, macName);
    mCollectedText.Construct(KAC_COLLECTED_TEXT_NAME, mpStateInterface, macName);
}

// @ 0x82419910 -- nothing to do until the selectable is dirtied; then the apt state
// mirrors highlighted / highlightable / hidden.
void ImageGallerySelectable::Update()
{
    // The flag tests compare with true (rlwinm + cmplwi <flag> @0x82419918/30/60), unlike the
    // other selectables' plain GetFlag tests.
    if (IsDirty() == true)
    {
        ClearFlag(E_FLAG_DIRTY);

        if (IsHighlighted() == true)
        {
            AddOutputAptViewState("apt_state", "selected", false);
        }
        else if (IsHighlightable() == true)
        {
            AddOutputAptViewState("apt_state", "unselected", false);
        }
        else
        {
            AddOutputAptViewState("apt_state", "invisible", false);
        }
    }
}

// @ 0x82419998 -- two inlined strcmps against the children's names; a just-loaded
// child re-pushes its stored text (the ImageGalleryCarouselItem idiom).
bool ImageGallerySelectable::HandleLoadNotifications(const char* lpcComponentName)
{
    bool lbReturnValue = false;
    if (std::strcmp(mCategoryText.GetName(), lpcComponentName) == 0)
    {
        mCategoryText.RefreshText();
        lbReturnValue = true;
    }
    else if (std::strcmp(mCollectedText.GetName(), lpcComponentName) == 0)
    {
        mCollectedText.RefreshText();
        lbReturnValue = true;
    }
    return lbReturnValue;
}

}
