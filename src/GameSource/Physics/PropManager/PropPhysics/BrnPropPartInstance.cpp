#include "GameSource/Physics/PropManager/PropPhysics/BrnPropPartInstance.h"
#include "rw/math/vpu/vector3_operation.h"           // rw::math::vpu::IsValid(Vector3)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT
#define CGS_ARTIST_BRN_PROP_PART_INSTANCE_ASSERT_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\physics\\propmanager\\PropPhysics/BrnPropPartInstance.h" // ARTIST filename 0x82095E08
// ===========================================================================
// BrnPhysics::Props::PropPartInstance out-of-line setters, reconstructed store-for-
// store from BURNOUT_X360_ARTIST.XEX (SetPosition @0x825DE798,
// SetLinearVelocity @0x825DE860). Each runs the SDK's non-gating per-lane finiteness
// tripwire (RwMath::IsValid) then stores the vector at its member offset.
// ===========================================================================

namespace BrnPhysics
{
namespace Props
{

    // X360 0x825DE798. Non-gating finiteness tripwire (per-lane vcmpeqfp self-equality NaN
    // check on x/y/z) then stores the position at this+0.
    void PropPartInstance::SetPosition(Vector3 lPosition)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lPosition), "RwMath::IsValid( lPosition )", CGS_ARTIST_BRN_PROP_PART_INSTANCE_ASSERT_FILE, 191);
        mPos = lPosition;
    }

    // X360 0x825DE860. Non-gating finiteness tripwire (per-lane vcmpeqfp self-equality NaN
    // check on x/y/z) then stores the linear velocity at this+0x10.
    void PropPartInstance::SetLinearVelocity(Vector3 lLinearVelocity)
    {
        CGS_ASSERT_AT(rw::math::vpu::IsValid(lLinearVelocity), "RwMath::IsValid( lLinearVelocity )", CGS_ARTIST_BRN_PROP_PART_INSTANCE_ASSERT_FILE, 205);
        mLinearVelocity = lLinearVelocity;
    }
}
}
