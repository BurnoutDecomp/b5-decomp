#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.h"
#include "GameSource/Physics/VehicleManager/BrnVehicleConstants.h"            // KVF_MAX_BUCKLE_ANGLE_CRASHING / KAVF_WHEEL_TWIST_DIRECTIONS (crash arm)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/VehicleAttribs.h"  // the full VehicleAttribs (SwitchAttribs reads its base/suspension lanes)
#include "GameSource/AttribSys/Generated/classes/burnoutcarasset.h"           // the car-asset wrapper (SetAttributes' key chase)
#include "GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h"    // the handling wrapper + its checked copy ctor
#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"              // CgsGeometric::Box::Set

#include "GameShared/GameClasses/Core/CgsAssert.h"     // CGS_ASSERT_AT, CGS_FAIL_STREAM_AT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                     // CgsDev::Log::gpDebugPrint, gxMessageFilterFlags
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModule.h"        // AttribSysModule::GetVaultArray
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysVaultArray.h"    // operator<<(StrStreamBase&, const VaultArray&)
#include <cmath>                                        // std::sqrt (AddTractionPoint's line distance)
#include "rw/math/vpu/vector3_operation.h"             // rw::math::vpu::{IsValid, operator+/-, Mult, Dot}
#include "rw/math/vpu/matrix44affine_operation.h"      // rw::math::vpu::IsValid(Matrix44Affine) (Prepare's :98 assert)
#define CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/BrnSimpleVehiclePhysics.cpp"
// BrnPhysics::Vehicle::SimpleVehiclePhysics -- the 3 functions owned by the BrnPhysics-bodies
// group. The X360 build is VMX128 inline asm; these are the DE-SIMD'd named-member equivalents
// (no __asm), recovered store-for-store from the asm at 0x825BF158 / .618 / .870.
//
// COM-offset transform identity (used by both graphics-transform funcs): the physics body's
// mTransform pivots about the centre of mass; the graphics mesh pivots about the model origin.
// The two differ by the COM offset rotated into world space by the transform's rotation basis:
//
//     comWorld = mTransform.xAxis * com.x + yAxis * com.y + zAxis * com.z
//
// (the vmul + two vmaddfp chain in the asm). Graphics = physics with comWorld SUBTRACTED from
// the translation; Set = physics with comWorld ADDED back.
#define CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\vehiclephysics\\BrnSimpleVehiclePhysics.h"
#define CGS_ARTIST_FILE_WHEEL_H "..\\..\\..\\GameSource\\Physics/VehicleManager/VehiclePhysics/Wheel.h"
namespace BrnPhysics
{
namespace Vehicle
{
    namespace vpu = rw::math::vpu;

    // DWARF BrnSimpleVehiclePhysics.cpp:32 / :33: two namespace-scope VecFloat constants, set by dynamic initialisers
    // (ARTIST _cinit 0x82CD1878 / 0x82CD187C: lfs flt_82004F5C / flt_8209AE88, vspltw, stvx128). SwitchAttribs 0x82601978
    // and SetAttributes 0x826020A0 read both: the first is the mass handed to Wheel::SwitchAttribs / Prepare, the second
    // floors the suspension's downward travel (vmaxfp).
    const VecFloat KVF_WHEELMASS(30.0f);                // :32 0x82FB8BB0 <- flt_82004F5C
    const VecFloat KVF_WHEELONGROUNDTHRESHOLD(0.025f);  // :33 0x82FB8440 <- flt_8209AE88

    // m/s -> MPH. The console constant is flt_830180B0, whose static initialiser is a DIVISION
    // (0x82C6D0C0: f0 = flt_82001C98 == 1.0f, f13 = flt_82F31928 == 0.447039992f, `fdivs`), i.e.
    // 1 / 0.44704 == 2.2369363f. VehiclePhysics.cpp homes the same value under KF_MPS_TO_MPH with
    // that derivation written out; it is TU-static there, so the same literal is re-stated here
    // rather than reached across a translation unit. Prepare @0x8262FC10 loads it by symbol.

    // Rotate the (model-space) COM offset into world space by the matrix's 3x3 basis.
    static Vector3 RotateCOMOffsetToWorld(const Matrix44Affine& lrTransform, const Vector3& lrCOMOffset)
    {
        // xAxis*com.x + yAxis*com.y + zAxis*com.z with the offset's lanes splatted (vspltw): ARTIST evaluates
        // the y product first (vmulfp) and folds the x and z products in with vmaddfp (0x825BF424..0x825BF44C).
        return lrTransform.xAxis * lrCOMOffset.GetX() + lrTransform.yAxis * lrCOMOffset.GetY()
             + lrTransform.zAxis * lrCOMOffset.GetZ();
    }

