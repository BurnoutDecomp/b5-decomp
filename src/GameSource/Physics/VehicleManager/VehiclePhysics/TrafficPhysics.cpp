#include "GameSource/Physics/VehicleManager/VehiclePhysics/TrafficPhysics.h"
#define CGS_ARTIST_TRAFFICPHYSICS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/TrafficPhysics.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"             // rw::math::vpu::{Add, Mult}
#include "rw/math/vpu/matrix44affine_operation.h"      // rw::math::vpu::TransformPoint (COM spawn seat)
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleEvents.h"  // CreatePhysicalTrafficEvent (real layout)
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"  // CgsCore::KF_MPH_TO_MPS (ARTIST .data 0x82F31928)
// PreparePhysical dereferences lpDeformSpec for the
// lHalfExtent argument (mHandlingBodyDimensions @+0x40), and VehiclePhysics.h only FORWARD-declares
// StreamedDeformationSpec. The 2026-08-11 create-drain commit that introduced that dereference left
// this TU un-compilable (incomplete type -> the 9-argument call silently reported as 8); this is
// the missing definition, not a new dependency.
#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"

// BrnPhysics::Vehicle::TrafficPhysics -- C11_simple_traffic_attribs group.
//   PreparePhysical: bodied (de-SIMD'd from 0x82639380).
//   Update: PARTIAL -- the control-halving + freak-out FSM are bodied (de-SIMD'd from the legible
//   parts of 0x82639590); the inlined per-axis VMX128 angular-velocity damping curve on the
//   crashing path (un-homed rodata coefficient tables unk_82014AC0..AF0 driving a vlogefp/vexptefp
//   powf) is NOT fabricated -- it is delegated to the committed VehiclePhysics::UpdateCrashing
//   entry, which owns that math in the full-physics TU.

namespace BrnPhysics
{
namespace Vehicle
{
    namespace vpu = rw::math::vpu;

    // ---- DWARF TrafficPhysics.cpp:39..:44: the freak-out tuning constants. The four products are dynamic initialisers
    //      (ARTIST _cinit 0x82CD1820..0x82CD182C, one `fmuls` each of CgsCore::KF_MPH_TO_MPS, .data 0x82F31928, with a rodata float):
    //        0x82C5CE48  flt_82FB838C = mph * flt_8209D72C (250000.0)    -- read by Update 0x82639590
    //        0x82C5CE68  flt_82FB8388 = mph * flt_8209D730 (6400.0)      -- read by Update 0x82639590
    //        0x82C5CE88  flt_82FB9144 = mph * flt_82092BC8 (120.0)       -- read only by the next initialiser
    //        0x82C5CEA8  flt_82FB8384 = flt_82FB9144 * flt_82FB9144      -- read by SetFreakedOut 0x825B8948
    //      The unity's order and DWARF's line order agree (:39, :40, :42, :43).
    //      FLAG: Update compares these against a squared gate inside SetFreakedOut, which is dimensionally odd (250000 clears
    //      it, 6400 does not); that is what the initialisers and the compare produce, so it is recorded, not corrected.
    const f32 KF_FREAKOUT_TRAFFIC_IF_HANDBRAKE_CLOSINGSPEEDSQ_ROLL = CgsCore::KF_MPH_TO_MPS * 250000.0f;   // :39
    const f32 KF_FREAKOUT_TRAFFIC_IF_HANDBRAKE_CLOSINGSPEEDSQ_SPIN = CgsCore::KF_MPH_TO_MPS * 6400.0f;     // :40
    const f32 KF_FREAKOUT_MIN_CLOSING_MPS_FOR_ROLLING              = CgsCore::KF_MPH_TO_MPS * 120.0f;      // :42
    const f32 KF_FREAKOUT_MIN_CLOSING_MPS_FOR_ROLLING_SQ =                                                 // :43
        KF_FREAKOUT_MIN_CLOSING_MPS_FOR_ROLLING * KF_FREAKOUT_MIN_CLOSING_MPS_FOR_ROLLING;
    const f32 KF_FREAKOUT_MIN_MPH_FOR_ROLLING                      = 20.0f;                                // :44 0x8208F9D4

    // ---- DWARF TrafficPhysics.cpp:206..:208: the file-scope VecFloat constants (ARTIST initializers 0x82C5CEC0..0x82C5CF10) ----
    const VecFloat KVF_LINEAR_DRAG(0.99f);          // :206 0x820224B0 -> 0x82FB9100
    const VecFloat KVF_ANGULAR_DRAG(0.99f);         // :207 0x820224B0 -> 0x82FB9BD0
    const VecFloat KVF_MASS_TO_DAMP_MOTION(3500.0f);   // :208 0x8205878C -> 0x82FB9300

