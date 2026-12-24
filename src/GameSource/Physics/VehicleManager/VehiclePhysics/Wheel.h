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

// Forward decl: the generated AttribSys base-attribs wrapper (full type in
// GameSource/AttribSys/Generated/classes/physicsvehiclebaseattribs.h).
namespace Attrib { namespace Gen { class physicsvehiclebaseattribs; } }

namespace BrnPhysics
{
namespace Vehicle
{
    // DWARF Wheel.h:39..:41. ARTIST 0x82C5AF90 splats the literal 0.44704f (0x8200D4DC) into 0x82FB8AB0, the speed scale
    // Wheel::Reset reads; LegacySrc gives the two scalar expressions.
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
            VecFloat GetDynamicFrictionCo() const;
            VecFloat GetAdhesiveLimit() const     { return maPackedVariables[2]; }
            VecFloat GetLongForceBias() const;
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

        // @0x825D7190: reset the wheel to a road-contact position -- Clear-like zeroing plus a
        // normalize of the supplied vector (vrsqrtefp+Newton) scaled by an un-homed rodata factor,
        // stored into the integration register, then SetPosition(). Bodied in Wheel.cpp.
        // FLAG (rodata): the scale factor unk_82FB8AB0 is un-homed -> flagged-inert.
        void Reset(Vector3 lvPosition);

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
        bool IsAttached() const     { return mu8State == 0; }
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

        void Attach()               { mu8State = 0; }
        void Twist()                { mu8State = 1; mIntegrationVariables.mV.x = 0.0f; }
        void Detach()               { mu8State = 2; }
        void SetTwistAmount(f32 lfAmount) { mStreamedPositionPlusTwistAmount.mV.w = lfAmount; }
        f32  GetTwistAmount() const       { return mStreamedPositionPlusTwistAmount.mV.w; }

        // @0x825D6C08: stamp this frame's road-contact result (on-ground / close-to-ground flags,
        // position, normal, two collision-tag halfwords, line distance) and derive mbHasTraction
        // from the contact normal's up component vs a 0.5 threshold. Bodied in Wheel.cpp.
        void SetRoadContact(bool lbIsOnGround, bool lbIsCloseToGround,
                            Vector3 lPosition, Vector3 lNormal,
                            u16 lu16MaterialId, u16 lu16GroupId, f32 lfDistanceToRoad);

        // @0x825FEBE8: prepare the wheel from a streamed position + per-wheel scalars + tire attribs
        // (Clear, set mpTireAttribs, scatter the scalars into their SIMD lanes, then SetPosition).
        // Bodied in Wheel.cpp.
        // LANE MAP CORRECTED against the raw asm (seat wave 2026-08-05) -- the old "inferred from
        // the SwitchAttribs sibling" scatter was wrong on every lane. Proven map (asm 0x825FEC48..
        // 0x825FED10, caller SimpleVehiclePhysics::SetAttributes asm 0x826027F4..0x82602840):
        //   f1 -> mSlipVariables.w                 = THE WHEEL RADIUS (the analytic seat's input;
        //                                            caller passes lpafWheelRadii[i])
        //   f2 -> mIntegrationVariables.w           (caller passes the .data scalar flt_82FB8BB0)
        //   f3 -> mSuspensionAndInertiaVariables.y = lStreamedPosition.y + f3  (travel up bound)
        //   f4 -> mSuspensionAndInertiaVariables.x = lStreamedPosition.y - f4  (travel down bound)
        //   v1 -> mStreamedPositionPlusTwistAmount.xyz (the w lane is PRESERVED, not written)
        bool Prepare(Vector3 lStreamedPosition, f32 lfWheelRadius, f32 lfIntegrationSeed,
                     f32 lfSuspensionTravelUp, f32 lfSuspensionTravelDown,
                     const TireAttribs* lpTireAttribs);

        // @0x825D6D38: re-point the tire attribs + re-derive the suspension lanes WITHOUT
        // clearing the running state (the in-place sibling of Prepare). Bodied in Wheel.cpp.
        // RE-VERIFIED against its own asm 2026-08-09 (attribs-setup wave), exactly as the
        // old FLAG here demanded -- the old parameter roles WERE the disproven inference. The
        // real scatter mirrors Prepare's proven map (f1 = radius -> mSlipVariables.w,
        // f2 = integration seed -> mIntegrationVariables.w, f3/f4 = travel up/down ->
        // mSuspensionAndInertiaVariables .y/.x), and v1 is a POSITION DELTA subtracted from
        // the running +0x80/+0x90 registers, not an absolute position (the sole caller,
        // SimpleVehiclePhysics::SwitchAttribs, passes (oldCOM - newCOM) + dHeight * yhat).
        void SwitchAttribs(Vector3 lPositionDelta, f32 lfWheelRadius, f32 lfIntegrationSeed,
                           f32 lfSuspensionTravelUp, f32 lfSuspensionTravelDown,
                           const TireAttribs* lpTireAttribs);

