#pragma once

// BrnPhysics::Vehicle::Wheel -- reconstruction.
//
// ORIGINALLY this header reconstructed ONLY the nested RoadContact struct (which WheelLite /
// RaceCarState embed by value). The "C04_wheels_tire_gripcurve" group GROWS it into the full
// Wheel layout: the five 16-byte SIMD variable blobs, the position/velocity/direction vectors,
// the tire-attribs pointer + the four trailing flag bytes, AND the two nested tuning types
// TireGripCurve / TireAttribs. The member NAMES + ORDER are authoritative from
// references/DecFIGS/dwarfdump/GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h; the
// absolute per-wheel stride is 0xE0 (offsets ASM-confirmed against the bodied funcs of this group).
//
// RoadContact occupies the leading 0x30 bytes of the wheel. The collision tag keeps
// its group and material halfwords at +0x24 and +0x26.
//
// ROAD-NOISE DESTINATION (Breaker UpdateRoadNoise @0x825F6AE0..0x825F6B84): the update loads
// mRoadContact.mNormal at wheel+0x10 and mRoadContact.mPosition at wheel+0x00, computes
// position + normal * noise, and stores the complete vector back to wheel+0x00. DecFIGS names the
// corresponding header inline `SetRoadContactPosition(Vector3)` (Wheel.h:351). Road noise is thus
// a stochastic displacement of the contact point, not a separate accumulator or a force-register
// lane. The full Wheel layout remains the DWARF/asm-confirmed 0xE0 bytes.
#include "BrnCommonTypes.h"   // Vector3, Vector3Plus, Vector4, VecFloat
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"   // ARTIST: its constants precede this header's in every unity
#include "SharedClasses/World/BrnCollisionTag.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"               // CGS_ASSERT_STREAM_AT (GetPosition)
#include "GameShared/GameClasses/Development/CgsStrStream.h"     // operator<<(Vector3) in GetPosition's message

// This header's path as ARTIST's copies of GetPosition assert it (string 0x8208FE68, Wheel.h:412).
#ifndef CGS_ARTIST_WHEEL_H_FILE
#define CGS_ARTIST_WHEEL_H_FILE "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
#endif
#include "types.hpp"          // f32, s8, u8, u16
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"   // NewtonRaphsonReciprocal (GetCurveCoefficient4)
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"

// Forward decl: the generated AttribSys base-attribs wrapper (full type in
// GameSource/AttribSys/Generated/classes/physicsvehiclebaseattribs.h).
namespace Attrib { namespace Gen { class physicsvehiclebaseattribs; } }

namespace BrnPhysics
{
namespace Vehicle
{
    // DWARF Wheel.h:39..:41. ARTIST 0x82C5AF90 splats the literal 0.44704f (0x8200D4DC) into 0x82FB8AB0, the speed scale
    // Wheel::Reset reads.
    const f32 krMPS2MPH = (60.0f * 60.0f) / 1609.344f;
    const f32 krMPH2MPS = 1.0f / krMPS2MPH;
    const VecFloat kvrMPH2MPS(1.0f / krMPS2MPH);

    // the `PhysicsVehicleBaseAttribs` MINIMAL OWNING SLICE
    // that stood here is RETIRED, exactly per its own contract ("MUST be reconciled when the
    // real physicsvehiclebaseattribs type lands") -- the real generated wrapper is committed at
    // GameSource/AttribSys/Generated/classes/physicsvehiclebaseattribs.h. The tire scatters take
    // it by const-ref (fwd-declared; the X360 reads the record via the wrapper's data pointer,
    // `lwz +4`). 2026-08-09 (attribs-data wave): the scatters are REAL -- the permute table
    // 0x8327F140 is homed (static-init writer bank @0x82C74000) and all eight bodies are
    // image-emulated; see the Wheel.cpp banner.
    // Forward decl only -- the full generated header is pulled by the TUs that construct one.

    // Wheel: full layout. The RoadContact (and its accessor) are the pre-existing committed slice;
    // the rest is ADDITIVE GROW (C04 group), pinned BY NAME + SEQUENCE per the DWARF (stride 0xE0).
    struct Wheel
    {
        // DWARF Wheel.h:56 -- the inertia mode SetInertiaType selects (driven / locked while braked /
        // burnout). Reproduced for the shared vocabulary.
        enum EWheelInertiaType
        {
            eWheelInertiaTypeDriven         = 0,
            eWheelInertiaTypeLocked         = 1,
            eWheelInertiaTypeDriven_Burnout = 2,
        };

        // One wheel/road line-test contact result (position, surface normal, distance,
        // collision tag, on/near-ground flags). Embedded by value in WheelLite. PRE-EXISTING --
        // do not reorder/retype.
        struct RoadContact
        {
            Vector3      mPosition;
            Vector3      mNormal;
            f32          mfLineDistanceToRoad;
            BrnWorld::CollisionTag mCollisionTag;
            bool         mbIsOnGround;
            bool         mbWasOnGroundLastUpdate;
            bool         mbIsCloseToGround;
            bool         mbLineTestIsValid;

            // DWARF Wheel.h:83: header-inline (no out-of-line copy in the PS3 image; the DWARF function entry has
            // no locals and no calls). ARTIST DebugComponent::Update 0x825B8F08..0x825B8FFC copies the 0x30 bytes
            // member by member: two vectors, the distance float, the 4-byte collision tag, four bytes.
            void operator=(const RoadContact& lRhs)
            {
                mPosition               = lRhs.mPosition;
                mNormal                 = lRhs.mNormal;
                mfLineDistanceToRoad    = lRhs.mfLineDistanceToRoad;
                mCollisionTag           = lRhs.mCollisionTag;
                mbIsOnGround            = lRhs.mbIsOnGround;
                mbWasOnGroundLastUpdate = lRhs.mbWasOnGroundLastUpdate;
                mbIsCloseToGround       = lRhs.mbIsCloseToGround;
                mbLineTestIsValid       = lRhs.mbLineTestIsValid;
            }
        };

        // ----- ADDITIVE GROW (C04 group): the tire grip-curve model (DWARF Wheel.h:87 / :152) -----

