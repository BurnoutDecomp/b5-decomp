#pragma once

// BrnPhysics::Vehicle::AboveGroundTestResult -- the above-ground (down-ray) test result
// embedded by value in RaceCarState (and in SimpleVehiclePhysics). Namespace-scope struct,
// NOT nested, per references/DecFIGS/dwarfdump/.../BrnSimpleVehiclePhysics.h (line :71).
//
// Only this result struct is reconstructed; the SimpleVehiclePhysics class that also owns
// it (and its methods Reset/SetFrom/SetValidResult) is a separate future TU. Those methods
// are declared-only here so that TU can define them later without an ODR clash.
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsCoreConstants.h"   // CgsCore::KVF_MPH_TO_MPS (GetSpeed)
#include "BrnCommonTypes.h"   // Vector3, Vector3Plus, Matrix44Affine, CollisionTag, VecFloat
#include "types.hpp"          // f32, u16, u64, s32
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT_AT
#include "SharedClasses/World/BrnCollisionTag.h"   // BrnWorld::CollisionTag

#include <cstddef>            // offsetof (the SimpleVehicleAttribs interior gate)
#include "GameSource/Physics/PhysicsUtilities/ExternalPhysicsBody.h"   // BrnPhysics::ExternalPhysicsBody (base)
#include "GameSource/Physics/VehicleManager/VehiclePhysics/Wheel.h"    // BrnPhysics::Vehicle::Wheel (full 0xE0 layout)
#include "GameShared/GameClasses/Geometric/Primitives/CgsAxisAlignedBox.h"
#include "rw/math/vpu/matrix44affine_operation.h"   // InverseOfMatrixWithOrthonormal3x3 (GetInverseTransform)
#include "GameShared/GameClasses/Geometric/Primitives/CgsSweptSphere.h"       // CgsGeometric::SweptSphere (maWheelSpheres)

namespace BrnPhysics
{
namespace Vehicle
{
    // Forward decl: the per-car tuning block (full type owned by the VehicleAttribs TU).
    // struct, not class -- the committed home (VehicleAttribs.h:83) spells `struct`, and MSVC
    // bakes the class-key into the mangling (?AU vs ?AV): a `class` forward-decl here made
    // SimpleVehicleAttribs::SetupAttribs(const VehicleAttribs*) mangle to a symbol no TU defines.
    struct VehicleAttribs;
}
}

// Forward decl: the generated AttribSys handling wrapper (full type in
// GameSource/AttribSys/Generated/classes/physicsvehiclehandling.h).
namespace Attrib { namespace Gen { class physicsvehiclehandling; } }
namespace CgsGeometric { struct Box; }

namespace BrnPhysics
{
namespace Vehicle
{
    // DWARF BrnSimpleVehiclePhysics.h:52 -- the driven-wheel index enum used across the vehicle
    // physics. Reproduced here for the shared vocabulary (the bodies index maWheels by it).
    enum EVehicleDrivenWheel
    {
        eFrontLeftWheel  = 0,
        eFrontRightWheel = 1,
        eRearLeftWheel   = 2,
        eRearRightWheel  = 3,
        eNumDrivenWheels = 4,
    };

    // DWARF gives this operator in this header; ARTIST inlines it with the assert at line 332 (file string 0x8202BB50,
    // RumbleManager::UpdateSurfaceRumble 0x82378C64..0x82378C94).
    inline EVehicleDrivenWheel operator++(EVehicleDrivenWheel& leEnumIndex, int)
    {
        const EVehicleDrivenWheel leOldEnumIndex = leEnumIndex;
        leEnumIndex = static_cast<EVehicleDrivenWheel>(leEnumIndex + 1);
        CGS_ASSERT_AT(leEnumIndex <= eNumDrivenWheels, "leEnumIndex <= eNumDrivenWheels",
                      "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\vehiclephysics\\BrnSimpleVehiclePhysics.h", 332);
        return leOldEnumIndex;
    }

    struct AboveGroundTestResult
    {
        Vector3      mIntersectionPosition;
        Vector3      mIntersectionNormal;
        f32          mfVerticalDistance;
        BrnWorld::CollisionTag mCollisionTag;
        bool         mbValid;

        // DWARF BrnSimpleVehiclePhysics.h:76: header-inline (no .cpp entry in the dump; ARTIST has no out-of-line copy and expands it in
        // VehicleManager::UpdateVehiclePhysics 0x82645430..0x82645444, RaceCarState::Clear 0x822A0134..0x822A0158 and the vehicle physics
        // resets). DWARF _compile/BrnPhysicsUnity2.cpp:32102..:32104 lists Vector3::SetZero for both vectors (vspltisw 0 + stvx128);
        // the two CollisionTag halfwords (0xFFFF at +0x24, 0x8000 at +0x26) come before the distance and the valid byte.
        void Reset()
        {
            mIntersectionPosition.SetZero();   // stvx128 0, +0x00
            mIntersectionNormal.SetZero();     // stvx128 0, +0x10
            mCollisionTag.Construct(0x8000, 0xFFFF);   // sth 0xFFFF/+0x24, 0x8000/+0x26 (the invalid-surface tag)
            mfVerticalDistance    = 0.0f;      // stfs 0, +0x20
            mbValid               = false;     // stb 0, +0x28
        }
        // DWARF BrnSimpleVehiclePhysics.h:80, header-inline: ARTIST has no copy of it, and VehicleOutputInterface::UpdateRaceCarState
        // expands it at 0x825ECEE8..0x825ECF48. The result moves with the offset; the vertical distance takes its y lane.
        void SetFrom(Vector3 lOffset, const AboveGroundTestResult* lpResult)
        {
            mIntersectionPosition = lpResult->mIntersectionPosition + lOffset;
            mIntersectionNormal   = lpResult->mIntersectionNormal;
            mCollisionTag         = lpResult->mCollisionTag;
            mfVerticalDistance    = lpResult->mfVerticalDistance + lOffset.Y();
            mbValid               = lpResult->mbValid;
        }
        // DWARF BrnSimpleVehiclePhysics.h:90: header-inline (ARTIST has no out-of-line copy; SimpleVehiclePhysics::
        // SetAboveGroundTestResult 0x82602880 holds its stores: position, normal, the tag halfwords, the distance,
        // the valid byte).
        void SetValidResult(Vector3 lPosition, Vector3 lNormal, f32 lfVerticalDistance, u16 lu16MaterialTag, u16 lu16GroupTag)
        {
            mIntersectionPosition = lPosition;
            mIntersectionNormal   = lNormal;
            mCollisionTag.Construct(lu16MaterialTag, lu16GroupTag);
            mfVerticalDistance    = lfVerticalDistance;
            mbValid               = true;
        }
    };