    // (The four freak-out FSM constants moved to TrafficPhysics_Construct.cpp with Update, their
    // only consumer -- 2026-08-03.)

    // -------------------------------------------------------------------------------------------
    // PreparePhysical  @0x82639380
    //   asserts the event/attribs/wheel-position/wheel-radii pointers are non-null (debug), sums the
    //   four streamed wheel positions, folds 1/4 of that sum into the attribs' COM offset, builds a
    //   local transform from the spawn event, forwards into VehiclePhysics::Prepare +
    //   SetWheelVelocities, then seeds the freak-out fields.
    // -------------------------------------------------------------------------------------------
    bool TrafficPhysics::PreparePhysical(const CreatePhysicalTrafficEvent* lpEvent,
                                         VehicleAttribs* lpAttribs,
                                         const CgsGeometric::AxisAlignedBox& lrAABB,
                                         const StreamedDeformationSpec* lpDeformSpec,
                                         const Vector3* lpWheelPositions, const f32* lpafWheelRadii)
    {
        CGS_ASSERT_AT(lpEvent != 0,          "lpEvent != NULL", CGS_ARTIST_TRAFFICPHYSICS_FILE, 115);
        CGS_ASSERT_AT(lpAttribs != 0,        "lpAttribs != NULL", CGS_ARTIST_TRAFFICPHYSICS_FILE, 116);
        CGS_ASSERT_AT(lpWheelPositions != 0, "lpWheelPositions != NULL", CGS_ARTIST_TRAFFICPHYSICS_FILE, 117);
        CGS_ASSERT_AT(lpafWheelRadii != 0,   "lpafWheelRadii != NULL", CGS_ARTIST_TRAFFICPHYSICS_FILE, 118);

        // Sum the four streamed wheel positions (the `do { v12 += lvx128 } while (v15<4)` loop).
        Vector3 lvWheelPosSum(0.0f, 0.0f, 0.0f);
        for (int liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            lvWheelPosSum = vpu::Add(lvWheelPosSum, lpWheelPositions[liWheel]);

        // mean = (1/4) * sum. The asm forms the reciprocal as `vrefp` + TWO Newton-Raphson
        // refinement steps, then `v3 = recip * sum` (corrected 2026-08-11: this note used to say
        // ONE step). Verbatim: 0x826394B8 vrefp v0,v0 ; 0x826394BC vnmsubfp v11,v0,v13,v11 +
        // 0x826394C0 vmaddfp v0,v0,v0,v11 (step 1) ; 0x826394C4 vnmsubfp v13,v0,v13,v10 +
        // 0x826394C8 vmaddfp v0,v0,v0,v13 (step 2) ; 0x826394CC vmulfp128 v3,v0,v12. Two steps of
        // Newton on a vrefp seed is full f32 precision, which is why the exact 0.25f below is a
        // faithful de-SIMD and not a tightening of the console's answer.
        const Vector3 lvWheelPosMean = vpu::Mult(lvWheelPosSum, 0.25f);

        // The old note here said the wheel-mean was
        // folded into the attribs' COM lane and then `(void)`-discarded it, and the AABB was
        // discarded too -- both because the VehiclePhysics::Prepare declaration this file called was
        // a FIVE-parameter fork (see that declaration's banner). With the DWARF/PS3 nine-parameter
        // signature in place, the console's own use of both values is plain, read off the asm:
        //   0x826394CC  vmulfp128 v3, v0, v12    <- v3 = 0.25f * sum(wheelPositions), and v3 is NOT
        //                                           written again before the call, i.e. the wheel
        //                                           mean IS the lHandlingBodyOffset argument.
        //   0x826394E8  mr  r5, r25              <- r25 is PreparePhysical's own lrAABB parameter.
        //   0x82639550  lvx128 v4, r24, 0x40     <- r24 == lpDeformSpec; +0x40 == +64 ==
        //                                           StreamedDeformationSpec::mHandlingBodyDimensions
        //                                           (static_asserted in that header) == lHalfExtent.
        //   0x8263950C  lvx128 v1, r0, r29       <- r29 == lpEvent + 0x50 == mInitialVelocity.
        //   0x8263951C  lvx128 v2, r30, 0x60     <- lpEvent + 0x60 == mAngularVelocity.
        //   0x826394E0  addi  r4, r1, var_90     <- the local transform built from the spawn event.
        //
        // VERIFIER CATCH, CORRECTED 2026-08-11 (adversarial verify of this wave): the three
        // instructions the note above stopped short of were console BEHAVIOUR, not scaffolding,
        // and the first pass omitted both:
        //   0x8263949C  lvx128 v9, r0, r10       <- r10 = lpAttribs + 0x20 == mBaseAttribs.mCOMOffset
        //   0x826394D0  vaddfp v0, v9, v3        <- COM += wheelMean
        //   0x826394D4  stvx128 v0, r0, r10      <- WRITE-BACK into the attribs record (a `+=`,
        //                                           reproduced verbatim -- if the record is shared
        //                                           across spawns the console accumulates; that is
        //                                           the console's own semantics either way).
        //   0x82639520..48  row0*P.x + row1*P.y + row2*P.z + event.row3, P = the UPDATED COM
        //                   -> the r4 handed to Prepare is the event transform with its
        //                   TRANSLATION REPLACED by TransformPoint(event, COM) -- NOT
        //                   lpEvent->mInitialTransform verbatim.
        lpAttribs->mBaseAttribs.mCOMOffset =
            vpu::Add(lpAttribs->mBaseAttribs.mCOMOffset, lvWheelPosMean);      // @0x826394D4

        Matrix44Affine lSpawnTransform = lpEvent->mInitialTransform;
        lSpawnTransform.wAxis = vpu::TransformPoint(lpEvent->mInitialTransform,
                                                    lpAttribs->mBaseAttribs.mCOMOffset); // @0x82639548

        VehiclePhysics::Prepare(lSpawnTransform,
                                lpEvent->mInitialVelocity,
                                lpEvent->mAngularVelocity,
                                lvWheelPosMean,
                                lpDeformSpec->mHandlingBodyDimensions,
                                lrAABB,
                                lpAttribs,
                                lpWheelPositions,
                                lpafWheelRadii);
        // asm: `lvx128 v1, r0, r29` where r29 = lpEvent+0x50 = &lpEvent->mInitialVelocity -- the
        // post-Prepare SetWheelVelocities call passes the spawn event's initial velocity vector,
        // NOT a zero vector (Hex-Rays dropped this VMX128 register argument from the pseudocode).
        VehiclePhysics::SetWheelVelocities(lpEvent->mInitialVelocity);

        // Seed the freak-out fields. mOwnerID = *(event+8) = event->mCrasherID; the others zeroed.
        mOwnerID            = lpEvent->mCrasherID;                            // +5104
        mfFreakOutDirection = 0.0f;                                            // +5112
        mfFreakOutTime      = 0.0f;                                            // +5116
        mu8FreakOutState    = E_FREAK_OUT_STATE_OFF;                           // +5108
        return true;
    }

}
}

// FOLDED FROM TrafficPhysics_Construct.cpp
#include "GameSource/Physics/VehicleManager/VehiclePhysics/TrafficPhysics.h"
#include "GameSource/Physics/VehicleManager/SharedIO/BrnVehicleDriverControls.h"  // BrnPlayerDriverControls (Update's 72-byte copy)

#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT (Update's default arm)
#include "rw/math/vpu/vector3_operation.h"             // rw::math::vpu::Mult (the heavy-crash damping)

#include <cmath>    // std::pow (the vlogefp/vexptefp pair -> DampenAngularVelocity precedent)
#include <cstring>  // std::memcpy (the 0x48 control-block copy)

// =================================================================================================
// BrnPhysics::Vehicle::TrafficPhysics -- Construct + SetFreakedOut + Update.
//
// WHY THIS IS A SEPARATE TU FROM TrafficPhysics.cpp (the RaceCarPhysics_Construct.cpp /
// BrnSimpleVehiclePhysics_Construct.cpp precedent). TrafficPhysics.cpp cannot be mounted:
// PreparePhysical calls VehiclePhysics::Prepare, which is still declare-only. Everything that CAN
// be mounted lives here, and THIS file is on the build's source list.
// There is exactly ONE definition of each function in the tree. Update MOVED here from
// TrafficPhysics.cpp (it had to -- see the note above its body); it was not copied.
//
// Construct @0x8262E980 IS AN `.ida-exports` HOLE and was pulled first-hand. The X360 JSON set
// jumps 0x8262E848 (VehiclePhysics::UpdateEngine, which ends at 0x8262E97C) -> 0x8262EBE8
// (RaceCarPhysics::UpdateAftertouch), and headless IDA 9.3 on BURNOUT_X360_ARTIST.XEX.i64 shows the
// gap is one whole function, 0x8262E980..0x8262EBE8, 154 instructions, already named
// `BrnPhysics::Vehicle::TrafficPhysics::Construct`, with one prologue (`bl __savegprlr_28`) and one
// epilogue (`b __restgprlr_28`). Its only caller in the image is PhysicalTrafficManager::Construct
// @0x82636CA8 (the `bl` at 0x82636D80).
//
// The DecFIGS PS3 twin (0x6EB440, 47 instructions) exists too and agrees on the shape, but it is a
// month older and materially SHORTER -- it has neither the mbFrozen clear nor the second Reset call
// -- so everything below is written off the X360, with the PS3 used only where it disambiguates.
// =================================================================================================

namespace BrnPhysics
{
namespace Vehicle
{
    namespace vpu = rw::math::vpu;
    // The four freak-out FSM constants (moved here with Update, 2026-08-03; they were in
    // TrafficPhysics.cpp and Update is their only consumer).
    // RE-NAMED 2026-08-09 (crash/shunt wave): the gate's operand is splat(mpAttribs Mass .x)
    // -- the SAME +0x70 lane UpdateCrashing's mass regime reads -- vs flt_82019638 == 5000.0.
    // It is a heavy-vehicle MASS gate, not a speed gate.
    static const f32 KF_TRAFFIC_CONTROL_HALVE_MASS = 5000.0f;   // flt_82019638
    static const f32 KF_FREAKOUT_SPINOUT_TIMEOUT    = 4.0f;   // SPIN_OUT times out at 4.0s
    static const f32 KF_FREAKOUT_TURNROLL_MAX       = 2.0f;   // TURN_AND_ROLL window <= 2.0s
    static const f32 KF_FREAKOUT_SEVERITY_GATE      = 0.5f;   // entry gated on control-severity > 0.5

