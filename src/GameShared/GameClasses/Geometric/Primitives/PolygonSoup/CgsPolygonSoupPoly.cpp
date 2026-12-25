#include "GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupPoly.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Numeric/CgsVPUConstantInitializers.h"

// ============================================================================
// CgsGeometric::PolygonSoupPoly's five vector constants, DWARF CgsPolygonSoupPoly.cpp:33..:37. The two decoders,
// GetEdgeCosineUncompressed 0x82839568 and LoadEdgeCosines 0x8283A120, are inlines of the header their asserts name.
// ============================================================================

namespace CgsGeometric
{
    using rw::math::vpu::VectorIntrinsic;

    // ------------------------------------------------------------------------
    // Set at start-up; each value is its initializer's argument in ARTIST. The scale's word is 0x411DE9E7 (0x820DF65C),
    // one ulp above float32(pi * pi).
    // ------------------------------------------------------------------------
    const VectorIntrinsic gPolygonSoupPoly_EdgeAngleMask =          // ARTIST 0x82C6DA98: the 5-bit code mask
        CgsNumeric::CreateIntegerVector(0x1F);
    const VectorIntrinsic gPolygonSoupPoly_EdgeDecompressScale =    // ARTIST 0x82C6DAC8, 0x820DF65C
        CgsNumeric::CreateFloatVector(9.86960506439209f);
    const VectorIntrinsic gPolygonSoupPoly_EdgePermuteMask =        // ARTIST 0x82C6DB00: byte 8 + k across word k
        CgsNumeric::CreateIntegerVector(0x08080808, 0x09090909, 0x0A0A0A0A, 0x0B0B0B0B);
    const VectorIntrinsic gPolygonSoupPoly_Eight =                  // ARTIST 0x82C6DB50: the vslw shift base
        CgsNumeric::CreateIntegerVector(8, 8, 8, 8);
    const VectorIntrinsic gPolygonSoupPoly_MaxShift =               // ARTIST 0x82C6DB90: the vminuw shift clamp
        CgsNumeric::CreateIntegerVector(28, 28, 28, 28);
}

// The record is SERIALISED (it lives inside WORLDCOL.BIN) and pointer-free, so
// its console size is a contract this host must keep exactly.
namespace
{
    typedef char KI_POLYGON_SOUP_POLY_IS_12_BYTES
        [(sizeof(CgsGeometric::PolygonSoupPoly) == 12) ? 1 : -1];
    typedef char KI_POLYGON_SOUP_POLY_TAG_IS_U32
        [(sizeof(((CgsGeometric::PolygonSoupPoly*)0)->muSurfaceTag) == 4) ? 1 : -1];
    typedef char KI_POLYGON_SOUP_POLY_EDGE_CODES_ARE_4
        [(sizeof(((CgsGeometric::PolygonSoupPoly*)0)->mauCompressedEdgeCosines) == 4) ? 1 : -1];
}
