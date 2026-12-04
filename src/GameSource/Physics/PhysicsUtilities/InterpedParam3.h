#pragma once

// BrnPhysics::InterpedParam3 -- a three-parameter interpolated curve packed into one 16-byte
// SIMD register.
//
// CANONICAL HOME. DecFIGS puts this type at GameSource/Physics/PhysicsUtilities/InterpedParam3.h
// (see references/DecFIGS/dwarfdump/GameSource/Physics/PhysicsUtilities/InterpedParam3.h and the
// matching .cpp); before this file existed, VehicleAttribs.h carried a private declaration of it.
//
// LAYOUT: the DWARF's single member is `Vector3 mvParams` -- three live lanes, `.w` unused. That
// is confirmed by the asm: Construct @0x8259CD30 and Prepare @0x8259CDC0 each perform exactly
// THREE lane inserts and never touch lane 3. (The LegacySrc partial source spells the same member
// as the pre-SIMD `float32_t mafParams[3]`.)

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3

namespace BrnPhysics
{
    class InterpedParam3
    {
    public:
        // @0x8259CD30 (36 instrs) -- zero the three parameters.
        void Construct();

        // @0x8259CDC0 (34 instrs) -- seed the three parameters.
        void Prepare(f32 lParamA, f32 lParamB, f32 lParamC);

        // DWARF InterpedParam3.h:60. The console asserts 0 <= liParamIndex < 3.
        f32 GetParam(s32 liParamIndex) const
        {
            return (&mvParams.mV.x)[liParamIndex];
        }

        // DWARF InterpedParam3.h:57 `VecFloat GetInterped(VecFloat) const`, header-inline (no out-of-line copy in ARTIST).
        // One de Casteljau step pair over the three broadcast parameters, a quadratic Bezier through A (t=0) and C (t=1)
        // with B as the control point: ARTIST Engine::Update 0x825CB404..0x825CB494 splats x / y / z, vsubfp C-B and B-A,
        // vmaddfp (C-B)*t+B and (B-A)*t+A, then vsubfp and vmaddfp for the final step. DWARF Engine::Update lists the
        // operator-<VectorAxisZ, VectorAxisY> and operator+<VectorAxisX> / <VectorAxisY> lane forms this text uses.
        VecFloat GetInterped(VecFloat lvfI) const
        {
            const VecFloat lvfAB = (mvParams.Y() - mvParams.X()) * lvfI + mvParams.X();
            const VecFloat lvfBC = (mvParams.Z() - mvParams.Y()) * lvfI + mvParams.Y();
            return (lvfBC - lvfAB) * lvfI + lvfAB;
        }

    private:
        Vector3 mvParams;   // +0x00 (.x = ParamA, .y = ParamB, .z = ParamC; .w unused)
    };

    CGS_STATIC_ASSERT((sizeof(InterpedParam3) == 16), "InterpedParam3 is one 16-byte register");
}
