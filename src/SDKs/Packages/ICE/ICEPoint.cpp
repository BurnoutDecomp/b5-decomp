#include "SDKs/Packages/ICE/ICEPoint.hpp"
#include "SDKs/Packages/ICE/ICEData.hpp"   // ICE_EPSILON

// ============================================================================
// SDKs/Packages/ICE/ICEPoint.cpp
//
// ICE::Cubic1D -- derivative clamps + the per-frame Update for the ICE camera
// system's 1-D cubic follower. Out-of-line definitions for the three exported
// functions in this slice:
//   ICE::Cubic1D::ClampDerivative        @0x8252CD30
//   ICE::Cubic1D::ClampSecondDerivative  @0x8252CD98
//   ICE::Cubic1D::Update                 @0x8252CE70 (inlines MakeCoeffs)
//
// The cubic is f(t) = Coeff[0]*t^3 + Coeff[1]*t^2 + Coeff[2]*t + Coeff[3] over
// the normalised parameter t in [0,1] (t == time). Its derivatives w.r.t. real
// time pick up a factor (1/duration) per order of differentiation:
//   f'(t)  = ( 3*Coeff[0]*t^2 + 2*Coeff[1]*t + Coeff[2] ) / duration
//   f''(t) = ( 6*Coeff[0]*t   + 2*Coeff[1]              ) / duration^2
//
// ARTIST evaluates each normalised endpoint using the reciprocal duration.
// Keep those operations and their rounding when clamping the first derivative
// at the end of the curve and the second derivative at both endpoints.
// ============================================================================

// DWARF ICEPoint.cpp:8; 0x8207AB94 == 0x3727C5AC.

