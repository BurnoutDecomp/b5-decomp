#ifndef CGS_TRIANGLE4_H
#define CGS_TRIANGLE4_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "BrnCommonTypes.h"   // Vector3 / Vector4 / VecFloat (rw::math::vpu aliases)
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // IsUsed's assert
#define CGS_ARTIST_FILE_CGSTRIANGLE4_H "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsTriangle4.h"   // 0x8208FC10

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h
//
// CgsGeometric::Triangle4 -- a SoA (structure-of-arrays) batch of FOUR triangles
// packed for SIMD. Each geometric component is a 16-byte Vector4 holding the
// same component of the four triangles across its x/y/z/w lanes (lane i belongs
// to triangle i). This is the OWNING home for the X360 ARTIST build's Triangle4
// TU; it declares the class shape and the two functions defined in CgsTriangle4.cpp:
//
//     CgsGeometric::Triangle4::GetAOSTriangle      @ 0x825B2808
//     CgsGeometric::Triangle4::AOSTriangle::IsValid @ 0x825BD208
//
// LAYOUT (from the DecFIGS DWARF for this source path; offsets confirmed against
// the GetAOSTriangle asm, which lvx128-loads each component as a 16-byte vector
// at this+0x00, +0x10, ... +0xD0):
//
//   +0x00  Vector4 mVertex0X      vertex 0, x of the four triangles
//   +0x10  Vector4 mVertex0Y      vertex 0, y
//   +0x20  Vector4 mVertex0Z      vertex 0, z
//   +0x30  Vector4 mVertex1X      vertex 1, x
//   +0x40  Vector4 mVertex1Y      vertex 1, y
//   +0x50  Vector4 mVertex1Z      vertex 1, z
//   +0x60  Vector4 mVertex2X      vertex 2, x
//   +0x70  Vector4 mVertex2Y      vertex 2, y
//   +0x80  Vector4 mVertex2Z      vertex 2, z
//   +0x90  Mask4   mValidMasks    per-lane "this lane holds a real triangle" mask
//   +0xA0  Vector4 mSurfaceTags   per-lane surface tag
//   +0xB0  Vector4 mEdge0Cosigns  per-lane edge-0 cosine
//   +0xC0  Vector4 mEdge1Cosigns  per-lane edge-1 cosine
//   +0xD0  Vector4 mEdge2Cosigns  per-lane edge-2 cosine
//   sizeof == 0xE0 (224)
//
// The validity register uses the genuine SDK Mask4 class. All fourteen rows
// retain their16-byte storage and the complete batch retains its0xE0 stride.
// ============================================================================

namespace CgsGeometric
{
    // A single triangle extracted out of one SoA lane, in array-of-structs form
    // (the shape GetAOSTriangle writes). Member offsets are proven by the asm's
    // stvx128 / stfs store targets: mVertex0 @+0x00, mVertex1 @+0x10,
    // mVertex2 @+0x20, mNormal @+0x30, then three trailing floats @+0x40/+0x44/+0x48.
    struct Triangle4
    {
        typedef rw::math::vpu::Mask4 Mask4;

        struct AOSTriangle
        {
            Vector3 mVertex0;        // +0x00  triangle vertex 0 (xyz)
            Vector3 mVertex1;        // +0x10  triangle vertex 1 (xyz)
            Vector3 mVertex2;        // +0x20  triangle vertex 2 (xyz)
            Vector3 mNormal;         // +0x30  unit face normal (xyz)
            f32     mfEdgeCosine0;   // +0x40  edge-0 cosine
            f32     mfEdgeCosine1;   // +0x44  edge-1 cosine
            f32     mfEdgeCosine2;   // +0x48  edge-2 cosine

            // True iff the triangle is well formed: all four xyz rows finite, the
            // normal is unit length within tolerance, and the edge cosines lie in
            // their recovered ranges. (Body @ 0x825BD208.)
            bool IsValid() const;

            // Debug-only assert wrapper around IsValid (declared to match the
            // DWARF class shape; bodied in its own TU).
            void AssertIsValid() const;
        };

        Vector4 mVertex0X;     // +0x00
        Vector4 mVertex0Y;     // +0x10
        Vector4 mVertex0Z;     // +0x20
        Vector4 mVertex1X;     // +0x30
        Vector4 mVertex1Y;     // +0x40
        Vector4 mVertex1Z;     // +0x50
        Vector4 mVertex2X;     // +0x60
        Vector4 mVertex2Y;     // +0x70
        Vector4 mVertex2Z;     // +0x80
        Mask4   mValidMasks;   // +0x90
        Vector4 mSurfaceTags;  // +0xA0
        Vector4 mEdge0Cosigns; // +0xB0
        Vector4 mEdge1Cosigns; // +0xC0
        Vector4 mEdge2Cosigns; // +0xD0

