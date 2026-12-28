#ifndef CGS_POLYGON_SOUP_POLY_H
#define CGS_POLYGON_SOUP_POLY_H

#include "types.hpp"
#include "BrnCommonTypes.h"   // VecFloat (rw::math::vpu::Vector4)
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"
#include "SDKs/EATech/include/rw/math/vpu/scalar.h"                                   // IsValid(VecFloat)
#include "SDKs/EATech/include/rw/math/vpl/detail/xenon/vec_operation_inline.h"       // VecPermute, VecAnd, VecSplat_Word
#include "rw/math/fpu/scalar_operation.h"                                             // fpu::IsValid / IsZero
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"                          // the streamed asserts
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"                             // NewtonRaphsonReciprocal2

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/PolygonSoup/CgsPolygonSoupPoly.h
//
// CgsGeometric::PolygonSoupPoly -- one polygon record inside a relocated
// PolygonSoup collision resource. OWNING home reconstructed from the X360
// ARTIST build:
//
//   CgsGeometric::PolygonSoupPoly::GetEdgeCosineUncompressed @ 0x82839568  (38)
//   CgsGeometric::PolygonSoupPoly::LoadEdgeCosines           @ 0x8283A120 (534)
//
// SOURCE PATH, read out of the image (the file string the LoadEdgeCosines
// asserts carry, @0x820DF680):
//   d:\p4\b5_main\burnout\main\code\gameshared\gameclasses\geometric\primitives\
//   polygonsoup\CgsPolygonSoupPoly.h
//
// ⭐⭐ 2026-08-11 (the extractor wave): THE OPAQUE 8-BYTE HEADER IS RETIRED.
// This header used to carry `u8 mauHeader[8]` with the note "an opaque on-disk
// record header that this function never reads ... sized (not interpreted) to
// keep the +0x08 displacement exact". ExtractTriangle4ListIntersectingSphere
// @0x82844C80 reads every one of those eight bytes, so they are named now:
//
//   +0x00  u32 muSurfaceTag              `lwz r29, 0(r31)` @0x82844D58, handed to
//                                        PolySoupAddToTriangleBuffer as
//                                        luSurfaceTag and ending up in
//                                        Triangle4::mSurfaceTags.
//   +0x04  u8  mau8VertexIndex[4]        `lbz r11, 4(r31)` .. `lbz r6, 7(r31)`,
//                                        each `rotlwi ,4` (x16) into the unpacked
//                                        vertex buffer. Slot 3 is
//                                        KU8_POLYGON_NO_VERTEX (0xFF) on a
//                                        TRIANGLE record and the triangle paths
//                                        never read it.
//   +0x08  u8  mauCompressedEdgeCosines[4]
//                                        one compressed cosine exponent per edge;
//                                        the low 5 bits are the shift.
//   sizeof == 12 == CgsPolygonSoup.h's KI_POLYGON_STRIDE.
//
// ⭐ SERIALISED. This record lives inside WORLDCOL.BIN, so every slot keeps its
// console width; it is pointer-free, so it is pinnable and the sizeof gate in
// the .cpp is meaningful.
//
// ⭐ THE PERIMETER ORDER, and it is the key to reading LoadEdgeCosines' outputs.
// CgsPolygonSoup.h:25 already records, MEASURED over WORLDCOL.BIN, that "a quad's
// four indices are a STRIP, not a fan: they run 0-1-3-2 around the perimeter".
// LoadEdgeCosines emits one cosine per vertex slot, for the perimeter edge
// LEAVING that vertex:
//   quad     : out0 = V0->V1   out1 = V1->V3   out2 = V2->V0   out3 = V3->V2
//   triangle : out0 = V0->V1   out1 = V1->V2   out2 = V2->V0   out3 = unused
// which is exactly how the extractor re-associates them onto its two split
// triangles (0,1,2) and (3,2,1) -- proved by matching the four output pointers
// against the four PolySoupAddToTriangleBuffer argument slots at 0x82844E60,
// 0x82844EC0, 0x82844F20 and 0x82844F80.
// ============================================================================

#define CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\primitives\\polygonsoup\\CgsPolygonSoupPoly.h"   // ARTIST 0x820DF680