        // One Pacejka-like slip->coefficient curve. The four lanes of maGripVariables are
        // {peakSlipRatio (g0), floorSlipRatio (g1), peakCoefficient (g2), fallCoefficient (g3)}
        // (confirmed by the Get{Peak,Floor}SlipRatio / Get{Peak,Fall}Coefficient accessors).
        struct TireGripCurve
        {
            // @0x825B82B0: the slip->coefficient evaluator. Split slip S into |S| and sign(S),
            // evaluate a sign-symmetric rise-then-fall piecewise curve delimited by peakSlipRatio/
            // floorSlipRatio (ramp toward peakCoefficient, fall toward fallCoefficient, plateau
            // beyond), and re-apply sign(S). Bodied in Wheel.cpp.
            VecFloat GetCoefficient(VecFloat lvfSlip) const;

            // DWARF Wheel.h:104 / :108 / :112 / :116 declare these header-inline (no .cpp entry). Each reads one
            // lane of maGripVariables by index: ARTIST GripCurveDebugWindow::Update 0x825B9448..0x825B9460 builds
            // the lane splats with lvsl(4 * index) / vspltw / vperm for index 3 / 2 / 1 / 0, the
            // VecFloat(VecFloatRefIndex) form.
            VecFloat GetPeakSlipRatio() const   { return maGripVariables[0]; }
            VecFloat GetFloorSlipRatio() const  { return maGripVariables[1]; }
            VecFloat GetPeakCoefficient() const { return maGripVariables[2]; }
            VecFloat GetFallCoefficient() const { return maGripVariables[3]; }
            void     Construct();
            // DWARF Wheel.cpp:322; bodied in Wheel.cpp (inlined into the eight Prepare*Tire*).
            void     Prepare(f32 lfPeakSlipRatio, f32 lfFloorSlipRatio,
                             f32 lfPeakCoefficient, f32 lfFallCoefficient);

            // +0x00 (DWARF Wheel.h:148). {peakSlipRatio, floorSlipRatio, peakCoefficient, fallCoefficient}.
            // DWARF Wheel.h:861: four curves read side by side, each with its own lane of lfSlipRatios.
            static void GetCurveCoefficient4(Vector4& lOutResults, const TireGripCurve& lCurve0, const TireGripCurve& lCurve1,
                                             const TireGripCurve& lCurve2, const TireGripCurve& lCurve3, Vector4::InParam lfSlipRatios);

            Vector4 maGripVariables;
        };

        // The full per-tire tuning: three grip curves (long / lat / dedicated drift-lat) + a packed
        // {staticFrictionCo, dynamicFrictionCo, adhesiveLimit, longForceBias} register. DWARF
        // Wheel.h:152; offsets confirmed by the eight Prepare*Tire scatter routines (curve0 @+0x00,
        // curve1 @+0x10, curve2 @+0x20, packed @+0x30 -- the stvx128 targets r3 / r3+16 / r3+32 / r3+48).
        struct TireAttribs
        {
            // ----- C04 group: the eight tire-preset scatter routines (bodies in Wheel.cpp) -----
            // Each is a pure VMX permute-scatter that lays a handful of scalar inputs across the
            // three curves + the packed register via the lane-insert permute table @0x8327F140.
            // They differ only in their source numbers, not logic. The attrib-driven pair take
            // the per-car base-attribs record; the Default/AI/DonutAI presets lay out .rdata
            // tuning constants. 2026-08-09 (attribs-data wave): table homed + all eight bodies
            // REAL (image-emulated, values exact -- see the Wheel.cpp banner). The DonutAI
            // pair deliberately PRESERVES maPackedVariables.w (15 vperms, not 16).
            void PrepareDefaultFrontTire();
            void PrepareDefaultRearTire();
            void PrepareFrontTire(const Attrib::Gen::physicsvehiclebaseattribs& lrAttribs);
            void PrepareRearTire(const Attrib::Gen::physicsvehiclebaseattribs& lrAttribs);
            void PrepareFrontTireForAI();
            void PrepareRearTireForAI();
            void PrepareFrontTireForDonutAI();
            void PrepareRearTireForDonutAI();

            // Declared-only accessors (the curve refs are trivial and inlined; the scalar getters
            // are owned elsewhere -- declare only).
            const TireGripCurve& GetLongGripCurve() const     { return mLongGripCurve; }
            const TireGripCurve& GetLatGripCurve() const      { return mLatGripCurve; }
            const TireGripCurve& GetDriftLatGripCurve() const { return mDriftLatGripCurve; }
            // DWARF Wheel.h:196 / :204. ARTIST RenderTireFrictions reads maPackedVariables (+0x30) at 0x825DA0A8 with element
            // offset 0 and at 0x825DA0E8 with offset 8 (li r11,8; lvsl; vperm), the indexed form of the curve getters above.
            VecFloat GetStaticFrictionCo() const  { return maPackedVariables[0]; }
            VecFloat GetDynamicFrictionCo() const { return maPackedVariables[1]; }
            VecFloat GetAdhesiveLimit() const     { return maPackedVariables[2]; }
            VecFloat GetLongForceBias() const     { return maPackedVariables[3]; }
            void Construct();

            TireGripCurve mLongGripCurve;      // +0x00
            TireGripCurve mLatGripCurve;       // +0x10
            TireGripCurve mDriftLatGripCurve;  // +0x20
            Vector4       maPackedVariables;   // +0x30 {staticFrictionCo,dynamicFrictionCo,adhesiveLimit,longForceBias}
        };

        // ----- ADDITIVE GROW (C04 group): the bodied Wheel instance methods -----

        // @0x825D6E88: zero the running state (variable blobs / position / velocity / direction
        // registers) and clear the tire-attribs pointer + count/traction/state flags. Bodied in
        // Wheel.cpp.
        void Clear();