    // SimpleVehicleAttribs -- the per-car physics attribute block (DecFIGS DWARF
    // VehicleAttribs.h:1831). GROWN TO THE FULL 240-BYTE TYPE (attribs-setup wave,
    // ) from the 20-byte {mCOMOffset, mbIsValid} slice, additively per the slice's
    // own contract: every member below is the DWARF's, in DWARF sequence. The console offsets
    // in the right column CLOSE EXACTLY at 0xF0 == 240 == the 0x690-0x5A0 gap the layout gate
    // already pinned, and mCOMOffset lands at +0xD0 => SimpleVehiclePhysics+0x670, matching the
    // long-committed "mSimpleAttribs.mCOMOffset @+1648" witness independently.
    //
    // HOST == CONSOLE WIDTH: no pointer, no vptr; TireAttribs is 0x40 on both (static_assert in
    // VehicleAttribs.h); Attribute::Key is 8 bytes, spelled u64 per the VehicleAttribs.h
    // precedent (this tree's AttribSys header typedefs Attribute::Key to u32; the console
    // record is plainly 64-bit -- SimpleVehicleAttribs::SetupAttribs @0x825BE0C8 copies it
    // with one ld/std pair).
    struct SimpleVehicleAttribs
    {
        Vector4 mvUpwardMovement_DownwardMovement_Mass_TractionLineLength;                 // :1282 @0x00
        Vector4 mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset; // :1283 @0x10
        Wheel::TireAttribs mFrontTireAttribs;   // :1287 @0x20
        Wheel::TireAttribs mRearTireAttribs;    // :1288 @0x60
        u64     mAttribsKey;                    // :1289 @0xA0 (Attribute::Key, 8 bytes; see above)
        Vector3 mFrontRightWheelPos;            // :1290 @0xB0
        Vector3 mRearRightWheelPos;             // :1291 @0xC0
        Vector3 mCOMOffset;                     // :1292 @0xD0
        s32     miRaceCarID;                    // :1301 @0xE0
        bool    mbIsValid;                      // :1304 @0xE4  -> 16-rounds to 0xF0 == 240

        bool IsValid() const { return mbIsValid; }   // :1879

        // DWARF VehicleAttribs.h:1325..:1385 (lane accessors over the two packed rows; lane i of
        // `mv<N1>_<N2>_<N3>_<N4>` is N_i):
        VecFloat GetUpwardMovement() const          { return mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.X(); }
        VecFloat GetDownwardMovement() const        { return mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.Y(); }
        VecFloat GetMass() const                    { return mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.Z(); }
        VecFloat GetTractionLineLength() const      { return mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.W(); }
        VecFloat GetFrontWheelMass() const          { return mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.X(); }
        VecFloat GetRearWheelMass() const           { return mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.Y(); }
        VecFloat GetFrontWheelHeightOffset() const  { return mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.Z(); }
        VecFloat GetRearWheelHeightOffset() const   { return mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.W(); }
        void SetUpwardMovement(VecFloat lValue)         { mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.SetX(lValue); }
        void SetDownwardMovement(VecFloat lValue)       { mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.SetY(lValue); }
        void SetMass(VecFloat lValue)                   { mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.SetZ(lValue); }
        void SetTractionLineLength(VecFloat lValue)     { mvUpwardMovement_DownwardMovement_Mass_TractionLineLength.SetW(lValue); }
        void SetFrontWheelMass(VecFloat lValue)         { mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.SetX(lValue); }
        void SetRearWheelMass(VecFloat lValue)          { mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.SetY(lValue); }
        void SetFrontWheelHeightOffset(VecFloat lValue) { mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.SetZ(lValue); }
        void SetRearWheelHeightOffset(VecFloat lValue)  { mvFrontWheelMass_RearWheelMass_FrontWheelHeightOffset_RearWheelHeightOffset.SetW(lValue); }

        // @0x825E6580 (125 insns) -- the default-attribs initialiser (car geometry defaults,
        // zeroed tires, mbIsValid = false). Bodied in VehicleAttribs.cpp (the DWARF home file
        // for this type).
        void Construct();

        // @0x825BE0C8 (81 insns) -- stream the simple set out of a full VehicleAttribs (the
        // masses/heights/wheel positions/COM/tires/key; sets mbIsValid = true; miRaceCarID is
        // NOT copied). Bodied in VehicleAttribs.cpp.
        void SetupAttribs(const VehicleAttribs* lpSource);

        // @0x825E6778 (104 insns) -- stream the simple set out of a loaded AttribSys handling
        // record (the physicsvehiclebaseattribs + physicsvehiclesuspensionattribs sub-records).
        // Bodied in VehicleAttribs.cpp. The wrapper is passed BY VALUE (DWARF
        // VehicleAttribs.h:1322 `void SetupAttribs(physicsvehiclehandling)`): the console call site runs
        // the checked copy-ctor @0x825BDB88 and passes the copy, and the callee destroys it.
        void SetupAttribs(Attrib::Gen::physicsvehiclehandling lPhysicsHandlingAttribs);
    };

    // The grown type is pointer-free and width-identical host vs console, so its interior IS
    // gated with offsetof/sizeof (unlike the owning classes around it).
    CGS_STATIC_ASSERT((sizeof(SimpleVehicleAttribs) == 240), "SimpleVehicleAttribs must be 240 bytes");
    CGS_STATIC_ASSERT((offsetof(SimpleVehicleAttribs, mFrontTireAttribs) == 0x20),
                  "mFrontTireAttribs @0x20");
    CGS_STATIC_ASSERT((offsetof(SimpleVehicleAttribs, mAttribsKey) == 0xA0), "mAttribsKey @0xA0");
    CGS_STATIC_ASSERT((offsetof(SimpleVehicleAttribs, mCOMOffset) == 0xD0),
                  "mCOMOffset @0xD0 (SimpleVehiclePhysics +0x670 == the +1648 witness)");
    CGS_STATIC_ASSERT((offsetof(SimpleVehicleAttribs, mbIsValid) == 0xE4), "mbIsValid @0xE4");