namespace CgsGeometric
{
    // DWARF CgsPolygonSoupPoly.h:43..:47, defined in CgsPolygonSoupPoly.cpp:33..:37.
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupPoly_EdgeAngleMask;
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupPoly_EdgeDecompressScale;
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupPoly_EdgePermuteMask;
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupPoly_Eight;
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupPoly_MaxShift;

    struct PolygonSoupPoly
    {
        // +0x00  the polygon's surface tag, read whole as a u32.
        u32 muSurfaceTag;

        // +0x04  four vertex indices into the soup's packed vertex array.
        u8 mau8VertexIndex[4];

        // +0x08  One compressed cosine exponent per edge (0..3). The low 5 bits
        // (& 0x1F) of each byte are the shift used to reconstruct the cosine.
        u8 mauCompressedEdgeCosines[4];

        // GetEdgeCosineUncompressed @ 0x82839568 -- decode the cosine of the
        // angle across edge `liEdge`. Asserts liEdge in [0,4). Returns a double.
        f32 GetEdgeCosineUncompressed(s32 liEdge) const;

        // LoadEdgeCosines @0x8283A120 -- decode all four at once into broadcast
        // VecFloats. Same formula as GetEdgeCosineUncompressed, computed in VMX.
        //
        // DWARF (PS3 twin @0xB7024C, mangled
        //  _ZNK12CgsGeometric15PolygonSoupPoly15LoadEdgeCosinesERN2rw4math3vpu8VecFloatES5_S5_S5_):
        //   void LoadEdgeCosines(VecFloat& lOutEdge0, VecFloat& lOutEdge1,
        //                        VecFloat& lOutEdge2, VecFloat& lOutEdge3) const;
        // ⚠️ IDA's X360 prototype prints nine integer parameters and a trailing
        // `double a9`. The double is the `__savefpr_26` spill of the callee-save
        // FPRs the debug half uses, NOT a parameter (the standing "pseudocode
        // misattributes stack spills" rule); the DWARF arity of five is correct
        // and matches the five registers the body actually reads (r3..r7).
        void LoadEdgeCosines(VecFloat& lOutEdge0, VecFloat& lOutEdge1,
                             VecFloat& lOutEdge2, VecFloat& lOutEdge3) const;

        // DWARF :111 (body :147): ARTIST 0x82844D58 `lwz r29, 0(r31)`.
        u32 GetCollisionTag() const { return muSurfaceTag; }

        // DWARF :119: one of the four indices; the array itself is protected there.
        u8 GetVertexIndex(s32 liVertex) const { return mau8VertexIndex[liVertex]; }

        // DWARF :92 / :102: the record loaded unaligned, and its tag word in every lane (ARTIST 0x8283C684..0x8283C6BC).
        rw::math::vpu::VectorIntrinsic LoadTagAndIndicesAndCompressedCosines() const { return __loadunalignedvector(this); }
        rw::math::vpu::VectorIntrinsic LoadTag() const { return __vspltw(LoadTagAndIndicesAndCompressedCosines(), 0); }
    };

    // GetEdgeCosineUncompressed, ARTIST 0x82839568, DWARF CgsPolygonSoupPoly.h:155 (its assert names this header). The low five
    // bits of an edge's byte are a shift of 8, and the cosine is 1 - 9.8696051 / (8 << shift): a logarithmic angle quantisation,
    // fine near cos 1 (nearly flat edges) and coarse for sharp ones. The numerator is the word at 0x820DF65C (0x411DE9E7), one ulp
    // above pi squared. The shift is 64 bits wide, so codes 29..31 do not wrap here; LoadEdgeCosines clamps them at 28.
    inline f32 PolygonSoupPoly::GetEdgeCosineUncompressed(s32 liEdge) const
    {
        CGS_ASSERT_AT(liEdge >= 0 && liEdge < 4, "liEdge >= 0 && liEdge < 4", CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 156);
        u64 lu64ComprEdgeCos = mauCompressedEdgeCosines[liEdge] & 0x1F;
        u64 lu64Shifted = static_cast<u64>(8) << lu64ComprEdgeCos;
        return 1.0f - 9.86960506439209f / static_cast<f32>(lu64Shifted);
    }

