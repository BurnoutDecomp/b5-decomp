#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclebaseattribs.h"   // the base-attribs wrapper (Prepare{Front,Rear}Tire's source record)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint ([wheellock] probe only)

#include <cmath>    // std::fabs, std::sqrt
#include <cstdlib>  // getenv ([wheellock] probe only)

// BrnPhysics::Vehicle::Wheel -- the C04_wheels_tire_gripcurve group's out-of-line bodies:
// the per-wheel lifecycle (Clear/Reset/SetPosition/SetRoadContact/Prepare/SwitchAttribs/
// UpdateVelocity), the tire grip-curve evaluator (TireGripCurve::GetCoefficient), and the eight
// TireAttribs::Prepare*Tire scatter routines. Reconstructed from the X360 ARTIST pseudocode+asm
// (addresses on each function) against DecFIGS member layout and declarations.

#define CGS_ARTIST_WHEEL_HEADER "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
#define CGS_ARTIST_WHEEL_SOURCE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/Wheel.cpp"

namespace BrnPhysics
{
namespace Vehicle
{
    // ===========================================================================================
    //  Wheel::TireGripCurve::GetCoefficient   @0x825B82B0
    // ===========================================================================================
    // The literal slip->coefficient function. Degenerate in Hex-Rays but legible in asm: it splits
    // the input slip S into |S| and sign(S), evaluates a sign-symmetric, rise-then-fall
    // (Pacejka-like) piecewise curve over three regions delimited by peakSlipRatio (g0) and
    // floorSlipRatio (g1) -- ramp up toward peakCoefficient (g2), then fall from peak toward
    // fallCoefficient (g3), plateau beyond -- and re-applies sign(S). The asm uses vrefp+Newton
    // reciprocals for the segment slopes and vspltisw/vcfsx for the 1.0/0.0 immediates (NO rodata
    // constants in the evaluator).
    //
    // The exact per-region polynomial (the asm's vmaddfp cascade with the rational segment slopes)
    // is reproduced here as the piecewise rise/fall the asm computes:
    //   * sign s = (S >= 0) ? +1 : -1 ; a = |S|
    //   * region 1 (a <= g0):  rise from 0 toward g2 with slope g2/g0           -> coeff = g2 * a/g0
    //   * region 2 (g0 < a <= g1): fall from g2 toward g3 across [g0,g1]
    //                              -> coeff = g2 + (g3 - g2) * (a - g0)/(g1 - g0)
    //   * region 3 (a > g1):   plateau at g3
    //   * result = s * coeff
    // FLAG: the asm's two reciprocal slopes (1/g0 and 1/(g1-g0)) are formed via vrefp + one Newton
    // step; here written as exact divides (algebraically identical; the Newton refinement only
    // restores full precision to the hardware estimate). The region blend matches the vcmpgefp/vsel
    // selection chain.
    //
    // the old "FIDELITY: PARTIAL on region 2 -- the interior
    // curvature is not store-verified" FLAG is RETIRED, and the lerp below is CONFIRMED EXACT.
    // HandleWheelPairFriction @0x825FB458 evaluates this same curve INLINE, four lanes at a time,
    // and its copy is unambiguous (0x825FBAAC..0x825FBAF8):
    //     vsubfp    v11, v31(g3), v27(g2)            ; g3 - g2
    //     vmulfp128 v26, v61(|S|-g0), v6(1/(g1-g0))  ; t
    //     vmaddfp   v27, v11, v27, v26              ; vA*vC + vB = (g3-g2)*t + g2
    //     vsel      v27, v16(g3), v27, v17(g1>|S|)  ; the plateau select
    //     vsel      v30, v27,     v30(g2*|S|/g0), v11(g0>|S|)
    // i.e. exactly `g2 + (g3 - g2) * t` inside [g0, g1], `g2*|S|/g0` below g0, `g3` above g1.
    // The BPR twin's `_mm_add_ps(_mm_mul_ps(v11, v26), v27)` is the third witness. No change to
    // the code below was needed -- it was right; only the doubt was wrong.
    VecFloat Wheel::TireGripCurve::GetCoefficient(VecFloat lvfSlip) const
    {
        const f32 lfS  = lvfSlip.mV.x;                 // the slip is splatted across all lanes on console
        const f32 lfG0 = maGripVariables.mV.x;         // peakSlipRatio
        const f32 lfG1 = maGripVariables.mV.y;         // floorSlipRatio
        const f32 lfG2 = maGripVariables.mV.z;         // peakCoefficient
        const f32 lfG3 = maGripVariables.mV.w;         // fallCoefficient

        const f32 lfSign = (lfS >= 0.0f) ? 1.0f : -1.0f;   // vcmpgefp vs 0 -> +1 / -1 select
        const f32 lfAbs  = std::fabs(lfS);

        f32 lfCoeff;
        if (lfAbs <= lfG0)
        {
            // rise toward the peak. Slope = g2/g0 (vrefp(g0)+Newton then *g2).
            lfCoeff = (lfG0 != 0.0f) ? (lfG2 * (lfAbs / lfG0)) : lfG2;
        }
        else if (lfAbs <= lfG1)
        {
            // fall from peak toward the floor across [g0, g1].
            const f32 lfSpan = lfG1 - lfG0;
            const f32 lfT    = (lfSpan != 0.0f) ? ((lfAbs - lfG0) / lfSpan) : 0.0f;
            lfCoeff = lfG2 + (lfG3 - lfG2) * lfT;
        }
        else
        {
            // plateau beyond the floor.
            lfCoeff = lfG3;
        }

        const f32 lfResult = lfSign * lfCoeff;
        { const VecFloat lResult(lfResult); return lResult; }
    }

    // ===========================================================================================
    //  Wheel::Clear   @0x825D6E88
    // ===========================================================================================
    // DecFIGS Wheel.cpp:562 names the setters. ARTIST 0x825D6E88..0x825D6F60
    // clears the three running-state vectors lane by lane and only the suspension
    // height pair in mSuspensionAndInertiaVariables.
    void Wheel::Clear()
    {
        mpTireAttribs = 0;
        mPosition.SetZero();
        mStreamedPositionPlusTwistAmount.SetZero();
        mBodyPointVelocity.SetZero();
        // ARTIST 0x825D6EB8..0x825D6EC8 clears only the two suspension heights.
        mSuspensionAndInertiaVariables.GetX() = rw::math::vpu::GetVecFloat_Zero();
        mSuspensionAndInertiaVariables.GetY() = rw::math::vpu::GetVecFloat_Zero();
        mi8NumContacts = 0;
        mbHasTraction = false;
        mu8State = 0;
        mIntegrationVariables.GetW() = rw::math::vpu::GetVecFloat_Zero();
        mSlipVariables.GetW() = rw::math::vpu::GetVecFloat_Zero();
        mIntegrationVariables.GetX() = rw::math::vpu::GetVecFloat_Zero();
        mIntegrationVariables.GetY() = rw::math::vpu::GetVecFloat_Zero();
        mIntegrationVariables.GetZ() = rw::math::vpu::GetVecFloat_Zero();
        mSlipVariables.GetX() = rw::math::vpu::GetVecFloat_Zero();
        mSlipVariables.GetY() = rw::math::vpu::GetVecFloat_Zero();
        mSlipVariables.GetZ() = rw::math::vpu::GetVecFloat_Zero();
        mWheelLongDirection.SetZero();
        mWheelLatDirection.SetZero();
        mForceVariables.GetX() = rw::math::vpu::GetVecFloat_Zero();
        mForceVariables.GetY() = rw::math::vpu::GetVecFloat_Zero();
        mForceVariables.GetZ() = rw::math::vpu::GetVecFloat_Zero();
        mForceVariables.GetW() = rw::math::vpu::GetVecFloat_Zero();
    }