    // BrnPhysics::Vehicle::SimpleVehiclePhysics -- the lightweight ("simple") vehicle physics
    // body used for traffic/secondary cars. Derives from ExternalPhysicsBody (which derives
    // from ExternallySimulatedBody, the owner of mTransform / mAngularVelocity). Member
    // SEQUENCE verbatim from the DecFIGS DWARF (BrnSimpleVehiclePhysics.h:357-373).
    //
    // ADDITIVE GROW (flagged by BrnPhysics-bodies group): only this group's 3 ledger funcs are
    // bodied (the two graphics-transform funcs + IsContactBelowWheelPlane). The remaining ~50
    // methods listed in the DWARF (Construct/Prepare/SwitchAttribs/SetAttributes/wheel & traction
    // accessors/...) are a separate future TU and are NOT declared here. The embedded sibling
    // types (Wheel, SweptSphere, SimpleVehicleAttribs, AxisAlignedBox) are owned by their normal
    // headers; the
    // ones whose storage precedes the funcs' members are reconstructed minimally so the members
    // this group touches resolve BY NAME. POINTER/SIZE DIVERGENCE: the X360 absolute offsets
    // (mTransform @+16, mSimpleAttribs.mCOMOffset @+1648, mbMinWheelDistValid @+1812,
    // mWheelPlanePosAndHeight @+1712) assume the console sub-type sizes; per project rule we pin
    // BY NAME + SEQUENCE and do NOT static_assert absolute leaf offsets.
    // maWheelSpheres holds the committed CgsGeometric::SweptSphere (two Vector3Plus lanes, 0x20): a
    // type with constructors, which is why ARTIST's VehicleManager::VehicleManager (0x827E4D58) builds
    // each car's four of them in a `vector constructor iterator` loop at +0x4B0 (the opaque slice that
    // stood here had no constructor, so the loop was missing).

    class SimpleVehiclePhysics : public ExternalPhysicsBody
    {
    public:
        // DWARF BrnSimpleVehiclePhysics.h:142 declares the default constructor and its body at :312 (header-inline,
        // empty). The member constructors run through it: ARTIST's PhysicalTrafficManager::Prepare placement-builds the
        // pool's element as the vtable store plus three `vector constructor iterator` calls over maWheels (+0x130,
        // 4 x 0xE0), maWheelSpheres (+0x4B0, 4 x 0x20) and maLocalTractionPoints (+0x530, 4 x 0x10), 0x8262CD28..0x8262CD78.

        // @0x825BF158: graphics transform = physics transform with the centre-of-mass offset
        // removed from the translation (the physics body pivots about the COM; the graphics
        // mesh pivots about the model origin). Asserts the attribs are valid and both the source
        // mTransform and the produced lTransform are finite.
        Matrix44Affine GetGraphicsVehicleTransform() const;

        // @0x825BF618: inverse of the above -- store a graphics transform back as the physics
        // transform, ADDING the COM offset back into the translation. Asserts the incoming
        // graphics transform is finite.
        void SetGraphicsVehicleTransform(Matrix44Affine::InParam lTransform);

        // @0x825BF870: true when a contact point lies below the wheel plane, within a vertical
        // threshold (projected on the vehicle up axis = mTransform.yAxis). Returns false early
        // when the wheel plane has not been computed (mbMinWheelDistValid == false).
        // DWARF h:611, defined in the class (PS3 ValidateTrafficContact expands h:611..:619).
        bool IsContactBelowWheelPlane(Vector3 lContactPoint, const VecFloat lvfCullHeight) const
        {
            // DWARF BrnSimpleVehiclePhysics.h:614 / :617: lvfCompareDistance and lvfDistFromPlane, both VecFloat. ARTIST
            // 0x825BF870: contact - plane position (vsubfp), the cull height plus the plane height splatted from the
            // w lane (vaddfp), the dot with the up axis (vmsum3fp128) and one record compare; the invalid-plane exit
            // and the failed compare share one `li r3, 0` (`if (...) return true;` inside the validity test).
            if (mbMinWheelDistValid)
            {
                const VecFloat lvfCompareDistance = lvfCullHeight + mWheelPlanePosAndHeight.GetPlus();
                const VecFloat lvfDistFromPlane = rw::math::vpu::Dot(lContactPoint - mWheelPlanePosAndHeight.GetVector3(), mTransform.yAxis);
                if (lvfCompareDistance > lvfDistFromPlane)
                    return true;
            }
            return false;
        }

        // Attribs accessor (DWARF :252/:256): returns &mSimpleAttribs. Inlined here so this
        // group's transform funcs resolve it BY NAME without depending on the future TU.
        const SimpleVehicleAttribs* GetSimpleAttribs() const { return &mSimpleAttribs; }
        SimpleVehicleAttribs*       GetSimpleAttribs()       { return &mSimpleAttribs; }

        // ----- ADDITIVE GROW (C11_simple_traffic_attribs group): the SimpleVehiclePhysics body
        //       set. The leading sub-type members (maWheels/maWheelSpheres/maLocalTractionPoints/
        //       mAboveGroundTestResult) that the DWARF places before mSimpleAttribs are now laid out
        //       BY NAME below so these bodies resolve their members without raw-offset casts. -----

        // @0x826203E8: construct -- base Construct, Wheel::Clear each of the 4 wheels,
        // SimpleVehicleAttribs::Construct, zero mHandlingBodyOffset/mHalfExtent, reset the
        // above-ground result, then run the zero-argument Reset wrapper. Bodied in the .cpp.
        void Construct();

        // @0x826206D0: destruct -- base Destruct, Wheel::Clear loop, Reset. Bodied below.
        void Destruct();

        // The no-argument source wrapper (DecFIGS @0x6D8824) calls Reset(Vector3::Zero) and
        // clears the base frozen flag.  Breaker inlines that wrapper in Construct/Destruct.
        void Reset();

        // @0x825D9A58: the Vector3 overload (DecFIGS @0x6D8718).  The source parameter is real
        // and is passed in v1 by Breaker callers, although this build's body does not consume it.
        // Wheel::Reset is gated by !mSimpleAttribs.IsValid(), then the local traction points,
        // speed and crash-state flags are cleared.
        void Reset(Vector3 lInitialVelocity);

        // DecFIGS BrnSimpleVehiclePhysics.cpp:834; its emitted PS3 body @0x6B4400 is empty.
        // Breaker's callers inline the more-derived VehiclePhysics implementation, which attests
        // this non-virtual VecFloat declaration without requiring an X360 out-of-line emission.
        void UpdatePostSimulation(VecFloat lvfTimeStep);

        // @0x82602880: stamp the above-ground (down-ray) test result from a position+normal+two
        // collision-tag halfwords. Asserts the position/normal are finite (debug). Bodied below.
        void SetAboveGroundTestResult(Vector3 lvPosition, Vector3 lvNormal,
                                      u16 lu16TagHi, u16 lu16TagLo);

