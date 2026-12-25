#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/RenderWare/Math/RwMathVectorTemplates.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::Lerp

namespace BrnEffects
{
namespace Curves
{

// ARTIST823FD314/318 passes the packed records at +18/+24 to Evaluate.
// DecFIGS Curves.h:135/138 names these FPU Vector3/Vector2 members.
struct SmoothStep
{
    typedef rw::math::fpu::Vector3Template<f32> Vector3;
    typedef rw::math::fpu::Vector2Template<f32> Vector2;

    Vector3 mCurveParams;
    Vector2 mScaleFactors;

    // DecFIGS Curves.h:51; the table initializer copies all five scalar lanes.
    SmoothStep(const Vector3& lvParams, const Vector2& lvScale)
        : mCurveParams(lvParams), mScaleFactors(lvScale) {}

    // DWARF Curves.h:63: the mid point is the middle of the two ends (JumpStateMachine::SetVapourBlend 0x82288B7C..0x82288BB0).
    static f32 Evaluate(const Vector2& lvCurveParams, const Vector2& lvScaleFactors, f32 lfCurrentValue)
    {
        Vector3 lvTempCurveParams(lvCurveParams.GetComponent(0),
                                  rw::math::fpu::Lerp(lvCurveParams.GetComponent(0), lvCurveParams.GetComponent(1), 0.5f),
                                  lvCurveParams.GetComponent(1));     // Curves.h:65
        return Evaluate(lvTempCurveParams, lvScaleFactors, lfCurrentValue);
    }
    // ARTIST 0x8227D2F0; DWARF Curves.h:77, defined in this header (_compile/BrnGraphicsUnity.cpp:2078 lists its locals
    // and the two Lerp<float> calls).
    static f32 Evaluate(const Vector3& lvCurveParams, const Vector2& lvScaleFactors, f32 lfCurrentValue)
    {
        f32 lfInverseLerpValue;     // Curves.h:79
        f32 lfReturnValue;          // Curves.h:80
        if (lfCurrentValue < lvCurveParams.GetComponent(0))
        {
            lfReturnValue = lvScaleFactors.GetComponent(0);
        }
        else if (lfCurrentValue > lvCurveParams.GetComponent(2))
        {
            lfReturnValue = lvScaleFactors.GetComponent(1);
        }
        else if (lfCurrentValue <= lvCurveParams.GetComponent(1))
        {
            lfInverseLerpValue = (lfCurrentValue - lvCurveParams.GetComponent(0)) / (lvCurveParams.GetComponent(1) - lvCurveParams.GetComponent(0));
            lfInverseLerpValue *= 0.5f;     // 0x82001DA0
            lfReturnValue = rw::math::fpu::Lerp(lvScaleFactors.GetComponent(0), lvScaleFactors.GetComponent(1), lfInverseLerpValue);
        }
        else
        {
            lfInverseLerpValue = (lfCurrentValue - lvCurveParams.GetComponent(1)) / (lvCurveParams.GetComponent(2) - lvCurveParams.GetComponent(1));
            lfInverseLerpValue *= 0.5f;
            lfInverseLerpValue += 0.5f;
            lfReturnValue = rw::math::fpu::Lerp(lvScaleFactors.GetComponent(0), lvScaleFactors.GetComponent(1), lfInverseLerpValue);
        }
        return lfReturnValue;
    }
    // DWARF Curves.h:126, header-inline (no .cpp definition in any per-file dump): ARTIST expands it at every
    // caller (AddCorona 0x823FD314..0x823FD330 passes the members' addresses, r3 = this + 0x18, r4 = r3 + 0xc, to the
    // out-of-line static above).
    f32 Evaluate(f32 lfInput) const
    {
        return Evaluate(mCurveParams, mScaleFactors, lfInput);
    }
};

CGS_STATIC_ASSERT((sizeof(SmoothStep) == 20), "ARTIST packed distance curve");
CGS_STATIC_ASSERT((__alignof(SmoothStep) == 4), "ARTIST scalar curve alignment");

}
}