        // @0x825D7190 (DWARF Wheel.cpp:963): clear the running state and start the wheel rolling at the given velocity.
        void Reset(Vector3 lInitialVelocityInMph);
        void SetVelocity(VecFloat lfInitialSpeedInMps);   // DWARF Wheel.h:481
        // DWARF Wheel.cpp:677. ARTIST expands all four calls (UpdateWheels 0x8261F4AC..0x8261F67C) and keeps no copy.
        __forceinline void UpdateRotation(VecFloat lfTimeStep);
        void IntegrateForcesIntoVelocity(const VecFloat lfTimeStep);   // DWARF Wheel.cpp:942

        // @0x825BDA10: validate + commit the wheel position (the X360 asserts the position is
        // finite, debug-only, then stores the supplied vector at +0x80 mPosition). Bodied in
        // Wheel.cpp. DWARF Wheel.h:372 spells it SetPosition(Vector3).
        void SetPosition(Vector3 lNewPos);

        // ----- console-inline wheel-state API (DWARF Wheel.h:463-487; no X360 emission) -----
        // Attested by DeformableObject::UpdateWheels @0x826254C0, which inlines every one of
        // these on the wheel record: `lbz 0xD7` state reads (== 2 skips a detached wheel,
        // == 1 selects the twisting arm), `stb 1,0xD7` + `vrlimi128 <+0x30>, zero, 8` (Twist:
        // state 1 and the x lane of mIntegrationVariables -- the spin rate -- zeroed),
        // `stb 2,0xD7` (Detach), `vrlimi128 <+0x90>, amount, 1` (SetTwistAmount: the w lane of
        // mStreamedPositionPlusTwistAmount), and the +0x80 read behind the "Invalid wheel
        // position: ... please tell Graham D." tripwire (GetPosition, DWARF Wheel.h:412).
        // State values: 0 attached, 1 being twisted, 2 detached -- the same 2 every
        // `mu8State == 2` consumer in VehiclePhysics.cpp already tests.
        // DecFIGS Wheel.h:367 `Vector3 GetPosition() const` (lStrStream local, :368): the NaN tripwire is the member's own
        // streamed assert, header line 412 on X360 (ARTIST ApplySuspensionForces 0x825D2084 / 0x825D2190: three
        // vcmpeqfp. lane self-compares, the Vector3 stream operator 0x82203F70 between "Invalid wheel position: " and
        // ", please tell Graham D.").
        // __forceinline (D19 amendment; DECISIONS.md "D19 ruling, Wheel::GetPosition", the TimeManager::ResetNetworkTime
        // precedent), all four conditions: (a) DWARF homes it in this header (Wheel.h:367, assert :368 / X360 :412);
        // (b) the PS3 line table expands it, assert included (Wheel.h:368, BeginAssert / FireAssert), inside
        // ApplyWheelWeight 0x6ECBF8, ApplySuspensionForces 0x6EC698, UpdateSuspensionPostSimulation 0x6ECEF0 and
        // UpdateSuspensionSprings 0x71ED0C; (c) ARTIST keeps no out-of-line copy (the universe has no function of the
        // name) and expands it at every caller (ApplySuspensionForces 0x825D2028 / 0x825D2120, ApplyWheelWeight
        // 0x825F7944); (d) the plain forms keep a call in BrnPhysicsUnity2 (ApplyWheelWeight 16.9, 256 B of 596 B;
        // ApplySuspensionForces 19.5, 416 B of 900 B): the in-class `inline` keyword, an out-of-class `inline`
        // definition after the struct and the definition first in the struct all measure the same, and the unity
        // member order is ARTIST's link range. Forced: ApplyWheelWeight exact (596 B), ApplySuspensionForces 98.7.
        __forceinline Vector3 GetPosition() const
        {
            CGS_ASSERT_STREAM_AT(rw::math::vpu::IsValid(mPosition),
                                 "Invalid wheel position: " << mPosition << ", please tell Graham D.",
                                 CGS_ARTIST_WHEEL_H_FILE, 412);
            return mPosition;
        }
        // DWARF Wheel.h:565 / :569 / :594 / :598. A twisted wheel is still attached: the two asserts that print IsAttached()
        // (ProcessResetEvents 0x82617820, the deformable object's :1767) fail on state 2 only. The drivable flag of
        // UpdateRaceCarState, which needs state 0, is the third predicate, IsDrivable.
        bool IsAttached() const     { return mu8State != 2; }
        bool IsDrivable() const     { return mu8State == 0; }
        bool IsBeingTwisted() const { return mu8State == 1; }
        bool IsDetached() const     { return mu8State == 2; }
        // DWARF Wheel.h:274, header-inline: PhysicalTrafficManager::ResetAboveGroundTestResults 0x825E8960..0x825E89CC and
        // VehicleManager::UpdateVehiclePhysics 0x826453B0.. expand it once per wheel.
        void ClearCollisions()
        {
            mi8NumContacts                       = 0;
            mRoadContact.mbWasOnGroundLastUpdate = mRoadContact.mbIsOnGround;
            mRoadContact.mbIsOnGround            = false;
            mRoadContact.mbIsCloseToGround       = false;
            mRoadContact.mbLineTestIsValid       = false;
            mbHasTraction                        = false;
        }

        // ARTIST ResetDeformation 0x8263A508..0x8263A524: the state byte and the twist amount.
        void Attach()               { mu8State = 0; mStreamedPositionPlusTwistAmount.SetPlus(rw::math::vpu::GetVecFloat_Zero()); }
        void Twist()                { mu8State = 1; mIntegrationVariables.SetX(rw::math::vpu::GetVecFloat_Zero()); }
        void Detach()               { mu8State = 2; }
        void SetTwistAmount(VecFloat lvfAmount) { mStreamedPositionPlusTwistAmount.SetPlus(lvfAmount); }
        // DWARF Wheel.h:481 / :343, both `VecFloat ... const`: GetWheelsWorldTransfrom reads the two lanes as splats.
        VecFloat GetTwistAmount() const   { return mStreamedPositionPlusTwistAmount.GetPlus(); }
        VecFloat GetRotation() const      { return mIntegrationVariables.GetZ(); }