        // @0x825D85C0 (174 insns) -- BODIED 2026-08-11 (lifetime wave). THE SUSPENSION PROBE:
        // one wheel's downward traction line, in world space. This is the last piece of the
        // ground chain's GENERATION half -- VehicleManager::AddRaceCarTractionLineTests calls it
        // once per wheel and drops the two points straight into the stream command's
        // maLineStart[w] / maLineEnd[w].
        //
        // THE X360 EXPORT SET HAS NO JSON FOR IT (a true directory hole, re-verified this wave
        // by a name index over all 30,084). Recovered TWO independent ways that agree:
        //   1. the image bytes at 0x825D85C0..0x825D8874, decoded with a VMX128 decoder fitted
        //      and self-tested against an EXPORTED twin (VehicleManager::UpdateTriangleCache
        //      @0x82615C38, whose IDA export carries full VMX128 mnemonics);
        //   2. the PS3 export @0x6E894C, which is what gives the CONST-ness, the three parameter
        //      names and the argument types:
        //      _ZNK..SimpleVehiclePhysics15GetTractionLineENS0_19EVehicleDrivenWheelE
        //          RN2rw4math3vpu7Vector3ES7_
        //      Its member offsets match the X360 body exactly (maWheels +0x130 stride 0xE0,
        //      mTransform +0x10, mSimpleAttribs +0x5A0, its IsValid byte at +0xE4 within it).
        void GetTractionLine(EVehicleDrivenWheel leWheel,
                             Vector3& lOutSusLineStart, Vector3& lOutSusLineEnd) const;

        // DWARF BrnSimpleVehiclePhysics.h (cpp:536): the car's above-ground test ray, ten metres down.
        void GetAboveGroundTestLine(Vector3& lOutSusLineStart, Vector3& lOutSusLineEnd) const;

        // DWARF BrnSimpleVehiclePhysics.h:193.
        // Per-frame reset of the wheel/road latch set + the car-level above-ground result. The
        // X360 inlines it whole into VehicleManager::UpdateVehiclePhysics' live-car loop
        // (asm 0x826453B0..0x82645444), which is the byte source for the body: per wheel
        // {shift mbIsOnGround into mbWasOnGroundLastUpdate; clear mbIsOnGround /
        // mbIsCloseToGround / mbLineTestIsValid / mi8NumContacts / mbHasTraction}, then
        // mAboveGroundTestResult.Reset(). Bodied in BrnSimpleVehiclePhysics.cpp.
        // DWARF BrnSimpleVehiclePhysics.h:193, header-inline: ARTIST has no out-of-line copy (0x825E8A08..0x825E8A1C).
        void ResetAboveGroundTestResult() { mAboveGroundTestResult.Reset(); }

        // DWARF BrnSimpleVehiclePhysics.h:241, header-inline, four Wheel::ClearCollisions calls (0x825E8954..0x825E89CC).
        void ClearCollisions()
        {
            // ARTIST's order: the rear pair (0x825E8954 / 0x825E8960) before the front pair (0x825E8998 / 0x825E89B4).
            maWheels[eRearLeftWheel].ClearCollisions();
            maWheels[eRearRightWheel].ClearCollisions();
            maWheels[eFrontLeftWheel].ClearCollisions();
            maWheels[eFrontRightWheel].ClearCollisions();
        }

        // The first three virtuals are kept in the DecFIGS order.  The base steering implementation
        // is the ICF-folded zero-return leaf; VehiclePhysics overrides it at 0x825D4028.
        // DWARF :588 (body :590, PS3), expanded at every caller.
        void GetInverseTransform(Matrix44Affine& lOutInvTransform) const { lOutInvTransform = rw::math::vpu::InverseOfMatrixWithOrthonormal3x3(mTransform); }
        virtual VecFloat GetSteeringAngle() const;

        // @0x825B8EA8: clear the crash master flag (mbCrashing) + mbStartedFatallyCrashing. Bodied.
        // Virtual in the DWARF (BrnSimpleVehiclePhysics.cpp:786).
        virtual void ClearCrashing();

        // DWARF BrnSimpleVehiclePhysics.h:285 -- the crash master-gate getter (reads mbCrashing).
        // Trivial inline; TrafficPhysics::Update consults it before arming SetCrashing.
        bool IsCrashing() const { return mbCrashing; }

        // ----- The following SimpleVehiclePhysics methods are part of this group's ledger but are
        //       BLOCKED (fidelity:blocked): they are deep VMX128 routines whose math touches per-wheel
        //       swept-sphere / reciprocal-mass / box-inertia internals that cannot be faithfully
        //       reproduced BY NAME (their pseudocode is the degenerate "local variable allocation has
        //       failed" form and/or depends on un-homed rodata / sub-types owned by other TUs). They
        //       are DECLARED here (so the class is complete) and their structural skeletons are in the
        //       group's flags -- no fabricated math is committed. -----
        bool Prepare(Matrix44Affine::InParam lTransform, Vector3 lLinearVelocity, Vector3 lAngularVelocity,
                     Vector3 lHandlingBodyOffset, Vector3 lHalfExtent,
                     const CgsGeometric::AxisAlignedBox& lrAABB,
                     VehicleAttribs* lpAttribs, const Vector3* lpWheelPositions,
                     const f32* lpafWheelRadii);

        // OUT of the BLOCKED list 2026-08-09 (attribs-setup wave): BODIED in
        // BrnSimpleVehiclePhysics.cpp from @0x82601978 (458 insns) -- the blocker (the 20-byte
        // SimpleVehicleAttribs slice) fell with the full 240-byte type above.
        void SwitchAttribs(VehicleAttribs* lpAttribs);

        // The three DWARF overloads (BrnSimpleVehiclePhysics.h:163/:166/:170; the PS3 export set
        // carries all three mangled names -- 7355CC/734B10/734274). ALL return bool.
        //   0-arg @0x82620498 (142): refresh mSimpleAttribs from the AttribSys handling record
        // keyed by mSimpleAttribs.mAttribsKey, then chain to the 2-arg. BODIED 2026-08-09
        //     (was the unnamed sub_82620498 -- recovered by caller set + the
        //     "mSimpleAttribs.IsValid()" assert's __FILE__/__LINE__).
        //   2-arg @0x826020A0 (503): the shared tail -- mass/inertia from mSimpleAttribs +
        // per-wheel Wheel::Prepare. BODIED 2026-08-09.
        //   3-arg: declared for the class surface (the PS3 attests it); no X360 body recovered
        //     to it yet.
        bool SetAttributes();
        bool SetAttributes(const Vector3* lpaWheelPositions, const f32* lpafWheelRadii);
        bool SetAttributes(VehicleAttribs* lpAttribs, const Vector3* lpWheelPositions,
                           const f32* lpafWheelRadii);

