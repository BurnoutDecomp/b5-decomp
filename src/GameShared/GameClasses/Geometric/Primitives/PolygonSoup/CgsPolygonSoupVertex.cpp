#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupVertex.h"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"

namespace CgsGeometric
{
    // Keeps the low half of X, Y and Z (ARTIST 0x82C6DBD0), DWARF :27.
    const rw::math::vpu::VectorIntrinsic gPolygonSoupVertex_16BitVertexZeroMask =
        CgsNumeric::CreateIntegerVector(0xFFFF, 0xFFFF, 0xFFFF, 0);

    // Brings the two bytes of each component into the low half of its word (ARTIST 0x82C6DC10), DWARF :28.
    const rw::math::vpu::VectorIntrinsic gPolygonSoupVertex_16BitVertexPermuteMask =
        CgsNumeric::CreateIntegerVector(0x00000001, 0x00000203, 0x00000405, 0x00000000);
}