        // @0x825D6C08: stamp this frame's road-contact result (on-ground / close-to-ground flags,
        // position, normal, two collision-tag halfwords, line distance) and derive mbHasTraction
        // from the contact normal's up component vs a 0.5 threshold. Bodied in Wheel.cpp.
        void SetRoadContact(bool lbIsOnGround, bool lbIsCloseToGround,
                            Vector3 lPosition, Vector3 lNormal,
                            u16 lu16MaterialId, u16 lu16GroupId, f32 lfDistanceToRoad);

        // @0x825FEBE8 (DWARF Wheel.cpp:474).
        bool Prepare(Vector3 lCarSpacePosition, f32 lfRadius, f32 lfMass,
                     f32 lfUpwardSuspensionTravel, f32 lfDownwardSuspensionTravel,
                     const TireAttribs* lpTireAttribs);

        // @0x825D6D38 (DWARF Wheel.cpp:513): Prepare for a wheel already in use, moved by lCarSpacePositionDiff.
        void SwitchAttribs(Vector3 lCarSpacePositionDiff, f32 lfRadius, f32 lfMass,
                           f32 lfUpwardSuspensionTravel, f32 lfDownwardSuspensionTravel,
                           const TireAttribs* lpTireAttribs);

        // @0x825D7008 (DWARF Wheel.cpp:788): integrate the accumulated torque into the wheel's spin and apply the brakes.
        void UpdateVelocity(VecFloat lfTimeStep, VecFloat lfMaxAngularVelocity,
                            VecFloat lfBrakeFactor, VecFloat lfBrakeStaticFriction,
                            VecFloat lfBrakeDynamicFriction, bool lbAllowNaturalBraking, bool lbReversing);

        // @0x825D6F68: the wheel-SPIN reaction to the tyre's longitudinal contact force -- the
        // second half of the tyre model's torque couple. VehiclePhysics::HandleWheelPairFriction
        // calls it once per wheel with
        //     lvfWheelTorque   = -longitudinalForce * radius   (the reaction on the wheel)
        //     lvfRoadLongSpeed =  the road-relative longitudinal contact speed
        //     lvfTimeStep      =  dt
        // and it integrates the torque into mIntegrationVariables.x (the wheel's angular velocity),
        // never overshooting the free-rolling speed (roadLongSpeed / radius), then zeroes a locked
        // wheel. Bodied in Wheel.cpp.
        //
        // Its own .ida-exports JSON is a HOLE -- the address and
        // the name came out of HandleWheelPairFriction's `xrefs_from`, exactly the documented
        // hole-recovery route -- and the BODY did not need the hole closed at all: the X360
        // compiler INLINED this call for the pair's first wheel (0x825FBE6C..0x825FBF00) and only
        // emitted the real `bl` for the second, so a store-for-store copy of the callee sits inside
        // the caller this wave was already reading. Recovered from that inlined copy; the shape is
        // cross-witnessed by the BPR twin sub_B90DB0's call site (torque, longSpeed, dt).
        void ApplyFrictionReaction(VecFloat lvfWheelTorque, VecFloat lvfRoadLongSpeed,
                                   VecFloat lvfTimeStep);

        // PRE-EXISTING accessor -- UNTOUCHED. Returns by const-ref (the committed RoadContact-only
        // consumers depend on this signature; the DWARF spells it by-value but that is not changed
        // here to avoid breaking the committed callers).
        RoadContact GetRoadContact() const { return mRoadContact; }   // by value: DWARF Wheel.h:354
        u8 GetSurfaceId() const { return static_cast<u8>(mRoadContact.mCollisionTag.GetSurfaceId()); }   // DWARF Wheel.h
        bool IsCloseToGround() const { return mRoadContact.mbIsCloseToGround; }   // DWARF Wheel.h:358
        // DWARF Wheel.h:421 (PS3 line 505; ARTIST's assert line is 549).
        const TireAttribs& GetTireAttribs() const
        {
            CGS_ASSERT_AT(mpTireAttribs != 0, "mpTireAttribs != NULL", CGS_ARTIST_WHEEL_H_FILE, 549);
            return *mpTireAttribs;
        }
        bool IsOnGround() const { return mRoadContact.mbIsOnGround; }   // DWARF Wheel.h

        // The wheel's
        // road-relative LONGITUDINAL contact speed -- lane .x of mSpeedAndMassOnWheelVariables,
        // broadcast into all four lanes.
        //
        // SIGNATURE IS DWARF-AUTHORITATIVE: references/DecFIGS/dwarfdump/GameSource/Physics/
        // VehicleManager/VehiclePhysics/Wheel.h:457 reads `VecFloat GetRoadLongSpeed() const;`
        // (source line Wheel.h:557), directly above its GetRoadLatSpeed sibling at :460/:561.
        //
        // WHICH LANE IS NOT INFERRED -- three independent attestations agree:
        //   1. the X360 consumer PropManager::HandleContactWithLeanProp @0x8260FEA8 does
        //      `addi r11, r26, 0x360` / `lvx128 v0, r0, r11` / `vspltw v12, v0, 0`, and
        //      0x360 == maWheels(+0x130) + 2*0xE0 + 0x70 == maWheels[eRearLeftWheel]
        //      .mSpeedAndMassOnWheelVariables; the `vspltw ...,0` is lane .x broadcast.
        //      HandleContactWithTiltProp repeats it verbatim at 0x82610A48/0x82610A8C.
        //   2. this tree's own WRITER, VehiclePhysics.cpp:735-737, seats
        //      `mSpeedAndMassOnWheelVariables.x = lrIn.mfLongSpeed`.
        //   3. this tree's own READER, BrnVehicleOutputInterface_UpdateRaceCarState.cpp:356,
        //      publishes `mfRoadLongSpeed = lrWheel.mSpeedAndMassOnWheelVariables.x`.
        //
        // Header-inline like the console (Wheel.h:557 is an SDK-style accessor the X360
        // compiler folds -- it has no address of its own). Spelled as an explicit four-lane
        // brace init rather than vpu::Splat so this widely-included header pulls in no new
        // dependency; VecFloat/Vector4 already arrive through BrnCommonTypes.h above.
        VecFloat GetRoadLongSpeed() const { return mSpeedAndMassOnWheelVariables.GetX(); }

