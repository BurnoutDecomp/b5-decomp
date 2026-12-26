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
    // CollisionResultList::SetNumResults @ 0x8280FFE8 is header-inline: CgsCollisionResult.h (DWARF CgsCollisionResultList.h:159).
    // CollisionResultList::GetLineTestResult @ 0x828A9EF8 is header-inline now: CgsCollisionResult.h (DWARF CgsCollisionResultList.h:142 / :143).
}
}