namespace ICE
{

// ICEPoint.cpp:11 (PS3 0x5AFB64, statements :13..:16). Fit the cubic so that f(0) = Val, f'(0) = dVal,
// f(1) = ValDesired, f'(1) = dValDesired. ARTIST expands it in Update (0x8252CED8..0x8252CF0C).
void Cubic1D::MakeCoeffs()
{
    Coeff[0] = (dVal + dValDesired) - (ValDesired - Val) * 2.0f;
    Coeff[1] = ((ValDesired - Val) * 3.0f - dValDesired) - dVal * 2.0f;
    Coeff[2] = dVal;
    Coeff[3] = Val;
}

// ICEPoint.cpp:20 (PS3 0x5AFF7C); expanded in Update (0x8252CF80..0x8252CFA4).
f32 Cubic1D::GetVal(f32 t) const
{
    return t * (t * (t * Coeff[0] + Coeff[1]) + Coeff[2]) + Coeff[3];
}

// ICEPoint.cpp:25 (PS3 0x5B0400); expanded in Update (0x8252CF80..0x8252CFAC).
f32 Cubic1D::GetdVal(f32 t) const
{
    return t * (3.0f * t * Coeff[0] + 2.0f * Coeff[1]) + Coeff[2];
}

// ICE::Cubic1D::ClampDerivative  @0x8252CD30
//
// Limit the curve's first derivative at the end of the seek (t == 1) to +/-limit.
// ARTIST 0x8252CD5C through 0x8252CD70 evaluates the end derivative with the
// separately rounded reciprocal duration and normalised endpoint. The
// asm clamp `fsel f12,f0,f0,f12` with f12 = -f0 computes (deriv>=0 ? deriv : -deriv)
// == fabs(deriv). When the magnitude exceeds the limit, dValDesired (result[3])
// is reset so the rescaled target derivative is sign(deriv)*duration*limit -- the
// asm divides fabs(deriv) by deriv to recover the sign, then * duration * limit.
void Cubic1D::ClampDerivative(f32 limit)
{
    const f32 lfInverseDuration = 1.0f / duration;
    const f32 lfT = duration * lfInverseDuration;
    const f32 lfDerivative =
        (((Coeff[0] * lfT) * 3.0f + Coeff[1] * 2.0f) * lfT + Coeff[2]) * lfInverseDuration;

    const f32 lfMagnitude = (lfDerivative >= 0.0f) ? lfDerivative : -lfDerivative;

    if (lfMagnitude > limit)
    {
        // (magnitude / derivative) == sign(derivative); rescale the target slope.
        const f32 lfSign = lfMagnitude / lfDerivative;
        dValDesired = lfSign * duration * limit;
    }
}

// DWARF ICEPoint.cpp:34 / :39: ICETake::GetSlope expands both (0x8253040C..0x82530420).
f32 Cubic1D::GetVal() const
{
    return Val;
}

f32 Cubic1D::GetValDesired() const
{
    return ValDesired;
}

// ICE::Cubic1D::ClampSecondDerivative  @0x8252CD98
//
// Limit the curve's second derivative at both ends of the seek (t == 0 and t == 1)
// to +/-limit, then -- if either end was clamped -- re-derive Coeff[0]/Coeff[1]
// from the clamped accelerations.
// ARTIST 0x8252CDC8 through 0x8252CDF4 applies the same reciprocal duration
// to each endpoint and twice to the evaluated second derivative.
// The two `fsel` ops are fabs() (operand negated into the false slot). For each
// end, if |f''| > limit, replace f'' with sign(f'')*limit and mark clamped. When
// clamped, back-solve: 2*Coeff[1] = duration^2*f''(0) -> Coeff[1] = that * 0.5;
// 6*Coeff[0] = duration^2*f''(1) - duration^2*f''(0) -> Coeff[0] = that * (1/6).
void Cubic1D::ClampSecondDerivative(f32 limit)
{
    const f32 lfInverseDuration = 1.0f / duration;
    const f32 lfStartTime = lfInverseDuration * 0.0f;
    const f32 lfEndTime = duration * lfInverseDuration;
    f32 lfSecondDerivAtStart =
        (((lfStartTime * Coeff[0]) * 6.0f + Coeff[1] * 2.0f) * lfInverseDuration) * lfInverseDuration;
    f32 lfSecondDerivAtEnd =
        (((lfEndTime * Coeff[0]) * 6.0f + Coeff[1] * 2.0f) * lfInverseDuration) * lfInverseDuration;

    bool lbClamped = false;

    const f32 lfMagStart = (lfSecondDerivAtStart >= 0.0f) ? lfSecondDerivAtStart
                                                          : -lfSecondDerivAtStart;
    const f32 lfMagEnd = (lfSecondDerivAtEnd >= 0.0f) ? lfSecondDerivAtEnd
                                                      : -lfSecondDerivAtEnd;

    if (lfMagStart > limit)
    {
        lbClamped = true;
        // (magnitude / value) == sign(value); clamp magnitude to limit.
        lfSecondDerivAtStart = (lfMagStart / lfSecondDerivAtStart) * limit;
    }

    if (lfMagEnd > limit)
    {
        lbClamped = true;
        lfSecondDerivAtEnd = (lfMagEnd / lfSecondDerivAtEnd) * limit;
    }

    if (lbClamped)
    {
        const f32 lfDurationSq = duration * duration;
        const f32 lfTwoCoeff1 = lfDurationSq * lfSecondDerivAtStart;            // 2*Coeff[1]
        const f32 lfSixCoeff0 = lfDurationSq * lfSecondDerivAtEnd - lfTwoCoeff1; // 6*Coeff[0]
        Coeff[1] = lfTwoCoeff1 * 0.5f;          // / 2
        Coeff[0] = lfSixCoeff0 * 0.16666667f;   // / 6
    }
}

// ICE::Cubic1D::Update  @0x8252CE70 (ICEPoint.cpp:140, PS3 0x5B3100, statements :142..:192)
//
// State 2 (re)starts the seek: time 0, the clamps and the coefficients, then it runs as state 1 (unless
// flags keep it restarting every frame). Any other state is idle.
void Cubic1D::Update(f32 dt, f32 derivativeLimit, f32 secondDerivativeLimit)
{
    switch (state)
    {
    case 2:
        time = 0.0f;
        if (flags == 0)
        {
            state = 1;
        }
        if (derivativeLimit > 0.0f)
        {
            ClampDerivative(derivativeLimit);
        }
        MakeCoeffs();
        if (secondDerivativeLimit > 0.0f)
        {
            ClampSecondDerivative(secondDerivativeLimit);
        }
        // fall through
    case 1:
        if (duration > ICE_EPSILON /* ARTIST 0x8252CF24 reads 0x8207AB94 */)
        {
            const f32 interval = duration;   // DWARF ICEPoint.cpp:176
            time += dt / interval;
        }
        else
        {
            time = 1.0f;
        }

        if (time > 1.0f)
        {
            time = 1.0f;
            Snap();
        }

        const f32 t = time;   // DWARF ICEPoint.cpp:190
        Val  = GetVal(t);
        dVal = GetdVal(t);
        break;
    }
}

} // namespace ICE