    // ---------------------------------------------------------------------------------------
    // GetGraphicsVehicleTransform  @0x825BF158
    //   asserts attribs valid + mTransform finite + COM finite, copies mTransform into the
    //   result, then subtracts the world-space COM offset from the translation row, and
    //   asserts the produced transform is finite.
    // ---------------------------------------------------------------------------------------
    Matrix44Affine SimpleVehiclePhysics::GetGraphicsVehicleTransform() const
    {
        // The asserts name BrnSimpleVehiclePhysics.h lines 356..358 and 367 (0x825BF188 / 0x825BF350 /
        // 0x825BF3DC / 0x825BF5F4): a header-inline body in the original.
        CGS_ASSERT_AT(GetSimpleAttribs()->IsValid(), "GetSimpleAttribs()->IsValid()",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 356);
        CGS_ASSERT_AT(vpu::IsValid(mTransform), "RwMathVPU::IsValid( mTransform )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 357);
        CGS_ASSERT_AT(vpu::IsValid(GetSimpleAttribs()->mCOMOffset),
                      "RwMathVPU::IsValid( GetSimpleAttribs()->mCOMOffset )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 358);

        Matrix44Affine lTransform = mTransform;
        lTransform.wAxis -= mTransform.xAxis * GetSimpleAttribs()->mCOMOffset.X()
                            + mTransform.yAxis * GetSimpleAttribs()->mCOMOffset.Y()
                            + mTransform.zAxis * GetSimpleAttribs()->mCOMOffset.Z();

        CGS_ASSERT_AT(vpu::IsValid(lTransform), "RwMathVPU::IsValid( lTransform )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 367);
        return lTransform;
    }

    // ---------------------------------------------------------------------------------------
    // SetGraphicsVehicleTransform  @0x825BF618
    //   asserts the incoming graphics transform is finite, copies it into mTransform, then adds
    //   the world-space COM offset (rotated by the INCOMING transform's basis) back into the
    //   translation row -- the inverse of GetGraphicsVehicleTransform.
    // ---------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::SetGraphicsVehicleTransform(Matrix44Affine::InParam lTransform)
    {
        CGS_ASSERT_AT(vpu::IsValid(lTransform), "RwMathVPU::IsValid( lTransform )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 385);

        mTransform = lTransform;
        mTransform.wAxis += mTransform.xAxis * GetSimpleAttribs()->mCOMOffset.X()
                            + mTransform.yAxis * GetSimpleAttribs()->mCOMOffset.Y()
                            + mTransform.zAxis * GetSimpleAttribs()->mCOMOffset.Z();
    }

    // ===========================================================================================
    //  C11_simple_traffic_attribs group -- the tractable SimpleVehiclePhysics body set.
    //  The X360 originals are VMX128 inline asm; these are the de-SIMD'd named-member equivalents.
    // ===========================================================================================

    // -------------------------------------------------------------------------------------------
    // Construct @0x826203E8 -- RE-MERGED 2026-08-09 (attribs-setup wave), exactly per the
    // split TU's own contract ("TO RE-MERGE: body SimpleVehicleAttribs::Construct, then move
    // this body back and delete the TU"). SimpleVehicleAttribs::Construct @0x825E6580 is now
    // BODIED in VehicleAttribs.cpp (every constant image-read), so the 2026-08-02 build-mechanics
    // split (BrnSimpleVehiclePhysics_Construct.cpp, never mounted) is retired. The body below is
    // the split TU's, byte-identical.
    //
    //   base Construct, Wheel::Clear each of the 4 wheels (the do/while walks +304 stride 224
    //   until Wheel::Clear returns the sentinel), SimpleVehicleAttribs::Construct, zero
    //   mHandlingBodyOffset(+1680)/mHalfExtent(+1696), reset mAboveGroundTestResult, then run
    //   the source-level zero-argument Reset wrapper (Vector3 zero reset + frozen clear).
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::Construct()
    {
        // The X360 calls the DIRECT base's Construct on the base subobject (`this+16`):
        // `bl BrnPhysics__ExternalPhysicsBody__Construct`.
        ExternalPhysicsBody::Construct();
        for (int liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            maWheels[liWheel].Clear();
        mSimpleAttribs.Construct();

        // DWARF's call list names Vector3::SetZero (not an assignment from a zero constant): ARTIST stores the
        // vspltisw zero register straight to +0x690 / +0x6A0 (0x82620454 / 0x8262045C).
        mHandlingBodyOffset.SetZero();                           // +0x690
        mHalfExtent.SetZero();                                   // +0x6A0

        // 0x82620454..0x8262047C initialises the above-ground result at +0x570.  These are not
        // AABB stores: +0x590/+0x594/+0x596/+0x598 are the distance, tag halves and valid byte.
        mAboveGroundTestResult.Reset();
        Reset();
        mbFrozen = false;   // DWARF ExternallySimulatedBody.h:134 (protected); ARTIST 0x8262047C `stb 0, 0x70(r31)`
    }

    // -------------------------------------------------------------------------------------------
    // Destruct  @0x826206D0
    //   base Destruct, the same Wheel::Clear loop, Reset, *(+112)=0.
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::Destruct()
    {
        ExternalPhysicsBody::Destruct();
        for (int liWheel = 0; liWheel < eNumDrivenWheels; ++liWheel)
            maWheels[liWheel].Clear();
        Reset();
        mbFrozen = false;   // ARTIST 0x8262071C `stb 0, 0x70(r31)`
    }

    // -------------------------------------------------------------------------------------------
    // Reset(Vector3)  @0x825D9A58
    //   if !mSimpleAttribs.IsValid() (`lbz this+0x684`, exactly +0x5A0+0xE4) Wheel::Reset each
    //   wheel; then zero maLocalTractionPoints[0..3]
    //   (+1328/+1344/+1360/+1376), splat mfSpeedMPH(+1728) to 0, and clear the crash bools
    //   (+1808 mbCrashing, +1809 mbStartedFatallyCrashing, +1812 mbMinWheelDistValid,
    //   +1813 mbAnyWheelsDetatched).
    //
    // The four 16-byte stores at +1328/+1344/+1360/+1376 were
    // FLAGGED here as "the body's velocity / angular-velocity / transform-delta scratch
    // registers" and reproduced as `mLinearVelocity = 0; mAngularVelocity = 0;
    // mWheelPlanePosAndHeight = 0;`. All THREE of those were INVENTED STORES -- this function
    // touches none of those members -- and the four members it does clear were left out.
    //
    // 1328 == 0x530, and the asm is `li r9,0x530 ; li r8,0x540 ; li r7,0x550 ; li r6,0x560` with
    // four `stvx128 v0(==0), r31, rX`: four consecutive 16-byte slots at stride 16 starting at
    // +0x530. That is exactly `Vector3 maLocalTractionPoints[4]` (BrnSimpleVehiclePhysics.h:190,
    // DWARF :359). Two independent witnesses:
    //   * VehiclePhysics.h's own map already records "maLocalWheelPositions +0x530 ->
    //     SimpleVehiclePhysics::maLocalTractionPoints", and StoreLocalWheelPositions writes
    //     +0x530/+0x540/+0x550/+0x560;
    //   * VehiclePhysics::Reset @0x825FDD78 (pulled from the .i64 this wave) zeroes the SAME four
    //     addresses with the same `li 0x530/0x540/0x550/0x560` idiom, alongside its own separate
    //     clears -- and it does NOT touch mLinearVelocity (base+0x40 == this+0x50) either.
    // mWheelPlanePosAndHeight is +1712 (0x6B0); the only register in that neighbourhood this
    // function writes is +0x6C0 == mfSpeedMPH, which was already correct.
    //
    // This mattered: Reset is on the car-placement path, and zeroing mLinearVelocity /
    // mAngularVelocity there destroys the velocity the caller is resetting the car WITH
    // (VehiclePhysics::Reset takes the velocity as its argument and re-publishes it).
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::Reset(Vector3 lInitialVelocity)
    {
        // The parameter is part of the DecFIGS-mangled source signature and Breaker ABI, but is
        // dead in this build: @0x825D9A80 constructs its own zero before every Wheel::Reset.
        (void)lInitialVelocity;

        if (!mSimpleAttribs.IsValid())                  // lbz this+0x684
        {
            // ARTIST 0x825D9A84..0x825D9AB0: four calls, one per wheel, not a loop.
            maWheels[eFrontLeftWheel].Reset(rw::math::vpu::GetVector3_Zero());
            maWheels[eFrontRightWheel].Reset(rw::math::vpu::GetVector3_Zero());
            maWheels[eRearLeftWheel].Reset(rw::math::vpu::GetVector3_Zero());
            maWheels[eRearRightWheel].Reset(rw::math::vpu::GetVector3_Zero());
        }

        // DWARF's call list for Reset(Vector3) names four Vector3::SetZero instances (and VecFloat::operator= for the speed).
        maLocalTractionPoints[eFrontLeftWheel].SetZero();    // +0x530
        maLocalTractionPoints[eFrontRightWheel].SetZero();   // +0x540
        maLocalTractionPoints[eRearLeftWheel].SetZero();     // +0x550
        maLocalTractionPoints[eRearRightWheel].SetZero();    // +0x560

        mfSpeedMPH = 0.0f;   // +0x6C0

        mbCrashing               = false;               // +1808
        mbStartedFatallyCrashing = false;               // +1809
        mbMinWheelDistValid      = false;               // +1812
        mbAnyWheelsDetatched     = false;               // +1813
    }

    // DecFIGS @0x6D8824.  Breaker inlines this wrapper in Construct @0x82620430..47C and
    // Destruct @0x8262070C..718: splat zero into v1, call @0x825D9A58, clear +0x70.
    void SimpleVehiclePhysics::Reset()
    {
        Reset(rw::math::vpu::GetVector3_Zero());
        SetFrozen(false);
    }

    // DecFIGS @0x6B4400 is an emitted empty body. UpdatePostSimulation is deliberately
    // non-virtual; full-physics callers select the VehiclePhysics implementation statically.
    void SimpleVehiclePhysics::UpdatePostSimulation(VecFloat lvfTimeStep)
    {
        (void)lvfTimeStep;
    }

    // -------------------------------------------------------------------------------------------
    // SetAboveGroundTestResult(Vector3,Vector3,u16,u16)  @0x82602880
    //   asserts the position + normal are finite (debug), stores the position at +348
    //   (mAboveGroundTestResult.mIntersectionPosition), the normal at +364
    //   (mIntersectionNormal), the two tag halfwords at +714/+715 (mCollisionTag), derives the
    //   vertical distance = (test position - normal-lane1 splat).y stored at +356, then sets the
    //   valid flag (+1432). FLAG: the +356 distance store reproduces the asm `vsubfp v0,v0(@+64),v13`
    //   exactly; the +64 source is a vehicle-relative reference height -- pinned BY NAME as
    //   mfVerticalDistance, value = the y delta the asm computes.
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::SetAboveGroundTestResult(Vector3 lLineTestResultPosition, Vector3 lLineTestResultNormal,
                                                        u16 luMaterialTag, u16 luGroupTag)
    {
        CGS_ASSERT_AT(vpu::IsValid(lLineTestResultPosition), "RwMathVPU::IsValid( lLineTestResultPosition )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 607);
        CGS_ASSERT_AT(vpu::IsValid(lLineTestResultNormal),   "RwMathVPU::IsValid( lLineTestResultNormal )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 608);

        // DWARF :610 lLineStart / :611 lLineEnd / :612 lfVerticalDistanceToRoad: the ray runs from the car's world
        // position (mTransform.wAxis, `lvx128 v0, this, 0x40`) down to the hit, and the vertical distance is the
        // difference of their Y lanes (operator-<VectorAxisY, VectorAxisY>, read back through the VecFloat float
        // conversion: ARTIST's `vsubfp` result goes through the stack slot at 0x60).
        Vector3 lLineStart;
        Vector3 lLineEnd;
        GetAboveGroundTestLine(lLineStart, lLineEnd);
        f32 lfVerticalDistanceToRoad = lLineStart.Y() - lLineTestResultPosition.Y();
        mAboveGroundTestResult.SetValidResult(lLineTestResultPosition, lLineTestResultNormal,
                                              lfVerticalDistanceToRoad, luMaterialTag, luGroupTag);
    }

    // The base vtable's first slot is the ICF-folded zero-return implementation.  DecFIGS names
    // it at BrnSimpleVehiclePhysics.cpp:768; VehiclePhysics overrides it with @0x825D4028.
    VecFloat SimpleVehiclePhysics::GetSteeringAngle() const
    {
        return rw::math::vpu::GetVecFloat_Zero();   // 0x825B8E98
    }

    // -------------------------------------------------------------------------------------------
    // ClearCrashing  @0x825B8EA8  -- clear the crash master flag + the fatal-crash latch.
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::ClearCrashing()
    {
        mbCrashing               = false;   // +1808
        mbStartedFatallyCrashing = false;   // +1809
    }

    // -------------------------------------------------------------------------------------------
    // SetCrashing @0x825D98F0.  Arm the two car-level latches, clear each wheel's accumulated
    // torque/broken-adhesive state and match its angular speed to the body's forward speed.
    // -------------------------------------------------------------------------------------------
    void SimpleVehiclePhysics::SetCrashing()
    {
        mbCrashing         = true;    // +0x710
        mbCrashedThisFrame = true;    // +0x713

        VecFloat lvfRoadLongSpeed = vpu::Dot(mLinearVelocity, mTransform.zAxis);
        maWheels[eFrontLeftWheel].SetVelocity(lvfRoadLongSpeed);
        maWheels[eFrontRightWheel].SetVelocity(lvfRoadLongSpeed);
        maWheels[eRearLeftWheel].SetVelocity(lvfRoadLongSpeed);
        maWheels[eRearRightWheel].SetVelocity(lvfRoadLongSpeed);
    }
    // ===========================================================================================
    //  SimpleVehiclePhysics::AddTractionPoint   @0x825D9608  (185 insns)
    // ===========================================================================================
    // this had sat in this header's BLOCKED list as
    // "deep VMX whose math cannot be faithfully reproduced BY NAME"; the claim was UNVERIFIED
    // and false: every lane it touches was already a named member. The traction-line
    // ingestion point: VehicleManager::ReadRaceCarTractionLineTestResults /
    // DoPlayerTractionLineTestsPostSimulation feed each wheel's line-test hit through
    // RaceCarPhysics::AddTractionPoint (a register-transparent chain into here).
    //
    //   0x825D9638  skip entirely while maWheels[leWheel].mu8State (+0xD7) == 2
    //   0x825D9654  split the collision tag: hi = tag >> 16 (r23), lo = tag & 0xFFFF (r22)
    //   0x825D965C  debug NaN sweep over the wheel's local mPosition (xyz vcmpeqfp chain);
    //               on failure the console streams "Invalid wheel position: " << pos <<
    //               ", please tell Graham D." and fires (VehiclePhysics.h-adjacent file, :412)
    //   0x825D9764  worldWheelPos = mTransform * wheel.mPosition (the three vmaddfp rows +
    //               translation, vmaddfp vD,vA,vB,vC == vA*vC + vB with the wAxis seed)
    //   0x825D97CC  lineDist = |worldWheelPos - lvPosition|   (vmsum3fp128 + rsqrt NR chain,
    //               vsel 0-guard; rounded through the var_90 store -- kept f32 here)
    //   0x825D9834  lbIsOnGround      = (wheel.mPosition.y
    //                                    - wheel.mSuspensionAndInertiaVariables.x
    //                                    + wheel.mSlipVariables.w) > lineDist
    //   0x825D98AC  lbIsCloseToGround = (same sum + the +0x5A0 register's .w lane) > lineDist
    //
    // A LIVE STALE-MEMBER BUG, not a comment fix.
    // This body used to spell that .w lane `mSimpleAttribs.mCOMOffset.w`, and the note here said
    // "the attribs block's leading vector; the committed slice names it mCOMOffset". That was
    // true when it was written: SimpleVehicleAttribs was then a 20-byte slice whose LEADING
    // member was mCOMOffset. The attribs-setup wave (2026-08-09) grew the type to the full
    // 240-byte DWARF layout and moved mCOMOffset to +0xD0 -- so from that day this line has been
    // reading `this + 0x5A0 + 0xD0 + 12`, **208 bytes past the seat the console reads**. It
    // compiled, linked and ran; the member still existed and was still a Vector3, so nothing
    // could catch it.
    // The console is unambiguous (0x825D9880 `lvx128 v13, r0, r10` with r10 = this+0x5A0, then
    // 0x825D988C `vspltw v13, v13, 3`): it is the LEADING vector's .w, which the grown type
    // names `mvUpwardMovement_DownwardMovement_Mass_TractionLineLength` -- i.e. the attribute is
    // literally TractionLineLength. Independently corroborated by
    // SimpleVehiclePhysics::GetTractionLine @0x825D85C0 (bodied this wave), which adds the SAME
    // lane to the SAME three-term reach to size the suspension probe it shoots.
    //   0x825D98D0  Wheel::SetRoadContact(onGround, close, position, normal, tagHi, tagLo,
    //               lineDist)  -- f1 still holds the distance at the bl, v1/v2 pass through
    void SimpleVehiclePhysics::AddTractionPoint(EVehicleDrivenWheel leWheel, Vector3 lPosition, Vector3 lNormal, u32 lu32CollisionTag)
    {
        if (maWheels[leWheel].mu8State != 2)
        {
            u16 luMaterialId = static_cast<u16>(lu32CollisionTag >> 16);                                             // :728
            u16 luGroupId = static_cast<u16>(lu32CollisionTag & 0xFFFFu);                                            // :729

            Vector3 lWheelPosWorld = vpu::TransformPoint(maWheels[leWheel].GetPosition(), mTransform);               // :736
            f32 lfDistanceToRoad = vpu::Magnitude(lWheelPosWorld - lPosition);                                       // :739
            bool lbIsOnGround = maWheels[leWheel].GetDistToBottomOfSuspension()      // :740
                              + maWheels[leWheel].GetRadius() > lfDistanceToRoad;
            bool lbIsCloseToGround = maWheels[leWheel].GetDistToBottomOfSuspension() // :741
                                   + maWheels[leWheel].GetRadius() + mSimpleAttribs.GetTractionLineLength() > lfDistanceToRoad;

            maWheels[leWheel].SetRoadContact(lbIsOnGround, lbIsCloseToGround, lPosition, lNormal, luMaterialId, luGroupId, lfDistanceToRoad);
        }
    }

    // ===========================================================================================
    // SimpleVehiclePhysics::GetTractionLine   @0x825D85C0  (174 insns)   THE SUSPENSION PROBE
    // ===========================================================================================
    // One wheel's downward traction line, in WORLD space --
    // the two points VehicleManager::AddRaceCarTractionLineTests drops into the stream command's
    // maLineStart[w] / maLineEnd[w].
    //
    // EXPORT HOLE: no per-function JSON in the 30,084-file X360 set (directory gap
    // 0x825D8490+76 -> 0x825D8878), re-verified this wave by a name index over all of them.
    // Recovered TWO ways that agree, neither of them guesswork:
    //
    //  (1) THE IMAGE BYTES, 0x825D85C0..0x825D8874, read with x360rd (10/10 calibration) and
    //      decoded with a VMX128 decoder FITTED AND SELF-TESTED against an exported twin
    //      (VehicleManager::UpdateTriangleCache @0x82615C38 carries full VMX128 mnemonics in its
    //      export, so its 24 vector instructions are ground truth for the field layout:
    //      VD128 = D|(bits28..29<<5), VA128 = A|(bit26<<5)|(bit21<<6), VB128 = B|(bits30..31<<5);
    //      op5 opcode bits {22,23,24,25,27}: 0x010 vaddfp128 / 0x050 vsubfp128 / 0x090 vmulfp128 /
    //      0x0D0 vmaddfp128 / 0x150 vnmsubfp128 / 0x190 vmsum3fp128 / 0x2D0 vor128).
    // AND THE TRAP THAT COMES WITH IT, because it changes the arithmetic: for the op-4
    //      A-form IDA prints operands in ENCODING order vD,vA,vB,vC, not the assembler's
    //      vD,vA,vC,vB. `vmaddfp v13, v7, v13, v6` (0x11A769AE: A=7,B=13,C=6) is
    //      v13 = v7*v6 + v13, NOT v7*v13 + v6. Read the natural way it turns the standard
    //      vrsqrtefp Newton-Raphson refinement into nonsense -- which is how it was caught.
    //
    //  (2) THE PS3 EXPORT @0x6E894C (251 insns), which supplies the signature the X360 image
    //      cannot: `_ZNK..SimpleVehiclePhysics15GetTractionLineENS0_19EVehicleDrivenWheelE
    //      RN2rw4math3vpu7Vector3ES7_` -- CONST, (wheel, Vector3& lOutSusLineStart,
    //      Vector3& lOutSusLineEnd), and the parameter names are its own. Its member offsets are
    //      the X360's byte for byte (maWheels +0x130 stride 0xE0, mTransform +0x10,
    //      mSimpleAttribs +0x5A0 with the IsValid byte at +0xE4 inside it).
    //
    // THE PROBE LENGTH IS CORROBORATED BY A DIFFERENT CONSOLE FUNCTION ALREADY IN THIS TREE.
    // AddTractionPoint above (bodied 2026-08-07 from @0x825D9608, an unrelated body) computes
    // exactly `mPosition.y - mSuspensionAndInertiaVariables.x + mSlipVariables.w` and then adds
    // the same mSimpleAttribs leading-vector .w lane for its close-to-ground test. This function
    // adds that same sum, that same lane, and one metre. Two console functions agreeing on a
    // four-term expression, with the attribute's own generated name reading
    // ...Mass_TractionLineLength, is as strong as recovery gets here.
    //
    // BOTH FLOAT CONSTANTS READ OUT OF THE IMAGE, NOT GUESSED:
    //   0x825D87D4  lfs f0, 0x82001C98   ==  1.0f   -> added to the probe length
    //   0x825D87E8  lfs f0, 0x8200473C   ==  0.4f   -> the start point's lift up the body Y axis
    // FLAG -- A BUILD DIVERGENCE, reproduced as the X360 has it: the PS3 body uses 0.4f for
    // BOTH terms (it materialises one stack vector, 0x3ECCCCCD in all lanes, and uses it twice).
    // The X360 loads two DIFFERENT .rdata floats. The X360 image is the reconstruction target.
    //
    // AS SHIPPED, all four lanes travel: the console loads/stores with lvx128/stvx128 and this
    // tree's Vector3 is the same 16-byte four-lane register, so the w lane is carried rather
    // than dropped (it falls out as mTransform.wAxis.w, exactly as on the console).
    void SimpleVehiclePhysics::GetTractionLine(EVehicleDrivenWheel leWheel, Vector3& lOutSusLineStart, Vector3& lOutSusLineEnd) const
    {
        Vector3 lSusLineStart;                                                                                       // :498
        Vector3 lSusLineEnd;                                                                                         // :499

        CGS_ASSERT_AT(leWheel >= eFrontLeftWheel,  "leWheel >= eFrontLeftWheel", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 501);
        CGS_ASSERT_AT(leWheel <  eNumDrivenWheels, "leWheel < eNumDrivenWheels", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 502);

        const f32 krAdditionalSuspensionHeight = 0.4f;                                                               // :508, 0x8200473C
        const f32 krAdditionalSuspensionLength = 1.0f;                                                               // :509, 0x82001C98
        lSusLineStart = vpu::Mult3x3(maWheels[leWheel].GetPosition(), mTransform);
        lSusLineStart += mTransform.Pos();
        CGS_ASSERT_AT(GetSimpleAttribs()->IsValid(), "GetSimpleAttribs()->IsValid()", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 511);

        lSusLineEnd = lSusLineStart;
        lSusLineStart += mTransform.yAxis * krAdditionalSuspensionHeight;
        lSusLineEnd -= mTransform.yAxis * (maWheels[leWheel].GetDistToBottomOfSuspension()
                                           + GetSimpleAttribs()->GetTractionLineLength() + krAdditionalSuspensionLength + maWheels[leWheel].GetRadius());
        lOutSusLineStart = lSusLineStart;
        lOutSusLineEnd = lSusLineEnd;
    }

    // DWARF BrnSimpleVehiclePhysics.cpp:536 (locals :538 lSusLineStart / :539 lSusLineEnd, call
    // VecFloatRef<VectorAxisY>::operator-=). ARTIST has no out-of-line copy: its only caller,
    // DebugComponent::DrawAboveGroundLineTest 0x826031A0, inlines it (both are members of
    // BrnPhysicsUnity2). The 10.0f is the .rdata float at 0x82004A20.
    void SimpleVehiclePhysics::GetAboveGroundTestLine(Vector3& lOutSusLineStart, Vector3& lOutSusLineEnd) const
    {
        Vector3 lSusLineStart = GetPosition();
        Vector3 lSusLineEnd = lSusLineStart;
        lSusLineEnd.Y() -= 10.0f;
        lOutSusLineStart = lSusLineStart;
        lOutSusLineEnd = lSusLineEnd;
    }

    // ===========================================================================================
    //  SimpleVehiclePhysics::GetWheelsWorldTransfrom   @0x825D8878  (868 insns)
    // ===========================================================================================
    // from the operand-level decode bank
    // (scratchpad wheeltransform_bank.md -- X360 export 0x825D8878 + PS3 twin 0x6E78CC + image
    // reads for every constant). This is the reader that turns wheel physics state into the four
    // render transforms: WriteOutVehicleStats' SetWheelTransform loop consumes it once per wheel.
    //
    // Composition (row-vector convention, v' = v * M -- proven by the compose at 0x825D9490 and
    // the body multiply at 0x825D94F0):
    //   local = mbCrashing ? RotZ(buckle) * RotX(spin) * RotY(twist)          (steer NEVER runs)
    //                      : RotX(spin) [ * RotY(GetSteeringAngle()) iff front wheel ]
    //   out   = local * mTransform;   left wheels (0/2) mirrored pi-about-Y when the bool is
    //   false (rows X and Z negated, 0x825D95AC);  out.wAxis = mTransform.wAxis +
    //   RotateVector(wheel.mPosition, mTransform)  (0x825D95C4..0x825D95F4).
    //
    // ===========================================================================================

    // DWARF BrnSimpleVehiclePhysics.cpp:642 / :643 / :644 (the three after KVF_WHEELONGROUNDTHRESHOLD in ARTIST's table,
    // _cinit 0x82CD1880 / 0x82CD1884 / 0x82CD1888). GetWheelsWorldTransfrom 0x825D8878 reads the first and the table.
    //   0x82C5D1E0  lfs flt_82004744 (0.2f)  vspltw  stvx128 -> 0x82FB9070
    //   0x82C5D208  lfs flt_82004014 (0.1f)  vspltw  stvx128 -> 0x82FB9B40   (no ARTIST reader)
    //   0x82C5D230  vspltisw 1 / -1, vcfsx, stvx128 x4  -> 0x82FB91E0         (the table: +1, -1, +1, -1, indexed by wheel)
    // DWARF declares the table non-const without `extern`, so it is internal like the other file-scope variables.
    const VecFloat KVF_MAX_BUCKLE_ANGLE_CRASHING(0.2f);   // :642
    const VecFloat KVF_MAX_BUCKLE_ANGLE_DRIVING(0.1f);    // :643
    static VecFloat KAVF_WHEEL_TWIST_DIRECTIONS[4] =      // :644
        { vpu::GetVecFloat_One(), vpu::GetVecFloat_NegativeOne(), vpu::GetVecFloat_One(), vpu::GetVecFloat_NegativeOne() };

    Matrix44Affine SimpleVehiclePhysics::GetWheelsWorldTransfrom(
        EVehicleDrivenWheel leWheel, bool lbHackDontReverseRightWheels) const
    {
        Matrix44Affine lWheelTransform;                          // :653
        Vector3  lWheelPos;                                       // :654
        VecFloat lvfRotation;                                     // :655

        lWheelPos   = maWheels[leWheel].GetPosition();
        lvfRotation = maWheels[leWheel].GetRotation();

        if (IsCrashing())
        {
            // Buckle (twice the wheel's sideways displacement, squared and clamped), then spin, then twist. A crashing
            // car's wheels are not steered.
            VecFloat lvfBuckleAmount;                                 // :664
            VecFloat lvfDisplacement;                                 // :665
            VecFloat lvfTwistAmount;                                  // :666

            lvfDisplacement = vpu::Abs(maWheels[leWheel].GetPosition().Z() - maWheels[leWheel].GetStreamedPosition().Z());
            lvfBuckleAmount = lvfDisplacement * vpu::GetVecFloat_Two();
            lvfBuckleAmount = vpu::Min(lvfBuckleAmount * lvfBuckleAmount, KVF_MAX_BUCKLE_ANGLE_CRASHING);
            lvfTwistAmount = maWheels[leWheel].GetTwistAmount() * KAVF_WHEEL_TWIST_DIRECTIONS[leWheel];
            lWheelTransform = vpu::Matrix44AffineFromZRotationAngle(lvfBuckleAmount);
            lWheelTransform *= vpu::Matrix44AffineFromXRotationAngle(lvfRotation);
            lWheelTransform *= vpu::Matrix44AffineFromYRotationAngle(lvfTwistAmount);
        }
        else
        {
            lWheelTransform = vpu::Matrix44AffineFromXRotationAngle(lvfRotation);
            if (leWheel == eFrontLeftWheel || leWheel == eFrontRightWheel)
            {
                lWheelTransform *= vpu::Matrix44AffineFromYRotationAngle(GetSteeringAngle());
            }
        }

        lWheelTransform *= mTransform;

        // The left wheels are the right wheels' model turned round.
        if (!lbHackDontReverseRightWheels && (leWheel == eRearLeftWheel || leWheel == eFrontLeftWheel))
        {
            lWheelTransform.xAxis *= vpu::GetVecFloat_NegativeOne();
            lWheelTransform.zAxis *= vpu::GetVecFloat_NegativeOne();
        }

        lWheelPos = vpu::Mult3x3(lWheelPos, GetTransform());
        lWheelTransform.wAxis += lWheelPos;
        return lWheelTransform;
    }

    // ===========================================================================================
    // SimpleVehiclePhysics::GetSimpleVehicleBox @0x82602A20
    //
    // Build the local bounds from the streamed body half-extent and the bottom of every wheel,
    // move the graphics transform to the local bounds' centre, then publish an oriented box with
    // zero fatness.  This is the exact named-member form of the vminfp/vmaxfp loop in Breaker.
    // ===========================================================================================
    void SimpleVehiclePhysics::GetSimpleVehicleBox(CgsGeometric::Box& lOutBoxPrimitive) const
    {
        CgsGeometric::AxisAlignedBox lAabbLocalSpace;   // :945
        Matrix44Affine lAabbTransform;                  // :946

        lAabbLocalSpace.SetMin(-mHalfExtent);
        lAabbLocalSpace.SetMax(mHalfExtent);

        // The box grows to the lowest point of each wheel: its centre less its radius along the body's y axis.
        for (u8 lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)   // :951
        {
            EVehicleDrivenWheel leWheel = static_cast<EVehicleDrivenWheel>(lu8Wheel);   // :955
            const Wheel* lpWheel = GetWheel(leWheel);                                   // :954
            Vector3 lLowestPointOnWheel;                                                // :956
            Vector3 lWheelRadiusVec;                                                    // :958

            lWheelRadiusVec.SetZero();
            lWheelRadiusVec.Y() = lpWheel->GetRadius();
            lLowestPointOnWheel = mSimpleAttribs.mCOMOffset + lpWheel->GetPosition() - lWheelRadiusVec;
            lAabbLocalSpace.Extend(lLowestPointOnWheel);                                // :964
        }

        lAabbTransform = GetGraphicsVehicleTransform();                                 // :971
        lAabbTransform.wAxis = vpu::TransformPoint(lAabbLocalSpace.GetCentrePos(), lAabbTransform);
        lOutBoxPrimitive.Set(lAabbTransform, lAabbLocalSpace.GetHalfExtents(), 0.0f);   // :978
    }

    // ===========================================================================================
    //  SimpleVehiclePhysics::CalculateNewWheelPlane   @0x82602CB8  (171 insns)
    // ===========================================================================================
    // Derive the frame's wheel/road plane from the
    // four wheels' line-test contacts: keep the contact whose wheel-bottom sits LOWEST above it
    // (measured along the body up axis) and publish {contact.xyz, max(minHeight, 0)} into
    // mWheelPlanePosAndHeight (+0x6B0) -- the register IsContactBelowWheelPlane consumes.
    //
    // The exported pseudocode mis-renders the whole loop (base "this+108", stride 56); the
    // ASM is unambiguous: `addi r29, r20, 0x1B0` (= &maWheels[0].mPosition) and `addi r29, r29,
    // 0xE0` -- the standard wheel stride. Decoded from the asm:
    //
    //   0x82602CCC  best = splat(1000.0 [flt_82009E10]); bestPoint = 0; v125 = mTransform.Up
    //               (+0x20); mbAnyWheelsDetatched (+0x715) = 0
    //   0x82602D48  per wheel (0..3): mu8State == 2 -> EARLY OUT: mbMinWheelDistValid = 0,
    //               mbAnyWheelsDetatched = 1, return (one detached wheel aborts the whole fit)
    //   0x82602D54  copy the 48-byte RoadContact to the stack (the ld/std x6 loop), then:
    //               [mbLineTestIsValid +0x2B] -> the wheel VOTES (r14 latches 1):
    //                 [mbIsOnGround +0x28]  best = 0, bestPoint = contact.mPosition
    //                 else: NaN sweep of wheel.mPosition (the same "Invalid wheel position: "
    //                       << pos << ", please tell Graham D." stream, Wheel.h:412 == 0x19C);
    //                       localBottom = mPosition with .y -= mSlipVariables.w (radius --
    //                       vrlimi mask 4 == lane y); worldBottom = mTransform * localBottom;
    //                       h = dot3(worldBottom - contact.mPosition, Up);
    //                       h <= best (the vnot'd vcmpgtfp + two vsel) -> best = h,
    //                       bestPoint = contact.mPosition
    //   0x82602F14  mWheelPlanePosAndHeight = {bestPoint.xyz, w = max(best, 0)} (two stvx: the
    //               first preserves the old .w, the second inserts the vmaxfp'd height --
    //               vrlimi mask 1 == lane w); mbMinWheelDistValid (+0x714) = the vote latch
    void SimpleVehiclePhysics::CalculateNewWheelPlane()
    {
        Vector3  lvWheelPlanePosition;                                    // :995
        Vector3  lvWheelPlaneNormal = GetTransform().Up();                // :996
        bool     lbWheelLineTestsValid = false;                           // :997
        VecFloat lvfMinHeightFromGround = 1000.0f;                        // :998, 0x82009E10

        lvWheelPlanePosition.SetZero();
        mbAnyWheelsDetatched = false;                                     // :1002

        for (s32 liWheelIndex = 0; liWheelIndex < eNumDrivenWheels; ++liWheelIndex)   // :1006
        {
            const Wheel* lpWheel = &maWheels[liWheelIndex];               // :1009
            if (lpWheel->IsDetached())                                    // :1010
            {
                mbMinWheelDistValid  = false;
                mbAnyWheelsDetatched = true;
                return;
            }

            const Wheel::RoadContact& lRoadContact = lpWheel->GetRoadContact();   // :1017
            if (lRoadContact.mbLineTestIsValid)                           // :1019
            {
                lbWheelLineTestsValid = true;
                if (lRoadContact.mbIsOnGround)                            // :1025
                {
                    lvfMinHeightFromGround = vpu::GetVecFloat_Zero();
                    lvWheelPlanePosition   = lRoadContact.mPosition;
                }
                else
                {
                    // The wheel's lowest point against its contact, along the body's up axis.
                    Vector3 lWheelPosition = lpWheel->GetPosition();      // :1034
                    lWheelPosition.Y() -= lpWheel->GetRadius();
                    lWheelPosition = vpu::TransformPoint(lWheelPosition, GetTransform());

                    VecFloat   lvfHeightFromGround = vpu::Dot(lWheelPosition - lRoadContact.mPosition, lvWheelPlaneNormal);   // :1041
                    vpu::MaskScalar lvbIsSmaller = vpu::CompLessEqual(lvfHeightFromGround, lvfMinHeightFromGround);                // :1042
                    lvfMinHeightFromGround = vpu::Select(lvbIsSmaller, lvfHeightFromGround, lvfMinHeightFromGround);
                    lvWheelPlanePosition   = vpu::Select(lvbIsSmaller, lRoadContact.mPosition, lvWheelPlanePosition);
                }
            }
        }

        mWheelPlanePosAndHeight.SetVector3(lvWheelPlanePosition);
        mWheelPlanePosAndHeight.SetPlus(vpu::Max(lvfMinHeightFromGround, vpu::GetVecFloat_Zero()));
        mbMinWheelDistValid = lbWheelLineTestsValid;                      // :1057
    }

    // ===========================================================================================
    //  SimpleVehiclePhysics::SwitchAttribs   @0x82601978   (458 insns)
    // ===========================================================================================
    // the "BLOCKED on the 240-byte
    // SimpleVehicleAttribs" stub is retired: the full type now lives in the header. Decoded
    // store-for-store from the X360 asm. Four phases:
    //   1. mfMass = splat(new attribs Mass), asserted positive        (0x826019B0..0x82601A18)
    //   2. mLocalInverseInertia = the solid-box diagonal inverse tensor from
    //      lBoxExtent = 2 * mHalfExtent (flt_82001D9C == 2.0, flt_82094724 == 1/12), with
    //      IsValid + per-axis positivity asserts on the extent        (0x82601A1C..0x82601F10)
    //   3. per-wheel Wheel::SwitchAttribs with a POSITION DELTA built against the OLD
    //      mSimpleAttribs (COM delta + per-axle height-offset delta), the wheel's own current
    //      radius, the .data integration seed, and the new suspension travel bounds
    //                                                                 (0x82601F14..0x82602074)
    //   4. mSimpleAttribs.SetupAttribs(lpAttribs) -- the old set is only replaced AFTER the
    //      deltas were computed from it                               (0x82602078..0x82602080)
    //
    // The X360 computes the three tensor diagonals with vrefp + two Newton refines; the host
    // spells the same quantity as a division (established convention, see UpdateWheels).
    void SimpleVehiclePhysics::SwitchAttribs(VehicleAttribs* lpAttribs)
    {
        Vector3  lInertialTensor;   // :158
        Vector3  lBoxExtent;        // :159
        VecFloat lvfMass;           // :160
        VecFloat lvfOne;            // :161

        mfMass = lpAttribs->mBaseAttribs.GetMass();                                                  // :163
        CGS_ASSERT_AT(mfMass > 0.0f, "mfMass > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 165);

        // A solid box about its centre: mass / 12 (0x82094724) times the sum of two squared sides per axis.
        lvfOne     = vpu::GetVecFloat_One();
        lvfMass    = 1.0f / 12.0f;
        lvfMass   *= mfMass;                                                        // :168
        lBoxExtent = mHalfExtent * 2.0f;
        CGS_ASSERT_AT(vpu::IsValid(lBoxExtent), "RwMath::IsValid( lBoxExtent )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 171);
        CGS_ASSERT_AT(lBoxExtent.X() > 0.0f, "lBoxExtent.X() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 173);
        CGS_ASSERT_AT(lBoxExtent.Y() > 0.0f, "lBoxExtent.Y() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 174);
        CGS_ASSERT_AT(lBoxExtent.Z() > 0.0f, "lBoxExtent.Z() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 175);

        lInertialTensor.X() = lvfOne / (lvfMass * (lBoxExtent.Y() * lBoxExtent.Y() + lBoxExtent.Z() * lBoxExtent.Z()));
        lInertialTensor.Y() = lvfOne / (lvfMass * (lBoxExtent.X() * lBoxExtent.X() + lBoxExtent.Z() * lBoxExtent.Z()));
        lInertialTensor.Z() = lvfOne / (lvfMass * (lBoxExtent.X() * lBoxExtent.X() + lBoxExtent.Y() * lBoxExtent.Y()));

        mLocalInverseInertia.xAxis.Set(lInertialTensor.X(), 0.0f, 0.0f);                           // :181
        mLocalInverseInertia.yAxis.Set(0.0f, lInertialTensor.Y(), 0.0f);
        mLocalInverseInertia.zAxis.Set(0.0f, 0.0f, lInertialTensor.Z());
        CGS_ASSERT_AT(vpu::IsValid(mLocalInverseInertia), "RwMath::IsValid( mLocalInverseInertia )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 185);

        // The wheels keep their radius and move by the change of the centre of mass and of their axle's height offset.
        Vector3                   laOffsetWheelPositions[eNumDrivenWheels];                          // :190
        const Wheel::TireAttribs* lapTireAttribs[eNumDrivenWheels];                                  // :191
        Vector3                   lCOMOffsetDelta = GetSimpleAttribs()->mCOMOffset - lpAttribs->mBaseAttribs.mCOMOffset;   // :194

        laOffsetWheelPositions[eFrontLeftWheel]  = lCOMOffsetDelta;
        laOffsetWheelPositions[eFrontRightWheel] = lCOMOffsetDelta;
        laOffsetWheelPositions[eRearLeftWheel]   = lCOMOffsetDelta;
        laOffsetWheelPositions[eRearRightWheel]  = lCOMOffsetDelta;
        laOffsetWheelPositions[eFrontLeftWheel].Y()  += lpAttribs->mSuspensionAttribs.GetFrontWheelHeightOffset() - GetSimpleAttribs()->GetFrontWheelHeightOffset();
        laOffsetWheelPositions[eFrontRightWheel].Y() += lpAttribs->mSuspensionAttribs.GetFrontWheelHeightOffset() - GetSimpleAttribs()->GetFrontWheelHeightOffset();
        laOffsetWheelPositions[eRearLeftWheel].Y()   += lpAttribs->mSuspensionAttribs.GetRearWheelHeightOffset() - GetSimpleAttribs()->GetRearWheelHeightOffset();
        laOffsetWheelPositions[eRearRightWheel].Y()  += lpAttribs->mSuspensionAttribs.GetRearWheelHeightOffset() - GetSimpleAttribs()->GetRearWheelHeightOffset();
        lapTireAttribs[eFrontLeftWheel]  = &lpAttribs->mFrontTireAttribs;
        lapTireAttribs[eFrontRightWheel] = &lpAttribs->mFrontTireAttribs;
        lapTireAttribs[eRearLeftWheel]   = &lpAttribs->mRearTireAttribs;
        lapTireAttribs[eRearRightWheel]  = &lpAttribs->mRearTireAttribs;

        for (u32 luWheelIdx = 0; luWheelIdx < eNumDrivenWheels; ++luWheelIdx)                        // :187
        {
            Wheel& lWheel = maWheels[luWheelIdx];                                              // :216
            f32 lfDownwardMovement = vpu::Max(lpAttribs->mSuspensionAttribs.GetDownwardMovement(), KVF_WHEELONGROUNDTHRESHOLD);   // :219
            lWheel.SwitchAttribs(laOffsetWheelPositions[luWheelIdx], lWheel.GetRadius(), KVF_WHEELMASS.GetFloat(),
                                               lpAttribs->mSuspensionAttribs.GetUpwardMovement(), lfDownwardMovement,
                                               lapTireAttribs[luWheelIdx]);
        }

        GetSimpleAttribs()->SetupAttribs(lpAttribs);                                                 // :234
    }

    // ===========================================================================================
    //  SimpleVehiclePhysics::SetAttributes()   @0x82620498   (142 insns)
    // ===========================================================================================
    // This was the unnamed `sub_82620498`; identity
    // recovered from its caller set (VehiclePhysics::SetAttributes' first call, `this` in r3)
    // and its own "mSimpleAttribs.IsValid()" assert -- it is the DWARF's 0-arg overload
    // (BrnSimpleVehiclePhysics.h:163, PS3 mangled 7355CC).
    //
    // Refresh mSimpleAttribs from the car's AttribSys handling record, then chain to the 2-arg
    // with wheel positions/radii captured from the CURRENT (pre-refresh) state:
    //   positions[i] = maWheels[i].mStreamedPositionPlusTwistAmount + OLD mSimpleAttribs.mCOMOffset,
    //                  .y -= OLD height offset (front lanes for wheels 0/1, rear for 2/3)
    //   radii[i]     = maWheels[i].mSlipVariables.w  (the current radius, preserved)
    // The AttribSys chase is the inlined generated-ctor chain: burnoutcarasset(key) ->
    // PhysicsVehicleHandlingAsset RefSpec (data+0x158) -> physicsvehiclehandling -> the checked
    // COPY (@0x825BDB88, the by-value argument) -> SimpleVehicleAttribs::SetupAttribs.
    bool SimpleVehiclePhysics::SetAttributes()
    {
        Vector3 laWheelPositions[eNumDrivenWheels];
        f32     lafWheelRadii[eNumDrivenWheels];
        for (u32 luWheelIdx = 0; luWheelIdx < eNumDrivenWheels; ++luWheelIdx)
        {
            laWheelPositions[luWheelIdx] = maWheels[luWheelIdx].GetStreamedPosition() + mSimpleAttribs.mCOMOffset;
            lafWheelRadii[luWheelIdx]    = maWheels[luWheelIdx].GetRadius();
        }

        laWheelPositions[0].Y() -= mSimpleAttribs.GetFrontWheelHeightOffset();
        laWheelPositions[1].Y() -= mSimpleAttribs.GetFrontWheelHeightOffset();
        laWheelPositions[2].Y() -= mSimpleAttribs.GetRearWheelHeightOffset();
        laWheelPositions[3].Y() -= mSimpleAttribs.GetRearWheelHeightOffset();

        CGS_ASSERT_AT(mSimpleAttribs.IsValid(), "mSimpleAttribs.IsValid()", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 269);

        Attrib::Gen::burnoutcarasset        lBaseCarAsset(mSimpleAttribs.mAttribsKey, NULL);
        Attrib::Gen::physicsvehiclehandling lHandling(
            const_cast<Attrib::Collection*>(lBaseCarAsset.PhysicsVehicleHandlingAsset().GetCollection()), NULL);
        // By value (DWARF VehicleAttribs.h:1322): the checked copy-ctor 0x825BDB88 builds the argument.
        mSimpleAttribs.SetupAttribs(lHandling);

        mSimpleAttribs.mCOMOffset += mHandlingBodyOffset;

        return SetAttributes(laWheelPositions, lafWheelRadii);
    }

    // ===========================================================================================
    //  SimpleVehiclePhysics::SetAttributes(const Vector3*, const f32*)  @0x826020A0  (503 insns)
    // ===========================================================================================
    // The shared tail of every SetAttributes wrapper:
    // mass + solid-box inverse inertia from the (freshly re-streamed) mSimpleAttribs, then a
    // per-wheel Wheel::Prepare. The Wheel.h Prepare lane map (proven 2026-08-05) named this
    // function's asm (0x826027F4..0x82602840) as its caller witness; the register roles here
    // match it exactly.
    bool SimpleVehiclePhysics::SetAttributes(const Vector3* lpaWheelPositions,
                                             const f32* lpafWheelRadii)
    {
        Vector3  lInertialTensor;   // :324
        Vector3  lBoxExtent;        // :325
        VecFloat lfMass;            // :326
        VecFloat lfOne;             // :327

        CGS_ASSERT_AT(lpaWheelPositions != NULL, "lpaWheelPositions", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 329);
        CGS_ASSERT_AT(lpafWheelRadii != NULL,    "lpafWheelRadii", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 330);

        mfMass = GetSimpleAttribs()->GetMass();
        if (mfMass <= 0.0f)
        {
            // The vault dump goes to the TTY (0x82602174..0x82602198), then the assert.
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                *CgsDev::Log::gpDebugPrint << *CgsAttribSys::AttribSysModule::GetVaultArray();
            }
            CGS_FAIL_STREAM_AT("\n\nZero vehicle mass. Please tell Graham D and include the TTY!",
                               CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 338);
        }

        // The solid box of SwitchAttribs below. It takes mHalfExtent alone (0x8260224C..0x82602280): the centre of mass offset
        // that VehicleManager::ProcessCreateEvents adds to its own box is not part of the tensor the car turns on.
        lBoxExtent = mHalfExtent * 2.0f;
        lfMass     = 1.0f / 12.0f;                                                                   // the float at 0x82094724
        lfMass    *= mfMass;
        lfOne      = 1.0f;
        CGS_ASSERT_AT(vpu::IsValid(lBoxExtent), "RwMath::IsValid( lBoxExtent )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 346);
        CGS_ASSERT_AT(lBoxExtent.X() > 0.0f, "lBoxExtent.X() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 348);
        CGS_ASSERT_AT(lBoxExtent.Y() > 0.0f, "lBoxExtent.Y() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 349);
        CGS_ASSERT_AT(lBoxExtent.Z() > 0.0f, "lBoxExtent.Z() > 0.0f", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 350);

        lInertialTensor.X() = lfOne / (lfMass * (lBoxExtent.Y() * lBoxExtent.Y() + lBoxExtent.Z() * lBoxExtent.Z()));
        lInertialTensor.Y() = lfOne / (lfMass * (lBoxExtent.X() * lBoxExtent.X() + lBoxExtent.Z() * lBoxExtent.Z()));
        lInertialTensor.Z() = lfOne / (lfMass * (lBoxExtent.X() * lBoxExtent.X() + lBoxExtent.Y() * lBoxExtent.Y()));

        mLocalInverseInertia.xAxis.Set(lInertialTensor.X(), 0.0f, 0.0f);
        mLocalInverseInertia.yAxis.Set(0.0f, lInertialTensor.Y(), 0.0f);
        mLocalInverseInertia.zAxis.Set(0.0f, 0.0f, lInertialTensor.Z());
        CGS_ASSERT_AT(vpu::IsValid(mLocalInverseInertia), "RwMath::IsValid( mLocalInverseInertia )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 360);

        // The callers took the axles' height offsets off the positions; they go back on here.
        Vector3                   laOffsetWheelPositions[eNumDrivenWheels];                          // :365
        const Wheel::TireAttribs* lapTireAttribs[eNumDrivenWheels];                                  // :366

        for (u32 luWheelIdx = 0; luWheelIdx < eNumDrivenWheels; ++luWheelIdx)
        {
            laOffsetWheelPositions[luWheelIdx] = lpaWheelPositions[luWheelIdx];
        }
        laOffsetWheelPositions[eFrontLeftWheel].Y()  += GetSimpleAttribs()->GetFrontWheelHeightOffset();
        laOffsetWheelPositions[eFrontRightWheel].Y() += GetSimpleAttribs()->GetFrontWheelHeightOffset();
        laOffsetWheelPositions[eRearLeftWheel].Y()   += GetSimpleAttribs()->GetRearWheelHeightOffset();
        laOffsetWheelPositions[eRearRightWheel].Y()  += GetSimpleAttribs()->GetRearWheelHeightOffset();
        lapTireAttribs[eFrontLeftWheel]  = &mSimpleAttribs.mFrontTireAttribs;
        lapTireAttribs[eFrontRightWheel] = &mSimpleAttribs.mFrontTireAttribs;
        lapTireAttribs[eRearLeftWheel]   = &mSimpleAttribs.mRearTireAttribs;
        lapTireAttribs[eRearRightWheel]  = &mSimpleAttribs.mRearTireAttribs;

        for (u32 luWheelIdx = 0; luWheelIdx < eNumDrivenWheels; ++luWheelIdx)                        // :362
        {
            Wheel& lWheel = maWheels[luWheelIdx];                                                    // :389
            f32 lfDownwardMovement = vpu::Max(GetSimpleAttribs()->GetDownwardMovement(), KVF_WHEELONGROUNDTHRESHOLD);   // :392
            lWheel.Prepare(laOffsetWheelPositions[luWheelIdx] - GetSimpleAttribs()->mCOMOffset, lpafWheelRadii[luWheelIdx],
                           KVF_WHEELMASS.GetFloat(), GetSimpleAttribs()->GetUpwardMovement(), lfDownwardMovement,
                           lapTireAttribs[luWheelIdx]);
        }

        return true;
    }

    // ===============================================================================================
    // SimpleVehiclePhysics::SetAttributes(VehicleAttribs*, const Vector3*, const f32*)
    //
    // This header's own note said
    // "3-arg: declared for the class surface (the PS3 attests it); no X360 body recovered to it
    // yet" -- i.e. a DECLARED-BUT-UNDEFINED member, which is the [[shadowing-redeclarations]]
    // landmine: it mangles fine, no per-TU gate can see it, and the first real caller turns into
    // an LNK2019. VehiclePhysics::SetAttributes @0x8262E140 is exactly that first real caller,
    // so the symbol is closed here rather than routed around.
    //
    // There is no out-of-line X360 body to read: the console INLINES this at every site. It is
    // recovered from TWO independent inlined copies that agree statement for statement, which is
    // the same evidence standard the VehicleDriver::ClearControls recovery used last wave:
    //   * VehiclePhysics::SetAttributes @0x8262E16C..0x8262E1A0 --
    //         assert(lpAttribs) [aLpattribs, aDP4B5MainBurno_219, line 0x12B == 299]
    //         bl SimpleVehicleAttribs::SetupAttribs   r3 = this+0x5A0 == &mSimpleAttribs, r4 = lpAttribs
    //         bl SimpleVehiclePhysics::SetAttributes  r4 = positions, r5 = radii  (the 2-arg)
    //   * SimpleVehiclePhysics::Prepare @0x8262FC90..0x8262FCC4 -- the SAME three, same string,
    //     same file symbol, same line 0x12B. That copy is already spelled out inline in Prepare
    //     below (it was written before this overload had a body); it is left as it is, because
    //     what the console emits there IS the inline.
    // The PS3 build carries the overload out of line and NAMED (0x734B10,
    // `_ZN10BrnPhysics7Vehicle20SimpleVehiclePhysics13SetAttributesEPNS0_14VehicleAttribsE...`),
    // which is what identifies the three-statement run as one function rather than three
    // statements of the caller.
    // ===============================================================================================
    bool SimpleVehiclePhysics::SetAttributes(VehicleAttribs* lpAttribs,
                                             const Vector3* lpWheelPositions,
                                             const f32* lpafWheelRadii)
    {
        CGS_ASSERT_AT(lpAttribs != 0, "lpAttribs", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 299);                 // BrnSimpleVehiclePhysics.cpp:299
        mSimpleAttribs.SetupAttribs(lpAttribs);                  // bl @0x8262E190
        return SetAttributes(lpWheelPositions, lpafWheelRadii);  // bl @0x8262E1A0 (the 2-arg)
    }

    // ===============================================================================================
    // SimpleVehiclePhysics::Prepare  @0x8262F620 (554 insns)
    //
    // OUT OF THE "BLOCKED (fidelity:blocked)" LIST, 2026-08-11 (the create-drain wave). The header
    // blocked-list banner said this was "deep VMX128 ... cannot be faithfully reproduced BY NAME".
    // That was assessed against the 20-byte SimpleVehicleAttribs slice and before the member map was
    // pinned. RE-READ FROM THE ASM: the great majority of the 554 instructions are the inlined
    // RwMathVPU::IsValid NaN cascades of the nine debug asserts (each lane is a vspltw + vcmpeqfp. +
    // branch triple), and every one of the remaining stores lands on a member this header ALREADY
    // NAMES. Nothing here is de-SIMD'd by guess.
    //
    // THE SIGNATURE IS DWARF/PS3-ATTESTED, not inferred. PS3 export 0x734D58:
    //   _ZN10BrnPhysics7Vehicle20SimpleVehiclePhysics7PrepareE
    //     N2rw4math3vpu14Matrix44AffineE NS4_7Vector3E S6_ S6_ S6_
    //     RKN12CgsGeometric14AxisAlignedBoxE PNS0_14VehicleAttribsE PKS6_ PKf
    // which is exactly the declaration this header already carried, parameter for parameter. The
    // X360 register map confirms it: r4 = lTransform, v1..v4 = the four vectors in declaration
    // order, r5 = lAABB, r6/r7/r8 = attribs / wheel positions / wheel radii.
    //
    // Asserts in the console order (lines from the baked __FILE__/__LINE__ pairs): :98
    // IsValid(lTransform) - :99 IsValid(lLinearVelocity) - :100 IsValid(lAngularVelocity) - :101
    // IsValid(lHandlingBodyOffset) - :102 IsValid(lHalfExtent) - :103 lpAttribs != NULL - :104
    // lpaWheelPositions != NULL - :105 lpafWheelRadii != NULL - :110 IsValid(lpaWheelPositions[w])
    // per wheel - :299 the second, bare lpAttribs one - :134 IsValid(mLocalInverseInertia).
    //
    // Store map, every offset read off the asm and reached BY NAME below:
    //   0x8262FB94  bl ExternalPhysicsBody::Prepare      r3 = this + 0x10 (the base sub-object)
    //   0x8262FBA0  bl SimpleVehiclePhysics::Reset(Vector3) @0x825D9A58. The caller forwards
    //               lLinearVelocity in v1; that source/ABI argument is real even though this
    //               Breaker body never consumes it.
    //   0x8262FBB0  bl SimpleVehicleAttribs::SetupAttribs  r3 = this + 0x5A0 == &mSimpleAttribs
    //   0x8262FBC8  stvx128 v127, this+0x50    mLinearVelocity     = lLinearVelocity
    //   0x8262FBD0  stvx128 v125, this+0x690   mHandlingBodyOffset = lHandlingBodyOffset
    //   0x8262FBD8  stvx128 v126, this+0x60    mAngularVelocity    = lAngularVelocity
    //   0x8262FBE8/F8/FC04/FC0C   the four rows of lTransform -> mTransform (+0x10/0x20/0x30/0x40)
    //   0x8262FC38  stvx128 v124, this+0x6A0   mHalfExtent         = lHalfExtent
    //   0x8262FC28/FC44/FC48  mfSpeedMPH = vmsum3fp(mTransform.zAxis, mLinearVelocity) *
    //               KF_MPS_TO_MPH -- the forward-axis component of the velocity, in mph. The
    //               constant is the same flt_830180B0 == 2.2369363f VehiclePhysics.cpp already homes
    //               (1 / 0.44704); the asm splats it out of a 16-byte stack temp whose other three
    //               lanes are zeroed (`stw r30` x3), which is why the multiply is a lane-0 splat.
    //   0x8262FC4C..0x8262FC88  mDeformableAABB = *lAABB and mOriginalAABB = *lAABB -- four ld/std
    //               pairs each, from the SAME source. Both AABBs start life as the streamed box;
    //               VehicleManager::SetRaceCarCrashing's inlined ResetDeformableAABB copies +0x6F0
    //               back over +0x6D0, which is only meaningful if the two start equal.
    //   0x8262FCB4  bl SimpleVehicleAttribs::SetupAttribs   AGAIN, after the bare :299 assert. NOT a
    //               transcription slip -- the console has two distinct `bl` sites (0x8262FBB0 and
    //               0x8262FCB4), the second guarded by its own assert. Reproduced as-is.
    //   0x8262FCC4  bl SimpleVehiclePhysics::SetAttributes(lpaWheelPositions, lpafWheelRadii)
    //   0x8262FE88..0x8262FEB4  mbCrashing = false - mbStartedDeforming = false - and the
    //               mAboveGroundTestResult block at +0x570: position/normal zeroed, distance
    //               flt_82001CC0 (READ FROM THE IMAGE with x360rd: 0x00000000 == 0.0f), the two
    //               CollisionTag halfwords 0xFFFF/0x8000, valid byte cleared. That is
    //               AboveGroundTestResult::Reset() store for store -- the body already in this TU,
    //               recovered independently from a DIFFERENT console function's inlined copy, so it
    //               is called by name rather than re-spelled.
    //   0x8262FE94  li r3, 1   -> returns true.
    // ===============================================================================================
    bool SimpleVehiclePhysics::Prepare(Matrix44Affine::InParam lTransform, Vector3 lLinearVelocity,
                                       Vector3 lAngularVelocity, Vector3 lHandlingBodyOffset,
                                       Vector3 lHalfExtent,
                                       const CgsGeometric::AxisAlignedBox& lrAABB,
                                       VehicleAttribs* lpAttribs, const Vector3* lpWheelPositions,
                                       const f32* lpafWheelRadii)
    {
        CGS_ASSERT_AT(vpu::IsValid(lTransform),          "RwMathVPU::IsValid( lTransform )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 98);          // :98
        CGS_ASSERT_AT(vpu::IsValid(lLinearVelocity),     "RwMathVPU::IsValid( lLinearVelocity )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 99);     // :99
        CGS_ASSERT_AT(vpu::IsValid(lAngularVelocity),    "RwMathVPU::IsValid( lAngularVelocity )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 100);    // :100
        CGS_ASSERT_AT(vpu::IsValid(lHandlingBodyOffset), "RwMathVPU::IsValid( lHandlingBodyOffset )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 101); // :101
        CGS_ASSERT_AT(vpu::IsValid(lHalfExtent),         "RwMathVPU::IsValid( lHalfExtent )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 102);         // :102
        CGS_ASSERT_AT(lpAttribs != 0,                    "lpAttribs != NULL", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 103);                         // :103
        CGS_ASSERT_AT(lpWheelPositions != 0,             "lpaWheelPositions != NULL", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 104);                 // :104
        CGS_ASSERT_AT(lpafWheelRadii != 0,               "lpafWheelRadii != NULL", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 105);                    // :105
        // DWARF BrnSimpleVehiclePhysics.cpp:107 lu8Wheel (uint8_t). ARTIST 0x8262FAB8..0x8262FB60 asserts the position (:110) and then
        // the radius (:111, 0x8209B7C4) of each wheel.
        for (uint8_t lu8Wheel = 0; lu8Wheel < eNumDrivenWheels; ++lu8Wheel)
        {
            CGS_ASSERT_AT(vpu::IsValid(lpWheelPositions[lu8Wheel]),
                       "RwMathVPU::IsValid( lpaWheelPositions[lu8Wheel] )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 110);                        // :110
            CGS_ASSERT_AT(rw::math::fpu::IsValid(lpafWheelRadii[lu8Wheel]),
                       "RwMathFPU::IsValid( lpafWheelRadii[lu8Wheel] )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 111);                        // :111
        }

        ExternalPhysicsBody::Prepare();          // bl @0x8262FB94, r3 = this + 0x10
        Reset(lLinearVelocity);                  // v1 @0x8262FB98; source arg is real but callee-dead
        mSimpleAttribs.SetupAttribs(lpAttribs);  // bl @0x8262FBB0

        mLinearVelocity     = lLinearVelocity;     // +0x50
        mHandlingBodyOffset = lHandlingBodyOffset; // +0x690
        mAngularVelocity    = lAngularVelocity;    // +0x60
        mTransform          = lTransform;          // +0x10..+0x40, four stvx128
        mHalfExtent         = lHalfExtent;         // +0x6A0

        // +0x6C0: forward speed in mph -- vmsum3fp128(mLinearVelocity, mTransform.zAxis) broadcast (ARTIST 0x8262FC28: vA is the velocity,
        // loaded second), the argument order of the forward-speed read earlier in this file (Dot(mLinearVelocity, zAxis)),
        // times the lane-0 splat of KF_MPS_TO_MPH.
        mfSpeedMPH = vpu::Dot(mLinearVelocity, mTransform.zAxis) * krMPS2MPH;

        mDeformableAABB = lrAABB;                // +0x6D0, four ld/std out of lAABB
        mOriginalAABB   = lrAABB;                // +0x6F0, the SAME source

        CGS_ASSERT_AT(lpAttribs != 0, "lpAttribs", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 299);                                                    // :299
        mSimpleAttribs.SetupAttribs(lpAttribs);            // bl @0x8262FCB4 -- the second call
        SetAttributes(lpWheelPositions, lpafWheelRadii);   // bl @0x8262FCC4

        CGS_ASSERT_AT(vpu::IsValid(mLocalInverseInertia),
                   "RwMathVPU::IsValid( mLocalInverseInertia )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 134);                                   // :134, DWARF's IsValid(const Matrix33&)
        CGS_ASSERT_AT(rw::math::fpu::IsValid(mfMass.GetFloat()), "RwMathFPU::IsValid( mfMass )", CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_FILE, 135);   // :135, ARTIST 0x8262FE40 (lfs mfMass +0xE0, fcmpu)

        mbCrashing         = false;              // stb 0, +0x710
        mbStartedDeforming = false;              // stb 0, +0x712
        mAboveGroundTestResult.Reset();          // the +0x570 block, store for store

        return true;                             // li r3, 1
    }
}
}

#undef CGS_ARTIST_FILE_WHEEL_H
