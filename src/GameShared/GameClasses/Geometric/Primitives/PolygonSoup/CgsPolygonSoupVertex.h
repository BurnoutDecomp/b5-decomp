#pragma once

// CgsPolygonSoupVertex.h (DWARF GameShared/GameClasses/Geometric/Primitives/PolygonSoup): the packed collision vertex,
// three unsigned 16-bit components relative to the soup's 32-bit origin.

#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3
#include "SDKs/EATech/include/rw/math/vpu/vector_intrinsic.h"

namespace CgsGeometric
{
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupVertex_16BitVertexZeroMask;      // DWARF :38
    extern const rw::math::vpu::VectorIntrinsic gPolygonSoupVertex_16BitVertexPermuteMask;   // DWARF :39

    struct PolygonSoupVertex
    {
        // DWARF :74, the six bytes loaded unaligned (ARTIST 0x8283B4D4..0x8283B4E4: lvlx / lvrx / vor).
        rw::math::vpu::VectorIntrinsic LoadCompressedPosition() const
        {
            return __loadunalignedvector(this);
        }

        // DWARF :80, body :182 (ARTIST 0x8283B4F8..0x8283B508).
        static Vector3 Decompress16BitVertexPositionWith32BitOffset(rw::math::vpu::VectorIntrinsic l16BitCompressedValue,
                                                                    rw::math::vpu::VectorIntrinsic l32BitOffset,
                                                                    rw::math::vpu::VectorIntrinsic lfGranularity)
        {
            const rw::math::vpu::VectorIntrinsic lVertexOffsets =
                __vand(__vperm(l16BitCompressedValue, l16BitCompressedValue, gPolygonSoupVertex_16BitVertexPermuteMask),
                       gPolygonSoupVertex_16BitVertexZeroMask);
            const rw::math::vpu::VectorIntrinsic l32BitPosition = __vadduwm(l32BitOffset, lVertexOffsets);
            Vector3 lPos(__vmulfp(lfGranularity, __vcfsx(l32BitPosition, 0)));
            return lPos;
        }

        // DWARF names it and its four parameters (_compile/CgsSceneManagerUnity.cpp:5941); ARTIST 0x828AF11C..0x828AF1BC expands it.
        Vector3 GetVector3(s32 liOffsetX, s32 liOffsetY, s32 liOffsetZ, f32 lfVertexGranularity) const
        {
            return Vector3(static_cast<f32>(liOffsetX + mu16X) * lfVertexGranularity,
                           static_cast<f32>(liOffsetY + mu16Y) * lfVertexGranularity,
                           static_cast<f32>(liOffsetZ + mu16Z) * lfVertexGranularity);
        }

    protected:
        u16 mu16X;   // DWARF :101
        u16 mu16Y;   // DWARF :102
        u16 mu16Z;   // DWARF :103
    };
}
