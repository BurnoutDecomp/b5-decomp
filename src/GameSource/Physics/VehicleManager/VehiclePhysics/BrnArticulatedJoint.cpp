#include "GameSource/Physics/VehicleManager/VehiclePhysics/BrnArticulatedJoint.h"

#include "rw/math/vpu/vector3_operation.h"               // rw::math::vpu::IsValid(Vector3)
#include "rw/math/vpu/matrix44affine_operation.h"       // rw::math::vpu::IsValid(Matrix44Affine) (Set)
#include "GameShared/GameClasses/Core/CgsAssert.h"        // CGS_ASSERT

#include "GameSource/World/BrnEntityTypes.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"

#include <cstddef>                                       // offsetof (layout gate)
#define CGS_ARTIST_BRNARTICULATEDJOINT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/VehicleManager/VehiclePhysics/BrnArticulatedJoint.cpp"
// BrnPhysics::Vehicle::ArticulatedJoint::Set -- reconstructed store-for-store from
// BURNOUT_X360_ARTIST.XEX @ 0x825D7BC0.
//
// The X360 validates the parent->joint transform (an RwMathVPU::IsValid NaN check over
// the matrix's three populated lanes of each of its four rows -- the asm splats lanes
// 0/1/2 of each row register and self-compares with vcmpeqfp., AND-ing the four row
// results), fires the baked assert "RwMathVPU::IsValid( lParentToJointTransform )" on
// failure, then copies the four 16-byte rows (4x lvx128/stvx128 @ +0x00/+0x10/+0x20/
// +0x30) and stores the 64-bit joint id (`std r26, 0x40(r28)`).
//
// IsValid(Matrix44Affine) is reproduced as the per-row IsValid(Vector3) self-equality
// over the four rows (the canonical rw::math::vpu::IsValid(Vector3) = x==x && y==y &&
// z==z). The matrix copy is a memberwise Matrix44Affine assignment (the four-row vector
// copy), and the id is stored as the full u64.
namespace BrnPhysics
{
namespace Vehicle
{

    // ---------------------------------------------------------------------------------------
    // _AssertLayout -- never called; the gate that keeps this class on its console seats.
    //
    // AN ABSOLUTE offsetof GATE IS LEGITIMATE HERE, unlike the console-arithmetic gates one
    // level up (VehiclePhysics_layout_check.cpp): this class owns NO pointers and embeds no
    // reconstruction whose host size can drift -- Matrix44Affine is four 16-byte float rows and
    // ArticulatedJointId is one u64 -- so the host layout must reproduce the X360's byte for byte.
    //
    // THE FIRST VERSION OF THIS GATE WAS VACUOUS AND THE TAMPER TEST CAUGHT IT. It was
    // `static_assert(sizeof(ArticulatedJoint) == 80)` alone, in BrnArticulatedJointPool.cpp.
    // Adding a spare `u32` member to this class did NOT fail it: 64 + 8 == 72 and the type is
    // alignas(16) via Matrix44Affine, so there are EIGHT bytes of tail padding and anything up to
    // that size slides in free. The sizeof assert can only ever catch growth PAST 80; what
    // actually bites is DISPLACEMENT, and only the offsetof line below catches that (re-tested by
    // inserting a u32 before mJointId: `error C2338` on the +0x40 assert, as required).
    // ---------------------------------------------------------------------------------------
    void ArticulatedJoint::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(rw::math::vpu::Matrix44Affine) == 64),
                      "Matrix44Affine is four 16-byte rows; ArticulatedJoint::Set @0x825D7BC0 "
                      "copies it as 4x lvx128/stvx128 at +0x00/+0x10/+0x20/+0x30");
        CGS_STATIC_ASSERT((sizeof(ArticulatedJointId) == 8),
                      "ArticulatedJointId is one packed u64 (`std r26, 0x40(r28)`)");
        CGS_STATIC_ASSERT((offsetof(ArticulatedJoint, mParentToJointTransform) == 0x00),
                      "mParentToJointTransform @+0x00 -- Construct @0x825B8DC0 stores row 0 with "
                      "`stvx128 v0, r0, r3` (zero displacement from this)");
        CGS_STATIC_ASSERT((offsetof(ArticulatedJoint, mJointId) == 0x40),
                      "mJointId @+0x40 -- Construct @0x825B8DC0 `std r10, 0x40(r3)` and Set "
                      "@0x825D7BC0 `std r26, 0x40(r28)`");
        CGS_STATIC_ASSERT((sizeof(ArticulatedJoint) == 80),
                      "ArticulatedJointPool::Construct @0x82600938 indexes maJoints with i*80 "
                      "(slwi r11,r31,2 ; add r11,r31,r11 ; slwi r11,r11,4), and the embedded pool "
                      "must stay 832 bytes for BrnPhysicalTrafficManager.h's +103616..+104448 span");
        CGS_STATIC_ASSERT((__alignof(ArticulatedJoint) == 16),
                      "16-aligned via Matrix44Affine -- that alignment is what rounds 72 up to 80");
    }

    // ---------------------------------------------------------------------------------------
    // ArticulatedJoint::Construct  @0x825B8DC0  (54 instructions)
    //   Builds an identity Matrix44Affine in a stack frame and stores it as four 16-byte rows
    //   (lvx128/stvx128 to r3+0x00/+0x10/+0x20/+0x30), then constructs the joint id.
    //
    // The identity is proven by the literals: flt_82001C98 == 1.0f is stored at the three
    // diagonal lanes only (var_40 / var_2C / var_18, i.e. row0.x, row1.y, row2.z) and
    // flt_82001CC0 == 0.0f at every other populated lane, with four `stw r11(=0)` covering the
    // four rows' .w lanes. That is Matrix44Affine::SetIdentity() -- which sets wAxis to
    // (0,0,0,0), matching the console (an AFFINE matrix's implicit last column is not stored).
    //
    // RETURN TYPE. IDA types this `int __fastcall(int result)` and the pseudocode "returns"
    // r3. There is no return value: r3 is simply still live at the `blr` because it is the
    // implicit `this`. The DWARF declares `void Construct()` (BrnArticulatedJoint.h:100) and the
    // ladder puts DWARF above Hex-Rays for declaration shape, so `void` is what is committed.
    // ---------------------------------------------------------------------------------------
    void ArticulatedJoint::Construct()
    {
        mParentToJointTransform.SetIdentity();
        mJointId.Construct();
    }

    void ArticulatedJoint::Set(const rw::math::vpu::Matrix44Affine& lParentToJointTransform,
                               ArticulatedJointId lJointId)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lParentToJointTransform),
                   "RwMathVPU::IsValid( lParentToJointTransform )", CGS_ARTIST_BRNARTICULATEDJOINT_FILE, 70);

        mParentToJointTransform = lParentToJointTransform;  // 4x 16B row copy (lvx128/stvx128)
        mJointId = lJointId;                                 // std r26, 0x40(r28) -- full u64
    }

    // DWARF BrnArticulatedJoint.h:108; inlined in DrawPhysicalTraffic at
    // 0x825ED804/810/818/82C: read the four rows at joint +0/+16/+32/+48.
    rw::math::vpu::Matrix44Affine ArticulatedJoint::GetParentToJointTransform() const
    {
        return mParentToJointTransform;
    }
}
}
