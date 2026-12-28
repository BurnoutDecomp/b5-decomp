#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

// Reconstructed from BURNOUT_X360_ARTIST.XEX. CgsGeometric::PolygonSoup:
//   GetPolygon @ 0x8283A978 — return &mpPolygons[12 * lu8PolyIndex], asserting the index
//                             is in range (lu8PolyIndex < GetNumPolygons()).
//   GetVertex  @ 0x8283A9F0 — return &mpVertices[6 * lu16VertexIndex], asserting the index
//                             is in range (lu16VertexIndex < GetNumVertices()).
//
// Behaviour-faithful to the X360 pseudocode. The asm reads the index into r31 (after the
// clrlwi width truncation), bounds-checks it against the u8 count, then computes
// base + stride*index and returns that byte cursor. The leading int arg = `this`.

static const char KAC_ARTIST_ASSERT_FILE[] =
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\intersection\\../Primitives/PolygonSoup/CgsPolygonSoup.h";   // 0x820F3EB0

namespace CgsGeometric
{
    // ARTIST 0x828AF0D0 (DWARF CgsPolygonSoup.h:202): the packed vertex gives its position from the soup's origin and scale.
    Vector3 PolygonSoup::GetVertexPosition(u8 lu8VertexIndex) const
    {
        CGS_ASSERT_AT(lu8VertexIndex < GetNumVertices(), "lu8VertexIndex < GetNumVertices()",
            KAC_ARTIST_ASSERT_FILE, 202 /* ARTIST 0x828AF0FC */);
        return reinterpret_cast<const PolygonSoupVertex*>(mpVertices)[lu8VertexIndex].GetVector3(miPosX, miPosY, miPosZ, mfScale);
    }

}