        // DecFIGS Wheel.h:313 `Vector3 GetStreamedPosition() const`, header-inline (no .cpp entry; _compile/BrnPhysicsUnity2.cpp:3359):
        // xyz of mStreamedPositionPlusTwistAmount (+0x90). ARTIST's CalculateWeightTransfer reads the rest-pose geometry through it.
        Vector3 GetStreamedPosition() const { return mStreamedPositionPlusTwistAmount.GetVector3(); }

        // DecFIGS Wheel.h:445 `void SetMassOnWheel(VecFloat)`, header-inline (_compile/BrnPhysicsUnity2.cpp:15931, local lRef
        // = Vector3::VecFloatRefZ at Wheel.h:446): the z lane of mSpeedAndMassOnWheelVariables (+0x70), ARTIST
        // `vrlimi128 v12,v13,2,2` at 0x825FA218. Wheel.h:449 GetMassOnWheel reads the same lane.
        void SetMassOnWheel(VecFloat lfWeight)
        {
            rw::math::vpu::VecFloatRefZ lRef = mSpeedAndMassOnWheelVariables.Z();
            lRef = lfWeight;
        }
        VecFloat GetMassOnWheel() const { return mSpeedAndMassOnWheelVariables.GetZ(); }

        // DecFIGS Wheel.h: the header-inline lane accessors of the packed registers. Each setter has DWARF's one local, lRef, a VecFloatRef
        // on its lane (:294 angular velocity, :461 mass, :650 / :654 suspension bounds, :658 / :662 inertia, :666 radius, :670 rotation,
        // :674 torque, :678 / :682 slip ratios, :686 skid factor, :690..:702 forces). ARTIST Wheel::Clear 0x825D6E88, Reset 0x825D7190,
        // Prepare 0x825FEBE8 and UpdateVelocity 0x825D7008 show the lanes (`vrlimi128` masks 8 / 4 / 2 / 1).
        VecFloat GetAngularVelocity() const { return mIntegrationVariables.GetX(); }
        VecFloat GetTorque() const          { return mIntegrationVariables.GetY(); }
        VecFloat GetInertia() const         { return mSuspensionAndInertiaVariables.GetZ(); }
        VecFloat GetInverseInertia() const  { return mSuspensionAndInertiaVariables.GetW(); }
        void SetAngularVelocity(VecFloat lfVelocity)
        {
            rw::math::vpu::VecFloatRefX lRef = mIntegrationVariables.X();
            lRef = lfVelocity;
        }
        // DWARF Wheel.h:310.
        void AddAngularVelocity(VecFloat lfVelocity)
        {
            rw::math::vpu::VecFloatRefX lRef = mIntegrationVariables.X();
            lRef += lfVelocity;
        }
        void SetTorque(VecFloat lvfTorque)
        {
            rw::math::vpu::VecFloatRefY lRef = mIntegrationVariables.Y();
            lRef = lvfTorque;
        }
        // DWARF Wheel.h:297 (:299): ARTIST ApplyEngineForcesOntoWheels 0x825FB130..0x825FB154.
        void AddLocalTorque(VecFloat lvfTorque)
        {
            rw::math::vpu::VecFloatRefY lRef = mIntegrationVariables.Y();
            lRef += lvfTorque;
        }
        void SetRotation(VecFloat lvfRotation)
        {
            rw::math::vpu::VecFloatRefZ lRef = mIntegrationVariables.Z();
            lRef = lvfRotation;
        }
        void SetMass(VecFloat lvfMass)
        {
            rw::math::vpu::VecFloatRefW lRef = mIntegrationVariables.W();
            lRef = lvfMass;
        }
        void SetLatSlipRatio(VecFloat lvfRatio)
        {
            rw::math::vpu::VecFloatRefX lRef = mSlipVariables.X();
            lRef = lvfRatio;
        }
        void SetLongSlipRatio(VecFloat lvfRatio)
        {
            rw::math::vpu::VecFloatRefY lRef = mSlipVariables.Y();
            lRef = lvfRatio;
        }
        void SetSkidFactor(VecFloat lvfSkidFactor)
        {
            rw::math::vpu::VecFloatRefZ lRef = mSlipVariables.Z();
            lRef = lvfSkidFactor;
        }
        void SetRadius(VecFloat lvfRadius)
        {
            rw::math::vpu::VecFloatRefW lRef = mSlipVariables.W();
            lRef = lvfRadius;
        }
        void SetStaticLongForce(VecFloat lvfStaticLongForce)
        {
            rw::math::vpu::VecFloatRefX lRef = mForceVariables.X();
            lRef = lvfStaticLongForce;
        }
        void SetStaticLatForce(VecFloat lvfStaticLatForce)
        {
            rw::math::vpu::VecFloatRefY lRef = mForceVariables.Y();
            lRef = lvfStaticLatForce;
        }
        void SetDynamicLongForce(VecFloat lvfDynamicLongForce)
        {
            rw::math::vpu::VecFloatRefZ lRef = mForceVariables.Z();
            lRef = lvfDynamicLongForce;
        }
        void SetDynamicLatForce(VecFloat lvfDynamicLatForce)
        {
            rw::math::vpu::VecFloatRefW lRef = mForceVariables.W();
            lRef = lvfDynamicLatForce;
        }
        void SetMinSuspensionHeight(VecFloat lvfMinSuspensionHeight)
        {
            rw::math::vpu::VecFloatRefX lRef = mSuspensionAndInertiaVariables.X();
            lRef = lvfMinSuspensionHeight;
        }
        void SetMaxSuspensionHeight(VecFloat lvfMaxSuspensionHeight)
        {
            rw::math::vpu::VecFloatRefY lRef = mSuspensionAndInertiaVariables.Y();
            lRef = lvfMaxSuspensionHeight;
        }
        void SetInertia(VecFloat lvfInertia)
        {
            rw::math::vpu::VecFloatRefZ lRef = mSuspensionAndInertiaVariables.Z();
            lRef = lvfInertia;
        }
        void SetInverseInertia(VecFloat lvfInverseInertia)
        {
            rw::math::vpu::VecFloatRefW lRef = mSuspensionAndInertiaVariables.W();
            lRef = lvfInverseInertia;
        }

