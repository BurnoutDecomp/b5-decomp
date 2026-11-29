#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsTriangleList.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX. CgsSceneManager::CgsCollision::TriangleList:
//   CheckAlignment    @ 0x825B3858 — assert the triangle base pointer is 16-byte aligned.
//   ValidateTriangles @ 0x825C0C28 — debug-validate every Triangle4 record in the list.
//
// Behaviour-faithful to the X360 pseudocode. Both are debug-only validation helpers
// (assert-on-failure, otherwise no observable effect). The asm `result` register is the
// `this` pointer (the leading int arg = `this`, IDA-style).

namespace CgsSceneManager
{
namespace CgsCollision
{
    void TriangleList::CheckAlignment() const
    {
        const intptr_t liTriangleAddress = reinterpret_cast<intptr_t>(mpTriangles);
        CGS_ASSERT_STREAM_AT(liTriangleAddress % 16 == 0,
            "Triangles not aligned to 16 bytes: "
            << CgsDev::E_PRINTMODE_HEXONCE << static_cast<s32>(liTriangleAddress) << "\n",
            "..\\..\\..\\GameShared\\GameClasses\\SceneManager/Collision/Primitives/CgsTriangleList.h", 164);
    }

    void TriangleList::ValidateTriangles() const
    {
        for (s32 liTriangle = 0; liTriangle < miNumTriangles; ++liTriangle)
        {
            mpTriangles[liTriangle].AssertIsValid();
        }
    }
}
}