        // OUT of the BLOCKED list 2026-08-07 (orchestrator wave): BODIED in
        // BrnSimpleVehiclePhysics.cpp from @0x825D9608 -- the "cannot be reproduced BY NAME"
        // claim was unverified and false (every lane it touches was already a named member).
        void AddTractionPoint(EVehicleDrivenWheel leWheel, Vector3 lvPosition, Vector3 lvNormal,
                              u32 lu32CollisionTag);

        // @0x825D8878 (868 insns) -- BODIED 2026-08-13 (wheel-transform wave). THE WHEELS'
        // WORLD TRANSFORM: one wheel's render matrix -- spin (mIntegrationVariables.z) about the
        // axle, steer (GetSteeringAngle, front wheels only) about up, the crash arm's
        // buckle/spin/twist triple instead while mbCrashing, composed onto mTransform, left
        // wheels mirrored pi-about-Y unless the bool says not to; translation = body position +
        // body-rotated mPosition (suspension travel lives in mPosition.y). Decode bank:
        // scratchpad wheeltransform_bank.md; body in BrnSimpleVehiclePhysics.cpp.
        //
        // PARAMETER NAME CORRECTED from this tree's earlier `lbApplySteer` guess: the PS3
        // DWARF prototype (export 0x6E78CC) names it lbHackDontReverseRightWheels, and the body
        // agrees -- the bool NEVER gates steering (steer runs unconditionally for wheels 0/1);
        // it only gates the left-wheel mirror. (The console name says "Right", the DWARF enum
        // says the mirrored wheels 0/2 are the LEFT ones; the body and enum are the authority,
        // the ABI name is kept.) Every committed caller passes false == mirror ACTIVE.
        //
        Matrix44Affine GetWheelsWorldTransfrom(EVehicleDrivenWheel leWheel,
                                               bool lbHackDontReverseRightWheels) const;
        void GetSimpleVehicleBox(CgsGeometric::Box& lrOutBox) const;

        // OUT of the BLOCKED list 2026-08-07 (wheel-cluster wave): BODIED in
        // BrnSimpleVehiclePhysics.cpp from @0x82602CB8 -- the min-height plane fit over the four
        // wheels' line-test contacts, publishing mWheelPlanePosAndHeight / mbMinWheelDistValid /
        // mbAnyWheelsDetatched. Every lane it touches was already a named member; the exported
        // PSEUDOCODE (not the asm) was the only degenerate thing about it.
        void CalculateNewWheelPlane();
        virtual void SetCrashing();

        // DWARF BrnSimpleVehiclePhysics.h:244 --
        // the body-space box half extents (mHalfExtent @+0x6A0), by value. Consumed through
        // DeformableObject::GetHalfExtents() by the WithBoxes contact fix-up (its inside-the-
        // traffic-box test, `lvx [vehPhys+0x6A0]` @0x825DC0xx).
        Vector3 GetHalfExtent() const { return mHalfExtent; }

        // DWARF BrnSimpleVehiclePhysics.h:641, header-inline: VehicleManager::UpdateTriangleCache 0x82615D6C..0x82615DCC (the half
        // extent plus the padding 0x82FB91D0, then the vector's length).
        VecFloat GetInnerCacheSphereRadius() const
        {
            return rw::math::vpu::Magnitude(mHalfExtent + kvfVehicleTriangleCachePadding);
        }

