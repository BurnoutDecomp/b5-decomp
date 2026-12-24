#pragma once

// BrnPhysics::Vehicle::VehicleAttribs -- THE per-car handling attribute block.
//
// This is the canonical home. Before it existed the type was forked THREE ways:
//   * VehicleAttribs.cpp     -- a full, offset-faithful definition, private to that TU, which
//                               also re-declared rw::math::vpu::VecFloat/Vector3/Vector4,
//                               BrnPhysics::InterpedParam3 and Wheel::TireAttribs (an ODR fork
//                               of five types the tree already owns elsewhere).
//   * VehiclePhysics.h       -- a "by-name, not offset-faithful" slice of ~14 registers.
//   * Engine.h               -- a NAMESPACE-SCOPE `BrnPhysics::Vehicle::EngineAttribs`, which is
//                               a different symbol from the console's nested
//                               VehicleAttribs::EngineAttribs and is why Engine.cpp could never
//                               link (its Engine::Construct emitted a call to a symbol the
//                               console never had).
// All three are retired in favour of this file.
//
// ---------------------------------------------------------------------------------------------
// LAYOUT PROVENANCE -- and a CORRECTION to the layout that was committed in VehicleAttribs.cpp.
//
// Member ORDER is the DWARF's (references/DecFIGS/dwarfdump/GameSource/Physics/VehicleManager/
// VehiclePhysics/VehicleAttribs.h, the flattened `struct BrnPhysics::Vehicle::VehicleAttribs`):
//     mBaseAttribs mSteeringAttribs mDriftAttribs mEngineAttribs mSuspensionAttribs
//     mBodyRollAttribs mCollisionAttribs mBoostAttribs mFrontTireAttribs mRearTireAttribs
//     miRaceCarID mAttribsKey mbIsValid
//
// The previously-committed VehicleAttribs.cpp had **mEngineAttribs and mDriftAttribs
// transposed** (engine @0x100, drift @0x1A0) and five static_asserts that baked the error in.
//
// The referee is BrnPhysics::Vehicle::VehicleAttribs::SetupAttribsForDonutAI @0x825F6298, which
// writes exactly four places (asm, ARTIST):
//     addi r11, r7, 0x1B0  ; [this+0x1B0].x = flt_8205820C
//     addi r10, r7, 0x110  ; [this+0x110].x = 0.0f
//     addi r3,  r7, 0x2D0  ; PrepareFrontTireForDonutAI
//     addi r3,  r7, 0x310  ; PrepareRearTireForDonutAI
//     addi r11, r7, 0x70   ; [this+0x70].x  = flt_8205820C   (the SAME float, loaded once)
// Under the transposed layout that reads as "MinSpeedForDrift = 700, Differential = 0" -- a car
// that must reach 700 mph before it may drift and whose differential is zero (no drive at all).
// Under the DWARF layout it reads as "MinSpeedForDrift = 0, MaxTorque = 700" -- a donut AI that
// can drift at any speed with the torque cranked, matching the mass it sets at +0x70.
//
// Independent confirmation: every `lwz rX,0x720(this)` + `addi rA,rX,off` (the mpAttribs idiom)
// across ALL BrnPhysics::Vehicle::VehiclePhysics::/RaceCarPhysics:: functions yields 32 distinct
// offsets, and under the layout below every one of them lands on a DWARF field whose name matches
// what the reading function does. A sample of the ones that would NOT match under the old layout:
//     +0x060 mBrakeScaleToFactorCurve                     <- UpdateBrakesAndGetBrakingFactor
//     +0x100 mDriftAttribs.mDriftScaleToYawTorque         <- ApplyDriftYaw
//     +0x110 mvMinSpeedForDrift_...                       <- UpdateDriftState, UpdateDriftScale
//     +0x150 mvSideForcePeakDriftAngle_SideForceMagnitude <- ApplyDriftLatForce, ApplyNaturalDriftForces
//     +0x230 mvRestDisplacement_Dampening_...             <- SetupSuspension, UpdateSuspensionSprings
//     +0x250 mvMaxYawDampingOnLanding_..._TimeToDampAfterLanding <- StabiliseAfterHardLanding
//     +0x260 mvWeightTransferDecayX_...                   <- CalculateWeightTransfer
//     +0x270 mvWheelLongForceHeightOffset_WheelLatForceHeightOffset <- HandleWheelPairFriction
//     +0x280 mvCrashSpeedMPS_CarAngularImpulseScale_...   <- ApplyCrashedContactImpulse (.y)
//
// Consequence: VehiclePhysics.h's retired by-name slice had its OFFSETS right all along; it
// was VehicleAttribs.cpp that was wrong. The two sub-block sizes the old file did get right --
// `mPadAfterDrift[0xA0]` @0x230 and the 0x350/0x358/0x360 tail -- are exactly
// SuspensionAttribs+BodyRollAttribs+CollisionAttribs+BoostAttribs (0x30+0x20+0x10+0x40 == 0xA0)
// and miRaceCarID / Attribute::Key mAttribsKey / mbIsValid.
// ---------------------------------------------------------------------------------------------

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3, Vector3Plus, Vector4, VecFloat
#include "SDKs/EATech/include/rw/math/vpl/vec_operation.h"             // the SteeringAttribs accessors

namespace Attrib { namespace Gen { class physicsvehicleengineattribs; } }   // DWARF h:755's parameter type
#include "GameSource/Physics/PhysicsUtilities/InterpedParam3.h"        // BrnPhysics::InterpedParam3 (canonical home)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"   // Wheel::TireAttribs (canonical home)

#include <cstddef>

// Forward decl: the generated AttribSys handling wrapper (full type in
// GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h). The un-homed
// `PhysicsVehicleHandling` stand-in that used to carry SetupAttribs' parameter is RETIRED
// (2026-08-09) -- the wrapper type is committed now.
namespace Attrib { namespace Gen { class physicsvehiclehandling; } }

