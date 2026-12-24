#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (the two AssertIsValid bodies)
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (AOSTriangle::AssertIsValid's streamed dump)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero (the vspltisw zero register of the lane test)

#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/fpu/scalar_operation.h"   // rw::math::fpu::IsValid
#define CGS_ARTIST_FILE_CGSTRIANGLE4_H "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsTriangle4.h"

namespace CgsGeometric
{
    // ------------------------------------------------------------------------
    // GetAOSTriangle @ 0x825B2808: lane liTriangleIndex of every component row, gathered into the three vertices and the
    // three edge cosines, and the unit normal of (vertex1 - vertex0) x (vertex2 - vertex1).
    // ------------------------------------------------------------------------
    void Triangle4::GetAOSTriangle(s32 liTriangleIndex, AOSTriangle* lpTriangleOut) const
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

    // ------------------------------------------------------------------------
    // AOSTriangle::IsValid @ 0x825BD208
    // DWARF CgsTriangle4.h:147, local lbIsValid :149; PS3 lines :151..:178. Every test is evaluated and folded with `and`.
    // The cosine limits are ARTIST's -1.1f (0x82092E7C), 1.1f (0x82004A1C) and 2.1f (0x82092E78).
    // ------------------------------------------------------------------------
    bool Triangle4::AOSTriangle::IsValid() const
    {
        bool lbIsValid = true;
        lbIsValid &= rw::math::vpu::IsValid(mNormal);
        lbIsValid &= rw::math::vpu::IsValid(mVertex0);
        lbIsValid &= rw::math::vpu::IsValid(mVertex1);
        lbIsValid &= rw::math::vpu::IsValid(mVertex2);

        lbIsValid &= rw::math::vpu::IsZero(rw::math::vpu::Magnitude(mNormal) - rw::math::vpu::GetVecFloat_One(), K_TRIANGLE_NORMAL_TOLERANCE);

        lbIsValid &= mNormal == mNormal;
        lbIsValid &= mVertex0 == mVertex0;
        lbIsValid &= mVertex1 == mVertex1;
        lbIsValid &= mVertex2 == mVertex2;

        lbIsValid &= rw::math::fpu::IsValid(mfEdgeCosine0);
        lbIsValid &= rw::math::fpu::IsValid(mfEdgeCosine1);
        lbIsValid &= rw::math::fpu::IsValid(mfEdgeCosine2);

        lbIsValid &= mfEdgeCosine0 == mfEdgeCosine0;
        lbIsValid &= mfEdgeCosine1 == mfEdgeCosine1;
        lbIsValid &= mfEdgeCosine2 == mfEdgeCosine2;

        lbIsValid &= mfEdgeCosine0 > -1.1f && mfEdgeCosine0 < 1.1f;
        lbIsValid &= mfEdgeCosine1 > -1.1f && mfEdgeCosine1 < 2.1f;
        lbIsValid &= mfEdgeCosine2 > -1.1f && mfEdgeCosine2 < 1.1f;

        return lbIsValid;
    }

    // ============================================================================
    // ⭐ ADDED 2026-08-10 (fill-worker wave 2) -- the two AssertIsValid bodies, which
    // this header has declared as "bodied in its own TU" since the class landed and
    // which nothing in the tree defined. Their absence is what kept ODR FORK #2 alive
    // (see CgsTriangleList.h): a second, namespace-scoped `CgsGeometric::Triangle4::
    // AssertIsValid(void*)` was declared and wired to a `{ return 0; }` in
    // CgsTriangleList_embed_check.cpp because the real member had nothing behind it.
    //
    // ⚠️ THE PREVIOUS WAVE RECORDED THIS SYMBOL AS "CALLED ABSENT". IT IS NOT.
    // A name-index pass over all 30,084 X360 export JSONs finds it at 0x825BD808 with
    // a full 46-instruction body, and its two collaborators GetAOSTriangle @0x825B2808
    // and AOSTriangle::IsValid @0x825BD208 were ALREADY BODIED in this very file --
    // the TU was simply never on the build list. Fourth stale "absent" banner.
    // ============================================================================

    // ------------------------------------------------------------------------
    // Triangle4::AOSTriangle::AssertIsValid @0x825BD648 (112)
    //
    // `if (!IsValid()) <fire>`. The X360 arm is a streamed assert that dumps the
    // whole triangle through StrStreamBase -- " Edge Cos 0: ", " Edge Cos 1: ",
    // " Edge Cos 2: ", " Normal: ", " Vert 0: ", " Vert 1: ", " Vert 2: " and a newline
    // -- and fires at CgsTriangle4.h:0xE5 == 229 (`li r5, 0xE5` @0x825BD7EC).
    // The stream is ARTIST's own: the three edge cosines through operator<<(f32)
    // (0x821F0F40), then the normal and the three vertices through
    // operator<<(Vector3) (0x82203F70), each behind its label (the string literals
    // 0x82092EC0 .. 0x82092E80).
    // ------------------------------------------------------------------------
    void Triangle4::AOSTriangle::AssertIsValid() const
    {
        CGS_ASSERT_STREAM_AT(IsValid(),
            " Edge Cos 0: " << mfEdgeCosine0 << " Edge Cos 1: " << mfEdgeCosine1 << " Edge Cos 2: " << mfEdgeCosine2
            << " Normal: " << mNormal << " Vert 0: " << mVertex0 << " Vert 1: " << mVertex1
            << " Vert 2: " << mVertex2 << "\n",
            CGS_ARTIST_FILE_CGSTRIANGLE4_H, 229);   // CgsTriangle4.h:229
    }

    // ------------------------------------------------------------------------
    // Triangle4::AssertIsValid @0x825BD808 (46)
    //
    //   0x825BD838  addi r30, r27, 0x90        -> &mValidMasks
    //   0x825BD840  cmpwi r31, 4 ; blt         -> the lane accessor's bounds assert,
    //                                             "liIndex < 4", CgsTriangle4.h:0x83 == 131
    //   0x825BD860  slwi r11, r31, 2 ; lvsl / vspltw / vperm
    //               vcmpeqfp128. v0, v0, v127  -> lane r31 of mValidMasks == 0.0f ?
    //   0x825BD888  bne -> skip                -> a ZERO lane holds no triangle
    //   0x825BD898  GetAOSTriangle(r31, &stack)
    //   0x825BD8A0  AOSTriangle::AssertIsValid(&stack)
    //
    // ⚠️ The console peels the bounds assert: the back-edge at 0x825BD8AC re-enters at
    // 0x825BD860, AFTER it, so it executes only on lane 0. That is the compiler
    // hoisting a loop-invariant check out of the inlined lane accessor; the SOURCE
    // shape is the assert inside the loop, which is what is written here.
    // ------------------------------------------------------------------------
    void Triangle4::AssertIsValid() const
    {
        for (s32 liIndex = 0; liIndex < 4; ++liIndex)
        {
            CGS_ASSERT_AT(liIndex < 4, "liIndex < 4", CGS_ARTIST_FILE_CGSTRIANGLE4_H, 131);   // CgsTriangle4.h:131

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

#undef CGS_ARTIST_FILE_CGSTRIANGLE4_H
