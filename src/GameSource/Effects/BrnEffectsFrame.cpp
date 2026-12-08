#include "types.hpp"
#include "SharedClasses/Graphics/BrnEffectsData.h"   // BrnEffectsFrame and its six data structs

// ARTIST's `../Effects/BrnEffectsFrame.cpp` unity member (DWARF Effects/BrnEffectsFrame.cpp:36 `void
// BrnEffectsFrame::Construct()`; its call list names the Construct of BloomData, VignetteData, DepthOfFieldData,
// BlurData, TintData2d and TintData). The body was a header `inline` in SharedClasses/Graphics/BrnEffectsData.h
// (kept as it was: measured exact, 476 B); it is a real out-of-line function at its
// DWARF home: ARTIST 0x822791E8 (476 B) is called by BrnGraphics::EffectsArbitrator::Construct 0x824008C0 (a
// BrnGraphicsUnity member) and is never inlined there, which is what a definition that the other unity cannot see
// gives. Destruct / Prepare / Release (DWARF :71 / :86 / :103) have no statements.
void BrnEffectsFrame::Construct()
{
    mbUseBloom = false;
    mbUseVignette = false;
    mbUseDepthOfField = false;
    mbUseBlur = false;
    mbUseTint = false;
    mbUseTint2d = false;

    mfBloomWeight = 0.0f;
    mfVignetteWeight = 0.0f;
    mfDepthOfFieldWeight = 0.0f;
    mfBlurWeight = 0.0f;
    mfTintWeight = 0.0f;
    mf2dTintWeight = 0.0f;

    mBloomData.Construct();
    mVignetteData.Construct();
    mDepthOfFieldData.Construct();
    mBlurData.Construct();
    mTintData.Construct();
    mTintData2d.Construct();
    mMotionBlurData.Construct();
}
