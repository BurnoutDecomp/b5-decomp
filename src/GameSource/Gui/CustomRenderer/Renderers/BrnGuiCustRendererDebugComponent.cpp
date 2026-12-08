#include "GameSource/Gui/CustomRenderer/BrnGuiCustRendererDebugComponent.h"
#include "GameSource/Gui/BrnCustomRendererManager.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX GuiCustRendererDebugComponent::UpdateBoostColours
// @0x824F7C48. The full class declaration is shared with the manager-owned debug component; the
// DecFIGS accessor returns the embedded BoostBarRenderer without importing the console's +0xE520 offset.

namespace BrnGui
{
void GuiCustRendererDebugComponent::UpdateBoostColours()
{
    // DWARF BrnGuiCustRendererDebugComponent.cpp:362 / :363: lv3InnerBoost and lv3OuterBoost are declared
    // first and assigned from the accessors' returned vectors (ARTIST copies each result with an
    // lvx128 / stvx128 pair, 0x824F7C88 / 0x824F7C98, and loads the manager at 0xC(this) twice).
    Vector3 lv3InnerBoost;
    Vector3 lv3OuterBoost;

    lv3InnerBoost = mpCustRenderManager->GetBoostBarRendererInstance()->GetInnerBoostBarColour();
    lv3OuterBoost = mpCustRenderManager->GetBoostBarRendererInstance()->GetOuterBoostBarColour();

    mfBoostInnerRed   = lv3InnerBoost.GetX();  // guest +0x24
    mfBoostInnerGreen = lv3InnerBoost.GetY();  // guest +0x28
    mfBoostInnerBlue  = lv3InnerBoost.GetZ();  // guest +0x2C
    mfBoostOuterRed   = lv3OuterBoost.GetX();  // guest +0x18
    mfBoostOuterGreen = lv3OuterBoost.GetY();  // guest +0x1C
    mfBoostOuterBlue  = lv3OuterBoost.GetZ();  // guest +0x20
}
}
