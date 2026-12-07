// BrnCarouselSliderBar.cpp
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX.
//
//   Construct  @ 0x8241BB50 -- base GuiComponent::Construct, then mbVisible = true,
//                              mbAptUpdatestate = false.
//   Update     @ 0x8241BB90 -- compute the bar start/end as integer percentages of the
//                              item count and publish them as the "BarStart"/"BarEnd" apt
//                              view states; if the visibility was just changed, also publish
//                              "vis_state" + "apt_updatestate" and clear the dirty flag.
//   SetVisible @ 0x8241BD18 -- store mbVisible and raise mbAptUpdatestate.
//
// Update math (X360 floats):
//   start% = itemCount                    / (firstItem + 4) * 100  (flt_820049E0 = 100.0,
//   end%   = (itemCount + numVisibleItems) / (firstItem + 4) * 100   flt_82001C98 = 1.0,
//                                                                    flt_82F25648 = KF_NUM_VISIBLE_ITEMS)
// Each value is converted to int (fctiwz) and formatted with "%d" into an 8-byte buffer that
// is force-terminated at [7]. The percentages are published via the GuiComponent apt-view-
// state plumbing (the X360 reaches AddOutputAptViewState with immediate == 0 = false).

#include "GameSource/Gui/Flow/Screen/Components/BrnCarouselSliderBar.h"

#include "GameShared/GameClasses/Gui/Model/State/CgsGuiStateInterface.h" // CgsGui::StateInterface
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                  // CgsCore::SPrintf

namespace BrnGui
{

// BrnCarouselSliderBar.cpp:23/:24 -- the apt-view-state ids the bar extents are published to
// (off_82F253D4 / off_82F253D8).
const char* CarouselSliderBar::mspacBarStartID = "BarStart";
const char* CarouselSliderBar::mspacBarEndID = "BarEnd";

// BrnCarouselSliderBar.cpp:26 / :27 -- number of items visible at once, as an integer (DWARF holds its value, 5)
// and in float form for the end-extent calculation. DWARF gives the float no constant value, and ARTIST's copy
// (0x82F25648) sits in .data rather than .rdata: it is initialised from the integer, so the compiler cannot treat
// it as a literal (D18; the same shape as BrnEATraxMenuComponent's KF_NUM_VISIBLE_TRACKS).
const s32 CarouselSliderBar::KI_NUM_VISIBLE_ITEMS = 5;
const f32 CarouselSliderBar::KF_NUM_VISIBLE_ITEMS = static_cast<f32>(KI_NUM_VISIBLE_ITEMS);

// The pooled literals 100.0f (flt_820049E0) and 1.0f (flt_82001C98, the numerator of 1/(firstItem+4)) are open-coded below:
// DWARF names no constant for either, and a named file-static copy of the same value is folded into the other unity
// members' literals (BrnEATraxMenuComponent::SendDrawInformationToApt loads 100.0f / 1.0f from it).

// @ 0x8241BB50
void CarouselSliderBar::Construct(const char* lpacName, CgsGui::StateInterface* lpStateInterface,
                                  const char* lpacParentName)
{
    GuiComponent::Construct(lpacName, lpStateInterface, lpacParentName);
    mbVisible        = true;    // stb 1, 0x8C
    mbAptUpdatestate = false;   // stb 0, 0x8D
}

// @ 0x8241BB90
void CarouselSliderBar::Update(s32 lmNumCars, s32 liCurrentIndex)
{
    // DWARF BrnCarouselSliderBar.cpp:70..:78: liEffectiveNumSlots, lfEffectiveNumSlots, lfCurrentIndex and the two
    // eight-byte number buffers. X360: the effective slot count is the car count plus four; `1.0f / x` is formed once
    // (f29 = fdivs(1.0, (float)slots)) and shared by the two extents.
    const s32 liEffectiveNumSlots = lmNumCars + 4;
    const f32 lfEffectiveNumSlots = static_cast<f32>(liEffectiveNumSlots);
    const f32 lfCurrentIndex      = static_cast<f32>(liCurrentIndex);

    char lacBarStartNum[8];
    // BarStart = (index * 100) * (1 / slots)
    CgsCore::SPrintf(lacBarStartNum, 8, "%d",
                     static_cast<s32>((lfCurrentIndex * 100.0f) * (1.0f / lfEffectiveNumSlots)));
    lacBarStartNum[7] = 0;

    char lacBarEndNum[8];
    // BarEnd = ((index + KF_NUM_VISIBLE_ITEMS) * (1 / slots)) * 100
    CgsCore::SPrintf(lacBarEndNum, 8, "%d",
                     static_cast<s32>(((KF_NUM_VISIBLE_ITEMS + lfCurrentIndex) * (1.0f / lfEffectiveNumSlots)) * 100.0f));
    lacBarEndNum[7] = 0;

    AddOutputAptViewState(mspacBarStartID, lacBarStartNum, false);
    AddOutputAptViewState(mspacBarEndID, lacBarEndNum, false);

    if (mbAptUpdatestate)
    {
        if (mbVisible)
            AddOutputAptViewState("vis_state", "visible", false);
        else
            AddOutputAptViewState("vis_state", "invisible", false);
        AddOutputAptViewState("apt_updatestate", "1", false);
        mbAptUpdatestate = false;   // stb 0, 0x8D
    }
}

// @ 0x8241BD18
void CarouselSliderBar::SetVisible(bool lbVisible)
{
    mbVisible        = lbVisible;   // stb r4, 0x8C
    mbAptUpdatestate = true;        // stb 1, 0x8D
}

} // namespace BrnGui