namespace BrnPhysics
{
// InterpedParam3 used to be declared privately HERE. It is retired in favour of its DecFIGS home,
// GameSource/Physics/PhysicsUtilities/InterpedParam3.h, which is also where its two console leaves
// (Construct @0x8259CD30 / Prepare @0x8259CDC0) are now bodied. The private slice also had the
// member as a `Vector4`; the DWARF says `Vector3` -- the asm writes three lanes and never lane 3.

namespace Vehicle
{
    struct VehicleAttribs
    {
        // ---- +0x000 (0xE0) -------------------------------------------------------------------
        struct VehicleBaseAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetMass() const { return mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.X(); }
            VecFloat GetTimeForFullBrakeRecip() const { return mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.Y(); }
            void SetTimeForFullBrakeRecip(VecFloat lValue) { mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.SetY(lValue); }
            VecFloat GetMaxSpeed() const { return mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.Z(); }
            void SetMaxSpeed(VecFloat lValue) { mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.SetZ(lValue); }
            VecFloat GetDownForce() const { return mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.W(); }
            void SetDownForce(VecFloat lValue) { mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.SetW(lValue); }
            VecFloat GetDownForceZOffset() const { return mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.X(); }
            void SetDownForceZOffset(VecFloat lValue) { mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.SetX(lValue); }
            VecFloat GetMagicBrakeFactorTurning() const { return mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.Y(); }
            void SetMagicBrakeFactorTurning(VecFloat lValue) { mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.SetY(lValue); }
            VecFloat GetMagicBrakeFactorStraightLine() const { return mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.Z(); }
            void SetMagicBrakeFactorStraightLine(VecFloat lValue) { mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.SetZ(lValue); }
            VecFloat GetBrakeScaleToLockWheels() const { return mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.W(); }
            void SetBrakeScaleToLockWheels(VecFloat lValue) { mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels.SetW(lValue); }
            VecFloat GetTractionLineLength() const { return mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.X(); }
            void SetTractionLineLength(VecFloat lValue) { mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.SetX(lValue); }
            VecFloat GetLowSpeedDrivingMPH() const { return mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.Y(); }
            void SetLowSpeedDrivingMPH(VecFloat lValue) { mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.SetY(lValue); }
            VecFloat GetLowSpeedTyreFrictionTractionControl() const { return mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.Z(); }
            void SetLowSpeedTyreFrictionTractionControl(VecFloat lValue) { mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.SetZ(lValue); }
            VecFloat GetLowSpeedThrottleTractionControl() const { return mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.W(); }
            void SetLowSpeedThrottleTractionControl(VecFloat lValue) { mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl.SetW(lValue); }
            VecFloat GetLinearDrag() const { return mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.X(); }
            void SetLinearDrag(VecFloat lValue) { mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.SetX(lValue); }
            VecFloat GetAngularDrag() const { return mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.Y(); }
            void SetAngularDrag(VecFloat lValue) { mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.SetY(lValue); }
            VecFloat GetHighSpeedAngularDamping() const { return mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.Z(); }
            void SetHighSpeedAngularDamping(VecFloat lValue) { mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.SetZ(lValue); }
            VecFloat GetFrontWheelMass() const { return mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.W(); }
            void SetFrontWheelMass(VecFloat lValue) { mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass.SetW(lValue); }
            VecFloat GetRearWheelMass() const { return mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.X(); }
            void SetRearWheelMass(VecFloat lValue) { mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.SetX(lValue); }
            VecFloat GetPowerToFront() const { return mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.Y(); }
            void SetPowerToFront(VecFloat lValue) { mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.SetY(lValue); }
            VecFloat GetPowerToRear() const { return mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.Z(); }
            void SetPowerToRear(VecFloat lValue) { mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.SetZ(lValue); }
            // DWARF :126 / :130 / :134 / :138, read by DeformableObject::CalculateDriveTimeLimits 0x82609EF8..0x82609F24.
            VecFloat GetDriveTimeDeformLimitX() const { return mDrivetimeDeformLimits.X(); }
            VecFloat GetDriveTimeDeformLimitNegY() const { return mDrivetimeDeformLimits.Y(); }
            VecFloat GetDriveTimeDeformLimitPosZ() const { return mDrivetimeDeformLimits.Z(); }
            VecFloat GetDriveTimeDeformLimitNegZ() const { return mDrivetimeDeformLimits.W(); }
            VecFloat GetDownForceLiftCo() const { return mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.W(); }
            void SetDownForceLiftCo(VecFloat lValue) { mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo.SetW(lValue); }
            void SetPitchDampingOnTakeOff(VecFloat lValue) { mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.SetX(lValue); }
            void SetYawDampingOnTakeOff(VecFloat lValue) { mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.SetY(lValue); }
            void SetRollDampingOnTakeOff(VecFloat lValue) { mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.SetZ(lValue); }
            void SetRollLimitOnTakeOff(VecFloat lValue) { mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.SetW(lValue); }
            VecFloat GetFrontSurfaceGripFactor() const { return mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.X(); }
            void SetFrontSurfaceGripFactor(VecFloat lValue) { mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.SetX(lValue); }
            VecFloat GetRearSurfaceGripFactor() const { return mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.Y(); }
            void SetRearSurfaceGripFactor(VecFloat lValue) { mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.SetY(lValue); }
            void SetSurfaceRoughnessFactor(VecFloat lValue) { mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.SetZ(lValue); }
            VecFloat GetSurfaceLinearDragFactor() const { return mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.W(); }
            void SetSurfaceLinearDragFactor(VecFloat lValue) { mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.SetW(lValue); }

            Vector3        mFrontRightWheelPos;                                              // +0x00
            Vector3        mRearRightWheelPos;                                               // +0x10
            Vector3        mCOMOffset;                                                       // +0x20
            Vector3Plus    mCrashExtraVelocityFactors;                                       // +0x30
            Vector4        mDrivetimeDeformLimits;                                           // +0x40
            s32            miRaceCarID;                                                      // +0x50
            u8             mPad0054[12];                                                     // +0x54 (align the curve to 16)
            InterpedParam3 mBrakeScaleToFactorCurve;                                         // +0x60
            Vector4        mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce;                  // +0x70
            Vector4        mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels; // +0x80
            Vector4        mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl; // +0x90
            Vector4        mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass;   // +0xA0
            Vector4        mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo;          // +0xB0
            Vector4        mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff; // +0xC0
            Vector4        mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor; // +0xD0

            // DecFIGS VehicleAttribs.h:258 gives the original by-value coefficient accessor.
            VecFloat GetSurfaceRoughnessFactor() const
            { return mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor.Z(); }

            void SetMass(VecFloat lValue) { mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.SetX(lValue); }

            // DecFIGS VehicleAttribs.h:234/238/242/246 declares these as VecFloat returns,
            // not float returns. Breaker UpdateInAirBehaviour @0x825D0C88-0x825D0C98 and
            // @0x825D0F5C-0x825D106C/@0x825D113C-0x825D1158 loads the packed +0xC0 row and
            // splats lanes 0/1/2/3 respectively, which is the SDK VecFloat accessor lowering.
            VecFloat GetPitchDampingOnTakeOff() const
            {
                const f32 lfValue = mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.mV.x;
                { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfValue, lfValue, lfValue, lfValue }; const VecFloat lResult(lResultIntrinsic); return lResult; }
            }

