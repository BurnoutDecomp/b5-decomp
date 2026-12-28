#include "GameSource/World/AI/BrnAIUtils.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (StepTo negative-step guard)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CgsDev::Assert::MessageAt

#include <cmath>   // std::sqrt (the de-optimised VMX rsqrt paths)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../World/AI/BrnAIUtils.cpp"

namespace BrnAI
{
    // Convert3DVectorTo2D -- DWARF BrnAIUtils.cpp:138 (`SetX<VectorAxisX>`, `SetY<VectorAxisZ>`):
    // the XZ ground plane of a 3D vector as a Vector2. No out-of-line body in ARTIST: its callers
    // inline it (AIDriver::Update @0x8279AFC8/CC, one lvx of the returned position and the
    // vrlimi128 pair).
    void Convert3DVectorTo2D(Vector3 l3DVector, Vector2& l2DVector)
    {
        l2DVector.SetX(l3DVector.X());
        l2DVector.SetY(l3DVector.Z());
    }

    // DWARF BrnAIUtils.cpp:154 (SetX<VectorAxisX>, SetY, SetZ<VectorAxisY>; PS3 0x9B7FB4). No ARTIST copy: inlined in
    // AIDebugComponent::DrawNearbyVehicles (0x82773F08..0x82773F38).
    void Convert2DVectorTo3D(Vector2 l2DVector, f32 lfYValue, Vector3& l3DVector)
    {
        l3DVector.SetX(l2DVector.X());
        l3DVector.SetY(lfYValue);
        l3DVector.SetZ(l2DVector.Y());
    }

    // 0x82766BA8 - move lfCurrent toward lfTarget, capping the move at lfStep.
    // asm: f31=current, f29=target, f30=step; f28 = fabs(target-current). Assert step >= 0.
    // If step > |target-current| the move overshoots, so return the target. Otherwise step toward
    // the target: +step when target >= current, -step otherwise.
    //
    // UNORDERED (NaN) POLARITY (crash parity FX-AINAN2). Every test is `fcmpu` + one CR bit:
    //   0x82766BD4/0x82766BDC  fcmpu step,0.0      ; bge skip-assert  -> only an ORDERED step < 0
    //                                                                    fires "Negative Step"
    //   0x82766C00/0x82766C04  fcmpu step,|delta|  ; ble -> C10       -> return the target only
    //                                                                    on an ordered step > |d|
    //   0x82766C10/0x82766C14  fcmpu target,current; bge -> C20 (+)   -> +step on >= AND unordered
    // so a NaN target (|delta| NaN, the ble falls to C10) steps UP by lfStep. The old
    // `if (target >= current)` stepped a NaN target DOWN, and `CGS_ASSERT(step >= 0)` fired on a
    // NaN step the console lets through. UpdateSteeringAngle feeds this every frame.
    f32 StepTo(f32 lfCurrent, f32 lfTarget, f32 lfStep)
    {
        const f32 lfDelta = lfTarget - lfCurrent;
        const f32 lfAbsDelta = std::fabs(lfDelta);                  // fabs f28, f13 @0x82766BD8

        CGS_ASSERT_AT(!(lfStep < 0.0f), "Negative Step", CGS_ARTIST_FILE, 176);   // ARTIST 0x82766BE8

        if (lfStep > lfAbsDelta)
            return lfTarget;

        // ARTIST 0x82766C14 `bge` to the +step arm, the -step arm falling through: the test is
        // `target < current` (an unordered compare also takes the +step arm).
        if (lfTarget < lfCurrent)
            return lfCurrent - lfStep;

        return lfCurrent + lfStep;
    }