    protected:
        // ==========================================================================================
        // THE OWN-MEMBER BLOCK, SEATED 2026-08-03 (VehiclePhysics own-block wave).
        //
        // Member SEQUENCE is the DecFIGS DWARF's (BrnSimpleVehiclePhysics.h:357-373). Every OFFSET
        // in the right-hand column is an X360 ASM LITERAL or is forced with zero slack between two
        // asm literals. The two derivations know nothing about each other, and the block CLOSES:
        // its last data byte is 0x715, which 16-rounds to **0x720 == 1824**, and 0x720 is exactly
        // where `VehiclePhysics::Construct` @0x8262DC8C puts `mpAttribs` (`stw r30, 0x720(r31)`).
        //
        // THE FRAME. `SimpleVehiclePhysics::Construct` @0x82620400 calls
        // `ExternalPhysicsBody::Construct(this + 0x10)`, so the leaf's vptr occupies +0x00 and the
        // 16-aligned base sub-object starts at +0x10. Laid out from the committed base headers the
        // chain ends at +0x130 -- the asm-literal `addi r3, r31, 0x130` this Construct then uses as
        // &maWheels[0]. That closure independently re-derives Matrix33 == 48 and
        // sizeof(ExternalPhysicsBody) == 0x120:
        //     +0x10 mTransform(64)  +0x50 mLinearVelocity  +0x60 mAngularVelocity  +0x70 mbFrozen
        //     +0x80 mLocalInverseInertia(48)  +0xB0 mWorldInverseInertia(48)  +0xE0 mfMass
        //     +0xF0 mTotalLinearForce  +0x100 mTotalTorque  +0x110 mTotalLinearImpulse
        //     +0x120 mTotalAngularImpulse                                    -> ends 0x130
        //
        // HOST DIVERGENCE, stated once. The leaf vptr widens 4 -> 8 on x64 but the base is
        // 16-aligned either way, so the base chain does NOT drift. Some sub-types embedded below
        // are MINIMAL OWNING SLICES in this tree (SweptSphere is an opaque 0x20 -- correct, see
        // the closure note on it -- and Wheel/AxisAlignedBox are their own reconstructions;
        // SimpleVehicleAttribs is the FULL width-identical 240 as of 2026-08-09).
        //
        // ⭐ CORRECTED 2026-09-03 (traffic crash-severity wave). This banner used to end "So the
        // absolute console offsets below are NOT reproducible as host offsetofs and are NOT
        // static_asserted." The first half is FALSE and the second half is no longer true. MEASURED
        // on this tree's x64 build: mfSpeedMPH 1728 == 0x6C0, mDeformableAABB 1744 == 0x6D0,
        // mOriginalAABB 1776 == 0x6F0, mbCrashing 1808 == 0x710, sizeof 1824 == 0x720 -- every
        // one IDENTICAL to the console literal beside it. Nothing in the tail of this block is a
        // slice, and the leaf vptr's 4->8 widening is absorbed by the 16-aligned base, so the whole
        // own-member run reproduces exactly. Those five are now HOST static_asserts in
        // VehiclePhysics_layout_check.cpp::_AssertOwnBlockLayout, so a future edit that shifts them
        // breaks the build instead of silently moving the deformed AABB out from under
        // UpdateDeformedBBox. What is still only relatively gated is the interior of the head of
        // the block (maWheels/maWheelSpheres strides), which the arithmetic half covers.
        // ⛔ Do not re-derive this by reasoning -- it was measured with offsetof, and the previous
        // reasoning-only claim sent this wave hunting a widening ghost that does not exist.
        //
        //   X360   member                       first-hand evidence
        //   -----  ---------------------------  ------------------------------------------------
        //   0x130  maWheels[4]  stride 0xE0     Construct `addi r3,r31,0x130` + Wheel::Clear loop
        //                                       `addi r3,r3,0xE0`, 4 iterations
        //   0x4B0  maWheelSpheres[4]            closure: 0x530-0x4B0 == 128 == 4 x 32, so
        //                                       sizeof(SweptSphere) == 0x20 -- the committed
        //                                       opaque slice's size is CORRECT, not a guess
        //   0x530  maLocalTractionPoints[4]     Reset's zero loop (+0x530, stride 16)
        //   0x570  mAboveGroundTestResult       Construct `addi r11,r31,0x570`, then +0x00 pos,
        //                                       +0x10 normal, +0x20 mfVerticalDistance,
        //                                       +0x24/+0x26 the two CollisionTag halfwords,
        //                                       +0x28 mbValid -- the sub-struct's own DWARF order
        //   0x5A0  mSimpleAttribs (240)         Construct `addi r3,r31,0x5A0 ; bl
        //                                       SimpleVehicleAttribs::Construct`
        //   0x690  mHandlingBodyOffset          Construct `li r9,0x690 ; stvx128 v1,r31,r9`
        //   0x6A0  mHalfExtent                  Construct `li r8,0x6A0 ; stvx128 v1,r31,r8`
        //   0x6B0  mWheelPlanePosAndHeight      (bracketed, zero slack)
        //   0x6C0  mfSpeedMPH                   UpdateHandBrake `li r7,0x6C0 ; lvx128 v13,r3,r7`;
        //                                       AddSlam `li r10,0x6C0`
        // 0x6D0  mDeformableAABB (32)         VehicleManager::SetRaceCarCrashing
        //   0x6F0  mOriginalAABB   (32)         @0x82635438-0x82635468 copies 32 bytes FROM +0x6F0
        //                                       TO +0x6D0 -- ResetDeformableAABB() inlined. Pins
        //                                       both AABBs and sizeof(AxisAlignedBox) == 32.
        //   0x710  mbCrashing                   the console's own assert string:
        //                                       FireAssert("mbCrashing", ".../RaceCarPhysics.h", 328)
        //   0x711  mbStartedFatallyCrashing     DWARF order
        //   0x712  mbStartedDeforming           DWARF order
        //   0x713  mbCrashedThisFrame           DWARF order
        //   0x714  mbMinWheelDistValid          previously committed (gates IsContactBelowWheelPlane)
        //   0x715  mbAnyWheelsDetatched         DWARF order (last)
        //                                       -> 0x716 rounds to **0x720 == 1824**
        // ==========================================================================================
        Wheel                maWheels[eNumDrivenWheels];              // :357  @0x130 stride 0xE0
        CgsGeometric::SweptSphere maWheelSpheres[eNumDrivenWheels];   // :358  @0x4B0 stride 0x20
        Vector3              maLocalTractionPoints[eNumDrivenWheels]; // :359  @0x530 stride 0x10
        AboveGroundTestResult mAboveGroundTestResult;                 // :360  @0x570 (48 bytes)

        SimpleVehicleAttribs mSimpleAttribs;          // :361  @0x5A0 (console 240)
        Vector3      mHandlingBodyOffset;             // :362  @0x690
        Vector3      mHalfExtent;                     // :363  @0x6A0
        Vector3Plus  mWheelPlanePosAndHeight;         // :364  @0x6B0 (pos in xyz, plane height in w)
        VecFloat     mfSpeedMPH;                      // :365  @0x6C0
        CgsGeometric::AxisAlignedBox mDeformableAABB; // :366  @0x6D0
        CgsGeometric::AxisAlignedBox mOriginalAABB;   // :367  @0x6F0
        bool         mbCrashing;                      // :368  @0x710
        bool         mbStartedFatallyCrashing;        // :369  @0x711
        bool         mbStartedDeforming;              // :370  @0x712
        bool         mbCrashedThisFrame;              // :371  @0x713
        bool         mbMinWheelDistValid;             // :372  @0x714 (gates IsContactBelowWheelPlane)
        bool         mbAnyWheelsDetatched;            // :373  @0x715

    public:
        // DWARF :283. ADDED 2026-08-09 (conductor wave): X360-attested by
        // PhysicsModule::Update @0x825B0640's slow-motion block, which inlines the read
        // (`lbz 0x713(car)`) against the car GetRaceCarPhysics resolved. Placed after the
        // member run so the access-specifier does not split the layout block.
        bool HasCrashedThisFrame() const { return mbCrashedThisFrame; }

        // DWARF BrnSimpleVehiclePhysics.h:324 (dwarfdump line 286). No out-of-line body; its one
        // reader, PhysicalTrafficManager::ValidateTrafficContact @0x825CACB8, inlines it as
        // `lbz r11, 0x715(body)` at 0x825CAEAC (G32-D1). Writers: Reset 0x825D9B18 and
        // CalculateNewWheelPlane 0x82602D14 / 0x82602F50.
        bool AreAnyWheelsDetatched() const { return mbAnyWheelsDetatched; }

        // FIVE DWARF-declared read accessors
        // over the protected member run above, every one of them X360-ATTESTED by the same
        // function: BrnPhysics::Vehicle::VehicleOutputInterface::UpdateRaceCarState @0x825EC808,
        // the console's ONLY writer of RaceCarState, which inlines all five against the
        // RaceCarPhysics it is handed (asm offsets in the comments). They are declared HERE,
        // after the member run, so the access specifier cannot split the layout block.
        //   DWARF BrnSimpleVehiclePhysics.h -- GetSpeedMPH / IsFatallyCrashing /
        //   HasStartedDeforming / GetAboveGroundTestResult / GetLocalTractionPoint.
        VecFloat GetSpeedMPH() const { return mfSpeedMPH; }                          // @0x6C0 (`lvx128 v0,r30,0x6C0`)