        // DecFIGS Wheel.h:376 `VecFloat GetRadius() const`, header-inline (no .cpp entry; DWARF's call list names
        // VecFloat<VectorAxisW>, the VecFloat(VecFloatRefW) constructor). The radius is the w lane of mSlipVariables
        // (+0x40; see Prepare above): ARTIST's DrawTrafficBox reads it as `vspltw v13,v0,3` (0x8261CB4C).
        VecFloat GetRadius() const { return mSlipVariables.GetW(); }

        // DWARF Wheel.h:436 / :439 (PS3 :530 / :534) and :442 .. :451.
        Vector3 GetLongForceDirection() const { return mWheelLongDirection; }
        Vector3 GetLatForceDirection() const  { return mWheelLatDirection; }
        VecFloat GetStaticLongForce() const  { return mForceVariables.GetX(); }
        VecFloat GetStaticLatForce() const   { return mForceVariables.GetY(); }
        VecFloat GetDynamicLongForce() const { return mForceVariables.GetZ(); }
        VecFloat GetDynamicLatForce() const  { return mForceVariables.GetW(); }

        // The five recorders of DWARF Wheel.h:376 / :424 / :427 / :430 / :433, the PS3 lines of their statements (:682, :698, :706,
        // :1030, :1080). ARTIST expands them in VehiclePhysics::HandleWheelPairFriction (0x825FBEFC..0x825FC118).
        void RecordStaticWheelForces(VecFloat lvfLongForce, VecFloat lvfLatForce)
        {
            SetStaticLongForce(lvfLongForce);
            SetStaticLatForce(lvfLatForce);
        }
        void RecordDynamicWheelForces(VecFloat lvfLongForce, VecFloat lvfLatForce)
        {
            SetDynamicLongForce(lvfLongForce);
            SetDynamicLatForce(lvfLatForce);
        }
        void RecordWheelForceDirections(Vector3 lLongDirection, Vector3 lLatDirection)
        {
            mWheelLongDirection = lLongDirection;
            mWheelLatDirection = lLatDirection;
        }
        void SetRoadLongSpeed(VecFloat lvfRoadLongSpeed)
        {
            rw::math::vpu::VecFloatRefX lRef = mSpeedAndMassOnWheelVariables.X();
            lRef = lvfRoadLongSpeed;
        }
        void SetRoadLatSpeed(VecFloat lvfRoadLatSpeed)
        {
            rw::math::vpu::VecFloatRefY lRef = mSpeedAndMassOnWheelVariables.Y();
            lRef = lvfRoadLatSpeed;
        }
        void SetWheelLongSpeed(VecFloat lvfWheelLongSpeed)
        {
            rw::math::vpu::VecFloatRefW lRef = mSpeedAndMassOnWheelVariables.W();
            lRef = lvfWheelLongSpeed;
        }
        void RecordWheelSpeeds(VecFloat lvfWheelLongSpeed, VecFloat lvfRoadLongSpeed, VecFloat lvfRoadLatSpeed)
        {
            SetWheelLongSpeed(lvfWheelLongSpeed);
            SetRoadLongSpeed(lvfRoadLongSpeed);
            SetRoadLatSpeed(lvfRoadLatSpeed);
        }
        void RecordSlipRatios(VecFloat lfLongSlipRatio, VecFloat lfLatSlipRatio, VecFloat lfMaxVelocity);

        // DecFIGS Wheel.h:610 `VecFloat GetMinSuspensionHeight() const`, header-inline: the down-travel bound, lane x
        // of mSuspensionAndInertiaVariables (+0x60; Prepare / SwitchAttribs store it there). ARTIST reads it with
        // `lvx128` + `vspltw 0` inside the inlined MoveUpSuspension (0x825F7A94 / 0x825F7AA0).
        VecFloat GetMinSuspensionHeight() const { return mSuspensionAndInertiaVariables.GetX(); }

        // DecFIGS Wheel.h `VecFloat GetMaxSuspensionHeight() const`, header-inline (no .cpp entry): the up-travel bound, lane y
        // of mSuspensionAndInertiaVariables (+0x60), the partner of GetMinSuspensionHeight. ARTIST UpdateSuspensionSprings reads it
        // as `vspltw128` lane 1 of the +0x60 register (0x825F9C48 / 0x825F9C60).
        VecFloat GetMaxSuspensionHeight() const { return mSuspensionAndInertiaVariables.GetY(); }

        // DecFIGS Wheel.h:355 / :370 / :373 / :454 / :460, header-inline: VehicleOutputInterface::AddTrafficState (0x825EC5B0..)
        // and UpdateRaceCarState (0x825ECC6C..) publish every one of them.
        bool     WasOnGroundLastUpdate() const { return mRoadContact.mbWasOnGroundLastUpdate; }
        VecFloat GetSkidFactor() const         { return mSlipVariables.GetZ(); }
        // DecFIGS Wheel.h:496 / :500, header-inline: GripCurveDebugWindow::Render reads all four through them.
        VecFloat GetLatSlipRatio() const       { return mSlipVariables.GetX(); }
        VecFloat GetLongSlipRatio() const      { return mSlipVariables.GetY(); }
        // The height over whichever travel bound the wheel is inside. DWARF's calls for it are Vector3::GetY, the two bounds,
        // operator/ and the unary minus. ARTIST has no copy of it and expands both of its calls (0x825EC640..0x825EC6C4 in
        // AddTrafficState and UpdateRaceCarState's wheel loop), where the XDK would keep a plain inline out of line.
        __forceinline VecFloat GetSuspensionHeight() const
        {
            VecFloat lvfHeight;
            if (mPosition.GetY() >= 0.0f)
            {
                lvfHeight = mPosition.GetY() / GetMaxSuspensionHeight();
            }
            else
            {
                lvfHeight = -mPosition.GetY() / GetMinSuspensionHeight();
            }
            return lvfHeight;
        }
        VecFloat GetLongSpeed() const          { return mSpeedAndMassOnWheelVariables.GetW(); }
        VecFloat GetRoadLatSpeed() const       { return mSpeedAndMassOnWheelVariables.GetY(); }

