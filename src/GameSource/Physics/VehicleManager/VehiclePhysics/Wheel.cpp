#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"
#include "GameSource/AttribSys/Generated/classes/physicsvehiclebaseattribs.h"   // the base-attribs wrapper (Prepare{Front,Rear}Tire's source record)
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"
#include "SDKs/EATech/include/rw/math/vpu/constants.h"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/maskscalar_operation.h"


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
    // ---- DWARF Wheel.cpp:27..:767: the file-scope VecFloat constants ---------------------------------------------------------
    // ARTIST's initializers 0x82C5CC40..0x82C5CE48, in this order.
    const VecFloat KF_WHEEL_INERTIA(30.0f);                    // :27  0x82004F5C -> 0x82FB9F60
    const VecFloat KF_WHEEL_INVERSE_INERTIA = 1.0f / KF_WHEEL_INERTIA;   // :28  0x82001C98 / 1 -> 0x82FB92F0
    const VecFloat KVF_WHEEL_BURNOUT_INERTIA(200.0f);          // :31  0x8201A1F0 -> 0x82FB9BB0
    const VecFloat KVF_WHEEL_BURNOUT_INVERSE_INERTIA = 1.0f / KVF_WHEEL_BURNOUT_INERTIA;   // :32  0x82001C98 / 200 -> 0x82FB9CD0
    const VecFloat KF_PI(rw::math::fpu::PI);                   // :660 0x8208F5FC -> 0x82FB92C0
    const VecFloat KF_2_PI(2.0f * rw::math::fpu::PI);          // :661 0x82001C94 -> 0x82FB92A0
    const VecFloat KF_2_PI_RECIP = 1.0f / KF_2_PI;             // :662 0x82001C98 / 2pi -> 0x82FB9260
    const VecFloat KF_MAX_WHEEL_VELOCITY(9000.0f);             // :765 0x8209D728 -> 0x82FB9CF0
    const VecFloat KF_NATURAL_BRAKE_FACTOR(500.0f);            // :766 0x8200A034 -> 0x82FB8B40
    const VecFloat KF_EPSILON(rw::math::fpu::EPSILON);         // :767 0x8208F620 -> 0x82FB8BC0
    // DWARF Wheel.cpp:56 / :301. ARTIST keeps no copy: SimpleVehicleAttribs::Construct inlines both (0x825E6748..0x825E6764).
    void Wheel::TireAttribs::Construct()
    {
        mLongGripCurve.Construct();
        mLatGripCurve.Construct();
        mDriftLatGripCurve.Construct();
        maPackedVariables.SetZero();
    }

    void Wheel::TireGripCurve::Construct()
    {
        maGripVariables.SetZero();
    }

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
    // DWARF Wheel.cpp:344 (locals :346 lvfGripFactor, :347 lvfSlipRatioSign, :348 lvfAbsSlipRatio, :370 lvfLessThanPeakResult,
    // :371 lvfLessThanFallResult, :372 lvfGreaterThanFallResult; calls GetPeakCoefficient / GetFloorSlipRatio / Sgn /
    // GetPeakSlipRatio / GetFallCoefficient / operator- * + / CompLessThan / Select). ARTIST 0x825B82B0: vcmpgefp / vcmpgtfp
    // build Sgn, |S| = S * sign, the reciprocals are vrefp + two Newton steps, the two selects are vcmpgefp + vnot then vsel.
    VecFloat Wheel::TireGripCurve::GetCoefficient(VecFloat lvfSlipRatio) const
    {
        VecFloat lvfGripFactor;
        VecFloat lvfSlipRatioSign = rw::math::vpu::Sgn(lvfSlipRatio);
        VecFloat lvfAbsSlipRatio = lvfSlipRatio * lvfSlipRatioSign;
        VecFloat lvfLessThanPeakResult = GetPeakCoefficient() * (lvfAbsSlipRatio / GetPeakSlipRatio());
        VecFloat lvfLessThanFallResult = (GetFallCoefficient() - GetPeakCoefficient()) *
                                         ((lvfAbsSlipRatio - GetPeakSlipRatio()) / (GetFloorSlipRatio() - GetPeakSlipRatio())) +
                                         GetPeakCoefficient();
        VecFloat lvfGreaterThanFallResult = GetFallCoefficient();
        lvfGripFactor = rw::math::vpu::Select(rw::math::vpu::CompLessThan(lvfAbsSlipRatio, GetFloorSlipRatio()),
                                              lvfLessThanFallResult, lvfGreaterThanFallResult);
        lvfGripFactor = rw::math::vpu::Select(rw::math::vpu::CompLessThan(lvfAbsSlipRatio, GetPeakSlipRatio()),
                                              lvfLessThanPeakResult, lvfGripFactor);
        return lvfGripFactor * lvfSlipRatioSign;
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
    // DWARF Wheel.cpp:963. The wheel's own mass and radius (the w lanes of +0x30 / +0x40) are kept: ARTIST inserts lanes x, y, z only
    // (0x825D71C0..0x825D7210). The initial velocity is in MPH; the spin it gives is speed / radius (0x825D7254..0x825D7280).
    void Wheel::Reset(Vector3 lInitialVelocityInMph)
    {
        mBodyPointVelocity.SetZero();
        SetAngularVelocity(rw::math::vpu::GetVecFloat_Zero());
        SetTorque(rw::math::vpu::GetVecFloat_Zero());
        SetRotation(rw::math::vpu::GetVecFloat_Zero());
        SetLatSlipRatio(rw::math::vpu::GetVecFloat_Zero());
        SetLongSlipRatio(rw::math::vpu::GetVecFloat_Zero());
        SetSkidFactor(rw::math::vpu::GetVecFloat_Zero());
        SetMassOnWheel(rw::math::vpu::GetVecFloat_Zero());
        mi8NumContacts        = 0;
        mbHasTraction         = false;
        mbBrokenAdhesiveLimit = false;

        VecFloat lfInitialSpeedInMps = rw::math::vpu::Magnitude(lInitialVelocityInMph) * kvrMPH2MPS;
        SetAngularVelocity(lfInitialSpeedInMps / GetRadius());

        SetPosition(GetStreamedPosition());
    }

    // ===========================================================================================
    //  Wheel::Prepare   @0x825FEBE8
    // ===========================================================================================
    // DWARF Wheel.cpp:474. The caller (SimpleVehiclePhysics::SetAttributes 0x826027F4..0x82602840) passes the radius, the mass and the
    // suspension travel; the twist amount (w of +0x90) is kept (0x825FED08).
    bool Wheel::Prepare(Vector3 lCarSpacePosition, f32 lfRadius, f32 lfMass,
                        f32 lfUpwardSuspensionTravel, f32 lfDownwardSuspensionTravel,
                        const TireAttribs* lpTireAttribs)
    {
        Clear();

        CGS_ASSERT_AT(lpTireAttribs != NULL, "lpTireAttribs != NULL", CGS_ARTIST_WHEEL_SOURCE, 478);
        mpTireAttribs = lpTireAttribs;

        SetMinSuspensionHeight(lCarSpacePosition.Y() - lfDownwardSuspensionTravel);
        SetMaxSuspensionHeight(lCarSpacePosition.Y() + lfUpwardSuspensionTravel);
        SetMass(lfMass);
        SetRadius(lfRadius);

        mStreamedPositionPlusTwistAmount.SetVector3(lCarSpacePosition);
        SetPosition(GetStreamedPosition());
        return true;
    }

    // ===========================================================================================
    //  Wheel::SwitchAttribs   @0x825D6D38
    // ===========================================================================================
    // DWARF Wheel.cpp:513. The first argument is how far the car-space position moves: ARTIST subtracts it from +0x90 (0x825D6DD0) and
    // from the running position (0x825D6E64). The running state is kept.
    void Wheel::SwitchAttribs(Vector3 lCarSpacePositionDiff, f32 lfRadius, f32 lfMass,
                              f32 lfUpwardSuspensionTravel, f32 lfDownwardSuspensionTravel,
                              const TireAttribs* lpTireAttribs)
    {
        Vector3 lStreamedPosition;
        CGS_ASSERT_AT(lpTireAttribs != NULL, "lpTireAttribs != NULL", CGS_ARTIST_WHEEL_SOURCE, 516);
        mpTireAttribs = lpTireAttribs;

        lStreamedPosition = GetStreamedPosition();
        lStreamedPosition -= lCarSpacePositionDiff;
        SetMinSuspensionHeight(lStreamedPosition.Y() - lfDownwardSuspensionTravel);
        SetMaxSuspensionHeight(lStreamedPosition.Y() + lfUpwardSuspensionTravel);
        SetMass(lfMass);
        SetRadius(lfRadius);

        mStreamedPositionPlusTwistAmount.SetVector3(lStreamedPosition);
        mPosition -= lCarSpacePositionDiff;
    }

    // ===========================================================================================
    //  Wheel::UpdateVelocity   @0x825D7008
    // ===========================================================================================
    // DWARF Wheel.cpp:788 (locals :796..:841). Integrates the accumulated torque, then lets the brakes slow or hold the wheel.
    void Wheel::UpdateVelocity(VecFloat lfTimeStep, VecFloat lfMaxAngularVelocity,
                               VecFloat lfBrakeFactor, VecFloat lfBrakeStaticFriction,
                               VecFloat lfBrakeDynamicFriction, bool lbAllowNaturalBraking, bool lbReversing)
    {
        VecFloat lfCurrentAngularVelocity = GetAngularVelocity();
        VecFloat lfCurrentTorque = GetTorque();
        VecFloat lfCurrentInverseInertia = GetInverseInertia();
        VecFloat lfCurrentInertia = GetInertia();
        rw::math::vpu::MaskScalar lvbAllowNatural(lbAllowNaturalBraking);
        rw::math::vpu::MaskScalar lvbReversing(lbReversing);
        VecFloat lfWheelMomentum;

        // Integrate the accumulated torque.
        lfCurrentAngularVelocity += lfCurrentTorque * lfTimeStep * lfCurrentInverseInertia;
        lfCurrentAngularVelocity = rw::math::vpu::Clamp(lfCurrentAngularVelocity, -KF_MAX_WHEEL_VELOCITY, KF_MAX_WHEEL_VELOCITY);
        lfWheelMomentum = lfCurrentAngularVelocity * lfCurrentInertia;

        rw::math::vpu::MaskScalar lvbIsVelocityZero = rw::math::vpu::CompLessThan(rw::math::vpu::Abs(lfCurrentAngularVelocity), KF_EPSILON);

        // Up to the static friction the brakes hold the wheel; beyond it they only slow it down.
        rw::math::vpu::MaskScalar lvbApplyDynamicFriction = rw::math::vpu::CompGreaterThan(rw::math::vpu::Abs(lfWheelMomentum),
                                                                           lfBrakeFactor * lfBrakeStaticFriction);

        VecFloat lfSign = rw::math::vpu::Sgn(lfCurrentAngularVelocity);

        rw::math::vpu::MaskScalar lvbUseDynamic = rw::math::vpu::CompGreaterThan(lfBrakeFactor, rw::math::vpu::GetVecFloat_Zero());
        VecFloat lfInputBrakeFactor = rw::math::vpu::Select(lvbUseDynamic, lfBrakeDynamicFriction * lfBrakeFactor,
            rw::math::vpu::Select(lvbAllowNatural, KF_NATURAL_BRAKE_FACTOR, rw::math::vpu::GetVecFloat_Zero()));

        lfCurrentAngularVelocity = rw::math::vpu::Abs(lfCurrentAngularVelocity);
        lfCurrentAngularVelocity -= lfInputBrakeFactor * lfTimeStep * lfCurrentInverseInertia;
        lfCurrentAngularVelocity = rw::math::vpu::Max(lfCurrentAngularVelocity, rw::math::vpu::GetVecFloat_Zero());
        lfCurrentAngularVelocity *= lfSign;

        lfCurrentAngularVelocity = rw::math::vpu::Select(lvbApplyDynamicFriction, lfCurrentAngularVelocity,
                                                         rw::math::vpu::GetVecFloat_Zero());

        // Only reverse gear turns the wheel backwards.
        lfCurrentAngularVelocity = rw::math::vpu::Select(lvbReversing, lfCurrentAngularVelocity,
            rw::math::vpu::Max(lfCurrentAngularVelocity, rw::math::vpu::GetVecFloat_Zero()));

        // The engine's limit is negative in reverse.
        rw::math::vpu::MaskScalar lvbMaxAngularVelocityNegative = rw::math::vpu::CompLessThan(lfMaxAngularVelocity, rw::math::vpu::GetVecFloat_Zero());
        VecFloat lfCurrentAngularVelocity0 = rw::math::vpu::Max(lfCurrentAngularVelocity, lfMaxAngularVelocity);
        VecFloat lfCurrentAngularVelocity1 = rw::math::vpu::Min(lfCurrentAngularVelocity, lfMaxAngularVelocity);
        lfCurrentAngularVelocity = rw::math::vpu::Select(lvbMaxAngularVelocityNegative, lfCurrentAngularVelocity0, lfCurrentAngularVelocity1);

        lfCurrentAngularVelocity = rw::math::vpu::Select(rw::math::vpu::MaskScalar(IsBeingTwisted()), rw::math::vpu::GetVecFloat_Zero(),
                                                         lfCurrentAngularVelocity);

        SetAngularVelocity(lfCurrentAngularVelocity);
        SetTorque(rw::math::vpu::GetVecFloat_Zero());

        // A wheel the brakes hold while it still turns loses its inertia: it is locked until UpdateWheelInertia sets it again.
        SetInertia(rw::math::vpu::Select(rw::math::vpu::Or(lvbApplyDynamicFriction, lvbIsVelocityZero), lfCurrentInertia,
                                         rw::math::vpu::GetVecFloat_Zero()));
        SetInverseInertia(rw::math::vpu::Select(rw::math::vpu::Or(lvbApplyDynamicFriction, lvbIsVelocityZero), lfCurrentInverseInertia,
                                                rw::math::vpu::GetVecFloat_Zero()));
    }

    // ===========================================================================================
    //  Wheel::ApplyFrictionReaction   @0x825D6F68
    // ===========================================================================================
    // DWARF Wheel.cpp:720 (locals :724..:738, the calls are rw::math::vpl's). The tyre's reaction torque may bring the wheel to the speed
    // of the road but not past it: when the sign of the difference changes, the wheel takes the road's angular speed.
    void Wheel::ApplyFrictionReaction(VecFloat lvfFrictionTorque, VecFloat lvfRoadSpeed, VecFloat lvfTimeStep)
    {
        using rw::math::vpu::VectorIntrinsic;

        VectorIntrinsic lvfRoadAngularSpeed = rw::math::vpl::VecMult(lvfRoadSpeed.mV,
            CgsNumeric::NewtonRaphsonReciprocal(rw::math::vpl::VecSplat_Word<3>(mSlipVariables.mV)));
        VectorIntrinsic lvfAcceleration = rw::math::vpl::VecMult(lvfFrictionTorque.mV,
            rw::math::vpl::VecSplat_Word<3>(mSuspensionAndInertiaVariables.mV));
        VectorIntrinsic lvfAngularVelocity = rw::math::vpl::VecSplat_Word<0>(mIntegrationVariables.mV);

        VectorIntrinsic lvfDiffAngularVelocities = rw::math::vpl::VecSub(lvfAngularVelocity, lvfRoadAngularSpeed);
        VectorIntrinsic lvbBeforeGT0 = __vcmpgefp(lvfDiffAngularVelocities, rw::math::vpl::VecGetZero());

        lvfAngularVelocity = rw::math::vpl::VecMultAdd(lvfAcceleration, lvfTimeStep.mV, lvfAngularVelocity);

        VectorIntrinsic lvfNewDiffAngularVelocities = rw::math::vpl::VecSub(lvfAngularVelocity, lvfRoadAngularSpeed);
        VectorIntrinsic lvbAfterGT0 = __vcmpgefp(lvfNewDiffAngularVelocities, rw::math::vpl::VecGetZero());

        VectorIntrinsic lvbChangedSign = rw::math::vpl::VecXor(lvbBeforeGT0, lvbAfterGT0);
        lvfAngularVelocity = rw::math::vpl::VecSelect(lvfAngularVelocity, lvfRoadAngularSpeed, lvbChangedSign);

        VectorIntrinsic lvbIsBeingTwisted = rw::math::vpu::MaskScalar(IsBeingTwisted()).mV;
        lvfAngularVelocity = rw::math::vpl::VecSelect(lvfAngularVelocity, rw::math::vpl::VecGetZero(), lvbIsBeingTwisted);

        mIntegrationVariables.mV = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<8, 0>(mIntegrationVariables.mV, lvfAngularVelocity);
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

    // DWARF Wheel.cpp:677. ARTIST expands it at every call (VehiclePhysics::UpdateWheels 0x8261F4AC).
    __forceinline void Wheel::UpdateRotation(VecFloat lfTimeStep)
    {
        VecFloat lfNumRotations;
        VecFloat lfRotation;

        lfRotation = GetRotation();
        lfRotation += GetAngularVelocity() * lfTimeStep;

        lfNumRotations = rw::math::vpu::Floor(lfRotation * KF_2_PI_RECIP);                    // :687
        lfRotation -= lfNumRotations * KF_2_PI;

        lfRotation = rw::math::vpu::Select(rw::math::vpu::CompGreaterEqual(lfRotation, KF_PI), lfRotation - KF_2_PI, lfRotation);
        lfRotation = rw::math::vpu::Select(rw::math::vpu::CompLessThan(lfRotation, -KF_PI), lfRotation + KF_2_PI, lfRotation);

        SetRotation(lfRotation);
    }

    // DWARF Wheel.cpp:942. ARTIST expands it at every call (VehiclePhysics::UpdateWheels 0x8261EA58).
    void Wheel::IntegrateForcesIntoVelocity(const VecFloat lfTimeStep)
    {
        AddAngularVelocity(GetTorque() * lfTimeStep * GetInverseInertia());
        SetTorque(rw::math::vpu::GetVecFloat_Zero());
    }

    // DWARF Wheel.cpp:1006 (PS3 0x6BAE5C); no ARTIST copy, expanded four times in SimpleVehiclePhysics::SetCrashing 0x825D9938..0x825D9A4C.
    void Wheel::SetVelocity(VecFloat lfInitialSpeedInMps)
    {
        SetTorque(rw::math::vpu::GetVecFloat_Zero());
        SetAngularVelocity(lfInitialSpeedInMps / GetRadius());
        SetBrokenAdhesiveLimit(false);
    }

    // DWARF Wheel.cpp:605. ARTIST expands it at every call (VehiclePhysics::UpdateWheelInertia 0x825F6648). The assert is unreachable
    // there; its text is the PS3 build's (Wheel.cpp:632).
    void Wheel::SetInertiaType(EWheelInertiaType leInertiaType)
    {
        switch (leInertiaType)
        {
            case eWheelInertiaTypeDriven:
                SetInertia(KF_WHEEL_INERTIA);
                SetInverseInertia(rw::math::vpu::Reciprocal(KF_WHEEL_INERTIA));
                break;

            case eWheelInertiaTypeLocked:
                SetInertia(rw::math::vpu::GetVecFloat_Zero());
                SetInverseInertia(rw::math::vpu::GetVecFloat_Zero());
                break;

            case eWheelInertiaTypeDriven_Burnout:
                SetInertia(KVF_WHEEL_BURNOUT_INERTIA);
                SetInverseInertia(KVF_WHEEL_BURNOUT_INVERSE_INERTIA);
                break;

            default:
                CGS_FAIL("Unknown Wheel Inertia Type");
                break;
        }
    }
}
}

#undef CGS_ARTIST_WHEEL_SOURCE
#undef CGS_ARTIST_WHEEL_HEADER
