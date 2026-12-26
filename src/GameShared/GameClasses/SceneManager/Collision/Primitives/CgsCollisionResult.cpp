#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsCollisionResult.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// Reconstructed from BURNOUT_X360_ARTIST.XEX. CgsSceneManager::CgsCollision result
// containers:
//   CollisionResultList::SetNumResults @ 0x8280FFE8 — set the 16-bit result count.
//   CollisionResultList::GetResult     @ 0x828A9EF8 — bounds-checked result accessor.

namespace CgsSceneManager
{
namespace CgsCollision
{
    // -------------------------------------------------------------------------
    // CollisionResultList::SetNumResults @ 0x8280FFE8
    //
    //   0x8280FFE8  sth  r4, 0xC(r3)   ; this->mu16NumResults = lu16NumResults
    //   0x8280FFEC  blr                ; return this (r3 unchanged)
    //
    // A single 16-bit store of the count into offset 0xC, returning `this`. The arg
    // arrives as a halfword (the caller PolygonSoupTesterJob::ExecuteFillTriangleCache
    // passes the triangle-cache fill count); truncated to u16 by the sth.
    // -------------------------------------------------------------------------
    CollisionResultList* CollisionResultList::SetNumResults(u16 lu16NumResults)
    {
        mu16NumResults = lu16NumResults;
        return this;
    }

    // CollisionResultList::GetLineTestResult @ 0x828A9EF8 is header-inline now: CgsCollisionResult.h (DWARF CgsCollisionResultList.h:142 / :143).
}
}
