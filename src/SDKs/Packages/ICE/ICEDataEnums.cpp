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

// ICE::ICEChannel::GetIntervalStart() const  @0x82531810 is defined in-class in ICEDataEnums.hpp
// (DWARF :402): DecFIGS lists it with the header-defined ICEChannel/ICEValue accessors at the tail
// of its BrnICEUnity.cpp (_compile line 1682), so ARTIST's 0x82531810 is the out-of-line copy of a
// header-inline function. It takes only `this` (0x82531810 reads `lhz r11, 4(r3)`, its caller
// ICETake::SetParameter passes r3 alone at 0x825341F0) and forwards to the GetIntervalStart(u16) sibling
// (:403), which DecFIGS lists right behind it (_compile line 1686).

} // namespace ICE
