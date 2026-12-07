#include "GameShared/GameClasses/Geometric/Primitives/CgsTriangle4.h"

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT (the two AssertIsValid bodies)
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (AOSTriangle::AssertIsValid's streamed dump)
#include "SDKs/EATech/include/rw/math/vpu/constants.h"   // GetVecFloat_Zero (the vspltisw zero register of the lane test)

#include <cmath>
#define CGS_ARTIST_FILE_CGSTRIANGLE4_H "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsTriangle4.h"

// ============================================================================
// CgsGeometric::Triangle4 -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
//   CgsGeometric::Triangle4::GetAOSTriangle       @ 0x825B2808
//   CgsGeometric::Triangle4::AOSTriangle::IsValid @ 0x825BD208
//
// Both X360 bodies are dense hand-vectorised VMX/AltiVec (lvx128 / vperm /
// vrlimi128 / vmsum3fp128 / vrsqrtefp + Newton-Raphson / vcmpeqfp). Hex-Rays
// could not lower the intrinsics, so these are SEMANTIC reconstructions of the
// recovered intent (the project's established Triangle4/Line/PackedOobb
// precedent), preserving the observed memory layout and store order, lowered to
// portable scalar float math. Cited by X360 address only.
// ============================================================================

namespace CgsGeometric
{
    // K_TRIANGLE_NORMAL_TOLERANCE = 0.001f, MEASURED (walls leg 2, 2026-08-14):
    // the PS3 DecFIGS static initializer (__static_initialization_and_destruction_0
    // @0xB58360) builds `v65 = 0.001` and stvx's its splat into
    // &CgsGeometric::K_TRIANGLE_NORMAL_TOLERANCE. The X360 twin (unk_82FB9EE0,
    // zero in the image) has NO writer among the 30,084 exported functions --
    // its dynamic initializer sits in an export hole -- so the PS3 initializer
    // is the best evidence and replaces the 0.01 that was inferred here.
    // (Same recovery that settled KF_MIN_PLANE_DIST = 0.001, whose X360 writer
    // sub_82C6DCF0 IS exported and matches PS3 exactly.)
    const VecFloat K_TRIANGLE_NORMAL_TOLERANCE(0.001f);

    namespace
    {
        // vcmpeqfp self-compare per lane: a component equals itself iff not NaN.
        inline bool Vec3Finite(const Vector3& lrV)
        {
            return lrV.mV.x == lrV.mV.x && lrV.mV.y == lrV.mV.y && lrV.mV.z == lrV.mV.z;
        }
    }

    // ------------------------------------------------------------------------
    // GetAOSTriangle @ 0x825B2808
    //
    // Extracts triangle `liLane` out of the SoA batch into roOut. The asm uses a
    // per-element `lvsl`-built permute (selector = liLane*4 bytes) to gather lane
    // `liLane` of each component vector; lowered here to a direct lane index.
    //
    // Store order in the asm (preserved logically here):
    //   roOut.mVertex0 (+0x00)   <- (mVertex0X[i], mVertex0Y[i], mVertex0Z[i])
    //   roOut.mVertex1 (+0x10)   <- (mVertex1X[i], mVertex1Y[i], mVertex1Z[i])
    //   roOut.mVertex2 (+0x20)   <- (mVertex2X[i], mVertex2Y[i], mVertex2Z[i])
    //   roOut.mNormal  (+0x30)   <- normalize( edgeB x edgeA )
    //   roOut.mfEdgeCosine0/1/2 (+0x40/+0x44/+0x48) <- mEdgeNCosigns[i]
    //
    // where edgeB = mVertex1 - mVertex0 and edgeA = mVertex2 - mVertex1 (the two
    // vsubfp results the asm feeds, with the 0x63 swizzles, into the cross-product
    // nmsub idiom). The normal is normalised via vrsqrtefp + two Newton-Raphson
    // refinement steps; reproduced here with a single rsqrt.
    // ------------------------------------------------------------------------
    void Triangle4::GetAOSTriangle(s32 liLane, AOSTriangle& roOut) const
    {
        const s32 i = liLane;

        // Gather lane `i` of each SoA component into the AOS vertices.
        roOut.mVertex0.mV.x = (&mVertex0X.mV.x)[i];
        roOut.mVertex0.mV.y = (&mVertex0Y.mV.x)[i];
        roOut.mVertex0.mV.z = (&mVertex0Z.mV.x)[i];
        roOut.mVertex0.mV.w = 0.0f;

        roOut.mVertex1.mV.x = (&mVertex1X.mV.x)[i];
        roOut.mVertex1.mV.y = (&mVertex1Y.mV.x)[i];
        roOut.mVertex1.mV.z = (&mVertex1Z.mV.x)[i];
        roOut.mVertex1.mV.w = 0.0f;

        roOut.mVertex2.mV.x = (&mVertex2X.mV.x)[i];
        roOut.mVertex2.mV.y = (&mVertex2Y.mV.x)[i];
        roOut.mVertex2.mV.z = (&mVertex2Z.mV.x)[i];
        roOut.mVertex2.mV.w = 0.0f;

        // edges (matching the two vsubfp results)
        const f32 lfBx = roOut.mVertex1.mV.x - roOut.mVertex0.mV.x; // edgeB = V1 - V0
        const f32 lfBy = roOut.mVertex1.mV.y - roOut.mVertex0.mV.y;
        const f32 lfBz = roOut.mVertex1.mV.z - roOut.mVertex0.mV.z;
        const f32 lfAx = roOut.mVertex2.mV.x - roOut.mVertex1.mV.x; // edgeA = V2 - V1
        const f32 lfAy = roOut.mVertex2.mV.y - roOut.mVertex1.mV.y;
        const f32 lfAz = roOut.mVertex2.mV.z - roOut.mVertex1.mV.z;

        // normal = edgeB x edgeA (the vpermwi 0x63 swizzle + vnmsubfp idiom)
        f32 lfNx = lfBy * lfAz - lfBz * lfAy;
        f32 lfNy = lfBz * lfAx - lfBx * lfAz;
        f32 lfNz = lfBx * lfAy - lfBy * lfAx;

        // normalise: lenSq = dot3(n,n) (vmsum3fp128); inv = 1/sqrt(lenSq)
        // (vrsqrtefp + two Newton-Raphson refinements).
        const f32 lfLenSq = lfNx * lfNx + lfNy * lfNy + lfNz * lfNz;
        const f32 lfInv = (lfLenSq > 0.0f) ? (1.0f / std::sqrt(lfLenSq)) : 0.0f;
        lfNx *= lfInv;
        lfNy *= lfInv;
        lfNz *= lfInv;

        roOut.mNormal.mV.x = lfNx;
        roOut.mNormal.mV.y = lfNy;
        roOut.mNormal.mV.z = lfNz;
        roOut.mNormal.mV.w = 0.0f;

        // trailing per-lane edge cosines (lfsx loads of lane `i` of each Cosigns vec)
        roOut.mfEdgeCosine0 = (&mEdge0Cosigns.mV.x)[i];
        roOut.mfEdgeCosine1 = (&mEdge1Cosigns.mV.x)[i];
        roOut.mfEdgeCosine2 = (&mEdge2Cosigns.mV.x)[i];
    }

    // ------------------------------------------------------------------------
    // AOSTriangle::IsValid @ 0x825BD208
    //
    // Debug validity predicate. The X360 body is VMX (lvx128 of the four AOS rows,
    // vcmpeqfp. self-compares for finiteness, vmsum3fp128 dot3 + vrsqrtefp + NR for
    // the normal unit-length test, and vcmpgtfp range checks on the trailing
    // scalars against .rdata literals -1.1 / 1.1 / 2.0999999). Lowered to scalar:
    //
    //   1. all four xyz rows are finite (x==x lane self-compare)
    //   2. the face normal is unit length within K_TRIANGLE_NORMAL_TOLERANCE
    //   3. the three edge cosines lie in their recovered ranges:
    //        cosine0 in (-1.1, 1.1)
    //        cosine1 in (-1.1, 2.0999999)
    //        cosine2 in (-1.1, 1.1)
    //
    // FLAGGED: the unit-length epsilon (.rdata unk_82FB9EE0, unvalued in the
    // export) is inferred. The range literals are read from the asm.
    // ------------------------------------------------------------------------
    bool Triangle4::AOSTriangle::IsValid() const
    {
        if (!Vec3Finite(mVertex0)) return false;
        if (!Vec3Finite(mVertex1)) return false;
        if (!Vec3Finite(mVertex2)) return false;
        if (!Vec3Finite(mNormal))  return false;

        const f32 lfLenSq = mNormal.mV.x * mNormal.mV.x
                          + mNormal.mV.y * mNormal.mV.y
                          + mNormal.mV.z * mNormal.mV.z;
        const f32 lfLen = std::sqrt(lfLenSq);
        if (std::fabs(lfLen - 1.0f) > K_TRIANGLE_NORMAL_TOLERANCE.mV.x)
            return false;

        if (!(mfEdgeCosine0 > -1.1f && mfEdgeCosine0 < 1.1f))        return false;
        if (!(mfEdgeCosine1 > -1.1f && mfEdgeCosine1 < 2.0999999f))  return false;
        if (!(mfEdgeCosine2 > -1.1f && mfEdgeCosine2 < 1.1f))        return false;

        return true;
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
            GetAOSTriangle(liIndex, lTriangle);
            lTriangle.AssertIsValid();
        }
    }
}

#undef CGS_ARTIST_FILE_CGSTRIANGLE4_H