        // DecFIGS Wheel.h `VecFloat GetMass() const`, header-inline (no .cpp entry): the wheel's own mass, lane w of
        // mIntegrationVariables (+0x30). ARTIST UpdateSuspensionSprings 0x825F89F4 / 0x825F89F8 reads it (`lvx128` of wheel+0x30,
        // `vspltw` lane 3) as the airborne spring's mass.
        bool HasTraction() const { return mbHasTraction; }                       // DWARF Wheel.h
        bool HasBrokenAdhesiveLimit() const { return mbBrokenAdhesiveLimit; }   // DWARF Wheel.h
        void SetBrokenAdhesiveLimit(bool lbBrokenAdhesiveLimit) { mbBrokenAdhesiveLimit = lbBrokenAdhesiveLimit; }   // DWARF Wheel.h:492
        void SetInertiaType(EWheelInertiaType leInertiaType);   // DWARF Wheel.cpp:605
        Vector3 GetBodyVelocity() const { return mBodyPointVelocity; }   // DWARF Wheel.h:425
        void SetBodyVelocity(Vector3 lBodyVelocity) { mBodyPointVelocity = lBodyVelocity; }   // DWARF Wheel.h:419 (SetWheelVelocities 0x825FD710)
        VecFloat GetMass() const { return mIntegrationVariables.GetW(); }

        // DecFIGS Wheel.h `VecFloat GetSuspensionLength() const`, header-inline (no .cpp entry): how far the wheel sits above its
        // streamed rest height, mPosition.y - mStreamedPositionPlusTwistAmount.y. ARTIST UpdateSuspensionSprings 0x825F8750..0x825F8754
        // (`vspltw` lane 1 of wheel+0x80 and wheel+0x90, `vsubfp`).
        VecFloat GetSuspensionLength() const { return mPosition.GetY() - mStreamedPositionPlusTwistAmount.GetY(); }

        // DecFIGS Wheel.h `void SetVerticalPosition(VecFloat lfAttemptedHeight)`, header-inline (the _compile entry has no
        // locals): the wheel's y, clamped to its suspension travel. ARTIST UpdateSuspensionSprings 0x825F9C64..0x825F9C78
        // (`vmaxfp128` against the min bound, `vminfp` against the max bound, `vrlimi128` mask 4 into wheel+0x80).
        void SetVerticalPosition(VecFloat lfAttemptedHeight)
        {
            mPosition.SetY(rw::math::vpu::Clamp(lfAttemptedHeight, GetMinSuspensionHeight(), GetMaxSuspensionHeight()));
        }

        // DWARF Wheel.h `VecFloat GetDistToBottomOfSuspension() const`; ARTIST expands it in GetTractionLine 0x825D87BC..0x825D87F8 and
        // AddTractionPoint 0x825D97B4..0x825D9834.
        VecFloat GetDistToBottomOfSuspension() const { return mPosition.GetY() - GetMinSuspensionHeight(); }
        // DWARF Wheel.h:465; ARTIST expands it in UpdateSuspensionPostSimulation 0x825F7694..0x825F76D8 (0.05f, 0x820047C8).
        bool IsAtBottomOfSuspension() const { return GetDistToBottomOfSuspension() <= 0.05f; }

        // DecFIGS Wheel.h:389, bodied in Wheel.cpp (DWARF Wheel.cpp:651).
        void MoveUpSuspension(VecFloat lfDisplacement);

        // DecFIGS Wheel.h:351. Breaker UpdateRoadNoise inlines this setter: its final stvx128 at
        // 0x825F6B84 targets wheel+0x00 after forming mPosition + mNormal * noise.
        void SetRoadContactPosition(Vector3 lPosition) { mRoadContact.mPosition = lPosition; }

        // ----- Members: RoadContact is PRE-EXISTING (leading member). The rest is ADDITIVE GROW,
        //       pinned BY NAME + SEQUENCE per the DWARF (stride 0xE0). -----

        RoadContact mRoadContact;                       // +0x00

        // Five 16-byte SIMD "variable" registers (console VectorIntrinsic blobs). The PC type
        // vocabulary has no VectorIntrinsic union; each is one 16-byte 4-lane register (Vector4),
        // matching the console layout/offset exactly.
        Vector4 mIntegrationVariables;                  // +0x30
        Vector4 mSlipVariables;                         // +0x40
        Vector4 mForceVariables;                        // +0x50
        Vector4 mSuspensionAndInertiaVariables;         // +0x60
        Vector4 mSpeedAndMassOnWheelVariables;          // +0x70

        Vector3     mPosition;                           // +0x80
        Vector3Plus mStreamedPositionPlusTwistAmount;    // +0x90 (xyz = streamed pos, w = twist amount)
        Vector3     mBodyPointVelocity;                  // +0xA0
        Vector3     mWheelLongDirection;                 // +0xB0
        Vector3     mWheelLatDirection;                  // +0xC0

        const TireAttribs* mpTireAttribs;                // +0xD0
        s8   mi8NumContacts;                             // +0xD4
        bool mbBrokenAdhesiveLimit;                      // +0xD5
        bool mbHasTraction;                              // +0xD6
        u8   mu8State;                                   // +0xD7
    };

    // DWARF Wheel.h:1063..:1065, the skid-factor scales HandleWheelPairFriction 0x825FB458 reads (0x82FB83F0, 0x82FB9150,
    // 0x82FB9BF0).
    const VecFloat KVF_LONG_SLIP_SCALE(0.9f);           // 0x82005450
    const VecFloat KVF_LAT_SLIP_SCALE(1.0f / 15.0f);    // 0x8200D4E0
    const VecFloat KVF_MAX_VEL_SCALE(0.5f);             // 0x82001DA0