        // DecFIGS BrnSimpleVehiclePhysics.h:297 declares `VecFloat GetSpeed() const`.
        // Breaker inlines it in StuntOffencesManager::CheckForDrift @0x826138EC:
        // load the splatted MPH register at +0x6C0 and multiply it by the splatted
        // 0.44704 MPH-to-m/s constant at unk_83017FE0. This is a genuine VecFloat
        // accessor; the VMX splat represents one scalar speed, not an xyz velocity.
        VecFloat GetSpeed() const
        {
            return mfSpeedMPH * CgsCore::KVF_MPH_TO_MPS;
        }
        // ADDITIVE GROW, read-only, no layout change.
        // VehicleManager::HandleRaceCarTrafficCarPotentialContact @0x82640518/@0x826405C0 and
        // ::PredictCarCarIntersection @0x825C5A54 both reach mDeformableAABB with BARE loads off
        // a body they were handed (`addi r9, <body>, 0x6D0` then `lvx128` at +0 / +0x10), from a
        // class that is not a friend. This is the smallest honest seam that lets those bodies read
        // it BY NAME instead of by offset; it invents no API surface beyond the read.
        const CgsGeometric::AxisAlignedBox& GetDeformableAABB() const { return mDeformableAABB; }

        // ------------------------------------------------------------------------------------
        // ResetDeformableAABB -- DWARF BrnSimpleVehiclePhysics.h:348 (declared by name in the
        // DecFIGS class outline; the X360 has no out-of-line copy because the ONE caller inlines
        // it). Snap the deformed box back onto the undeformed one.
        //
        // X360 attestation -- VehicleManager::SetRaceCarCrashing @0x82635438..0x82635468, the
        // whole inlined body, load for store (r11 == the SimpleVehiclePhysics sub-object base):
        //     0x82635438  addi r10, r11, 0x6F0     ; src = &mOriginalAABB
        //     0x8263543C  addi r9,  r11, 0x6D0     ; dst = &mDeformableAABB
        //     0x8263544C  ld   r9, 0(r11)   0x82635450  ld r7, 8(r11)
        //     0x82635454  ld   r6, 0x10(r11) 0x82635458  ld r11, 0x18(r11)
        //     0x8263545C  std  r9, 0(r10)   0x82635460  std r7, 8(r10)
        //     0x82635464  std  r6, 0x10(r10) 0x82635468  std r11, 0x18(r10)
        // -- four `ld`/`std` pairs == the 32 bytes X360Layout::KU_SVP_AABB_SIZE below, i.e. one
        // whole AxisAlignedBox. Same additive-seam shape as the accessors around it: no member,
        // no layout, no existing signature is touched.
        // ⭐ ADDED 2026-09-02 (deform close-out wave). Until now NOTHING in the tree restored
        // mDeformableAABB, so the box a crash grew stayed grown -- and since 97c3a7e1 made it the
        // CLAMP SOURCE for UpdateSkinningOffsets, a stale one also mis-clamps the next impact.
        // ------------------------------------------------------------------------------------
        void ResetDeformableAABB() { mDeformableAABB = mOriginalAABB; }   // DWARF :348

        // ------------------------------------------------------------------------------------
        // SetDeformableBBox -- DWARF BrnSimpleVehiclePhysics.h:298
        //     void SetDeformableBBox(const AxisAlignedBox &);
        // (DecFIGS also shows the ONE call site: BrnDeformableObject.cpp:166 ->
        // `Vehicle::SimpleVehiclePhysics::SetDeformableBBox(...)`, i.e. UpdateDeformedBBox.)
        //
        // The X360 has no out-of-line copy because that one caller INLINES it --
        // DeformableObject::UpdateDeformedBBox @0x825E0D78..0x825E0DB0 stack-stages the
        // accumulated v12/v13 and copies both 16-byte halves into the body:
        //     0x825E0D7C  lwz  r10, 0x194C(r3)     ; the attached SimpleVehiclePhysics
        //     0x825E0D84  addi r10, r10, 0x6D0     ; &mDeformableAABB
        //     0x825E0D94..0x825E0DB0  four ld/std pairs == 32 bytes == one AxisAlignedBox
        //
        // ⭐ ADDED 2026-09-03 (traffic crash-severity wave). Until now UpdateDeformedBBox
        // reproduced those stores as RAW HOST BYTE WRITES at +0x6D0/+0x6E0 -- console offsets
        // applied to the x64 object, which the own-member banner above explicitly warns are "NOT
        // reproducible as host offsetofs". They happen to be reproducible for THIS class (measured,
        // and now GATED in VehiclePhysics_layout_check.cpp::_AssertOwnBlockLayout: host
        // mfSpeedMPH 0x6C0, mDeformableAABB 0x6D0, mOriginalAABB 0x6F0, mbCrashing 0x710,
        // sizeof 0x720 -- every one identical to the console), so the raw writes were landing on
        // the right members; but a producer reaching a member by literal while every consumer
        // reads it through GetDeformableAABB() is one header edit away from silently writing
        // somewhere else, with nothing to catch it. This is the named seam the DWARF already
        // declares, same additive shape as ResetDeformableAABB above: no member, no layout.
        // ------------------------------------------------------------------------------------
        void SetDeformableBBox(const CgsGeometric::AxisAlignedBox& lrNewBox)   // DWARF :298
        {
            mDeformableAABB = lrNewBox;
        }