        // DWARF :85 (body :127..:132): the valid mask of one triangle, read as a runtime lane. Header-inline: ARTIST expands it in
        // TestPolySoupSweptSphereCollision (0x828B3A08..0x828B3A3C) and TestPolySoupBoxCollision (0x828C0774..0x828C07AC).
        rw::math::vpu::MaskScalar IsUsed(s32 liIndex) const
        {
            CGS_ASSERT_AT(liIndex < 4, "liIndex < 4", CGS_ARTIST_FILE_CGSTRIANGLE4_H, 131);
            return rw::math::vpu::MaskScalar(__vperm(mValidMasks.mV, mValidMasks.mV, __vspltw(__lvsl(0, 4 * liIndex), 0)));
        }

        // DWARF :90, ARTIST 0x825B2808: lane liTriangleIndex of every component row, gathered into the three vertices and the three edge
        // cosines, and the unit normal of (vertex1 - vertex0) x (vertex2 - vertex1). Header-inline: the callers in the scene manager keep the
        // vertices in registers over the draw calls (0x828B3A64..0x828B3AE4), so they see that this body does not keep the pointer.
        void GetAOSTriangle(s32 liTriangleIndex, AOSTriangle* lpTriangleOut) const
        {
            lpTriangleOut->mVertex0 = Vector3(mVertex0X.GetComponent(liTriangleIndex), mVertex0Y.GetComponent(liTriangleIndex), mVertex0Z.GetComponent(liTriangleIndex));
            lpTriangleOut->mVertex1 = Vector3(mVertex1X.GetComponent(liTriangleIndex), mVertex1Y.GetComponent(liTriangleIndex), mVertex1Z.GetComponent(liTriangleIndex));
            lpTriangleOut->mVertex2 = Vector3(mVertex2X.GetComponent(liTriangleIndex), mVertex2Y.GetComponent(liTriangleIndex), mVertex2Z.GetComponent(liTriangleIndex));
            lpTriangleOut->mfEdgeCosine0 = mEdge0Cosigns.GetComponent(liTriangleIndex);
            lpTriangleOut->mfEdgeCosine1 = mEdge1Cosigns.GetComponent(liTriangleIndex);
            lpTriangleOut->mfEdgeCosine2 = mEdge2Cosigns.GetComponent(liTriangleIndex);
            lpTriangleOut->mNormal = rw::math::vpu::Normalize(rw::math::vpu::Cross(lpTriangleOut->mVertex1 - lpTriangleOut->mVertex0,
                                                                                  lpTriangleOut->mVertex2 - lpTriangleOut->mVertex1));
        }

        // Debug-only batch validation (declared to match the DWARF class shape;
        // bodied in its own TU).
        void AssertIsValid() const;
    };

    // DWARF CgsTriangle4.h:145, the tolerance of the face-normal unit-length check (AOSTriangle::IsValid). ARTIST
    // 0x82C4C780 splats 0.001f (0x82013F90).
    const VecFloat K_TRIANGLE_NORMAL_TOLERANCE(0.001f);
}

#undef CGS_ARTIST_FILE_CGSTRIANGLE4_H

#ifndef CGS_ARTIST_CGSTRIANGLE4_H_FILE
#define CGS_ARTIST_CGSTRIANGLE4_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsTriangle4.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGeometric {
    inline void Triangle4::AOSTriangle::AssertIsValid() const
    {
        CGS_ASSERT_STREAM_AT(IsValid(),
            " Edge Cos 0: " << mfEdgeCosine0 << " Edge Cos 1: " << mfEdgeCosine1 << " Edge Cos 2: " << mfEdgeCosine2
            << " Normal: " << mNormal << " Vert 0: " << mVertex0 << " Vert 1: " << mVertex1
            << " Vert 2: " << mVertex2 << "\n",
            CGS_ARTIST_CGSTRIANGLE4_H_FILE, 229);   // CgsTriangle4.h:229
    }

    inline void Triangle4::AssertIsValid() const
    {
        for (s32 liIndex = 0; liIndex < 4; ++liIndex)
        {
            CGS_ASSERT_AT(liIndex < 4, "liIndex < 4", CGS_ARTIST_CGSTRIANGLE4_H_FILE, 131);   // CgsTriangle4.h:131

            // The lane splat (lvsl / vspltw / vperm) compared against the zero register (vcmpeqfp128.):
            // an all-zero lane mask means the lane carries no triangle, and the console skips it.
            if (rw::math::vpu::Vector4(mValidMasks.mV).GetComponent(liIndex) == rw::math::vpu::GetVecFloat_Zero())
            {
                continue;
            }

            AOSTriangle lTriangle;
            GetAOSTriangle(liIndex, &lTriangle);
            lTriangle.AssertIsValid();
        }
    }
}

#endif // CGS_TRIANGLE4_H