    // DWARF Wheel.h:1070 (lfSkidFactor :1073; PS3 statement lines :1080 .. :1082). ARTIST 0x825FBF38..0x825FBFD4.
    __forceinline void Wheel::RecordSlipRatios(VecFloat lfLongSlipRatio, VecFloat lfLatSlipRatio, VecFloat lfMaxVelocity)
    {
        VecFloat lfSkidFactor;
        SetLongSlipRatio(lfLongSlipRatio);
        SetLatSlipRatio(lfLatSlipRatio);
        lfSkidFactor = rw::math::vpu::Abs(lfLongSlipRatio * KVF_LONG_SLIP_SCALE);
        lfSkidFactor += rw::math::vpu::Abs(lfLatSlipRatio) * KVF_LAT_SLIP_SCALE;
        lfSkidFactor *= rw::math::vpu::Min(lfMaxVelocity / KVF_MAX_VEL_SCALE, rw::math::vpu::GetVecFloat_One());
        SetSkidFactor(rw::math::vpu::Min(lfSkidFactor, rw::math::vpu::GetVecFloat_One()));
    }

    // DWARF Wheel.h:861, locals :864 .. :883 and :905 .. :907; the calls are rw::math::vpl's. ARTIST expands it in
    // VehiclePhysics::HandleWheelPairFriction (0x825FB8D4..0x825FBA84).
    // __forceinline: ARTIST expands the one call and holds no copy.
    __forceinline void Wheel::TireGripCurve::GetCurveCoefficient4(Vector4& lOutResults, const TireGripCurve& lCurve0, const TireGripCurve& lCurve1,
                                                           const TireGripCurve& lCurve2, const TireGripCurve& lCurve3, Vector4::InParam lfSlipRatios)
    {
        using namespace rw::math::vpl;
        using rw::math::vpu::VectorIntrinsic;

        VectorIntrinsic lvGripVariables0 = lCurve0.maGripVariables.mV;
        VectorIntrinsic lvGripVariables1 = lCurve1.maGripVariables.mV;
        VectorIntrinsic lvGripVariables2 = lCurve2.maGripVariables.mV;
        VectorIntrinsic lvGripVariables3 = lCurve3.maGripVariables.mV;
        VectorIntrinsic lvfSlipRatio = lfSlipRatios.mV;

        VectorIntrinsic lvfGripFactor;
        VectorIntrinsic lvfLessThanPeakResult;
        VectorIntrinsic lvfLessThanFallResult;
        VectorIntrinsic lvfGreaterThanFallResult;
        VectorIntrinsic lvfPeakSlipRatio;
        VectorIntrinsic lvfFloorSlipRatio;
        VectorIntrinsic lvfPeakCoefficient;
        VectorIntrinsic lvfFallCoefficient;
        VectorIntrinsic lvfPeakSlipRatio01;
        VectorIntrinsic lvfPeakCoefficient01;
        VectorIntrinsic lvfPeakSlipRatio23;
        VectorIntrinsic lvfPeakCoefficient23;
        VectorIntrinsic lvfSlipRatioSign;
        VectorIntrinsic lvfAbsSlipRatio;

        // One register for each of the four variables, a lane to a curve.
        lvfPeakSlipRatio01 = VecMergeHigh_Word(lvGripVariables0, lvGripVariables1);
        lvfPeakCoefficient01 = VecMergeLow_Word(lvGripVariables0, lvGripVariables1);
        lvfPeakSlipRatio23 = VecMergeHigh_Word(lvGripVariables2, lvGripVariables3);
        lvfPeakCoefficient23 = VecMergeLow_Word(lvGripVariables2, lvGripVariables3);
        lvfPeakSlipRatio = VecRotateLeftWithMaskedInsertionImm<3, 2>(lvfPeakSlipRatio01, lvfPeakSlipRatio23);
        lvfFloorSlipRatio = VecRotateLeftWithMaskedInsertionImm<12, 2>(lvfPeakSlipRatio23, lvfPeakSlipRatio01);
        lvfPeakCoefficient = VecRotateLeftWithMaskedInsertionImm<3, 2>(lvfPeakCoefficient01, lvfPeakCoefficient23);
        lvfFallCoefficient = VecRotateLeftWithMaskedInsertionImm<12, 2>(lvfPeakCoefficient23, lvfPeakCoefficient01);

        lvfSlipRatioSign = VecSelect(VecGetNegOne(), VecGetOne(), VecCompGreaterEqual(lvfSlipRatio, VecGetZero()));
        lvfAbsSlipRatio = VecAbs(lvfSlipRatio);

        VectorIntrinsic lvfFallPeakCoDiff = VecSub(lvfFallCoefficient, lvfPeakCoefficient);
        VectorIntrinsic lvfAbsPeakSlipDiff = VecSub(lvfAbsSlipRatio, lvfPeakSlipRatio);
        VectorIntrinsic lvfFloorPeakSlipDiff = VecSub(lvfFloorSlipRatio, lvfPeakSlipRatio);

        lvfLessThanPeakResult = VecMult(lvfPeakCoefficient, VecMult(lvfAbsSlipRatio, CgsNumeric::NewtonRaphsonReciprocal(lvfPeakSlipRatio)));
        lvfLessThanFallResult = VecAdd(lvfPeakCoefficient, VecMult(lvfFallPeakCoDiff, VecMult(lvfAbsPeakSlipDiff, CgsNumeric::NewtonRaphsonReciprocal(lvfFloorPeakSlipDiff))));
        lvfGreaterThanFallResult = lvfFallCoefficient;

        lvfGripFactor = VecSelect(lvfGreaterThanFallResult, lvfLessThanFallResult, VecCompGreaterThan(lvfFloorSlipRatio, lvfAbsSlipRatio));
        lvfGripFactor = VecSelect(lvfGripFactor, lvfLessThanPeakResult, VecCompGreaterThan(lvfPeakSlipRatio, lvfAbsSlipRatio));
        lOutResults.mV = VecMult(lvfGripFactor, lvfSlipRatioSign);
    }
}
}


namespace BrnPhysics { namespace Vehicle {
    // Check the three position lanes for NaN before writing mPosition (+0x80).
    inline void Wheel::SetPosition(Vector3 lNewPos)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lNewPos), "RwMathVPU::IsValid( lNewPos )",
            CGS_ARTIST_WHEEL_H_FILE, 417);
        mPosition = lNewPos;                         // stvx128 v127(arg) -> this+0x80
    }
}}