        // @0x825D7008: integrate the accumulated wheel torque into the wheel's angular velocity,
        // then resolve it against the brakes (the per-wheel spin/brake/lock-up step UpdateWheels
        // runs per wheel). Bodied in Wheel.cpp.
        //
        // SIGNATURE CONFORMED 2026-08-07 (wheel-cluster wave). The previous 3-arg
        // (maxAngVel, bool, bool) form was a SLICE ARTIFACT: the callee asm CONSUMES v1..v5
        // (`vmulfp128 v31,v9,v1` dt; `vmulfp128 v7,v3,v4` brakeFactor*capacityScale;
        // `vmulfp128 v5,v5,v3` decelScale*brakeFactor; the clamp vs v2), and the DWARF spells
        // Wheel.h:332 `UpdateVelocity(VecFloat, VecFloat, VecFloat, VecFloat, VecFloat, bool,
        // bool)`. UpdateWheels' register map names the lanes: v1 = dt, v2 = maxAngVel (engine
        // rev limit, negative in reverse), v3 = the axle brake factor, v4 = unk_82FB9E10 ==
        // 100.0 (the brake-capacity scale), v5 = unk_82FB9380 == 1000.0 (the brake-decel
        // scale), r4 = (gas < 0.1), r5 = (reversing || gear 0).
        // The old FLAG called unk_82FB9CF0/8BC0/8B40/8327F240 "un-homed / absent from the
        // exports": FALSE (another absence banner down). All four are static-init'd BSS with
        // rdata-attested writers -- 9000.0 / 100.0 / 500.0 / the shared FALSE|TRUE vsel mask
        // pair (see Wheel.cpp).
        void UpdateVelocity(VecFloat lvfTimeStep, VecFloat lvfMaxAngularVelocity,
                            VecFloat lvfBrakeFactor, VecFloat lvfBrakeCapacityScale,
                            VecFloat lvfBrakeDecelScale, bool lbGasReleased, bool lbInReverse);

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
        VecFloat GetRoadLongSpeed() const
        {
            const f32 lfRoadLongSpeed = mSpeedAndMassOnWheelVariables.mV.x;
            { const rw::math::vpu::VectorIntrinsic lResultIntrinsic = { lfRoadLongSpeed, lfRoadLongSpeed, lfRoadLongSpeed, lfRoadLongSpeed }; const VecFloat lResult(lResultIntrinsic); return lResult; }
        }

        // DecFIGS Wheel.h:313 `Vector3 GetStreamedPosition() const`, header-inline (no .cpp entry; _compile/BrnPhysicsUnity2.cpp:3359):
        // xyz of mStreamedPositionPlusTwistAmount (+0x90). ARTIST's CalculateWeightTransfer reads the rest-pose geometry through it.
        Vector3 GetStreamedPosition() const { return mStreamedPositionPlusTwistAmount.GetVector3(); }

        // DecFIGS Wheel.h:445 `void SetMassOnWheel(VecFloat)`, header-inline (_compile/BrnPhysicsUnity2.cpp:15931, local lRef
        // = Vector3::VecFloatRefZ at Wheel.h:446): the z lane of mSpeedAndMassOnWheelVariables (+0x70), ARTIST
        // `vrlimi128 v12,v13,2,2` at 0x825FA218. Wheel.h:449 GetMassOnWheel reads the same lane.
        void SetMassOnWheel(VecFloat lfWeight)
        {
            rw::math::vpu::VecFloatRef<rw::math::vpu::VectorAxisZ> lRef(mSpeedAndMassOnWheelVariables.mV);
            lRef = lfWeight;
        }
        VecFloat GetMassOnWheel() const { return mSpeedAndMassOnWheelVariables.GetZ(); }

        // DecFIGS Wheel.h:376 `VecFloat GetRadius() const`, header-inline (no .cpp entry; DWARF's call list names
        // VecFloat<VectorAxisW>, the VecFloat(VecFloatRefW) constructor). The radius is the w lane of mSlipVariables
        // (+0x40; see Prepare above): ARTIST's DrawTrafficBox reads it as `vspltw v13,v0,3` (0x8261CB4C).
        VecFloat GetRadius() const { return mSlipVariables.GetW(); }

        // DecFIGS Wheel.h:610 `VecFloat GetMinSuspensionHeight() const`, header-inline: the down-travel bound, lane x
        // of mSuspensionAndInertiaVariables (+0x60; Prepare / SwitchAttribs store it there). ARTIST reads it with
        // `lvx128` + `vspltw 0` inside the inlined MoveUpSuspension (0x825F7A94 / 0x825F7AA0).
        VecFloat GetMinSuspensionHeight() const { return mSuspensionAndInertiaVariables.GetX(); }

        // DecFIGS Wheel.h `VecFloat GetMaxSuspensionHeight() const`, header-inline (no .cpp entry): the up-travel bound, lane y
        // of mSuspensionAndInertiaVariables (+0x60), the partner of GetMinSuspensionHeight. ARTIST UpdateSuspensionSprings reads it
        // as `vspltw128` lane 1 of the +0x60 register (0x825F9C48 / 0x825F9C60).
        VecFloat GetMaxSuspensionHeight() const { return mSuspensionAndInertiaVariables.GetY(); }

        // DecFIGS Wheel.h `VecFloat GetMass() const`, header-inline (no .cpp entry): the wheel's own mass, lane w of
        // mIntegrationVariables (+0x30). ARTIST UpdateSuspensionSprings 0x825F89F4 / 0x825F89F8 reads it (`lvx128` of wheel+0x30,
        // `vspltw` lane 3) as the airborne spring's mass.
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
}
}