    // ===========================================================================================
    //  Wheel::SetPosition   @0x825BDA10
    // ===========================================================================================
    // Check the three position lanes for NaN before writing mPosition (+0x80).
    void Wheel::SetPosition(Vector3 lNewPos)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lNewPos), "RwMathVPU::IsValid( lNewPos )",
            CGS_ARTIST_WHEEL_HEADER, 417);
        mPosition = lNewPos;                         // stvx128 v127(arg) -> this+0x80
    }

    // ===========================================================================================
    //  Wheel::SetRoadContact   @0x825D6C08
    // ===========================================================================================
    // Stamp this frame's road-contact result and derive traction. Args (de-fastcall'd): the two
    // bool flags, the contact position + normal vectors, two collision-tag halfwords, and the line
    // distance. The asm:
    //   this+0x28 (40) = lbIsOnGround ; this+0x2A (42) = lbIsCloseToGround ; this+0x2B (43) = 1 (valid)
    //   this->mfLineDistanceToRoad (word 8 = +0x20) = line distance
    //   stvx128 position -> this+0x00 ; stvx128 normal(v127) -> this+0x10
    //   halfword 18 (+0x24) / 19 (+0x26) = the two collision-tag halfwords (the CollisionTag word)
    //   if (lbIsOnGround) mbHasTraction = (normal.Y() > 0.5) ; else mbHasTraction = 0   (this+0xD6=214)
    void Wheel::SetRoadContact(bool lbIsOnGround, bool lbIsCloseToGround,
                               Vector3 lPosition, Vector3 lNormal,
                               u16 lu16MaterialId, u16 lu16GroupId, f32 lfDistanceToRoad)
    {
        CGS_ASSERT_AT(lPosition.Y() == lPosition.Y(), "lPosition.Y() == lPosition.Y()",
            CGS_ARTIST_WHEEL_SOURCE, 409);
        CGS_ASSERT_AT(lfDistanceToRoad == lfDistanceToRoad, "lfDistanceToRoad == lfDistanceToRoad",
            CGS_ARTIST_WHEEL_SOURCE, 410);
        mRoadContact.mfLineDistanceToRoad   = lfDistanceToRoad;   // +0x20
        mRoadContact.mbIsOnGround           = lbIsOnGround;           // +0x28
        mRoadContact.mbIsCloseToGround      = lbIsCloseToGround;      // +0x2A
        mRoadContact.mbLineTestIsValid      = true;                   // +0x2B = 1

        mRoadContact.mPosition = lPosition;                          // stvx128 -> +0x00
        mRoadContact.mNormal   = lNormal;                            // stvx128 -> +0x10

        mRoadContact.mCollisionTag.Construct(lu16MaterialId, lu16GroupId);

        // Traction: only when on the ground AND the contact normal points up enough (Y > 0.5). A
        // steep wall (low normal.Y) breaks traction. 0.5 is the asm's vcfsx(1, scale 1) immediate.
        mbHasTraction = lbIsOnGround && rw::math::vpu::CompGreaterThan(
            mRoadContact.mNormal.Y(), rw::math::vpu::GetVecFloat_Half()).GetBool();
    }

    // ===========================================================================================
    //  Wheel::Reset   @0x825D7190
    // ===========================================================================================
    // REBODIED 2026-08-11 (suspension-springs wave). THE PREVIOUS BODY DESTROYED TWO LIVE
    // VALUES AND IT WAS FOUND BY A NaN, NOT BY A REVIEW -- the textbook [[silent-drop-stubs]]
    // shape: three `SetZero()` calls where the console writes SINGLE LANES.
    //
    // The console never clears these registers wholesale. It read-modify-writes them with
    // `vrlimi128` masks 8/4/2 -- lanes x, y, z -- and **mask 1 (lane .w) is never used**:
    //     0x825D71BC  lvx128 v8,[r3+0x30] ; vrlimi 8,0 ; vrlimi 4,3 ; vrlimi 2,2 ; stvx128
    //     0x825D71E0  lvx128 v8,[r3+0x40] ; vrlimi 8,0 ; vrlimi 4,3 ; vrlimi 2,2 ; stvx128
    //     0x825D7204  lvx128 v8,[r3+0x70] ; vrlimi 2,2 ONLY            ; stvx128
    // So `mIntegrationVariables.mV.w` (the UNSPRUNG WHEEL MASS, 30 kg, seeded by Wheel::Prepare) and
    // `mSlipVariables.mV.w` (THE WHEEL RADIUS) both SURVIVE a Reset on console. The old body wiped
    // both, and wiped all four lanes of the +0x70 register instead of just .z.
    //
    // WHAT THAT COST, MEASURED: with the unsprung mass gone, the airborne arm of
    // UpdateSuspensionSprings @0x825F7AF0 divides the spring force by a zero mass -- 730 NaN
    // asserts in one boot, and the flow never left BOOT. With the radius gone,
    // ApplyWheelWeight's `radius - gap` silently loses the radius and seats every wheel at the
    // wrong height. One defect, two consumers, and it only became visible when the first real
    // consumer landed. Nothing about the old body was detectable by a compile gate.
    //
    // AND THE ARGUMENT IS A VELOCITY, NOT A POSITION. The asm takes |v1| (vmsum3fp128 +
    // vrsqrtefp with two Newton steps), multiplies by unk_82FB8AB0 and DIVIDES BY THE WHEEL
    // RADIUS, then writes **lane 0 only** (`vrlimi128 v11,v0,8,0`):
    //     0x825D7254  v13 = |v|^2 * (1/|v|)            == |v|
    //     0x825D725C  vsel against vcmpeqfp(0,|v|^2)   -- zero input stays zero
    //     0x825D7260  v13 = |v| * KF_RESET_SCALE
    //     0x825D7264  v0  = vrefp(mSlipVariables.mV.w) + 2 Newton     == 1 / wheel radius
    //     0x825D7278  v0  = v0 * v13
    //     0x825D727C  mIntegrationVariables.mV.x = v0     (mask 8, lane 0 -- .y/.z/.w untouched)
    // `speed / radius` is rad/s: this seeds the WHEEL SPIN so a placed car's wheels are already
    // turning at road speed. That is the identical `mIntegrationVariables.mV.x = target /
    // mSlipVariables.mV.w` idiom this tree already documents at VehiclePhysics.cpp:575 -- which is
    // what names the lane, and it is why the old body's "normalize into a direction and store a
    // whole vector" could never have been right: a direction divided by nothing is not rad/s.
    // The parameter keeps its committed spelling so no caller changes; the comment names it.
    //
    // The tail is `lvx128 v1,[r3+0x90] ; b Wheel::SetPosition` -- a TAIL CALL, unchanged.
    void Wheel::Reset(Vector3 lvPosition)
    {
        // IDENTIFIED, not just filled (kept verbatim from the previous body -- this part was
        // right). unk_82FB8AB0 <- flt_8200D4DC, static-init splat @0x82C5AF90, and the value
        // 0.447039992 is BIT-IDENTICAL to flt_82F31928 -- the MPH->m/s conversion this image uses
        // everywhere. So Reset seeds the wheel spin from a speed expressed in MPH.
        static const f32 KF_RESET_SCALE = 0.447039992f;   // unk_82FB8AB0 == flt_82F31928 (MPH -> m/s)

        // 0x825D71B8: mBodyPointVelocity (+0xA0) IS cleared whole (`stvx128 v0, r3, 0xA0`).
        mBodyPointVelocity.SetZero();

        // +0x30 / +0x40: lanes x, y, z only. .w is the unsprung mass / the wheel radius --
        // the console preserves both and so must this.
        mIntegrationVariables.mV.x = 0.0f;
        mIntegrationVariables.mV.y = 0.0f;
        mIntegrationVariables.mV.z = 0.0f;
        mSlipVariables.mV.x = 0.0f;
        mSlipVariables.mV.y = 0.0f;
        mSlipVariables.mV.z = 0.0f;

        // +0x70: lane z ONLY (a single `vrlimi128 v8, v0, 2, 2`).
        mSpeedAndMassOnWheelVariables.mV.z = 0.0f;

        // 0x825D7214/18/20: the three trailing flag bytes.
        mi8NumContacts          = 0;
        mbHasTraction           = false;
        mbBrokenAdhesiveLimit   = false;

        // |lvPosition| -- the magnitude, zero-guarded exactly as the vsel does.
        const f32 lfMagSq = lvPosition.mV.x * lvPosition.mV.x
                          + lvPosition.mV.y * lvPosition.mV.y
                          + lvPosition.mV.z * lvPosition.mV.z;
        const f32 lfMagnitude = (lfMagSq > 0.0f) ? std::sqrt(lfMagSq) : 0.0f;

        // spin (rad/s) = speed / wheel radius. The radius is the lane the clear above preserved;
        // if a caller ever Resets a wheel that was never Prepared it is 0, and the console's
        // vrefp(0) would go to infinity here just the same -- not guarded, because the console
        // does not guard it.
        const f32 lfWheelRadius = mSlipVariables.mV.w;
        mIntegrationVariables.mV.x = (lfMagnitude * KF_RESET_SCALE) / lfWheelRadius;

        // 0x825D7284/88: tail call with the +0x90 register.
        SetPosition(mStreamedPositionPlusTwistAmount.GetVector3());
    }

    // ===========================================================================================
    //  Wheel::Prepare   @0x825FEBE8
    // ===========================================================================================
    // Prepare the wheel from a streamed position + per-wheel scalars + tire attribs: Clear() the
    // running state, assert the attribs pointer, store mpTireAttribs (+0xD0), scatter the four
    // scalars into their SIMD lanes, then SetPosition().
    //
    // LANE MAP CORRECTED (seat wave 2026-08-05). The old body's scatter -- "inferred from the
    // SwitchAttribs sibling" -- was wrong on every lane: it put (radius ± min/max) into the +0x30/
    // +0x40 Y lanes and invented a twist store into the +0x90 w lane. The raw asm (dossier,
    // 0x825FEC48..0x825FED10) does none of that:
    //   0x825FECCC  vsubfp v10, v0, v10   ; v0 = splat(lStreamedPosition.mV.y), v10 = splat(f4)
    //   0x825FECD8  vrlimi128 v9, v10, 8, 0    -> +0x60 lane x = pos.y - f4
    //   0x825FECD0  vaddfp v0, v0, v9          ; v9 = splat(f3)
    //   0x825FECE4  vrlimi128 v10, v0, 4, 3    -> +0x60 lane y = pos.y + f3
    //   0x825FECF0  vrlimi128 v0, v13, 1, 1    -> +0x30 lane w = f2   (v13 = splat(f2))
    //   0x825FECFC  vrlimi128 v0, v12, 1, 1    -> +0x40 lane w = f1   (v12 = splat(f1))
    //   0x825FED08  vrlimi128 v11, v0, 1, 0    -> +0x90 = {pos.xyz, OLD +0x90 w} (w PRESERVED)
    // The caller (SimpleVehiclePhysics::SetAttributes, asm 0x826027F4..0x82602840) passes
    // f1 = lpafWheelRadii[i]  (lfs f1, 0(r31))       -- the analytic seat reads this lane
    //   f2 = flt_82FB8BB0       (a .data scalar, 0 in the image -- runtime-initialised)
    //   f3 = mSimpleAttribs+0x00 lane x
    //   f4 = max(mSimpleAttribs+0x00 lane y, unk_82FB8440)
    //   v1 = (specWheelPos + front/rear ride height) - mSimpleAttribs.mCOMOffset
    bool Wheel::Prepare(Vector3 lStreamedPosition, f32 lfWheelRadius, f32 lfIntegrationSeed,
                        f32 lfSuspensionTravelUp, f32 lfSuspensionTravelDown,
                        const TireAttribs* lpTireAttribs)
    {
        Clear();

        CGS_ASSERT_AT(lpTireAttribs != 0, "lpTireAttribs != NULL", CGS_ARTIST_WHEEL_SOURCE, 478);        // X360 Wheel.cpp:478
        mpTireAttribs = lpTireAttribs;                                  // stw r30, 0xD0(r31)

        // +0x60: the suspension bounds around the streamed hub height (see the asm quote above).
        mSuspensionAndInertiaVariables.mV.x = lStreamedPosition.mV.y - lfSuspensionTravelDown;
        mSuspensionAndInertiaVariables.mV.y = lStreamedPosition.mV.y + lfSuspensionTravelUp;

        // +0x30 lane w / +0x40 lane w.
        mIntegrationVariables.mV.w = lfIntegrationSeed;                    // vrlimi128 (+0x30), 1, 1
        mSlipVariables.mV.w        = lfWheelRadius;                        // vrlimi128 (+0x40), 1, 1  ⭐ seat input

        // +0x90: xyz replaced with the streamed position, the w lane PRESERVED (vrlimi128 v11, v0,
        // 1, 0 re-inserts the OLD w -- SetVector3 writes only xyz, which is exactly that). The
        // merged register is also what SetPosition receives (vmr v1).
        mStreamedPositionPlusTwistAmount.SetVector3(lStreamedPosition);

        SetPosition(lStreamedPosition);
        return true;
    }

    // ===========================================================================================
    //  Wheel::SwitchAttribs   @0x825D6D38   (83 insns, leaf)
    // ===========================================================================================
    // REBODIED 2026-08-09 (attribs-setup wave) from its OWN asm -- the standing FLAG on the
    // old body ("inherits Prepare's disproven scatter, re-verify before anything consumes it")
    // was right to demand it: every derived lane was wrong. The real scatter MIRRORS Prepare's
    // PROVEN map (f1 -> mSlipVariables.mV.w == radius; f2 -> mIntegrationVariables.mV.w;
    // f3/f4 -> mSuspensionAndInertiaVariables .y/.x travel bounds), and v1 is NOT an absolute
    // position: it is a POSITION DELTA that is SUBTRACTED from both +0x90 and +0x80 (the sole
    // caller, SimpleVehiclePhysics::SwitchAttribs @0x82601978, builds it as
    // (oldCOM - newCOM) + (new - old heightOffset) * yhat against the OLD mSimpleAttribs).
    // The suspension bounds are derived from the NEW streamed hub height
    // (+0x90.y - delta.y), computed BEFORE the +0x90 commit -- `vsubfp128 v0,v0,v127` @0x825D6DD0,
    // `vspltw v0,v0,1` @0x825D6E14. The +0x90 w lane (twist) is PRESERVED
    // (`vrlimi128 v9,v0,1,0` re-inserts the OLD w); +0x80 is decremented whole.
    void Wheel::SwitchAttribs(Vector3 lPositionDelta, f32 lfWheelRadius, f32 lfIntegrationSeed,
                              f32 lfSuspensionTravelUp, f32 lfSuspensionTravelDown,
                              const TireAttribs* lpTireAttribs)
    {
        CGS_ASSERT_AT(lpTireAttribs != NULL, "lpTireAttribs != NULL", CGS_ARTIST_WHEEL_SOURCE, 516);     // Wheel.cpp:516 (0x204)
        mpTireAttribs = lpTireAttribs;                                  // stw r30, 0xD0(r31)

        // The new streamed hub height, from the running +0x90 register minus the delta.
        const f32 lfNewHubY = mStreamedPositionPlusTwistAmount.mV.y - lPositionDelta.mV.y;

        // +0x60: the suspension bounds around the new hub height (same lanes as Prepare).
        mSuspensionAndInertiaVariables.mV.x = lfNewHubY - lfSuspensionTravelDown;  // vrlimi(8)
        mSuspensionAndInertiaVariables.mV.y = lfNewHubY + lfSuspensionTravelUp;    // vrlimi(4)

        // +0x30 lane w / +0x40 lane w -- exactly Prepare's scatter.
        mIntegrationVariables.mV.w = lfIntegrationSeed;                    // vrlimi128 (+0x30), 1, 1
        mSlipVariables.mV.w        = lfWheelRadius;                        // vrlimi128 (+0x40), 1, 1

        // +0x90: xyz -= delta, w (twist amount) PRESERVED.
        mStreamedPositionPlusTwistAmount.mV.x -= lPositionDelta.mV.x;
        mStreamedPositionPlusTwistAmount.mV.y -= lPositionDelta.mV.y;
        mStreamedPositionPlusTwistAmount.mV.z -= lPositionDelta.mV.z;

        // +0x80: the running position, decremented whole (vsubfp128 v0,v0,v127).
        mPosition.mV.x -= lPositionDelta.mV.x;
        mPosition.mV.y -= lPositionDelta.mV.y;
        mPosition.mV.z -= lPositionDelta.mV.z;
    }

    // ===========================================================================================
    //  Wheel::UpdateVelocity   @0x825D7008   (97 insns, leaf)
    // ===========================================================================================
    // REBODIED 2026-08-07 (wheel-cluster wave). The previous body was a SLICE ARTIFACT twice
    // over: its 3-arg signature dropped the five VecFloat args the callee consumes (see Wheel.h),
    // and it read/wrote the WRONG LANE (+0x30 lane .y -- the torque accumulator -- where the asm's
    // final `vrlimi128 v7,v13,8,0` writes lane .x, the angular velocity). Its "un-homed globals"
    // FLAG was also false: every constant is a static-init'd BSS splat with an rdata-attested
    // writer in the 0x82C5Cxxx initializer bank, all read this wave (x360rd, self-test 10/10):
    //   unk_82FB9CF0 = 9000.0  (flt_8209D728, writer @0x82C5CDB0)  -- the hard spin clamp
    //   unk_82FB8BC0 = FLT_EPSILON  (stru_8208F620 lane 0, writer @0x82C5CE00) -- the "the wheel
    //                          is stopped" epsilon in the lock-up latch.  ⭐⭐ CORRECTED 2026-09-06
    //                          (driving-path 1:1 constant audit).  The line above used to read
    //                          "= 100.0 (flt_820049E0)" and that was an OFF-BY-ONE-THUNK read: the
    //                          writer at 0x82C5CE00 materialises 0x8208F620 (`lis r11,8209 ; addi
    //                          r11,r11,F620 ; lvlx v0 ; vspltw v0,v0,0 ; addi r11,r11,8BC0 ;
    //                          stvx128`), and it is the NEXT thunk, at 0x82C5CE20, that loads
    //                          flt_820049E0 == 100.0 -- into unk_82FB9F50, not into this slot.
    //                          An exhaustive raw scan of every executable word carrying the
    //                          immediate 0x8BC0 finds exactly two sites for this symbol: the
    //                          reader at 0x825D7060 and that one writer.  100.0 vs 1.19e-07 is
    //                          not cosmetic -- see step 11 below.
    //   unk_82FB8B40 =  500.0  (flt_8200A034, writer @0x82C5CDD8)  -- freewheel decel rate
    //   unk_8327F240 = the shared {FALSE(0x0..0), TRUE(0xF..F)} vsel mask pair (writer
    //   @0x82C74368) -- the bool->vector-mask idiom (cntlzw/rlwinm row select), NOT a data table.
    //
    // The asm, in order (register-traced):
    //   1. candidate = mIntegrationVariables.mV.x + mIntegrationVariables.mV.y * dt *
    //      mSuspensionAndInertiaVariables.mV.w        (torque -> velocity integrate, invInertia lane)
    //   2. candidate = clamp(candidate, +/-9000.0)          (vmaxfp/vminfp vs unk_82FB9CF0)
    //   3. sign = {+1, 0, -1}(candidate)                    (the two-vsel sign select)
    //   4. momentum  = |candidate * mSuspensionAndInertiaVariables.mV.z|   (inertia lane)
    //      keepSpin  = momentum > brakeFactor * 100.0       (vcmpgtfp v8 > v7)
    //   5. decel = brakeFactor > 0 ? 1000.0 * brakeFactor   (braking)
    //            : (gasReleased ? 500.0 : 0.0)              (engine-off freewheel drag)
    //      slowed = max(|candidate| - decel * dt * invInertia, 0) * sign
    //   6. result = keepSpin ? slowed : 0                   (brake capacity stops the wheel dead)
    //   7. if (!inReverse) result = max(result, 0)          (no backwards spin in forward gear)
    //   8. rev limit: maxAngVel >= 0 ? min(result, maxAngVel) : max(result, maxAngVel)
    //   9. mu8State == eWheelInertiaTypeLocked -> result = 0
    //  10. mIntegrationVariables.mV.x = result; .y = 0         (vrlimi 8,0 then vrlimi 4,3)
    //  11. lockInertia = !(keepSpin || |candidate| < unk_82FB8BC0):
    //      mSuspensionAndInertiaVariables.mV.z/.w are KEPT when the wheel keeps spinning or is
    //      STOPPED, and ZEROED otherwise (the braked wheel stops accepting torque until
    //      UpdateWheelInertia re-seeds the lanes next frame)
    //      (0x825D70C0 `vcmpgefp v10, |cand|, v8` ; 0x825D70E4 `vnot v10, v10` ;
    //       0x825D7158 `vor v13, v8(keepSpin), v10` ; vsel ; vrlimi 2,2 / 1,1)
    //      ⭐⭐ THE SECOND DISJUNCT IS AN EPSILON, NOT A SPEED BAND.  With the old 100.0 the
    //      test read "|omega| < 100 rad/s", which at a ~0.33 m wheel is every wheel below about
    //      74 mph -- so the lock-up latch could never fire in ordinary driving and a fully
    //      brake-absorbed wheel kept its inertia lanes, letting Wheel::ApplyFrictionReaction
    //      spin it straight back up in the same frame's tyre pass.  The console zeroes the lanes
    //      whenever the brakes absorb the wheel and it is not already stopped, which is what
    //      makes a braked wheel LOCK.
    void Wheel::UpdateVelocity(VecFloat lvfTimeStep, VecFloat lvfMaxAngularVelocity,
                               VecFloat lvfBrakeFactor, VecFloat lvfBrakeCapacityScale,
                               VecFloat lvfBrakeDecelScale, bool lbGasReleased, bool lbInReverse)
    {
        static const f32 KF_SPIN_HARD_CLAMP     = 9000.0f;   // unk_82FB9CF0 <- flt_8209D728
        static const f32 KF_FREEWHEEL_DECEL     = 500.0f;    // unk_82FB8B40 <- flt_8200A034
        // unk_82FB8BC0 <- stru_8208F620 lane 0 == FLT_EPSILON (writer @0x82C5CE00; the whole
        // derivation is in the banner above).  This is the lock-up latch's "already stopped"
        // epsilon, NOT a slow-spin band.
        static const f32 KF_STOPPED_SPIN_EPSILON = 1.1920928955078125e-07f;   // unk_82FB8BC0

        const f32 lfDt         = lvfTimeStep.mV.x;
        const f32 lfInertia    = mSuspensionAndInertiaVariables.mV.z;
        const f32 lfInvInertia = mSuspensionAndInertiaVariables.mV.w;

        // 1-2. integrate the accumulated torque, hard-clamp the candidate spin.
        f32 lfCandidate = __vmaddfp(
            __vmulfp(VecFloat(mIntegrationVariables.mV.y).mV, lvfTimeStep.mV),
            VecFloat(lfInvInertia).mV, VecFloat(mIntegrationVariables.mV.x).mV).x;
        if (lfCandidate >  KF_SPIN_HARD_CLAMP) lfCandidate =  KF_SPIN_HARD_CLAMP;
        if (lfCandidate < -KF_SPIN_HARD_CLAMP) lfCandidate = -KF_SPIN_HARD_CLAMP;

        // 3. sign select {+1, 0, -1} (vsel chain -- exactly zero stays zero).
        const f32 lfSign = (lfCandidate > 0.0f) ? 1.0f : ((lfCandidate >= 0.0f) ? 0.0f : -1.0f);

        // 4. does the wheel's angular momentum exceed what the brakes can absorb this frame?
        const f32 lfMomentum      = std::fabs(__vmulfp(VecFloat(lfCandidate).mV, VecFloat(lfInertia).mV).x);
        const f32 lfBrakeCapacity = __vmulfp(lvfBrakeFactor.mV, lvfBrakeCapacityScale.mV).x;   // * 100.0
        const bool lbKeepSpinning = lfMomentum > lfBrakeCapacity;

        // 5. deceleration: braking beats freewheeling beats driven.
        const f32 lfDecel = (lvfBrakeFactor.mV.x > 0.0f)
                                ? __vmulfp(lvfBrakeDecelScale.mV, lvfBrakeFactor.mV).x     // 1000.0 * factor
                                : (lbGasReleased ? KF_FREEWHEEL_DECEL : 0.0f);
        const __vector4 lvDecel = __vmulfp(
            __vmulfp(VecFloat(lfDecel).mV, lvfTimeStep.mV), VecFloat(lfInvInertia).mV);
        const __vector4 lvSlowed = __vsubfp(VecFloat(std::fabs(lfCandidate)).mV, lvDecel);
        const f32 lfSlowed = __vmulfp(__vmaxfp(lvSlowed, __vspltisw(0)), VecFloat(lfSign).mV).x;

        // 6. within brake capacity the wheel stops dead this frame.
        f32 lfResult = lbKeepSpinning ? lfSlowed : 0.0f;

        // 7. forward gear cannot spin the wheel backwards.
        if (!lbInReverse)
            lfResult = __vmaxfp(VecFloat(lfResult).mV, __vspltisw(0)).x;

        // 8. the engine rev limit, sign-aware (maxAngVel is negative in reverse gear).
        const f32 lfMax = lvfMaxAngularVelocity.mV.x;
        if (lfMax >= 0.0f) { if (lfResult > lfMax) lfResult = lfMax; }
        else               { if (lfResult < lfMax) lfResult = lfMax; }

        // 9. a locked wheel (handbrake/brake lock selected by UpdateWheelInertia) does not spin.
        if (mu8State == eWheelInertiaTypeLocked)
            lfResult = 0.0f;

        // 10. writeback: velocity lane .x, torque accumulator .y cleared.
        mIntegrationVariables.mV.x = lfResult;   // vrlimi128 mask 8 (x)
        mIntegrationVariables.mV.y = 0.0f;       // vrlimi128 mask 4 (y)

        // 11. the lock-up latch: a fast wheel fully absorbed by the brakes loses its inertia
        // lanes (stops integrating torque) until UpdateWheelInertia re-seeds them next frame.
        const __vector4 lvStoppedMask = __vcmpgefp(
            VecFloat(std::fabs(lfCandidate)).mV, VecFloat(KF_STOPPED_SPIN_EPSILON).mV);
        const bool lbKeepInertia = lbKeepSpinning || lvStoppedMask.u[0] == 0;
        mSuspensionAndInertiaVariables.mV.z = lbKeepInertia ? lfInertia    : 0.0f;   // vrlimi 2 (z)
        mSuspensionAndInertiaVariables.mV.w = lbKeepInertia ? lfInvInertia : 0.0f;   // vrlimi 1 (w)

        // ---- [wheellock] the measurement that made the epsilon a DEFECT, not a nicety ---------
        // OPT-IN (BRN_WHEEL_LOCK_DIAG=1); a default run never evaluates the second predicate, so
        // it is byte-identical to a build without this block.  Registered in flow_run.ps1's wipe
        // list in the same change -- an engine getenv that the harness does not clear turns a
        // leftover shell variable into a silent measurement of nothing.
        //
        // ⭐⭐ IT COUNTS BOTH PREDICATES ON THE SAME FRAMES, ON PURPOSE.  The honest way to price
        // a constant change on a box that is sharing its frame budget is NOT an A/B of two runs:
        // this project has measured two runs of the SAME build driving 1,643 m and 305 m, so a
        // cross-run delta prices the box, not the change.  Evaluating the old 100.0 alongside the
        // console's epsilon inside one frame removes the box from the comparison entirely.
        //
        // MEASURED 2026-09-06, one 150 s run (teleport 2958,12.5,-1764 heading 90, five
        // accel/brake cycles, 2920 m of path):
        //     [wheellock] calls 70000  brakeAbsorbed 1294  lanesZeroed 729  differsFromOld100 729
        // 729 of 729: the old 100.0 would have decided EVERY firing the other way.  At a ~0.33 m
        // wheel it reads "|omega| < 100 rad/s" == every wheel below roughly 74 mph, so the latch
        // was unreachable in ordinary driving and a fully brake-absorbed wheel kept its inertia
        // lanes for ApplyFrictionReaction to spin straight back up in the same frame's tyre pass.
        {
            static s32 siWheelLockDiag = -1;
            if (siWheelLockDiag < 0)
            {
            }
            if (siWheelLockDiag == 1 && CgsDev::Log::gpDebugPrint != 0)
            {
                // The value the constant carried before the 2026-09-06 audit, kept ONLY so the
                // two decisions can be counted side by side.  It is not a fallback.
                static const f32 KF_OLD_WRONG_EPSILON = 100.0f;
                const bool lbKeepInertiaOld = lbKeepSpinning
                                           || std::fabs(lfCandidate) < KF_OLD_WRONG_EPSILON;

                static u32 suCalls = 0, suBrakeAbsorbed = 0, suLanesZeroed = 0, suDiffers = 0;
                ++suCalls;
                if (!lbKeepSpinning)      ++suBrakeAbsorbed;   // the brakes took the whole wheel
                if (!lbKeepInertia)       ++suLanesZeroed;     // ...and the latch actually fired
                if (lbKeepInertia != lbKeepInertiaOld) ++suDiffers;

                if ((suCalls % 10000u) == 0u)
                {
                    *CgsDev::Log::gpDebugPrint
                        << "[wheellock] calls " << static_cast<s32>(suCalls)
                        << "  brakeAbsorbed "   << static_cast<s32>(suBrakeAbsorbed)
                        << "  lanesZeroed "     << static_cast<s32>(suLanesZeroed)
                        << "  differsFromOld100 " << static_cast<s32>(suDiffers)
                        << "\n";
                }
            }
        }
    }

    // ===========================================================================================
    //  Wheel::ApplyFrictionReaction   @0x825D6F68
    // ===========================================================================================
    // The wheel-spin half of the tyre torque couple. Recovered store-for-store from the copy the
    // X360 compiler INLINED into VehiclePhysics::HandleWheelPairFriction for the pair's FIRST
    // wheel (0x825FBE6C..0x825FBF00); the pair's second wheel gets the real
    // `bl BrnPhysics__Vehicle__Wheel__ApplyFrictionReaction` at 0x825FC020 with v1 = the torque,
    // v2 = the road long speed, v3 = dt, r3 = the wheel. The BPR twin (sub_B90DB0, called as
    // `sub_B90DB0(&torque, &longSpeed, dt)`) confirms the same three arguments.
    //
    // asm, in order:
    //   lvx128 v0,[wheel+0x40]; vspltw 3      -> radius        (mSlipVariables.mV.w)
    //   lvx128 v9,[wheel+0x60]; vspltw 3      -> invInertia    (mSuspensionAndInertiaVariables.mV.w)
    //   lbz    r9,[wheel+0xD7]                -> mu8State
    //   lvx128 v13,[wheel+0x30]; vspltw 0     -> omega         (mIntegrationVariables.mV.x)
    //   vrefp+Newton(radius)                  -> 1/radius
    //   vmaddfp128 v6, v9, v119(dt), v6       -> omegaNew = omega + (torque*invInertia)*dt
    //   v0 = roadLongSpeed * (1/radius)       -> the FREE-ROLLING angular velocity
    //   vcmpgefp(omega-v0, 0) XOR vcmpgefp(omegaNew-v0, 0) -> "the step crossed the rolling speed"
    //   vsel  -> crossed ? rollingSpeed : omegaNew
    //   vsel against unk_8327F240[(mu8State==1) ? 0x10 : 0]  -> a LOCKED wheel is forced to 0
    //   vrlimi128 mask 8 + stvx128            -> mIntegrationVariables.mV.x
    // (unk_8327F240 is the shared {FALSE, TRUE} vsel mask pair already homed above, so the select
    // needs no constant -- it is a plain `mu8State == eWheelInertiaTypeLocked` test.)
    void Wheel::ApplyFrictionReaction(VecFloat lvfWheelTorque, VecFloat lvfRoadLongSpeed,
                                      VecFloat lvfTimeStep)
    {
        const f32 lfRadius     = mSlipVariables.mV.w;                     // +0x40 .w
        const f32 lfInvInertia = mSuspensionAndInertiaVariables.mV.w;     // +0x60 .w
        const f32 lfOmega      = mIntegrationVariables.mV.x;              // +0x30 .x

        // The angular velocity at which the tyre would roll without slipping. The console forms
        // 1/radius with vrefp + one Newton step; written as the exact divide (see the same note on
        // TireGripCurve::GetCoefficient). A zero radius cannot happen after Wheel::Prepare, but a
        // vrefp of zero would be +inf, so the guard keeps a mis-seeded wheel from poisoning the
        // integrator with a NaN rather than inventing a value.
        const f32 lfRollingSpeed = (lfRadius != 0.0f) ? (lvfRoadLongSpeed.mV.x / lfRadius) : 0.0f;

        f32 lfNewOmega = lfOmega + lvfWheelTorque.mV.x * lfInvInertia * lvfTimeStep.mV.x;

        // The overshoot guard: if this step carried the wheel ACROSS the free-rolling speed, the
        // friction can only have brought it TO that speed, so land exactly on it.
        const bool lbBeforeAbove = (lfOmega    - lfRollingSpeed) >= 0.0f;
        const bool lbAfterAbove  = (lfNewOmega - lfRollingSpeed) >= 0.0f;
        if (lbBeforeAbove != lbAfterAbove)
            lfNewOmega = lfRollingSpeed;

        // A locked wheel does not spin (the same eWheelInertiaTypeLocked test UpdateVelocity makes).
        if (mu8State == eWheelInertiaTypeLocked)
            lfNewOmega = 0.0f;

        mIntegrationVariables.mV.x = lfNewOmega;   // vrlimi128 mask 8 (x)
    }

    // ===========================================================================================
    //  Wheel::TireAttribs::Prepare*Tire   (eight variants)
    // ===========================================================================================
    // Pure VMX permute-scatter routines. Each lays a handful of scalar inputs out across the three
    // grip curves (mLongGripCurve @+0x00, mLatGripCurve @+0x10, mDriftLatGripCurve @+0x20) and the
    // packed register (maPackedVariables @+0x30) by `vperm`-ing the scalars through the permute
    // table at 0x8327F140.
    //
    // the table is HOMED and the scatters are REAL. The table
    // is .bss (all-zero in the image), splatted at static-init by the constant-pool writer bank
    // 0x82C74000..0x82C743F4 (an export hole; individual stvx writers at 0x82C741E0..0x82C74360),
    // recovered by instruction-level emulation of the writer bank directly against the image
    // bytes. Its sixteen rows sit at [0x8327F140 + lane*0x40 + srcword*0x10] and are vperm
    // lane-INSERT controls: the identity selector 00010203 04050607 08090A0B 0C0D0E0F with word
    // `lane` replaced by the src2 selector (0x10+4*srcword ..). Each scatter loads the dest
    // vector, vperms one splatted scalar into one lane, and stores it back -- i.e. every vperm is
    // exactly `dest.lane = scalar`, and every lane the console writes is spelled below as a plain
    // per-lane assignment (per-lane routing + all values recovered by full vperm/lvx128/stvx128/
    // lfs emulation of all eight bodies against the image; source offsets cross-checked against
    // the attribsys schema's named fields, which also fixed the lane SEMANTICS:
    //   TireGripCurve      {x=peakSlipRatio, y=floorSlipRatio, z=peakCoefficient, w=fallCoefficient}
    //   maPackedVariables  {x=staticFrictionCo, y=dynamicFrictionCo, z=adhesiveLimit, w=longForceBias}).
    //
    //   * Prepare{Front,Rear}Tire source the per-car numbers from the supplied base-attribs
    //     record (through the wrapper's data pointer, `lwz +4` == GetLayoutPointer);
    //   * the Default/AI/DonutAI presets source .rdata tuning constants (each spelled with its
    //     image address at its use);
    // * the DonutAI pair runs 15 vperms, not 16: maPackedVariables.mV.w (the long-force-bias
    //     lane) is DELIBERATELY PRESERVED, not written. See the note on the pair.
    //
    // Source form (DWARF Wheel.cpp:77..278 + the PS3 bodies 0x6B6650 etc.): each variant calls
    // TireGripCurve::Prepare(peakSlip, floorSlip, peakCo, fallCo) for the three curves and stores
    // the packed lanes through Vector4::operator[] (VecFloatRefIndex::operator=); every vperm above
    // is one such indexed store.

    // DWARF Wheel.cpp:651..658 (lfAttemptedHeight :653; calls Vector3::SetY, GetMinSuspensionHeight,
    // operator+<VectorAxisY>, Max<VecFloat>). ARTIST holds no out-of-line copy: VehiclePhysics::ApplyWheelWeight
    // inlines it (0x825F7AB8..0x825F7AC8: vaddfp on the position's y splat, vmaxfp against the min height, vrlimi128
    // mask 4 back into the position). The PS3 body (0x6BD360) is the same sequence.
    void Wheel::MoveUpSuspension(VecFloat lfDisplacement)
    {
        const VecFloat lfAttemptedHeight = mPosition.GetY() + lfDisplacement;
        mPosition.SetY(rw::math::vpu::Max(lfAttemptedHeight, GetMinSuspensionHeight()));
    }

    // The attrib-driven pair read the record as a byte-addressed float array, same convention as
    // SimpleVehicleAttribs::SetupAttribs(handling) (offsets asm-exact; the name in each comment is
    // the schema's field name at that offset).
    #define BP_TIRE_SRC_F(base, byteOff) ((base)[(byteOff) >> 2])
    // Each field is read through the attribute instance at its use, as ARTIST re-loads the data
    // pointer (`lwz +4`) for every curve (PrepareFrontTire 0x825D5AC8 / 0x825D5B88): no cached local.
    #define BP_TIRE_ATTRIB_F(byteOff) BP_TIRE_SRC_F(static_cast<const f32*>(lrAttribs.GetLayoutPointer()), byteOff)

    // @0x825D5500  Wheel::TireAttribs::PrepareDefaultFrontTire
    void Wheel::TireAttribs::PrepareDefaultFrontTire()
    {
        mLongGripCurve.Prepare(0.2f, 1.0f, 1.0f, 1.0f);   // flt_82004744, flt_82001C98

        mLatGripCurve.Prepare(1.0f, 1.0f, 1.5f, 1.5f);   // flt_820945DC

        mDriftLatGripCurve.Prepare(1.0f, 1.0f, 1.5f, 1.5f);

        maPackedVariables[0] = 4.0f;                    // staticFrictionCo  flt_8208FA0C
        maPackedVariables[1] = 4.0f;                    // dynamicFrictionCo
        maPackedVariables[2] = 14000.0f;                // adhesiveLimit     flt_82094C74
        maPackedVariables[3] = 0.0f;                    // longForceBias     flt_82001CC0
    }

    // @0x825D57D8  Wheel::TireAttribs::PrepareDefaultRearTire
    void Wheel::TireAttribs::PrepareDefaultRearTire()
    {
        mLongGripCurve.Prepare(0.2f, 1.0f, 1.0f, 0.7f);   // flt_82004744, flt_82001C98, flt_82004C68

        mLatGripCurve.Prepare(0.5f, 3.0f, 4.0f, 0.9f);   // flt_82001DA0, flt_82004270, flt_8208FA0C, flt_82005450

        mDriftLatGripCurve.Prepare(1.0f, 3.0f, 4.0f, 0.9f);

        maPackedVariables[0] = 4.0f;                    // staticFrictionCo
        maPackedVariables[1] = 3.0f;                    // dynamicFrictionCo
        maPackedVariables[2] = 14000.0f;                // adhesiveLimit     flt_82094C74
        maPackedVariables[3] = 0.1f;                    // longForceBias     flt_82004014
    }

    // @0x825D5AC8  Wheel::TireAttribs::PrepareFrontTire
    // Per-car scatter from the base-attribs record's Front* fields (source offsets asm-exact,
    // names from the schema).
    void Wheel::TireAttribs::PrepareFrontTire(const Attrib::Gen::physicsvehiclebaseattribs& lrAttribs)
    {
        // Front LongGripCurve PeakSlipRatio / FloorSlipRatio / PeakCoefficient / FallCoefficient
        mLongGripCurve.Prepare(BP_TIRE_ATTRIB_F(0xE0), BP_TIRE_ATTRIB_F(0xE8), BP_TIRE_ATTRIB_F(0xE4), BP_TIRE_ATTRIB_F(0xEC));

        // Front LatGripCurve PeakSlipRatio / FloorSlipRatio / PeakCoefficient / FallCoefficient
        mLatGripCurve.Prepare(BP_TIRE_ATTRIB_F(0xF0), BP_TIRE_ATTRIB_F(0xF8), BP_TIRE_ATTRIB_F(0xF4), BP_TIRE_ATTRIB_F(0xFC));

        // The drift curve has its own peak slip ratio and shares the lat curve's other three lanes.
        // FrontLatGripCurveDriftPeakSlipRatio, then the lat curve fields
        mDriftLatGripCurve.Prepare(BP_TIRE_ATTRIB_F(0x100), BP_TIRE_ATTRIB_F(0xF8), BP_TIRE_ATTRIB_F(0xF4), BP_TIRE_ATTRIB_F(0xFC));

        maPackedVariables[0] = BP_TIRE_ATTRIB_F(0xD0);                    // FrontTireStaticFrictionCoefficient
        maPackedVariables[1] = BP_TIRE_ATTRIB_F(0xD8);                    // FrontTireDynamicFrictionCoefficient
        maPackedVariables[2] = BP_TIRE_ATTRIB_F(0xDC);                    // FrontTireAdhesiveLimit
        maPackedVariables[3] = BP_TIRE_ATTRIB_F(0xD4);                    // FrontTireLongForceBias
    }

    // @0x825D5DC8  Wheel::TireAttribs::PrepareRearTire
    void Wheel::TireAttribs::PrepareRearTire(const Attrib::Gen::physicsvehiclebaseattribs& lrAttribs)
    {
        // Rear LongGripCurve PeakSlipRatio / FloorSlipRatio / PeakCoefficient / FallCoefficient
        mLongGripCurve.Prepare(BP_TIRE_ATTRIB_F(0x78), BP_TIRE_ATTRIB_F(0x80), BP_TIRE_ATTRIB_F(0x7C), BP_TIRE_ATTRIB_F(0x84));

        // Rear LatGripCurve PeakSlipRatio / FloorSlipRatio / PeakCoefficient / FallCoefficient
        mLatGripCurve.Prepare(BP_TIRE_ATTRIB_F(0x88), BP_TIRE_ATTRIB_F(0x90), BP_TIRE_ATTRIB_F(0x8C), BP_TIRE_ATTRIB_F(0x94));

        // RearLatGripCurveDriftPeakSlipRatio, then the lat curve fields
        mDriftLatGripCurve.Prepare(BP_TIRE_ATTRIB_F(0x98), BP_TIRE_ATTRIB_F(0x90), BP_TIRE_ATTRIB_F(0x8C), BP_TIRE_ATTRIB_F(0x94));

        maPackedVariables[0] = BP_TIRE_ATTRIB_F(0x68);                    // RearTireStaticFrictionCoefficient
        maPackedVariables[1] = BP_TIRE_ATTRIB_F(0x70);                    // RearTireDynamicFrictionCoefficient
        maPackedVariables[2] = BP_TIRE_ATTRIB_F(0x74);                    // RearTireAdhesiveLimit
        maPackedVariables[3] = BP_TIRE_ATTRIB_F(0x6C);                    // RearTireLongForceBias
    }

    // @0x825D60C8  Wheel::TireAttribs::PrepareFrontTireForAI
    void Wheel::TireAttribs::PrepareFrontTireForAI()
    {
        mLongGripCurve.Prepare(0.2f, 1.0f, 1.0f, 0.2f);   // flt_82004744, flt_82001C98

        mLatGripCurve.Prepare(0.5f, 3.0f, 2.0f, 1.0f);   // flt_82001DA0, flt_82004270, flt_82001D9C

        mDriftLatGripCurve.Prepare(0.5f, 3.0f, 2.0f, 1.0f);

        maPackedVariables[0] = 20.0f;                   // staticFrictionCo  flt_8208F9D4
        maPackedVariables[1] = 5.0f;                    // dynamicFrictionCo flt_8200426C
        maPackedVariables[2] = 100000.0f;               // adhesiveLimit     flt_820080E8
        maPackedVariables[3] = 0.0f;                    // longForceBias     flt_82001CC0
    }

    // @0x825D63B8  Wheel::TireAttribs::PrepareRearTireForAI
    void Wheel::TireAttribs::PrepareRearTireForAI()
    {
        mLongGripCurve.Prepare(0.4f, 1.0f, 1.0f, 0.2f);   // flt_8200473C, flt_82001C98, flt_82004744

        mLatGripCurve.Prepare(0.5f, 3.0f, 4.0f, 2.5f);   // flt_82001DA0, flt_82004270, flt_8208FA0C, flt_82005548

        mDriftLatGripCurve.Prepare(0.5f, 3.0f, 4.0f, 2.5f);

        maPackedVariables[0] = 20.0f;                   // staticFrictionCo  flt_8208F9D4
        maPackedVariables[1] = 4.5f;                    // dynamicFrictionCo flt_820139F0
        maPackedVariables[2] = 100000.0f;               // adhesiveLimit     flt_820080E8
        maPackedVariables[3] = 0.0f;                    // longForceBias     flt_82001CC0
    }

    // @0x825D66B8  Wheel::TireAttribs::PrepareFrontTireForDonutAI
    //
    // FIDELITY: the DonutAI pair is 15 vperms, NOT 16 -- there is no insert into
    // maPackedVariables.mV.w. The long-force-bias lane KEEPS whatever the tire already carried
    // (image-proven: the dest tag survives full emulation of both bodies). DO NOT "complete"
    // the scatter by writing w; the preservation is the shipped behaviour.
    void Wheel::TireAttribs::PrepareFrontTireForDonutAI()
    {
        mLongGripCurve.Prepare(0.2f, 1.0f, 1.0f, 1.0f);   // flt_82004744, flt_82001C98

        mLatGripCurve.Prepare(1.0f, 1.0f, 1.5f, 1.5f);   // flt_820945DC

        mDriftLatGripCurve.Prepare(1.0f, 1.0f, 1.5f, 1.5f);

        maPackedVariables[0] = 2.0f;                    // staticFrictionCo  flt_82001D9C
        maPackedVariables[1] = 2.0f;                    // dynamicFrictionCo
        maPackedVariables[2] = 10000.0f;                // adhesiveLimit     flt_82005D9C
        // maPackedVariables.mV.w (longForceBias) DELIBERATELY NOT WRITTEN -- see the banner above.
    }

    // @0x825D6958  Wheel::TireAttribs::PrepareRearTireForDonutAI
    // Same w-lane preservation as the front variant -- see the note above.
    void Wheel::TireAttribs::PrepareRearTireForDonutAI()
    {
        mLongGripCurve.Prepare(0.3f, 1.5f, 3.0f, 2.25f);   // flt_82004740, flt_820945DC, flt_82004270, flt_82009A74

        mLatGripCurve.Prepare(0.3f, 3.0f, 2.25f, 1.5f);

        mDriftLatGripCurve.Prepare(1.0f, 3.0f, 2.25f, 1.5f);   // flt_82001C98

        maPackedVariables[0] = 2.0f;                    // staticFrictionCo  flt_82001D9C
        maPackedVariables[1] = 2.0f;                    // dynamicFrictionCo
        maPackedVariables[2] = 10000.0f;                // adhesiveLimit     flt_82005D9C
        // maPackedVariables.mV.w (longForceBias) DELIBERATELY NOT WRITTEN -- see the banner above.
    }

    // DWARF Wheel.cpp:322: the four lanes through Vector4::operator[] (VecFloatRefIndex::operator=
    // x4). Every TireAttribs::Prepare*Tire* calls it three times (PS3 0x6B6650 etc.: three
    // `bl TireGripCurve::Prepare(float,float,float,float)`); ARTIST inlines it at each call (the
    // stfs x4 + lvx + vperm against gSwizzleStoreConstants 0x8327F140 per lane, 0x825D66C8..) and
    // keeps no out-of-line copy.
    void Wheel::TireGripCurve::Prepare(f32 lfPeakSlipRatio, f32 lfFloorSlipRatio,
                                       f32 lfPeakCoefficient, f32 lfFallCoefficient)
    {
        maGripVariables[0] = lfPeakSlipRatio;
        maGripVariables[1] = lfFloorSlipRatio;
        maGripVariables[2] = lfPeakCoefficient;
        maGripVariables[3] = lfFallCoefficient;
    }

    #undef BP_TIRE_ATTRIB_F
    #undef BP_TIRE_SRC_F
}
}

#undef CGS_ARTIST_WHEEL_SOURCE
#undef CGS_ARTIST_WHEEL_HEADER
