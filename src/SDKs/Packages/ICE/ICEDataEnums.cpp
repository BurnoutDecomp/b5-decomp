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

// ICE::ICEParameter::SetValue  @ 0x8252ACE0
//
// Quantize a unit-interval scalar into muPacked. Faithful to the X360 asm:
//   - Two fsel ops clamp lfValue into [0.0, 1.0]:
//       fsel f13, (-value), 0.0, value   -> f13 = (-value >= 0) ? 0 : value
//                                              = max(value, 0.0)
//       fsel f12, (1.0 - f13), f13, 1.0  -> f12 = (1.0 - f13 >= 0) ? f13 : 1.0
//                                              = min(f13, 1.0)
//     so lfClamped = min(max(value, 0.0), 1.0).
//   - lfScaled = lfClamped * 65535.0; fctiwz truncates toward zero to liTrunc,
//     then liTrunc is floored (the lfFloor > lfScaled correction handles
//     truncation; a no-op for the non-negative values here), and the unit is
//     incremented when the fractional part is >= 0.5 (round half up).
//   - muPacked = (u16) of the rounded result.
void ICEParameter::SetValue(f32 lfValue)
{
    // ARTIST clamps with two ordered floating-point selects.
    const f32 lfNonnegative = (-lfValue >= 0.0f) ? 0.0f : lfValue;
    const f32 lfClamped = (1.0f - lfNonnegative >= 0.0f) ? lfNonnegative : 1.0f;

    // Scale across the full u16 range and round half up.
    f32 lfScaled = lfClamped * (f32)ICE_PARAMETER_MAX;   // * 65535.0
    s32 liRounded = (s32)lfScaled;                       // truncate toward zero (fctiwz)
    f32 lfFloor   = (f32)liRounded;
    if (lfFloor > lfScaled)                              // negative-truncation fix-up -> floor
    {
        lfFloor -= 1.0f;
    }
    if ((lfScaled - lfFloor) >= 0.5f)                    // fractional part >= 0.5 -> round up
    {
        ++liRounded;
    }

    muPacked = (u16)liRounded;
}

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
    const s32 liLastInterval = (s32)mu16Intervals - 1;

    // Forward: param[n] = max(param[n], param[n-1] + lfMinSpacing).
    for (s32 liInterval = (s32)lu16Interval; liInterval < liLastInterval; ++liInterval)
    {
        const u16 lu16Next = (u16)(liInterval + 1);
        const f32 lfPrev   = GetIntervalParameter((u16)liInterval);
        const f32 lfThis   = GetIntervalParameter(lu16Next);
        const f32 lfFloor  = lfPrev + lfMinSpacing;
        if (lu16Next != 0 && lu16Next < mu16Intervals)
        {
            const f32 lfNew = (lfThis >= lfFloor) ? lfThis : lfFloor;   // max
            mpParameters[lu16Next - 1].SetValue(lfNew);
        }
    }

    // Backward: param[n] = min(param[n], param[n+1] - lfMinSpacing).
    for (s32 liInterval = (s32)lu16Interval; liInterval > 1; --liInterval)
    {
        const u16 lu16Prev = (u16)(liInterval - 1);
        const f32 lfNext   = GetIntervalParameter((u16)liInterval);
        const f32 lfThis   = GetIntervalParameter(lu16Prev);
        const f32 lfCeil   = lfNext - lfMinSpacing;
        if (lu16Prev != 0 && lu16Prev < mu16Intervals)
        {
            const f32 lfNew = (lfThis <= lfCeil) ? lfThis : lfCeil;   // min
            mpParameters[lu16Prev - 1].SetValue(lfNew);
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
f32 ICEChannel::GetIntervalStart() const
{
    const u16 lu16Current = mu16CurrentInterval;
    if (lu16Current < 1)
        return 0.0f;
    if (lu16Current >= mu16Intervals)
        return 1.0f;
    return mpParameters[lu16Current - 1].GetValue();
}

} // namespace ICE
