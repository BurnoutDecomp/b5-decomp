#include "SDKs/Packages/ICE/ICEDataEnums.hpp"

// ============================================================================
// SDKs/Packages/ICE/ICEDataEnums.cpp
//
// Out-of-line ICE data definitions. Currently just ICE::ICEParameter::SetValue
// (the one exported function in this slice, @0x8252ACE0); other ICEDataEnums
// definitions (category-name tables, etc.) join this file as their TUs land.
// ============================================================================

namespace ICE
{

// The discrete-value token tables of the element schema, `char *[N]` objects in DWARF ICEDataEnums.cpp:22 / :28 / :46 /
// :55 / :65 / :73 (extern, so external linkage). ARTIST keeps them in .data, and the info-list refresh indexes
// ICEShakeTypeNames at run time (RefreshInfoList 0x8252ECDC loads from 0x82F28624). The strings are the image's.
char* ICEBoolNames[2] = { const_cast<char*>("No"), const_cast<char*>("Yes") };
char* ICESpaceNames[14] =
{
    const_cast<char*>("Car"), const_cast<char*>("World"), const_cast<char*>("Hybrid"), const_cast<char*>("Scene"),
    const_cast<char*>("Car 2"), const_cast<char*>("TrafficLight"), const_cast<char*>("Takedown"),
    const_cast<char*>("Impact"), const_cast<char*>("ReverseTakedown"), const_cast<char*>("Gameplay"),
    const_cast<char*>("Heading"), const_cast<char*>("Bystander"), const_cast<char*>("Heading2"),
    const_cast<char*>("LooseHeading")
};
char* ICEFadeColorNames[5] =
{
    const_cast<char*>("Black"), const_cast<char*>("White"), const_cast<char*>("Red"), const_cast<char*>("Green"),
    const_cast<char*>("Blue")
};
char* ICEShakeTypeNames[6] =
{
    const_cast<char*>("None"), const_cast<char*>("Jog"), const_cast<char*>("Still"), const_cast<char*>("WalkFast"),
    const_cast<char*>("WalkSlow"), const_cast<char*>("Procedural")
};
char* BlendCurveNames[4] =
{
    const_cast<char*>("Linear"), const_cast<char*>("Sinusoidal"), const_cast<char*>("Exponential Symmetrical"),
    const_cast<char*>("Exponential Out X-Cubed")
};
char* InterpolationMethodNames[2] = { const_cast<char*>("Slerp"), const_cast<char*>("Rotate About Car") };

// ICE::ICEChannel::EnforceSpacing(u16 lu16Interval, f32 lfMinSpacing)  @0x8252C4F0
//
// Enforce a minimum parameter spacing of lfMinSpacing on either side of the keyed
// interval lu16Interval. Forward sweep pushes each interval parameter up to at
// least param[n-1]+spacing (max); backward sweep pulls each down to at most
// param[n+1]-spacing (min). Only writable interior slots (1 <= n < mu16Intervals)
// are touched; the store is ICEParameter::SetValue (clamp [0,1] + round-half-up
// pack), which the backward sweep inlined in the asm.
void ICEChannel::EnforceSpacing(u16 lu16Interval, f32 lfMinSpacing)
{
    // No DWARF for this function (declared at ICEDataEnums.hpp:408, defined in no dumped .cpp); the
    // evidence is ARTIST 0x8252C4F0: the bound is GetNumIntervals() (lhz + extsh) less one, held in a
    // register across the loop, and each (u16)(interval +/- 1) is narrowed where it is used.
    const s32 liLastInterval = GetNumIntervals() - 1;

    // Forward: param[n] = max(param[n], param[n-1] + lfMinSpacing).
    for (s32 liInterval = (s32)lu16Interval; liInterval < liLastInterval; ++liInterval)
    {
        const f32 lfPrev   = GetIntervalParameter((u16)liInterval);
        const f32 lfThis   = GetIntervalParameter((u16)(liInterval + 1));
        const f32 lfFloor  = lfPrev + lfMinSpacing;
        if ((u16)(liInterval + 1) != 0 && (u16)(liInterval + 1) < mu16Intervals)
        {
            const f32 lfNew = rw::math::vpu::Max(lfThis, lfFloor);
            mpParameters[(u16)(liInterval + 1) - 1].SetValue(lfNew);
        }
    }

    // Backward: param[n] = min(param[n], param[n+1] - lfMinSpacing).
    for (s32 liInterval = (s32)lu16Interval; liInterval > 1; --liInterval)
    {
        const f32 lfNext   = GetIntervalParameter((u16)liInterval);
        const f32 lfThis   = GetIntervalParameter((u16)(liInterval - 1));
        const f32 lfCeil   = lfNext - lfMinSpacing;
        if ((u16)(liInterval - 1) != 0 && (u16)(liInterval - 1) < mu16Intervals)
        {
            const f32 lfNew = rw::math::vpu::Min(lfThis, lfCeil);
            mpParameters[(u16)(liInterval - 1) - 1].SetValue(lfNew);
        }
    }
}

// ICE::ICEChannel::GetIntervalStart() const  @0x82531810
//
// The parameter value at the START of the channel's CURRENT interval:
// GetIntervalParameter(mu16CurrentInterval) with the sentinel rules (0 -> 0.0,
// >= mu16Intervals -> 1.0).
//
// ⭐ OVERLOAD CORRECTED 2026-08-01, the same defect as ICEChannel::
// GetIntervalBracket in ICEData.cpp. This body used to be attached to the
// GetIntervalStart(u16) sibling with a `(void)lu16Interval;` line explaining that
// the argument was ignored. It is not ignored -- it was never there: 0x82531810
// touches only r3 (`lhz r11, 4(r3)` = mu16CurrentInterval) and its caller, the
// public ICETake::SetParameter @0x82534118, calls it with r3 alone
// (`addi r3, r31, 0x174; bl ICEChannel::GetIntervalStart` at 0x825341F0). Both
// overloads are DWARF-declared (ICEDataEnums.hpp:402 and :403); this is the :402
// no-argument one. The interval-argument sibling has no X360 body and no caller in
// the tree, so it stays declaration-only.
//
// `inline`: DecFIGS lists this accessor with the header-defined ICEChannel/ICEValue accessors (SetKeyData,
// SetNumKeys, GetLength, operator=) at the tail of its BrnICEUnity.cpp (_compile line 1682), declared at
// ICEDataEnums.hpp:402, so ARTIST's 0x82531810 is the out-of-line copy of a header-inline function. Its caller
// 0x82534118 keeps mpSubTakeData in r30 across the call at 0x825341F8, i.e. it does not use this body's
// register footprint, which is what the XDK does for an inline-declared callee.
inline f32 ICEChannel::GetIntervalStart() const
{
    const u16 lu16Current = mu16CurrentInterval;
    if (lu16Current < 1)
        return 0.0f;
    if (lu16Current >= mu16Intervals)
        return 1.0f;
    return mpParameters[lu16Current - 1].GetValue();
}

} // namespace ICE