    // ---------------------------------------------------------------------------------------------
    // Construct  @0x8262E980  (154 instructions)
    //
    //   bl VehiclePhysics::Construct                                    @0x8262DBD0
    //   bl SimpleVehiclePhysics::Reset                                  @0x825D9A58
    //   stb r30(=0), 0x70(r31)                                          mbFrozen = false
    //   bl VehiclePhysics::Reset  with v1 = {0,0,0,0} built on the stack from flt_82001CC0 (0.0f)
    //   addi r9,r31,0x1070 ; lvx128 ; vrlimi128 v0,v127,2,0 ; stvx128   the +0x1070 LANE-Z insert
    //   addi r11,r31,0x1400 ; <CgsNumeric::Random::Construct inlined>   mRandom.Construct()
    //
    // THE MIDDLE THREE STATEMENTS ARE THE SAME THREE `VehiclePhysics::Construct` ITSELF ENDS
    // WITH, in the same order (0x8262DD14 / 0x8262DD2C / 0x8262DD3C) -- so this really does run them
    // a second time. That is not a mis-read of the caller: both `bl` targets were resolved
    // numerically (0x825D9A58 and 0x825FDD78) and both functions carry their own copy.
    //   The likeliest source is a 0-arg `VehiclePhysics::Reset()` overload that the X360 compiler
    //   inlined at both sites and never emitted out of line (the X360 has exactly one `Reset`
    //   symbol, the Vector3 one). The DecFIGS PS3 build HAS that overload out of line
    //   (._ZN10BrnPhysics7Vehicle14VehiclePhysics5ResetEv @0x6EAEC4) and its whole body is
    //   `SimpleVehiclePhysics::Reset(); Reset(Vector3(0));` -- **with no store to mbFrozen anywhere**
    //   (+0x60 in PS3 frame terms; the function makes no `stb` at all). So either the X360's copy of
    //   that overload also clears mbFrozen -- a merge-window delta -- or the clear is spelled out at
    //   both call sites. The binary cannot tell the two apart, and it does not matter: the observable
    //   sequence is identical either way. It is written out here statement for statement, the same
    //   way the committed VehiclePhysics::Construct writes it, rather than inventing a declaration
    //   for an overload this tree's VehiclePhysics.h does not have.
    // ---------------------------------------------------------------------------------------------
    void TrafficPhysics::Construct()
    {
        VehiclePhysics::Construct();

        // The 0-arg base overload (explicitly qualified because Reset(Vector3) hides it), the
        // unfreeze, then the full reset at zero velocity -- see the note above.
        SimpleVehiclePhysics::Reset();

        mbFrozen = false;                       // +0x70  (ExternallySimulatedBody frame +0x60)

        const Vector3 lvZero(0.0f, 0.0f, 0.0f);
        Reset(lvZero);

        // LANE-Z-ONLY insert, read-modify-write: `lvx128 v0 ; vrlimi128 v0,v127,2,0 ; stvx128 v0`.
        // Mask 2 is lane z under the 8/4/2/1 == x/y/z/w convention, and the PS3 twin does the same
        // lane with `vperm` over VectorPermuteConstant<0,1,6,3> (x, y, SECOND-operand z, w). Every
        // other lane of the register survives.
        mvTimeSinceHardLanding_SteeringOverride_CarCarResponse_SecondsSinceLastWallContact.mV.z = 0.0f;

        // +0x1400. The X360 INLINES CgsNumeric::Random::Construct here; the inline is that function
        // statement for statement -- default seed 0xC87CD8C91AD0891B, ring slot 0 set to exactly
        // 1.0f, then SEVEN AddRandomFloatToBuffer() refills (each: bits = 1.0f | (oldSeedHigh >> 9)
        // via `inslwi rX, hi, 23, 9` into a `lis 0x3F80` base, seed = seed * 0x5851F42D4C957F2D + 1,
        // index = (index+1) & 7, `stwx` at index*4), then one final index bump. That asymmetric
        // 1-then-7-then-bump shape is what identifies the callee: it is CgsRandom.h's committed
        // Construct() and nothing else.
        mRandom.Construct();
    }