    // LoadEdgeCosines, ARTIST 0x8283A120, DWARF CgsPolygonSoupPoly.h:187: the four cosines at once, then checked against the
    // scalar form above. Lines 244..247 stream the constant 0.01f (0x82002138), not the difference: 0x8283A580, 0x8283A624.
    inline void PolygonSoupPoly::LoadEdgeCosines(VecFloat& lOutEdge0, VecFloat& lOutEdge1, VecFloat& lOutEdge2, VecFloat& lOutEdge3) const
    {
        using namespace rw::math::vpl;
        using rw::math::vpu::VectorIntrinsic;

        // The code bytes 8..11 gathered into the four lanes.
        VectorIntrinsic lPoly = LoadTagAndIndicesAndCompressedCosines();
        VectorIntrinsic lPermuted = VecPermute(lPoly, lPoly, gPolygonSoupPoly_EdgePermuteMask);
        VectorIntrinsic lEdgeCompressed = __vminuw(VecAnd(lPermuted, gPolygonSoupPoly_EdgeAngleMask), gPolygonSoupPoly_MaxShift);
        VectorIntrinsic lFixedPointEdgeCosines = __vslw(gPolygonSoupPoly_Eight, lEdgeCompressed);
        VectorIntrinsic lFloatEdgeCosines = VecConvertUnsignedFixedPointToFloat<0>(lFixedPointEdgeCosines);
        VectorIntrinsic lRecip = CgsNumeric::NewtonRaphsonReciprocal2(lFloatEdgeCosines);
        VectorIntrinsic lDivided = VecMult(gPolygonSoupPoly_EdgeDecompressScale, lRecip);
        VectorIntrinsic lResult = VecSub(VecGetOne(), lDivided);

        lOutEdge0 = VecFloat(VecSplat_Word<0>(lResult));
        lOutEdge1 = VecFloat(VecSplat_Word<1>(lResult));
        lOutEdge2 = VecFloat(VecSplat_Word<2>(lResult));
        lOutEdge3 = VecFloat(VecSplat_Word<3>(lResult));

        f32 lUnOptimisedEdge0 = GetEdgeCosineUncompressed(0);
        f32 lUnOptimisedEdge1 = GetEdgeCosineUncompressed(1);
        f32 lUnOptimisedEdge2 = GetEdgeCosineUncompressed(2);
        f32 lUnOptimisedEdge3 = GetEdgeCosineUncompressed(3);

        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsValid(lUnOptimisedEdge0), lUnOptimisedEdge0, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 238);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsValid(lUnOptimisedEdge1), lUnOptimisedEdge1, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 239);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsValid(lUnOptimisedEdge2), lUnOptimisedEdge2, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 240);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsValid(lUnOptimisedEdge3), lUnOptimisedEdge3, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 241);

        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsZero(lOutEdge0 - lUnOptimisedEdge0), 0.01f, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 244);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsZero(lOutEdge1 - lUnOptimisedEdge1), 0.01f, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 245);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsZero(lOutEdge2 - lUnOptimisedEdge2), 0.01f, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 246);
        CGS_ASSERT_STREAM_AT(rw::math::fpu::IsZero(lOutEdge3 - lUnOptimisedEdge3), 0.01f, CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 247);

        VecFloat lvfFloatEdgeCosines(lFloatEdgeCosines);
        CGS_ASSERT_STREAM_AT(IsValid(lvfFloatEdgeCosines), lvfFloatEdgeCosines.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 251);
        CGS_ASSERT_STREAM_AT(lvfFloatEdgeCosines == lvfFloatEdgeCosines, lvfFloatEdgeCosines.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 252);

        VecFloat lvfRecip(lRecip);
        CGS_ASSERT_STREAM_AT(IsValid(lvfRecip), lvfRecip.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 256);
        CGS_ASSERT_STREAM_AT(lvfRecip == lvfRecip, lvfRecip.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 257);

        VecFloat lvfResult(lResult);
        CGS_ASSERT_STREAM_AT(IsValid(lvfResult), lvfResult.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 261);
        CGS_ASSERT_STREAM_AT(lvfResult == lvfResult, lvfResult.GetFloat(), CGS_ARTIST_CGSPOLYGONSOUPPOLY_H_FILE, 262);
    }
}

#endif // CGS_POLYGON_SOUP_POLY_H
