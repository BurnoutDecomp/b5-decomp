#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoup.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include <cstring>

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
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\primitives\\polygonsoup\\CgsPolygonSoup.h";

namespace CgsGeometric
{
    // Raw ARTIST 828AF0D0: unsigned packed halfwords, signed 32-bit origin
    // addition, conversion to float, then scale. The porter emits native-endian
    // halfwords; this reads the external serialized vertex record, not object offsets.
    Vector3 PolygonSoup::GetVertexPosition(u8 lu8VertexIndex) const
    {
        CGS_ASSERT(lu8VertexIndex < mu8NumVertices, "lu8VertexIndex < GetNumVertices()");
        u16 lauPacked[3];
        std::memcpy(lauPacked, mpVertices + KI_VERTEX_STRIDE * lu8VertexIndex, sizeof(lauPacked));
        const rw::math::vpu::VectorIntrinsic lResult = {
            static_cast<f32>(static_cast<s32>(static_cast<u32>(miPosX) + lauPacked[0])) * mfScale,
            static_cast<f32>(static_cast<s32>(static_cast<u32>(miPosY) + lauPacked[1])) * mfScale,
            static_cast<f32>(static_cast<s32>(static_cast<u32>(miPosZ) + lauPacked[2])) * mfScale,
            0.f };
        return Vector3(lResult);
    }

}