    // ---------------------------------------------------------------------------------------------
    // SetFreakedOut  @0x825B8948  (18 instructions)
    //
    //   stfs f1, 0x13F8(r3)                      mfFreakOutDirection = lfDirection
    //   lfs  f0, flt_82FB8384 ; fcmpu f2, f0 ; ble -> state 3
    //   li   r9, 0x6C0 ; lvx128 v0, r3, r9       mfSpeedMPH
    //   lfs  20.0f ; stw 0,0,0 ; lvx128 v13 ; vspltw v13,v13,0
    //   vcmpgtfp. v0, v0, v13 ; mfocrf r11,2 ; extrwi r11,r11,1,24
    //                                            CR6 bit 0 == "ALL FOUR lanes greater"
    //   li r11, 2 ; bne -> keep 2 ; else li r11, 3
    //   stb  r11, 0x13F4(r3)                     mu8FreakOutState
    //
    // THE PARAMETER ORDER IS THE ASM'S, NOT A GUESS: f1 is the value stored into
    // mfFreakOutDirection and f2 is the value compared against the (120 mph)^2 gate. The call site
    // in Update @0x82639878 loads f1 from a stack local and f2 from one of the two `.data` tuning
    // floats, which is why the second parameter is named for what it is measured against.
    //
    // THE STATE NEVER COMES OUT AS INITIAL OR OFF. Both branches end in TURN_AND_ROLL (2) or
    // SPIN_OUT (3) -- there is no path to 0 or 1 here -- so the "freaked out" flag IsFreakedOut()
    // reads is always set by this call. That is the console's behaviour, not a simplification.
    //
    // FLAG (VMX all-lane compare): `vcmpgtfp.` + CR6 bit 0 tests all four lanes of the +0x6C0
    // register against a splat of 20.0f. mfSpeedMPH is a VecFloat whose lanes the physics keeps
    // uniform (SimpleVehiclePhysics::Reset zeroes the whole register; UpdateHandBrake and AddSlam
    // both read it as one scalar), so the all-lane test and the .x test agree; .x is written here
    // because it is the value the rest of the tree reads by name.
    // ---------------------------------------------------------------------------------------------
    // ---------------------------------------------------------------------------------------------
    // SetCrashingFromCheck  (DWARF TrafficPhysics.h:66; inlined into PhysicalTrafficVehicle::
    // OnChecked @0x8261E444..0x8261E47C -- the ONLY copy in the ARTIST image). Landed 2026-09-02
    // (traffic crash wave): the tree used to arm SetCrashing() and drop the fold as a FLAG.
    //
    //   0x8261E444  bl GetFullTraffic                 ; r3 = this (the full TrafficPhysics)
    //   0x8261E448  bl VehiclePhysics::SetCrashing    ; the NON-virtual base call (a direct bl)
    //   0x8261E44C  vspltisw v0,1 ; vcfsx v0,v0,1     ; GetVecFloat_Half (the body multiplies the passed speed by it)
    //   0x8261E450  addi r11, r3, 0x50                ; &mLinearVelocity
    //   0x8261E458  lvx128 v12, [r11]                 ; v   = mLinearVelocity
    //   0x8261E45C  vmulfp128 v13, v126, v0           ; min = speed.w * 0.5   (passed speed * Half)
    //   0x8261E464  vmsum3fp128 v0, v127, v0          ; d   = dot3(dir, v)
    //   0x8261E468  vmulfp128 v11, v127, v0           ; dir * d
    //   0x8261E46C  vmaxfp v0, v0, v13                ; a   = max(d, min)
    //   0x8261E470  vsubfp v13, v12, v11              ; perp = v - dir*d
    //   0x8261E474  stvx128 v13, [r11]                ; (intermediate store, kept)
    //   0x8261E478  vmaddfp128 v13, v127, v0, v13     ; v = dir * a + perp   (VMX128: vD = vA*vB + vD)
    //   0x8261E47C  stvx128 v13, [r11]
    //
    // i.e. the checked car goes CRASHING and its velocity component along the checker's heading is
    // floored at half the checker's speed. v126/v127 are the caller's
    // splat(w) / xyz of RaceCarPhysics::mNormLinearVelocityMag (+0x1340).
    // ---------------------------------------------------------------------------------------------
    void TrafficPhysics::SetCrashingFromCheck(Vector3 lRaceCarDirection, VecFloat lvfRaceCarSpeed)
    {
        VehiclePhysics::SetCrashing();                                     // 0x8261E448

        // DWARF TrafficPhysics.cpp:386 `VecFloat lvfSpeedInRaceCarDirection`; call order Dot, GetVecFloat_Half,
        // -=, *, *, Max<VecFloat>, *, += (three statements: 0x8261E464..0x8261E47C).
        VecFloat lvfSpeedInRaceCarDirection = rw::math::vpu::Dot(lRaceCarDirection, mLinearVelocity);
        mLinearVelocity -= lRaceCarDirection * lvfSpeedInRaceCarDirection;
        lvfSpeedInRaceCarDirection = rw::math::vpu::Max(lvfSpeedInRaceCarDirection, lvfRaceCarSpeed * rw::math::vpu::GetVecFloat_Half());
        mLinearVelocity += lRaceCarDirection * lvfSpeedInRaceCarDirection;
    }