    // 0x82771800 - 2D line-line intersection parameters for segments (lP1->lP2) and (lQ1->lQ2).
    // asm names the deltas:
    //   dQy = lQ2.mV.y - lQ1.mV.y   dPx = lP2.mV.x - lP1.mV.x
    //   dQx = lQ2.mV.x - lQ1.mV.x   dPy = lP2.mV.y - lP1.mV.y
    //   denom = dPx*dQy - dPy*dQx
    // When denom == 0 the segments are parallel: write 0 to both outputs and return false.
    // Otherwise (with rPx = lP1.mV.x - lQ1.mV.x, rPy = lP1.mV.y - lQ1.mV.y, inv = 1/denom):
    //   *lpfParamA = (rPy*dQx - rPx*dQy) * inv
    //   *lpfParamB = (rPy*dPx - rPx*dPy) * inv
    bool Calc2DIntersectionEquationData(Vector2 lLineOneStartPos,
                                        Vector2 lLineOneEndPos,
                                        Vector2 lLineTwoStartPos,
                                        Vector2 lLineTwoEndPos,
                                        f32*    lpfR,
                                        f32*    lpfS)
    {
        const f32 lfAX = lLineOneStartPos.GetX();
        const f32 lfAY = lLineOneStartPos.GetY();
        const f32 lfBX = lLineOneEndPos.GetX();
        const f32 lfBY = lLineOneEndPos.GetY();
        const f32 lfCX = lLineTwoStartPos.GetX();
        const f32 lfCY = lLineTwoStartPos.GetY();
        const f32 lfDX = lLineTwoEndPos.GetX();
        const f32 lfDY = lLineTwoEndPos.GetY();

        // ARTIST uses scalar coordinate differences and a fused subtract at 0x82771860.
        f32 lfDenominator = (lfBX - lfAX) * (lfDY - lfCY) - (lfBY - lfAY) * (lfDX - lfCX);

        if (lfDenominator == 0.0f)
        {
            *lpfR = 0.0f;
            *lpfS = 0.0f;
            return false;
        }

        lfDenominator = 1.0f / lfDenominator;
        *lpfR = ((lfAY - lfCY) * (lfDX - lfCX) - (lfAX - lfCX) * (lfDY - lfCY)) * lfDenominator;
        *lpfS = ((lfAY - lfCY) * (lfBX - lfAX) - (lfAX - lfCX) * (lfBY - lfAY)) * lfDenominator;
        return true;
    }

}

// FOLDED FROM BrnAIUtils_Angles.cpp
#include "GameSource/World/AI/BrnAIUtils.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

#include "SDKs/EATech/include/rw/math/vpu/trig.h"   // rw::math::vpu::ACos

#include <cmath>   // std::fabs
                   // (RwMath::IsValid is a NaN SELF-COMPARE on the console, not isfinite -- see below)

// BrnAIUtils partfile -- the two planar-angle helpers the AIDriver steering chain calls
// (CalculateSteeringAngle / CorneringTopSpeed / DetermineDriftSteeringAngle / GetQuickTurnSteering).
//
//   BrnAI::FindUnsignedAngleBetween2DVectors @0x82766B20  (IDA export; DWARF BrnAIUtils.cpp:19)
//   BrnAI::FindSignedAngleBetween2DVectors   @0x827716A8  (NO IDA export -- the .json is absent
//        and names.tsv lacks the row; the body below is read straight from the image bytes
//        0x827716A8..0x827717FC, disassembled with capstone; it is the only caller-attested
//        symbol at that address: CalculateSteeringAngle bl 0x827716A8.)
//
// Both take their Vector2 args in v1/v2 and return in f1. XMVectorACos is the XDK math library's
// arccos polynomial (not a correctly rounded acos: XMVectorACos(1) = 4.8e-7), written out in the
// shared XboxMath::XMVectorACos (crash parity FX-GATE; std::acos stood in for it before).

namespace BrnAI
{
    f32 FindUnsignedAngleBetween2DVectors(Vector2 lVector1, Vector2 lVector2)
    {
        const f32 lfCosAngle = rw::math::vpu::Dot(lVector1, lVector2);

        // ARTIST 0x82766B58 fcmpu / 0x82766B5C blt: only an ordered |cos| < 1 reaches the arc cosine; everything else,
        // a NaN included, returns 0.
        if (rw::math::vpu::Abs(lfCosAngle) >= 1.0f)
            return 0.0f;

        return rw::math::vpu::ACos(lfCosAngle);
    }

    f32 FindSignedAngleBetween2DVectors(Vector2 lVector1, Vector2 lVector2)
    {
        f32 lfAngle = FindUnsignedAngleBetween2DVectors(lVector1, lVector2);

        if (lfAngle == 0.0f)
        {
            return lfAngle;   // PS3 :48 leaves here with an epilogue of its own
        }

        const f32 lfDet = lVector1.X() * lVector2.Y() - lVector1.Y() * lVector2.X();

        CGS_ASSERT_AT(!rw::math::vpu::IsNaN(lfDet), "NAN error in AIDriver::FindSignedAngleBetween2DVectors",
                      CGS_ARTIST_FILE, 65);

        // Sgn is -1 for a NaN determinant (both of its masks are clear).
        lfAngle *= rw::math::vpu::Sgn(lfDet);

        CGS_ASSERT_AT(!rw::math::vpu::IsNaN(lfAngle), "NAN error in AIDriver::FindSignedAngleBetween2DVectors",
                      CGS_ARTIST_FILE, 70);

        return lfAngle;
    }
}

#undef CGS_ARTIST_FILE