        bool     IsFatallyCrashing() const { return mbStartedFatallyCrashing; }      // @0x711 (`lbz r11,0x711(r30)`)
        bool     HasStartedDeforming() const { return mbStartedDeforming; }          // @0x712 (`lbz r11,0x712(r30)`)
        // ADDITIVE named seats (2026-09-02, traffic-deformation wave) for the two latches
        // DeformableObject::ApplySensorImpulse @0x826078B0 pokes STRAIGHT into the body it owns
        // (`lwz r10, 0x194C(this)` == mpVehicle, then `stb 1, 0x712(r10)` @0x82607F28 for every
        // owner and `stb 1, 0x711(r10)` @0x82607F44 when the owner byte is TRAFFIC_VEHICLE).
        // Read back by VehicleOutputInterface::WriteOut* as PhysicalTrafficState::mbIsDeforming /
        // mbIsFatallyCrashing and by TrafficPhysics::Update. Same seam shape as the read-only
        // accessors above; no layout change. Cleared by Prepare (@0x8262FE90) and
        // DeformableObject::ResetDeformation (@0x8263A594).
        void     SetStartedDeforming()       { mbStartedDeforming = true; }         // @0x712
        void     SetStartedFatallyCrashing() { mbStartedFatallyCrashing = true; }   // @0x711
        // ADDITIVE 2026-09-02 (takedown-chain wave): the DWARF-attested spelling of the same seat
        // (BrnSimpleVehiclePhysics.h:274 `void SetFatallyCrashing();`), which is the name the
        // DWARF hints for VehicleManager::ProcessContactSpies @0x82646E38 (`stb 1, 0x711`) use.
        // Same store as SetStartedFatallyCrashing above; prefer this name in new code.
        void     SetFatallyCrashing()        { mbStartedFatallyCrashing = true; }   // @0x711 (DWARF :274)
        // The matching CLEAR, same seam (2026-09-02, deform close-out wave). X360
        // DeformableObject::ResetDeformation @0x8263A594 `stb r28, 0x712(r9)` with
        // r9 == *(model+0x194C) == this VehiclePhysics -- the reset drops the latch
        // ApplySensorImpulse @0x82607F28 raised. Nothing in the tree cleared it.
        void     ClearStartedDeforming()     { mbStartedDeforming = false; }        // @0x712
        const AboveGroundTestResult* GetAboveGroundTestResult() const                // @0x570 (`addi r11,r31,0x570`)
        {
            return &mAboveGroundTestResult;
        }
        Vector3 GetLocalTractionPoint(u8 lu8Wheel) const                             // @0x530 stride 16
        {                                                                            // (`r29 = (wheel+0x53)<<4 ; lvx128 v0,r29,r30`)
            return maLocalTractionPoints[lu8Wheel];
        }

        // ADDED wave T3 (physical traffic). DWARF BrnSimpleVehiclePhysics.h:214
        // (`const Wheel* GetWheel(EVehicleDrivenWheel) const`) -- the BASE's own wheel accessor,
        // which the tree previously carried only on the derived VehiclePhysics (:244, by
        // reference). X360-attested by VehicleOutputInterface::AddTrafficState @0x825EC390, whose
        // per-wheel loop walks `<physics>+0x130 + 224*i` -- maWheels below -- off a
        // SimpleVehiclePhysics*, the static type PhysicalTrafficVehicle::mpVehicleBody has.
        // Declaration + inline body only: no member, layout or existing signature is touched, and
        // VehiclePhysics::GetWheel continues to hide this one for every existing caller.
        const Wheel* GetWheel(EVehicleDrivenWheel leWheel) const { return &maWheels[leWheel]; }
        // Mutable twin (DWARF BrnSimpleVehiclePhysics.h: `Wheel* GetWheel(EVehicleDrivenWheel)`,
        // resolved by DeformableObject::UpdateWheels @0x826254C0, which walks
        // `<physics>+0x130 + 224*i` and WRITES the wheel: SetPosition, the state byte, the
        // twist lane). Same seam as the const one; no member or layout is touched.
        Wheel* GetWheel(EVehicleDrivenWheel leWheel) { return &maWheels[leWheel]; }
    };

    // The console sizes this block closes on, exported so the layout gate and the VehiclePhysics
    // own-block map can assert against ONE copy of each number instead of re-typing literals.
    // Every one is an X360 asm literal or forced with zero slack between two of them (see the map
    // above). They describe the CONSOLE object, not the host reconstruction.
    namespace X360Layout
    {
        const unsigned KU_SVP_BASE_END              = 0x130u;  // asm: Construct `addi r3,r31,0x130`
        const unsigned KU_SVP_WHEEL_STRIDE          = 0xE0u;   // asm: Wheel::Clear loop
        const unsigned KU_SVP_SWEPTSPHERE_SIZE      = 0x20u;   // closure 0x530-0x4B0 == 4*0x20
        const unsigned KU_SVP_ABOVEGROUND_OFF       = 0x570u;  // asm: `addi r11,r31,0x570`
        const unsigned KU_SVP_ABOVEGROUND_SIZE      = 0x30u;   // +0x28 mbValid -> 16-round
        const unsigned KU_SVP_SIMPLEATTRIBS_OFF     = 0x5A0u;  // asm: `addi r3,r31,0x5A0`
        const unsigned KU_SVP_HANDLINGBODYOFFSET    = 0x690u;  // asm: `li r9,0x690`
        const unsigned KU_SVP_DEFORMABLE_AABB_OFF   = 0x6D0u;  // asm: SetRaceCarCrashing copy dst
        const unsigned KU_SVP_ORIGINAL_AABB_OFF     = 0x6F0u;  // asm: SetRaceCarCrashing copy src
        const unsigned KU_SVP_AABB_SIZE             = 0x20u;   // asm: the copy is 4 x `ld`/`std`
        const unsigned KU_SVP_MBCRASHING_OFF        = 0x710u;  // console assert RaceCarPhysics.h:328
        const unsigned KU_SVP_SIZEOF                = 0x720u;  // == VehiclePhysics::mpAttribs offset
    }
}
}

#ifndef CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE
#define CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\vehiclemanager\\vehiclephysics\\BrnSimpleVehiclePhysics.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnPhysics { namespace Vehicle {
    inline Matrix44Affine SimpleVehiclePhysics::GetGraphicsVehicleTransform() const
    {
        // The asserts name BrnSimpleVehiclePhysics.h lines 356..358 and 367 (0x825BF188 / 0x825BF350 /
        // 0x825BF3DC / 0x825BF5F4): a header-inline body in the original.
        CGS_ASSERT_AT(GetSimpleAttribs()->IsValid(), "GetSimpleAttribs()->IsValid()",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 356);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(mTransform), "RwMathVPU::IsValid( mTransform )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 357);
        CGS_ASSERT_AT(rw::math::vpu::IsValid(GetSimpleAttribs()->mCOMOffset),
                      "RwMathVPU::IsValid( GetSimpleAttribs()->mCOMOffset )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 358);

        Matrix44Affine lTransform = mTransform;
        lTransform.wAxis -= mTransform.xAxis * GetSimpleAttribs()->mCOMOffset.X()
                            + mTransform.yAxis * GetSimpleAttribs()->mCOMOffset.Y()
                            + mTransform.zAxis * GetSimpleAttribs()->mCOMOffset.Z();

        CGS_ASSERT_AT(rw::math::vpu::IsValid(lTransform), "RwMathVPU::IsValid( lTransform )",
                      CGS_ARTIST_BRNSIMPLEVEHICLEPHYSICS_H_FILE, 367);
        return lTransform;
    }
}}
