#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "rw/math/vpu/vector3_operation.h"           // IsValid / IsZero

// Reconstructed from BURNOUT_X360_ARTIST.XEX. CgsSceneManager::CgsCollision result
// containers:
//   CollisionResultList::SetNumResults @ 0x8280FFE8 — set the 16-bit result count.
//   CollisionResultList::GetResult     @ 0x828A9EF8 — bounds-checked result accessor.
//   PrimitiveTestResult::IsValid       @ 0x82921378 — VMX validity test (KEYSTONE).

namespace CgsSceneManager
{
namespace CgsCollision
{
    // -------------------------------------------------------------------------
    // CollisionResultList::SetNumResults @ 0x8280FFE8
    //
    //   0x8280FFE8  sth  r4, 0xC(r3)   ; this->mu16NumResults = (u16)liNumResults
    //   0x8280FFEC  blr                ; return this (r3 unchanged)
    //
    // A single 16-bit store of the count into offset 0xC, returning `this`. The arg
    // arrives as a halfword (the caller PolygonSoupTesterJob::ExecuteFillTriangleCache
    // passes the triangle-cache fill count); truncated to u16 by the sth.
    // -------------------------------------------------------------------------
    CollisionResultList* CollisionResultList::SetNumResults(s32 liNumResults)
    {
        mu16NumResults = static_cast<u16>(liNumResults);
        return this;
    }

    // CollisionResultList::GetLineTestResult @ 0x828A9EF8 is header-inline now: CgsCollisionResult.h (DWARF CgsCollisionResultList.h:142 / :143).

    // -------------------------------------------------------------------------
    // PrimitiveTestResult::IsValid @ 0x82921378: the four vectors hold no NaN, and neither normal is zero within rwmath's
    // EPSILON (0x821016C0, 2^-23).
    // -------------------------------------------------------------------------
    bool PrimitiveTestResult::IsValid() const
    {
        return rw::math::vpu::IsValid(mPrimitive0Normal)
            && rw::math::vpu::IsValid(mPrimitive1Normal)
            && rw::math::vpu::IsValid(mPrimitive0Contact.GetVector3())
            && rw::math::vpu::IsValid(mPrimitive1Contact.GetVector3())
            && !rw::math::vpu::IsZero(mPrimitive0Normal)
            && !rw::math::vpu::IsZero(mPrimitive1Normal);
    }
}
}