    void TrafficPhysics::SetFreakedOut(f32 lfDirection, f32 lfSeveritySpeedSquared)
    {
        mfFreakOutDirection = lfDirection;                                   // +0x13F8

        EFreakOutState leState = E_FREAK_OUT_STATE_SPIN_OUT;
        if (lfSeveritySpeedSquared > KF_FREAKOUT_MIN_CLOSING_MPS_FOR_ROLLING_SQ &&
            mfSpeedMPH.mV.x > KF_FREAKOUT_MIN_MPH_FOR_ROLLING)
        {
            leState = E_FREAK_OUT_STATE_TURN_AND_ROLL;
        }

        mu8FreakOutState = static_cast<u8>(leState);                         // +0x13F4
    }

    // ---------------------------------------------------------------------------------------------
    // Update  @0x82639590  RECONCILED FULL 2026-08-09 (crash/shunt wave; 457 insns read
    // line by line -- every flagged stand-in below is gone).
    //
    // WHY THIS BODY IS IN THE **MOUNTED** TU RATHER THAN NEXT TO PreparePhysical. It is
    // `virtual`, and it is the only virtual TrafficPhysics introduces. Folding
    // `PhysicalTrafficManager::maFullTrafficPhysics[20]` to the real class (2026-08-03) put this
    // class's vtable on the link's critical path -- BrnPhysicsModule.obj emits the constructor chain
    // that seats twenty vptrs -- and a vtable needs a DEFINITION of every slot. The measured link
    // said so in exactly one line:
    //     BrnPhysicsModule.obj : error LNK2001: unresolved external symbol
    //       ?Update@TrafficPhysics@Vehicle@BrnPhysics@@UEAAXMMPEBU...
    // That is faithful, not incidental: the console constructor @0x827E42E8 writes those vtables
    // too. Both VehiclePhysics callees (UpdateShunt / UpdateCrashing) are now BODIED in
    // VehiclePhysics.cpp.
    //
    // What the 2026-08-03 slice had WRONG, all settled off the asm this wave:
    //   * "speed > 5000" -- the gate reads splat(mpAttribs Mass .x) > 5000.0 [flt_82019638]: a
    //     MASS gate (heavy traffic), and it halves GAS always + BRAKE only in gear 0
    //     (`lwz 0xFC0` == mEngine.mu8CurrentGear word, reverse/neutral) -- not throttle+steer.
    //   * the control mirrors were inert locals -- the real body memcpy's the 72-byte block and
    //     the FSM WRITES the copy (mfGas/mfBrake/mfSteering/mfHandBrake), which then feeds the
    //     shared solvers.
    //   * missed entirely: mLastLinearVelocity (+0x13B0) and mPreviousTransform (+0x1370, four
    //     stvx128 rows) are snapshotted every frame (asm 0x8263964C..0x8263968C).
    //   * the FSM severity is the copy's mfHandBrake channel (the traffic driver packs its
    //     severity there), the direction handed to SetFreakedOut is the copy's mfSteering, and
    //     every case writes the wheel-friction multiplier register (+0xFD0,
    //     mvfWheelFrictionLinearMultiplier).
    //   * UpdateShunt receives the COPY + the dt splat (v1), not the caller's block.
    //   * before UpdateCrashing, a crashing HEAVY car (mass >= 3500 [unk_82FB9300 <- init thunk
    //     @0x82C5CF18]) gets an extra exponential damping pair: v *= 0.99^(60*dt) on both
    //     velocity registers (bases unk_82FB9100/unk_82FB9BD0 <- flt_820224B0 == 0.99, thunks
    //     @0x82C5CEBC/@0x82C5CEE0; the 60.0 is flt_82092BC4). std::pow per the
    //     DampenAngularVelocity precedent (the console inlines the vlogefp/vexptefp polynomial).
    //   * UpdateCrashing receives the REAL pass-through args (r5 camera, the copy, r7/r8/r9
    //     bools verbatim) -- not null/false stand-ins.
    // ---------------------------------------------------------------------------------------------
    void TrafficPhysics::Update(f32 lfTimeStep, f32 lfUnused, const Matrix44Affine* lpCameraMatrix,
                                const BrnPlayerDriverControls* lpControls, bool lbImpactTime,
                                bool lbPlayerAftertouchForceAdditive, bool lbShowtimeAllowed)
    {
        // The traffic heavy-crash damping bank (image-recovered; see the banner).
        static const f32 KF_DAMP_RATE_SCALE             = 60.0f;     // flt_82092BC4
        // The TURN_AND_ROLL wheel-friction multiplier: the console lazily splats flt_82004744 ==
        // 0.2 into unk_82FBA2C0 behind the dword_82FBA2D0 bit-0 latch; the latch is a
        // static-init idiom with no observable state, so the constant lands directly.
        static const f32 KF_TURNROLL_WHEEL_FRICTION     = 0.2f;      // flt_82004744

        (void)lfUnused;   // the f2 slot is never read (its first mention is the FSM's own load)

        const VecFloat lvfTimeStep(lfTimeStep);

        // 0x826395A8..0x826395C8: the 72-byte control block, copied so the FSM's writes do not
        // corrupt the caller's input. The COPY is what feeds UpdateShunt/UpdateCrashing.
        BrnPlayerDriverControls lCopy;
        std::memcpy(&lCopy, lpControls, sizeof(BrnPlayerDriverControls));

        // --- the heavy-vehicle control halving (asm 0x826395CC..0x82639648) ---
        {
            const f32 lfMass =
                mpAttribs->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.mV.x;
            if (lfMass > KF_TRAFFIC_CONTROL_HALVE_MASS)          // vcmpgtfp vs 5000.0
            {
                lCopy.mfGas *= 0.5f;                             // flt_82001DA0
                if (mEngine.GetGear() == 0)               // lwz 0xFC0 == 0 (rev/neutral)
                    lCopy.mfBrake *= 0.5f;
            }
        }

        // --- the per-frame previous-state snapshots (asm 0x8263964C..0x8263968C) ---
        mLastLinearVelocity = mLinearVelocity;                   // stvx -> +0x13B0
        mPreviousTransform  = mTransform;                        // 4x stvx -> +0x1370..+0x13A0

        // --- the freak-out FSM (mu8FreakOutState @ +0x13F4; asm 0x82639690..0x826398B8) ---
        // The LCG-draw archaeology (the divide-by-101 magic reciprocal, the RandomUInt inline)
        // is unchanged from the 2026-08-03 correction -- see git history; the draw is
        // `RandomUInt() % 101 >= 50`.
        f32 lfNewFreakOutTime = 0.0f;
        switch (mu8FreakOutState)
        {
        case E_FREAK_OUT_STATE_OFF:
        {
            // Entry (asm 0x826397F8..0x82639898): the severity channel is the COPY's
            // mfHandBrake (+0xC -- the traffic driver packs its severity there); the direction
            // handed to SetFreakedOut is the COPY's mfSteering (var_80 == copy+0x10).
            if (lCopy.mfHandBrake > KF_FREAKOUT_SEVERITY_GATE)   // fcmpu vs 0.5
            {
                const u32 luDraw = mRandom.RandomUInt();
                SetFreakedOut(lCopy.mfSteering,
                              (luDraw % 101u) >= 50u ? KF_FREAKOUT_TRAFFIC_IF_HANDBRAKE_CLOSINGSPEEDSQ_SPIN
                                                     : KF_FREAKOUT_TRAFFIC_IF_HANDBRAKE_CLOSINGSPEEDSQ_ROLL);
                if (!IsCrashing())                               // lbz +0x710 == 0
                    SetCrashing();                               // vcall +0x08
            }
            // Both legs converge on loc_8263989C: full wheel friction + a ZEROED timer.
            {
                const VecFloat lAggregateValue(1.0f);
                mvfWheelFrictionLinearMultiplier = lAggregateValue;
            }   // +0xFD0
            lfNewFreakOutTime = 0.0f;                            // flt_82001CC0
            break;
        }
        case E_FREAK_OUT_STATE_INITIAL:
            // INITIAL -> SPIN_OUT immediately; if not already crashing, fire the crash virtual.
            mu8FreakOutState = E_FREAK_OUT_STATE_SPIN_OUT;       // stb 3 -> +0x13F4
            {
                const VecFloat lAggregateValue(1.0f);
                mvfWheelFrictionLinearMultiplier = lAggregateValue;
            }
            if (!IsCrashing())
                SetCrashing();
            lfNewFreakOutTime = mfFreakOutTime + lfTimeStep;
            break;

        case E_FREAK_OUT_STATE_TURN_AND_ROLL:
            // asm 0x8263972C..0x826397B0: steer to the stored freak-out direction, handbrake
            // hard on, wheel friction down to 0.2; full gas only inside the 2.0 s window.
            lCopy.mfSteering  = mfFreakOutDirection;             // stfs +0x13F8 -> copy+0x10
            lCopy.mfHandBrake = 1.0f;                            // flt_82001C98 -> copy+0xC
            {
                const VecFloat lAggregateValue(KF_TURNROLL_WHEEL_FRICTION);
                mvfWheelFrictionLinearMultiplier = lAggregateValue;
            }
            if (mfFreakOutTime < KF_FREAKOUT_TURNROLL_MAX)       // fcmpu vs 2.0 [flt_82001D9C]
                lCopy.mfGas = 1.0f;
            lfNewFreakOutTime = mfFreakOutTime + lfTimeStep;
            break;

        case E_FREAK_OUT_STATE_SPIN_OUT:
            // asm 0x826396E0..0x82639728: times out at 4.0 s; steer to the freak-out direction
            // with gas AND brake pinned to 1 (not "throttle+steer" as the old slice had it).
            if (mfFreakOutTime > KF_FREAKOUT_SPINOUT_TIMEOUT)    // fcmpu vs 4.0 [flt_8208FA0C]
                mu8FreakOutState = E_FREAK_OUT_STATE_OFF;
            lCopy.mfSteering = mfFreakOutDirection;
            lCopy.mfBrake    = 1.0f;
            lCopy.mfGas      = 1.0f;
            {
                const VecFloat lAggregateValue(1.0f);
                mvfWheelFrictionLinearMultiplier = lAggregateValue;
            }
            lfNewFreakOutTime = mfFreakOutTime + lfTimeStep;
            break;

        default:
            CGS_ASSERT_AT(false, "false", CGS_ARTIST_TRAFFICPHYSICS_FILE, 284);   // the X360 asserts on an out-of-range state
            lfNewFreakOutTime = mfFreakOutTime + lfTimeStep;
            break;
        }
        mfFreakOutTime = lfNewFreakOutTime;   // stfs -> +0x13FC (the common tail)

        // The shared shunt solver -- the SAME entry the player uses -- fed the COPY and the dt
        // splat (asm 0x826398B4..0x826398CC: r4 = &copy, v1 = dt).
        VehiclePhysics::UpdateShunt(&lCopy, lvfTimeStep);

        // --- the heavy-traffic crash damping (asm 0x826398D0..0x82639C84) ---
        // While crashing AND heavy (mass >= 3500), both velocity registers decay by
        // 0.99^(60*dt) -- the inlined vlogefp/vexptefp pair, landed as std::pow over the
        // image-recovered constants (see the banner).
        if (IsCrashing())
        {
            const f32 lfMass =
                mpAttribs->mBaseAttribs.mvMass_TimeForFullBrakeRecip_MaxSpeed_DownForce.mV.x;
            if (lfMass >= KVF_MASS_TO_DAMP_MOTION.mV.x)        // vcmpgefp
            {
                const f32 lfLinearFactor =
                    std::pow(KVF_LINEAR_DRAG.mV.x, KF_DAMP_RATE_SCALE * lfTimeStep);
                const f32 lfAngularFactor =
                    std::pow(KVF_ANGULAR_DRAG.mV.x, KF_DAMP_RATE_SCALE * lfTimeStep);
                mLinearVelocity  = vpu::Mult(mLinearVelocity,  lfLinearFactor);    // stvx +0x50
                mAngularVelocity = vpu::Mult(mAngularVelocity, lfAngularFactor);   // stvx +0x60
            }
        }

        // The shared crash solver with the REAL pass-through arguments (asm 0x82639C88..
        // 0x82639CA4: r5 = incoming camera, r6 = &copy, r7/r8/r9 = the incoming bools).
        VehiclePhysics::UpdateCrashing(lfTimeStep, lpCameraMatrix, &lCopy, lbImpactTime,
                                       lbPlayerAftertouchForceAdditive, lbShowtimeAllowed);
    }
}
}