            VecFloat GetYawDampingOnTakeOff() const
            {
                const f32 lfValue = mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.mV.y;
                { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfValue, lfValue, lfValue, lfValue }; const VecFloat lResult(lResultIntrinsic); return lResult; }
            }

            VecFloat GetRollDampingOnTakeOff() const
            {
                const f32 lfValue = mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.mV.z;
                { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfValue, lfValue, lfValue, lfValue }; const VecFloat lResult(lResultIntrinsic); return lResult; }
            }

            VecFloat GetRollLimitOnTakeOff() const
            {
                const f32 lfValue = mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff.mV.w;
                { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfValue, lfValue, lfValue, lfValue }; const VecFloat lResult(lResultIntrinsic); return lResult; }
            }
        };

        // ---- +0x0E0 (0x20) -------------------------------------------------------------------
        struct SteeringAttribs
        {
            // DWARF VehicleAttribs.h: these two rows are plain VectorIntrinsics (every other row is a Vector4), and the accessors read and
            // write them through rw::math::vpl (VecSplat_Word<lane>, VecRotateLeftWithMaskedInsertionImm<mask, 0>).
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetReactionPerSec() const { return VecFloat(rw::math::vpl::VecSplat_Word<0>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle)); }
            void SetReactionPerSec(VecFloat lValue) { mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<8, 0>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle, lValue.mV); }
            VecFloat GetSpeedForMinAngle() const { return VecFloat(rw::math::vpl::VecSplat_Word<1>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle)); }
            void SetSpeedForMinAngle(VecFloat lValue) { mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<4, 0>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle, lValue.mV); }
            VecFloat GetSpeedForMinAngleRecip() const { return VecFloat(rw::math::vpl::VecSplat_Word<2>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle)); }
            void SetSpeedForMinAngleRecip(VecFloat lValue) { mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<2, 0>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle, lValue.mV); }
            VecFloat GetMinAngle() const { return VecFloat(rw::math::vpl::VecSplat_Word<3>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle)); }
            void SetMinAngle(VecFloat lValue) { mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<1, 0>(mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle, lValue.mV); }
            VecFloat GetMaxAngle() const { return VecFloat(rw::math::vpl::VecSplat_Word<0>(mvMaxAngle_StraightReactionBias)); }
            void SetMaxAngle(VecFloat lValue) { mvMaxAngle_StraightReactionBias = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<8, 0>(mvMaxAngle_StraightReactionBias, lValue.mV); }
            VecFloat GetStraightReactionBias() const { return VecFloat(rw::math::vpl::VecSplat_Word<1>(mvMaxAngle_StraightReactionBias)); }
            void SetStraightReactionBias(VecFloat lValue) { mvMaxAngle_StraightReactionBias = rw::math::vpl::VecRotateLeftWithMaskedInsertionImm<4, 0>(mvMaxAngle_StraightReactionBias, lValue.mV); }

            rw::math::vpu::VectorIntrinsic mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle;   // +0x00
            rw::math::vpu::VectorIntrinsic mvMaxAngle_StraightReactionBias;                                    // +0x10
        };

        // ---- +0x100 (0x90) -------------------------------------------------------------------
        struct DriftAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetMinSpeedForDrift() const { return mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.X(); }
            VecFloat GetSteeringDriftScaleFactor() const { return mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.Y(); }
            void SetSteeringDriftScaleFactor(VecFloat lValue) { mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.SetY(lValue); }
            VecFloat GetCounterSteeringDriftScaleFactor() const { return mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.Z(); }
            void SetCounterSteeringDriftScaleFactor(VecFloat lValue) { mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.SetZ(lValue); }
            VecFloat GetBaseCounterSteeringDriftScaleFactor() const { return mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.W(); }
            void SetBaseCounterSteeringDriftScaleFactor(VecFloat lValue) { mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.SetW(lValue); }
            VecFloat GetBrakingDriftScaleFactor() const { return mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.X(); }
            void SetBrakingDriftScaleFactor(VecFloat lValue) { mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.SetX(lValue); }
            VecFloat GetGasDriftScaleFactor() const { return mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.Y(); }
            void SetGasDriftScaleFactor(VecFloat lValue) { mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.SetY(lValue); }
            VecFloat GetTimeToCapScale() const { return mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.Z(); }
            void SetTimeToCapScale(VecFloat lValue) { mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.SetZ(lValue); }
            VecFloat GetCappedScale() const { return mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.W(); }
            void SetCappedScale(VecFloat lValue) { mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale.SetW(lValue); }
            VecFloat GetDriftTorqueFallOff() const { return mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.X(); }
            void SetDriftTorqueFallOff(VecFloat lValue) { mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.SetX(lValue); }
            VecFloat GetGripFromSteering() const { return mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.Y(); }
            void SetGripFromSteering(VecFloat lValue) { mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.SetY(lValue); }
            VecFloat GetGripFromBrake() const { return mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.Z(); }
            void SetGripFromBrake(VecFloat lValue) { mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.SetZ(lValue); }
            VecFloat GetTimeForNaturalDrift() const { return mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.W(); }
            void SetTimeForNaturalDrift(VecFloat lValue) { mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift.SetW(lValue); }
            VecFloat GetNeutralTimeToReduceDrift() const { return mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.X(); }
            void SetNeutralTimeToReduceDrift(VecFloat lValue) { mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.SetX(lValue); }
            VecFloat GetSideForceDriftScaleCutOff() const { return mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.Y(); }
            void SetSideForceDriftScaleCutOff(VecFloat lValue) { mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.SetY(lValue); }
            VecFloat GetSideForceDriftAngleCutOff() const { return mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.Z(); }
            void SetSideForceDriftAngleCutOff(VecFloat lValue) { mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.SetZ(lValue); }
            VecFloat GetSideForceDriftSpeedCutOff() const { return mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.W(); }
            void SetSideForceDriftSpeedCutOff(VecFloat lValue) { mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff.SetW(lValue); }
            VecFloat GetSideForcePeakDriftAngle() const { return mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.X(); }
            void SetSideForcePeakDriftAngle(VecFloat lValue) { mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.SetX(lValue); }
            VecFloat GetSideForceMagnitude() const { return mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.Y(); }
            void SetSideForceMagnitude(VecFloat lValue) { mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.SetY(lValue); }
            VecFloat GetNaturalDriftDecay() const { return mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.Z(); }
            void SetNaturalDriftDecay(VecFloat lValue) { mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.SetZ(lValue); }
            VecFloat GetNaturalDriftDecayPower() const { return mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.W(); }
            void SetNaturalDriftDecayPower(VecFloat lValue) { mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower.SetW(lValue); }
            VecFloat GetNaturalYawTorque() const { return mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.X(); }
            void SetNaturalYawTorque(VecFloat lValue) { mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.SetX(lValue); }
            VecFloat GetNaturalYawTorqueCutOffAngle() const { return mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.Y(); }
            void SetNaturalYawTorqueCutOffAngle(VecFloat lValue) { mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.SetY(lValue); }
            VecFloat GetTorqueKickFromGasLetOff() const { return mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.Z(); }
            void SetTorqueKickFromGasLetOff(VecFloat lValue) { mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.SetZ(lValue); }
            VecFloat GetDriftSidewaysDamping() const { return mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.W(); }
            void SetDriftSidewaysDamping(VecFloat lValue) { mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping.SetW(lValue); }
            VecFloat GetDriftAngularDamping() const { return mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.X(); }
            void SetDriftAngularDamping(VecFloat lValue) { mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.SetX(lValue); }
            VecFloat GetMaxDriftAngle() const { return mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.Y(); }
            void SetMaxDriftAngle(VecFloat lValue) { mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.SetY(lValue); }
            VecFloat GetCounterSteerTorqueScaleFactor() const { return mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.Z(); }
            void SetCounterSteerTorqueScaleFactor(VecFloat lValue) { mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.SetZ(lValue); }
            VecFloat GetDriftPushTime() const { return mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.W(); }
            void SetDriftPushTime(VecFloat lValue) { mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime.SetW(lValue); }
            VecFloat GetDriftPushScaleLimit() const { return mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.X(); }
            void SetDriftPushScaleLimit(VecFloat lValue) { mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.SetX(lValue); }
            VecFloat GetDriftPushBaseFactor() const { return mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.Y(); }
            void SetDriftPushBaseFactor(VecFloat lValue) { mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.SetY(lValue); }
            VecFloat GetMaxPowerSlideFactor() const { return mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.Z(); }
            void SetMaxPowerSlideFactor(VecFloat lValue) { mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor.SetZ(lValue); }

            InterpedParam3 mDriftScaleToYawTorque;                                                                                  // +0x00
            Vector4 mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor; // +0x10
            Vector4 mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale;                                        // +0x20
            Vector4 mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift;                                         // +0x30
            Vector4 mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff;        // +0x40
            Vector4 mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower;                           // +0x50
            Vector4 mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping;                     // +0x60
            Vector4 mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime;                                 // +0x70
            Vector4 mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor;                                                   // +0x80

            void SetMinSpeedForDrift(VecFloat lValue)
            {
                mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor.SetX(lValue);
            }
        };

        // ---- +0x190 (0xA0) -------------------------------------------------------------------
        struct EngineAttribs
        {
            enum
            {
                KI_MAX_NUM_GEARS = 6   // DWARF: `extern const RwInt32 knMaxNumGears = 6`
            };

            // @0x825B7B90 (267 instrs) -- build the default engine attributes. Bodied in
            // VehicleAttribs.cpp. This is the symbol Engine::Construct @0x825F3EE8 calls; the
            // console spells it NESTED (VehicleAttribs::EngineAttribs::Construct), which is why
            // Engine.h's old namespace-scope declaration could never resolve.
            void Construct();

            // @0x825CF278 -- stream the engine tuning out of a loaded `physicsvehicleengineattribs`
            // (DWARF h:755, by reference) into the packed lanes. Bodied in VehicleAttribs.cpp.
            void InitializeFromAttribs(const Attrib::Gen::physicsvehicleengineattribs& lEngineAttribs);

            void SetDifferential(VecFloat lValue)             { mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.SetX(lValue); }
            void SetTransmissionEfficiency(VecFloat lValue)   { mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.SetY(lValue); }
            void SetEngineResistance(VecFloat lValue)         { mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.SetZ(lValue); }
            void SetGearDownRPM(VecFloat lValue)              { mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.SetW(lValue); }
            void SetMaxTorque(VecFloat lValue)                { mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.SetX(lValue); }
            void SetTorqueFallOffRPM(VecFloat lValue)         { mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.SetY(lValue); }
            void SetMaxRPM(VecFloat lValue)                   { mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.SetZ(lValue); }
            void SetLSDMSpeedToAllowGearChanges(VecFloat lValue) { mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.SetW(lValue); }
            void SetFlyWheelInertia(VecFloat lValue)          { mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.SetX(lValue); }
            void SetFlyWheelFriction(VecFloat lValue)         { mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.SetY(lValue); }
            void SetGearChangeTime(VecFloat lValue)           { mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.SetZ(lValue); }
            void SetGearRatio(s32 liGear, VecFloat lValue)    { mavGearRatios_TorqueScales_GearUpRPMs[liGear].SetX(lValue); }
            void SetTorqueScale(s32 liGear, VecFloat lValue)  { mavGearRatios_TorqueScales_GearUpRPMs[liGear].SetY(lValue); }
            void SetGearUpRPM(s32 liGear, VecFloat lValue)    { mavGearRatios_TorqueScales_GearUpRPMs[liGear].SetZ(lValue); }

            // DecFIGS VehicleAttribs.h:778..:830 declares every getter as a by-value VecFloat
            // (ARTIST's Engine::ComputeGear / Reset read each lane with lvx128 + vspltw, the
            // VecFloat accessor lowering). Lane bindings from the X360 asm splat indices.
            VecFloat GetDifferential() const                { return mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.X(); }   // h:778, +0x10.x
            VecFloat GetTransmissionEfficiency() const      { return mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.Y(); }   // h:782, +0x10.y
            VecFloat GetEngineResistance() const            { return mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.Z(); }   // h:786, +0x10.z
            VecFloat GetGearDownRPM() const                 { return mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM.W(); }   // h:790, +0x10.w
            VecFloat GetMaxTorque() const                   { return mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.X(); }      // h:794, +0x20.x
            VecFloat GetTorqueFallOffRPM() const            { return mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.Y(); }      // h:798, +0x20.y
            VecFloat GetMaxRPM() const                      { return mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.Z(); }      // h:802, +0x20.z
            VecFloat GetLSDMSpeedToAllowGearChanges() const { return mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges.W(); }      // h:806, +0x20.w
            VecFloat GetFlyWheelInertia() const             { return mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.X(); }                    // h:810, +0x30.x
            VecFloat GetFlyWheelFriction() const            { return mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.Y(); }                    // h:814, +0x30.y
            VecFloat GetGearChangeTime() const              { return mvFlyWheelInertia_FlyWheelFriction_GearChangeTime.Z(); }                    // h:818, +0x30.z
            VecFloat GetGearRatio(s32 liGear) const         { return mavGearRatios_TorqueScales_GearUpRPMs[liGear].X(); }                        // h:822, gear[g].x
            VecFloat GetTorqueScale(s32 liGear) const       { return mavGearRatios_TorqueScales_GearUpRPMs[liGear].Y(); }                        // h:826, gear[g].y
            VecFloat GetGearUpRPM(s32 liGear) const         { return mavGearRatios_TorqueScales_GearUpRPMs[liGear].Z(); }                        // h:830, gear[g].z

            InterpedParam3 mTorqueCurve;                                                        // +0x00
            Vector4 mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM;          // +0x10
            Vector4 mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges;             // +0x20
            Vector4 mvFlyWheelInertia_FlyWheelFriction_GearChangeTime;                           // +0x30
            Vector3 mavGearRatios_TorqueScales_GearUpRPMs[KI_MAX_NUM_GEARS];                     // +0x40 .. +0xA0
        };

        // ---- +0x230 (0x30) -------------------------------------------------------------------
        struct SuspensionAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetRestDisplacement() const { return mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.X(); }
            void SetRestDisplacement(VecFloat lValue) { mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.SetX(lValue); }
            VecFloat GetDampening() const { return mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.Y(); }
            void SetDampening(VecFloat lValue) { mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.SetY(lValue); }
            VecFloat GetUpwardMovement() const { return mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.Z(); }
            void SetUpwardMovement(VecFloat lValue) { mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.SetZ(lValue); }
            VecFloat GetDownwardMovement() const { return mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.W(); }
            void SetDownwardMovement(VecFloat lValue) { mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement.SetW(lValue); }
            VecFloat GetFrontWheelHeightOffset() const { return mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.X(); }
            void SetFrontWheelHeightOffset(VecFloat lValue) { mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.SetX(lValue); }
            VecFloat GetRearWheelHeightOffset() const { return mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.Y(); }
            void SetRearWheelHeightOffset(VecFloat lValue) { mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.SetY(lValue); }
            VecFloat GetInAirDamping() const { return mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.Z(); }
            void SetInAirDamping(VecFloat lValue) { mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.SetZ(lValue); }
            VecFloat GetMaxPitchDampingOnLanding() const { return mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.W(); }
            void SetMaxPitchDampingOnLanding(VecFloat lValue) { mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding.SetW(lValue); }
            VecFloat GetMaxYawDampingOnLanding() const { return mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.X(); }
            void SetMaxYawDampingOnLanding(VecFloat lValue) { mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.SetX(lValue); }
            VecFloat GetMaxRollDampingOnLanding() const { return mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.Y(); }
            void SetMaxRollDampingOnLanding(VecFloat lValue) { mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.SetY(lValue); }
            VecFloat GetMaxVertVelocityDampingOnLanding() const { return mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.Z(); }
            void SetMaxVertVelocityDampingOnLanding(VecFloat lValue) { mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.SetZ(lValue); }
            VecFloat GetTimeToDampAfterLanding() const { return mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.W(); }
            void SetTimeToDampAfterLanding(VecFloat lValue) { mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding.SetW(lValue); }

            Vector4 mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement;                        // +0x00
            Vector4 mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding; // +0x10
            Vector4 mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding; // +0x20
        };

        // ---- +0x260 (0x20) -------------------------------------------------------------------
        struct BodyRollAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetWeightTransferDecayX() const { return mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.X(); }
            void SetWeightTransferDecayX(VecFloat lValue) { mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.SetX(lValue); }
            VecFloat GetWeightTransferDecayZ() const { return mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.Y(); }
            void SetWeightTransferDecayZ(VecFloat lValue) { mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.SetY(lValue); }
            VecFloat GetFactorOfWeightX() const { return mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.Z(); }
            void SetFactorOfWeightX(VecFloat lValue) { mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.SetZ(lValue); }
            VecFloat GetFactorOfWeightZ() const { return mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.W(); }
            void SetFactorOfWeightZ(VecFloat lValue) { mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ.SetW(lValue); }
            VecFloat GetWheelLongForceHeightOffset() const { return mvWheelLongForceHeightOffset_WheelLatForceHeightOffset.X(); }
            void SetWheelLongForceHeightOffset(VecFloat lValue) { mvWheelLongForceHeightOffset_WheelLatForceHeightOffset.SetX(lValue); }
            VecFloat GetWheelLatForceHeightOffset() const { return mvWheelLongForceHeightOffset_WheelLatForceHeightOffset.Y(); }
            void SetWheelLatForceHeightOffset(VecFloat lValue) { mvWheelLongForceHeightOffset_WheelLatForceHeightOffset.SetY(lValue); }

            Vector4 mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ;  // +0x00
            Vector4 mvWheelLongForceHeightOffset_WheelLatForceHeightOffset;                       // +0x10
        };

        // ---- +0x280 (0x10) -------------------------------------------------------------------
        struct CollisionAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            void SetCrashSpeedMPS(VecFloat lValue) { mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.SetX(lValue); }
            VecFloat GetCarAngularImpulseScale() const { return mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.Y(); }
            void SetCarAngularImpulseScale(VecFloat lValue) { mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.SetY(lValue); }

            // DecFIGS VehicleAttribs.h:1090 gives the genuine VecFloat return. Breaker's inlined
            // Race crash test @0x825C7054..60 loads this packed Vector4 and broadcasts lane X.
            VecFloat GetCrashSpeedMPS() const
            {
                const f32 lfCrashSpeed =
                    mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare.mV.x;
                { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfCrashSpeed, lfCrashSpeed, lfCrashSpeed, lfCrashSpeed }; const VecFloat lResult(lResultIntrinsic); return lResult; }
            }

            Vector4 mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare;   // +0x00
        };

        // ---- +0x290 (0x40) -------------------------------------------------------------------
        // The DWARF's four members are 3 x Vector4 + int32_t; the trailing s32 pads the block out
        // to 0x40, which is what puts mFrontTireAttribs at the asm-literal +0x2D0.
        struct BoostAttribs
        {
            // DWARF VehicleAttribs.h lane accessors (generated from the member names: lane i of `mv<N1>_<N2>_...` is N_i).
            VecFloat GetBoostBase() const { return mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.X(); }
            void SetBoostBase(VecFloat lValue) { mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.SetX(lValue); }
            VecFloat GetMaxBoostSpeed() const { return mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.Y(); }
            void SetMaxBoostSpeed(VecFloat lValue) { mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.SetY(lValue); }
            VecFloat GetBoostLinearDrag() const { return mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.Z(); }
            void SetBoostLinearDrag(VecFloat lValue) { mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.SetZ(lValue); }
            VecFloat GetNormalBoostHeightOffset() const { return mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.W(); }
            void SetNormalBoostHeightOffset(VecFloat lValue) { mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset.SetW(lValue); }
            VecFloat GetNormalBoostAcceleration() const { return mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.X(); }
            void SetNormalBoostAcceleration(VecFloat lValue) { mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.SetX(lValue); }
            VecFloat GetBoostKickMaxStartSpeed() const { return mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.Y(); }
            void SetBoostKickMaxStartSpeed(VecFloat lValue) { mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.SetY(lValue); }
            VecFloat GetBoostKickMaxTime() const { return mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.Z(); }
            void SetBoostKickMaxTime(VecFloat lValue) { mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.SetZ(lValue); }
            VecFloat GetBoostKickMinTime() const { return mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.W(); }
            void SetBoostKickMinTime(VecFloat lValue) { mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime.SetW(lValue); }
            VecFloat GetBoostKickAcceleration() const { return mvBoostKickAcceleration_BoostKickHeightOffset.X(); }
            void SetBoostKickAcceleration(VecFloat lValue) { mvBoostKickAcceleration_BoostKickHeightOffset.SetX(lValue); }
            VecFloat GetBoostKickHeightOffset() const { return mvBoostKickAcceleration_BoostKickHeightOffset.Y(); }
            void SetBoostKickHeightOffset(VecFloat lValue) { mvBoostKickAcceleration_BoostKickHeightOffset.SetY(lValue); }

            Vector4 mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset;                    // +0x00
            Vector4 mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime;   // +0x10
            Vector4 mvBoostKickAcceleration_BoostKickHeightOffset;                                        // +0x20
            s32     miBoostRule;                                                                          // +0x30
            u8      mPad0034[12];                                                                         // +0x34
        };

        // --- functions -------------------------------------------------------------------------

        // @0x825F3FB8 (840 instrs) -- the console constructor. ABSENT from `.ida-exports` (an
        // export-set hole: Engine::Prepare @0x825F3F38 is 31 instrs and ends at 0x825F3FB4, and the
        // next indexed symbol is 0x825F4CD8); pulled from the .i64 with headless IDA and replayed
        // through a symbolic VMX128 simulator. The "declared only -- no body in the tree yet"
        // that stood here is STALE: it is BODIED in VehicleAttribs.cpp (commit 05456841), and
        // VehiclePhysics::Construct calls it twice (mAIVehicleAttribs / mPlayerVehicleAttribs).
        void Construct();

        // @0x825F4CD8 (770 instrs) -- the streamed-attribute loader: per-sub-block generated
        // wrappers (base/steering/engine/drift/collision/boost/bodyroll/suspension) streamed
        // into the packed lanes + the two tire scatters + EngineAttribs::InitializeFromAttribs.
        // BODIED in VehicleAttribs.cpp (attribs-data wave, 2026-08-09; full per-lane map
        // recovered by symbolic emulation of the raw image bytes). The handling is passed BY VALUE:
        // DWARF VehicleAttribs.h:1235 `void SetupAttribs(physicsvehiclehandling)` and PS3 6D41E0
        // `..12SetupAttribsEN6Attrib3Gen22physicsvehiclehandlingE`. The caller copy-constructs it
        // (sub_825BDB88) and the callee destroys it (ARTIST 0x825F58D0, `Instance::~Instance` on r28).
        void SetupAttribs(Attrib::Gen::physicsvehiclehandling lPhysicsHandlingAttribs);

        // @0x825F58E0 (622 instrs) -- derive the plain-AI set from a source set. BODIED in
        // VehicleAttribs.cpp (attribs-setup wave, 2026-08-09).
        void SetupAttribsForAI(VehicleAttribs* lpSource);

        // @0x825F6298 (40 instrs) -- bodied in VehicleAttribs.cpp.
        void SetupAttribsForDonutAI();

        // @0x825B2B68 (92 instrs) -- bodied in VehicleAttribs.cpp.
        VehicleAttribs& operator=(const VehicleAttribs& lrSource);

        bool IsValid() const { return mbIsValid; }

        // --- members, in DWARF order ------------------------------------------------------------
        VehicleBaseAttribs mBaseAttribs;         // +0x000
        SteeringAttribs    mSteeringAttribs;     // +0x0E0
        DriftAttribs       mDriftAttribs;        // +0x100
        EngineAttribs      mEngineAttribs;       // +0x190
        SuspensionAttribs  mSuspensionAttribs;   // +0x230
        BodyRollAttribs    mBodyRollAttribs;     // +0x260
        CollisionAttribs   mCollisionAttribs;    // +0x280
        BoostAttribs       mBoostAttribs;        // +0x290
        Wheel::TireAttribs mFrontTireAttribs;    // +0x2D0
        Wheel::TireAttribs mRearTireAttribs;     // +0x310
        s32                miRaceCarID;          // +0x350  (asm: lwz/stw, 4-byte)
        u8                 mPad0354[4];          // +0x354
        // DWARF `Attribute::Key mAttribsKey`. 8 bytes on this build -- operator= @0x825B2B68
        // copies it with a single ld/std pair. (This tree's AttribSys header typedefs
        // Attribute::Key to u32; the console record here is plainly 64-bit, so it is spelled as
        // a u64 rather than dragging in a contradictory typedef.)
        u64                mAttribsKey;          // +0x358
        bool               mbIsValid;            // +0x360  (operator= sets it to a literal 1)
    };

    // ---- THE ASSERT SET ----------------------------------------------------------------------
    // Every number below is asm-literal or DWARF-ordered.
    //
    // A `sizeof` assert is PERMUTATION-INVARIANT -- it cannot see two members swapped, which is
    // exactly the defect this file exists to correct. Tamper-tested 2026-08-03: with sizeof +
    // top-level offsetof asserts only, transposing two registers INSIDE DriftAttribs compiled
    // clean. The per-member offsetof block below is what closes that, and it is the part to keep
    // extending, not the sizeofs.
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::VehicleBaseAttribs) == 0xE0), "VehicleBaseAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::SteeringAttribs)    == 0x20), "SteeringAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::DriftAttribs)       == 0x90), "DriftAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::EngineAttribs)      == 0xA0), "EngineAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::SuspensionAttribs)  == 0x30), "SuspensionAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::BodyRollAttribs)    == 0x20), "BodyRollAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::CollisionAttribs)   == 0x10), "CollisionAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs::BoostAttribs)       == 0x40), "BoostAttribs size drift");
    CGS_STATIC_ASSERT((sizeof(Wheel::TireAttribs)                 == 0x40), "TireAttribs size drift");

    // the tire-scatter targets (attribs-data wave, 2026-08-09): the eight Prepare*Tire routines
    // stvx128 to r3 / r3+16 / r3+32 / r3+48, so the four registers must sit exactly there.
    CGS_STATIC_ASSERT((sizeof(Wheel::TireGripCurve)                    == 0x10), "TireGripCurve is one 16-byte register");
    CGS_STATIC_ASSERT((offsetof(Wheel::TireAttribs, mLongGripCurve)     == 0x00), "mLongGripCurve @+0x00 (stvx128 r3)");
    CGS_STATIC_ASSERT((offsetof(Wheel::TireAttribs, mLatGripCurve)      == 0x10), "mLatGripCurve @+0x10 (stvx128 r3+16)");
    CGS_STATIC_ASSERT((offsetof(Wheel::TireAttribs, mDriftLatGripCurve) == 0x20), "mDriftLatGripCurve @+0x20 (stvx128 r3+32)");
    CGS_STATIC_ASSERT((offsetof(Wheel::TireAttribs, maPackedVariables)  == 0x30), "maPackedVariables @+0x30 (stvx128 r3+48; DonutAI preserves its w lane)");

    // top-level placement
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBaseAttribs)       == 0x000), "mBaseAttribs @0x000");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mSteeringAttribs)   == 0x0E0), "mSteeringAttribs @0x0E0");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mDriftAttribs)      == 0x100), "mDriftAttribs @0x100 (DWARF order: drift BEFORE engine)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mEngineAttribs)     == 0x190), "mEngineAttribs @0x190 (SetupAttribsForDonutAI writes MaxTorque at 0x1B0 == +0x20)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mSuspensionAttribs) == 0x230), "mSuspensionAttribs @0x230 (SetupSuspension reads it)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBodyRollAttribs)   == 0x260), "mBodyRollAttribs @0x260 (CalculateWeightTransfer reads it)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mCollisionAttribs)  == 0x280), "mCollisionAttribs @0x280 (ApplyCrashedContactImpulse reads .y)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBoostAttribs)      == 0x290), "mBoostAttribs @0x290");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mFrontTireAttribs)  == 0x2D0), "mFrontTireAttribs @0x2D0 (SetupAttribsForDonutAI: addi r3,r7,0x2D0)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mRearTireAttribs)   == 0x310), "mRearTireAttribs @0x310 (SetupAttribsForDonutAI: addi r3,r7,0x310)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, miRaceCarID)        == 0x350), "miRaceCarID @0x350 (operator=: lwz/stw)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mAttribsKey)        == 0x358), "mAttribsKey @0x358 (operator=: ld/std)");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mbIsValid)          == 0x360), "mbIsValid @0x360 (operator=: li 1; stb)");
    CGS_STATIC_ASSERT((sizeof(VehicleAttribs)                       == 0x370), "VehicleAttribs size drift");

    // the two absolute offsets SetupAttribsForDonutAI writes, spelled through the members
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mDriftAttribs)
                  + offsetof(VehicleAttribs::DriftAttribs,
                             mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor)
                  == 0x110), "MinSpeedForDrift must land on the asm's [this+0x110]");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mEngineAttribs)
                  + offsetof(VehicleAttribs::EngineAttribs,
                             mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges)
                  == 0x1B0), "MaxTorque must land on the asm's [this+0x1B0]");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBaseAttribs)
                  + offsetof(VehicleAttribs::VehicleBaseAttribs, mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce)
                  == 0x070), "Mass must land on the asm's [this+0x70]");

    // the registers the (mounted) VehiclePhysics.cpp force pipeline reads through mpAttribs
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBaseAttribs)
                  + offsetof(VehicleAttribs::VehicleBaseAttribs, mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo)
                  == 0x0B0), "GetDownForce reads +0xB0 .w");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBaseAttribs)
                  + offsetof(VehicleAttribs::VehicleBaseAttribs, mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor)
                  == 0x0D0), "GetSurfaceGrip/Roughness/LinearDrag read +0xD0");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mSteeringAttribs)
                  + offsetof(VehicleAttribs::SteeringAttribs, mvMaxAngle_StraightReactionBias)
                  == 0x0F0), "GetMaxSteeringAngleDuringDrift reads +0xF0 .x");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mDriftAttribs)
                  + offsetof(VehicleAttribs::DriftAttribs, mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor)
                  == 0x180), "ApplyDriftLatForce reads +0x180");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mSuspensionAttribs)
                  + offsetof(VehicleAttribs::SuspensionAttribs, mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding)
                  == 0x250), "StabiliseAfterHardLanding reads +0x250");
    CGS_STATIC_ASSERT((offsetof(VehicleAttribs, mBoostAttribs)
                  + offsetof(VehicleAttribs::BoostAttribs, mvBoostKickAcceleration_BoostKickHeightOffset)
                  == 0x2B0), "ApplyBoostKickForce reads +0x2B0");

    // ---- PER-REGISTER PLACEMENT (the permutation test) ---------------------------------------
    // One assert per data member of every sub-block, so that reordering ANY two registers fails
    // the build. Offsets are the DWARF declaration order at 16 bytes per register.
    #define BP_VA_OFF(BLOCK, MEMBER) offsetof(VehicleAttribs::BLOCK, MEMBER)

    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mFrontRightWheelPos)        == 0x00), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mRearRightWheelPos)         == 0x10), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mCOMOffset)                 == 0x20), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mCrashExtraVelocityFactors) == 0x30), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mDrivetimeDeformLimits)     == 0x40), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, miRaceCarID)                == 0x50), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mBrakeScaleToFactorCurve)   == 0x60), "UpdateBrakesAndGetBrakingFactor reads base+0x60");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce) == 0x70), "Mass register at base+0x70");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvDownForceZOffset_MagicBrakeFactorTurning_MagicBrakeFactorStraightLine_BrakeScaleToLockWheels) == 0x80), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvTractionLineLength_LowSpeedDrivingMPH_LowSpeedTyreFrictionTractionControl_LowSpeedThrottleTractionControl) == 0x90), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvLinearDrag_AngularDrag_HighSpeedAngularDamping_FrontWheelMass) == 0xA0), "VehicleBaseAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvRearWheelMass_PowerToFront_PowerToRear_DownForceLiftCo) == 0xB0), "GetDownForce reads base+0xB0 .w");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvPitchDampingOnTakeOff_YawDampingOnTakeOff_RollDampingOnTakeOff_RollLimitOnTakeOff) == 0xC0), "UpdateInAirBehaviour reads base+0xC0");
    CGS_STATIC_ASSERT((BP_VA_OFF(VehicleBaseAttribs, mvFrontSurfaceGripFactor_RearSurfaceGripFactor_SurfaceRoughnessFactor_SurfaceLinearDragFactor) == 0xD0), "GetSurface* read base+0xD0");

    CGS_STATIC_ASSERT((BP_VA_OFF(SteeringAttribs, mvReactionPerSec_SpeedForMinAngle_SpeedForMinAngleRecip_MinAngle) == 0x00), "SteeringAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(SteeringAttribs, mvMaxAngle_StraightReactionBias) == 0x10), "GetMaxSteeringAngleDuringDrift reads steering+0x10");

    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mDriftScaleToYawTorque) == 0x00), "ApplyDriftYaw reads drift+0x00");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvMinSpeedForDrift_SteeringDriftScaleFactor_CounterSteeringDriftScaleFactor_BaseCounterSteeringDriftScaleFactor) == 0x10), "UpdateDriftState reads drift+0x10 .x");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvBrakingDriftScaleFactor_GasDriftScaleFactor_TimeToCapScale_CappedScale) == 0x20), "DriftAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvDriftTorqueFallOff_GripFromSteering_GripFromBrake_TimeForNaturalDrift) == 0x30), "DriftAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvNeutralTimeToReduceDrift_SideForceDriftScaleCutOff_SideForceDriftAngleCutOff_SideForceDriftSpeedCutOff) == 0x40), "DriftAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvSideForcePeakDriftAngle_SideForceMagnitude_NaturalDriftDecay_NaturalDriftDecayPower) == 0x50), "ApplyDriftLatForce reads drift+0x50");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvNaturalYawTorque_NaturalYawTorqueCutOffAngle_TorqueKickFromGasLetOff_DriftSidewaysDamping) == 0x60), "ApplyNaturalDriftForces reads drift+0x60");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvDriftAngularDamping_MaxDriftAngle_CounterSteerTorqueScaleFactor_DriftPushTime) == 0x70), "DriftAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(DriftAttribs, mvDriftPushScaleLimit_DriftPushBaseFactor_MaxPowerSlideFactor) == 0x80), "DriftAttribs order drift");

    CGS_STATIC_ASSERT((BP_VA_OFF(EngineAttribs, mTorqueCurve) == 0x00), "EngineAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(EngineAttribs, mvDifferential_TransmissionEfficiency_EngineResistance_GearDownRPM) == 0x10), "Engine::ComputeGear reads engine+0x10 .x");
    CGS_STATIC_ASSERT((BP_VA_OFF(EngineAttribs, mvMaxTorque_TorqueFallOffRPM_MaxRPM_LSDMSpeedToAllowGearChanges) == 0x20), "SetupAttribsForDonutAI writes engine+0x20 .x");
    CGS_STATIC_ASSERT((BP_VA_OFF(EngineAttribs, mvFlyWheelInertia_FlyWheelFriction_GearChangeTime) == 0x30), "EngineAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(EngineAttribs, mavGearRatios_TorqueScales_GearUpRPMs) == 0x40), "EngineAttribs order drift");

    CGS_STATIC_ASSERT((BP_VA_OFF(SuspensionAttribs, mvRestDisplacement_Dampening_UpwardMovement_DownwardMovement) == 0x00), "SetupSuspension reads suspension+0x00");
    CGS_STATIC_ASSERT((BP_VA_OFF(SuspensionAttribs, mvFrontWheelHeightOffset_RearWheelHeightOffset_InAirDamping_MaxPitchDampingOnLanding) == 0x10), "SuspensionAttribs order drift");
    CGS_STATIC_ASSERT((BP_VA_OFF(SuspensionAttribs, mvMaxYawDampingOnLanding_MaxRollDampingOnLanding_MaxVertVelocityDampingOnLanding_TimeToDampAfterLanding) == 0x20), "StabiliseAfterHardLanding reads suspension+0x20");

    CGS_STATIC_ASSERT((BP_VA_OFF(BodyRollAttribs, mvWeightTransferDecayX_WeightTransferDecayZ_FactorOfWeightX_FactorOfWeightZ) == 0x00), "CalculateWeightTransfer reads bodyroll+0x00");
    CGS_STATIC_ASSERT((BP_VA_OFF(BodyRollAttribs, mvWheelLongForceHeightOffset_WheelLatForceHeightOffset) == 0x10), "HandleWheelPairFriction reads bodyroll+0x10");

    CGS_STATIC_ASSERT((BP_VA_OFF(CollisionAttribs, mvCrashSpeedMPS_CarAngularImpulseScale_Spare_Spare) == 0x00), "ApplyCrashedContactImpulse reads collision+0x00 .y");

    CGS_STATIC_ASSERT((BP_VA_OFF(BoostAttribs, mvBoostBase_MaxBoostSpeed_BoostLinearDrag_NormalBoostHeightOffset) == 0x00), "UpdateBoost reads boost+0x00");
    CGS_STATIC_ASSERT((BP_VA_OFF(BoostAttribs, mvNormalBoostAcceleration_BoostKickMaxStartSpeed_BoostKickMaxTime_BoostKickMinTime) == 0x10), "ApplyNormalBoostForce reads boost+0x10");
    CGS_STATIC_ASSERT((BP_VA_OFF(BoostAttribs, mvBoostKickAcceleration_BoostKickHeightOffset) == 0x20), "ApplyBoostKickForce reads boost+0x20");
    CGS_STATIC_ASSERT((BP_VA_OFF(BoostAttribs, miBoostRule) == 0x30), "BoostAttribs order drift");

    #undef BP_VA_OFF
}
}
