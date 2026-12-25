#define CGS_ARTIST_CGSFRUSTUM_GETPLANE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\primitives\\CgsFrustum.h"   // 0x820DF600
#include "GameShared/GameClasses/Geometric/Primitives/CgsFrustum.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // ARTIST: VEC_EPSILON ahead of the debug renderer's defaults (0x82CD2CB8)
#include "GameShared/GameClasses/Graphics/CgsCamera.h"   // CgsGraphics::rw::collision::Frustum (SetFromRwFrustum source)
#include "GameShared/GameClasses/Development/DebugSystem/Interface/CgsDebugInterface.h"
#include "GameShared/GameClasses/Development/DebugSystem/Render/CgsDebugRender.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"   // ARTIST: NULLResourcePtr between them and K_VERY_SMALL (0x82CD2CCC)

#include "SDKs/EATech/include/rw/math/vpu/detail/vector4_operation_inline.h"
#include "SDKs/EATech/include/rw/math/vpu/matrix33_operation.h"   // Inverse / Transpose (CalcVertices)
#include "SDKs/EATech/include/rw/math/vpu/detail/matrix33_operation_platform_inline.h"   // Mult(Vector3, Matrix33)

// ============================================================================
// CgsGeometric::Frustum -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// Reconstructed here:
//   CgsGeometric::Frustum::VectorToPlane          @ 0x82840DB0
//   CgsGeometric::Frustum::GetPlaneByIndex        @ 0x8274EFE8
//   CgsGeometric::Frustum::SetPlaneByIndex        @ 0x827BAA48
//   CgsGeometric::Frustum::IsSphereInFrustum      @ 0x828AF020
//   CgsGeometric::Frustum::CalcVertices           @ 0x82840DF8  (2026-08-12)
//   CgsGeometric::Frustum::DebugRender            @ 0x82845EC0
//   CgsGeometric::Frustum::DebugRenderCustomPlanes@ 0x82845BB8
//
// The stored planes live in a struct-of-arrays layout across the 8 x 16-byte
// maSwizzledPlanes lanes: two batches of four planes, each batch four lanes
//   +0x00 Nx  +0x10 Ny  +0x20 Nz  +0x30 offset   (planes 0..3, one per float)
//   +0x40 Nx  +0x50 Ny  +0x60 Nz  +0x70 offset   (planes 4..7, one per float)
// -- proven by the fixed load offsets in IsSphereInFrustum. The X360 gathers /
// scatters a single plane with lvsl-built vperm control vectors (rodata permute
// masks); those masks are the SIMD encoding of "select float lane (index & 3)",
// so they lower to the per-lane component moves below (the same VMX-de-swizzling
// precedent as CgsLineTests.cpp / CgsTriangleBox.cpp). Get/Set share one lane
// mapping, so the round-trip is exact regardless of the intra-batch labelling.
//
// ⭐ THE LANE MAPPING IS NOW PROVEN, NOT INFERRED (2026-08-12). CalcVertices
// @0x82840DF8 de-swizzles the batch back to AoS in the open, and its rodata
// permute masks WERE recovered -- from the .i64, not the JSON export, which
// carries no data section (`ida_bytes.get_bytes`, big-endian):
//     unk_82CDA3C0 = 00010203 00010203 00010203 14151617  -> (A.w0,A.w0,A.w0,B.w1)
//     unk_82CDA400 = 08090A0B 1C1D1E1F 00010203 00010203  -> (A.w2,B.w3,A.w0,A.w0)
//     unk_82CDB450 = 0C0D0E0F 1C1D1E1F 00010203 00010203  -> (A.w3,B.w3,A.w0,A.w0)
// Combined with the vsldoi shift -- SHB=8, decoded from the RAW instruction word
// (0x82840EA4 = 0x11AA6A2C, bits 22..25 = 1000); IDA misrenders the immediate as
// "v8", and taking that at face value silently yields a wrong transpose -- each
// de-swizzle round emits exactly
//     (lane[b+0].w<k>, lane[b+1].w<k>, lane[b+2].w<k>, lane[b+3].w<k>)
// i.e. AoS plane k of batch b = (Nx, Ny, Nz, D), then a whole-vector vxor
// against the 0x80000000 splat. That is byte-for-byte the SoA layout above plus
// VectorToPlane's negate, independently confirming Get/SetPlaneByIndex.
//
// ARTIST-attested Frustum debug consumers are reconstructed below. Their typed
// drawing surface is CgsDev::DebugRender; plane components are the existing
// named rw::collision::Plane x/y/z/w fields. The two raw globals used by
// DebugRenderCustomPlanes have no attested source names: their names here describe
// only the observed byte gate and word reset, and retain their original addresses.
//
// ⚠ RETRACTED 2026-08-12 -- the banner here used to list SetFromRwFrustum
// @0x82839FA8 as BLOCKED on "its rodata vperm masks are NOT in the dossier ...
// the exact AoS->SoA lane mapping cannot be reproduced without them", and the
// body below was written to an ASSUMED identity mapping on that basis. Both
// halves of that claim were false. ALL EIGHT masks read straight out of the
// `.i64` (see SetFromRwFrustum's own banner), and they encode a real
// PERMUTATION, not identity -- which silently corrupted every frustum in the
// game until CalcVertices became the first permutation-sensitive reader and
// turned it into visible NaNs. Lesson for the next agent: "the export has no
// data section" is a statement about the EXPORT, never about the database.
// ============================================================================

namespace CgsGeometric
{


    // ------------------------------------------------------------------------
    // VectorToPlane @ 0x82840DB0
    //
    //   vspltisw v0, -1        ; v0 = 0xFFFFFFFF per lane
    //   lvx128   v13, r0, r5   ; v13 = *lrVector  (the packed swizzled lane; r4
    //                          ;                    == this is unused)
    //   vslw     v0, v0, v0    ; v0 = 0xFFFFFFFF << 31 = 0x80000000 (sign mask)
    //   vxor     v0, v13, v0   ; flip the sign bit of all four lanes -> negate
    //   stvx128  v0, r0, r3    ; *result = negated vector, reinterpreted as Plane
    //   blr
    //
    // The stored frustum lane is the negation of the plane it represents, so
    // recovering the plane is a whole-vector negate. `this` is never touched --
    // the method is const and ignores it (the stack lfs/stfs shuffle in the asm
    // is just the compiler's 16-byte copy of the negated result into the return
    // slot). The native SDK negation flips the sign bit in all four lanes.
    // ------------------------------------------------------------------------
    rw::collision::Plane Frustum::VectorToPlane(const Vector4& lrVector) const
    {
        const Vector4 lVecNegated = rw::math::vpu::Negate(lrVector);
        return rw::collision::Plane(Vector3(lVecNegated.mV), lVecNegated.W().GetFloat());
    }

    // ------------------------------------------------------------------------
    // PlaneToVector -- the exact inverse of VectorToPlane (see above): the stored
    // frustum lane IS the negation of the plane it represents, so packing a plane
    // back into its lane form is the same whole-vector sign flip. The X360 folds
    // this into SetPlaneByIndex's prologue (one `vxor` against the 0x80000000
    // splat, same idiom as 0x82840DB0); declared out-of-line by the header, so it
    // is homed here beside its only caller. `this` is untouched.
    // ------------------------------------------------------------------------
    Vector4 Frustum::PlaneToVector(const rw::collision::Plane& lrPlane)
    {
        const Vector4& lrPlaneVector = *reinterpret_cast<const Vector4*>(&lrPlane);
        return rw::math::vpu::Negate(lrPlaneVector);
    }

    // GetPlaneByIndex @ 0x8274EFE8 and SetPlaneByIndex @ 0x827BAA48 are header-inline
    // (CgsFrustum.h, their h:242 / h:296 asserts).

    // ------------------------------------------------------------------------
    // SetFromRwFrustum @ 0x82839FA8
    //
    // Transpose the SIX world-space camera planes (rw::collision::Frustum, each stored
    // [Nx, Ny, Nz, D] with `dot3(N, p) == D` and N pointing INTO the view volume)
    // into the EIGHT swizzled SoA lanes this class stores, negated (S = -plane,
    // the form VectorToPlane @0x82840DB0 un-negates).
    //
    // ⭐⭐ IT PERMUTES. The RW slot order is NOT the stored slot order, and this
    // body asserted identity from 2026-07-28 until 2026-08-12. Nothing caught it
    // because every reader that existed then (IsSphereInFrustum,
    // LooseOctree::FrustumTestEntities, FrustumTestVp) evaluates ALL eight lanes
    // and ORs the rejects -- permutation-invariant by construction. CalcVertices
    // @0x82840DF8 is the first permutation-SENSITIVE reader, and under identity
    // storage it paired near-with-left and far-with-top: two of its eight plane
    // triples became singular (NaN at vertex 2 and 6) and the other six solved
    // finite but geometrically WRONG. The silent six mattered as much as the NaN.
    //
    // THE MAPPING, READ OFF THE ASM (RW source index -> stored slot):
    //     slot 0 <- RW2   slot 1 <- RW4   slot 2 <- RW3   slot 3 <- RW5
    //     slot 4 <- RW1   slot 5 <- RW0   slot 6 <- RW1   slot 7 <- RW0
    //
    // HOW. The eight `stvx128`s at 0x8283A05C..0x8283A114 each combine two
    // `vperm`s with `vsldoi(A, B, 8)` = (A.w2, A.w3, B.w0, B.w1). Every mask came
    // out of the .i64 (the JSON export has no data section -- the same recovery
    // the CalcVertices banner describes):
    //     unk_82CDA3F0 = (A.w0, B.w0, A.w0, A.w0)   unk_82CDADB0 = (A.w0, A.w0, A.w0, B.w0)
    //     unk_82CDADC0 = (A.w1, B.w1, A.w0, A.w0)   unk_82CDADD0 = (A.w0, A.w0, A.w1, B.w1)
    //     unk_82CDADE0 = (A.w2, B.w2, A.w0, A.w0)   unk_82CDADF0 = (A.w0, A.w0, A.w2, B.w2)
    //     unk_82CDB430 = (A.w0, A.w0, A.w3, B.w3)   unk_82CDB450 = (A.w3, B.w3, A.w0, A.w0)
    // and all eight `vsldoi` immediates decode to SHB=8 from the raw words (IDA
    // renders the immediate as a register here too -- 0x8283A048 = 0x10E63A2C,
    // bits 22..25 = 1000). The batch split alone already disproves identity: the
    // loads are v13=RW0, v0=RW1, v12=RW2, v10=RW3, v11=RW4, v9=RW5, and BATCH 0
    // (this+0x00..0x30) is built only from {v12,v11,v10,v9} = RW{2,4,3,5} while
    // BATCH 1 (this+0x40..0x70) is built only from {v0,v13} = RW{1,0}. Resolving
    // the masks then gives each lane 0 exactly:
    //     lane0 = vsldoi(vperm(v12,v11,ADB0), vperm(v10,v9,A3F0), 8)
    //           = (-RW2.x, -RW4.x, -RW3.x, -RW5.x)
    // and the other three components repeat it with the .w1/.w2/.w3 mask pairs.
    //
    // ⭐ THREE INDEPENDENT ARTIFACTS AGREE. With the RW order both camera writers
    // emit (CgsCamera.h:52 -- near, far, left, right, top, bottom) this asm
    // permutation reads out as
    //     slot0=left  slot1=top  slot2=right  slot3=bottom  slot4=far  slot5=near
    // which is the DecFIGS `PlaneId` enum (CgsFrustum.h:50) VALUE FOR VALUE. The
    // asm was decoded without reference to the enum, so the enum, the camera
    // writers' plane order, and this permutation each corroborate the other two.
    //
    // ⚠ THE PAD LANES ARE NOT ZERO -- they DUPLICATE far and near. Slots 6/7 get
    // RW1/RW0 again, from the same `(A.w0,A.w0,A.w1,B.w1)`-style mask pairs that
    // fill 4/5 (batch 1's two vperm sources are both {v0,v13}, so its four lanes
    // can only ever be far/near/far/near). The previous body zeroed them on the
    // argument that "a zero plane can never reject, so it is forced rather than
    // guessed" -- the reasoning was sound but the premise was not, and the console
    // simply re-applies far/near, which rejects exactly when slots 4/5 already do.
    // Both are equivalent for every all-lane culling reader, but they are NOT
    // equivalent for GetPlaneByIndex(6)/(7), which on console returns a real
    // plane. Reproduce the binary.
    // ------------------------------------------------------------------------
    void Frustum::SetFromRwFrustum(const rw::collision::Frustum& lFrustum)
    {
        // DWARF CgsFrustum.cpp:73 `Vector4 laPlaneVec[6]`, in PlaneId order (CgsFrustum.h:50): the camera's
        // planes (near, far, left, right, top, bottom) negated. ARTIST 0x82839FF4..0x8283A050 xors them in
        // exactly this order (camera planes 2, 4, 3, 5, 1, 0 with the 0x80000000 splat).
        Vector4 laPlaneVec[6];
        laPlaneVec[PlaneLeft]   = PlaneToVector(lFrustum.GetPlane(2));
        laPlaneVec[PlaneTop]    = PlaneToVector(lFrustum.GetPlane(4));
        laPlaneVec[PlaneRight]  = PlaneToVector(lFrustum.GetPlane(3));
        laPlaneVec[PlaneBottom] = PlaneToVector(lFrustum.GetPlane(5));
        laPlaneVec[PlaneFar]    = PlaneToVector(lFrustum.GetPlane(1));
        laPlaneVec[PlaneNear]   = PlaneToVector(lFrustum.GetPlane(0));

        // Each stored SoA lane is one Vector4::Set<A, A, A, A> (DWARF lists eight, two per axis): the same
        // component of four planes, batch 0 of left / top / right / bottom and batch 1 of far / near
        // repeated (the pad slots 6 / 7 duplicate far / near, see the banner).
        maSwizzledPlanes[0].Set<rw::math::vpu::VectorAxisX, rw::math::vpu::VectorAxisX,
            rw::math::vpu::VectorAxisX, rw::math::vpu::VectorAxisX>(
            laPlaneVec[0].X(), laPlaneVec[1].X(), laPlaneVec[2].X(), laPlaneVec[3].X());
        maSwizzledPlanes[1].Set<rw::math::vpu::VectorAxisY, rw::math::vpu::VectorAxisY,
            rw::math::vpu::VectorAxisY, rw::math::vpu::VectorAxisY>(
            laPlaneVec[0].Y(), laPlaneVec[1].Y(), laPlaneVec[2].Y(), laPlaneVec[3].Y());
        maSwizzledPlanes[2].Set<rw::math::vpu::VectorAxisZ, rw::math::vpu::VectorAxisZ,
            rw::math::vpu::VectorAxisZ, rw::math::vpu::VectorAxisZ>(
            laPlaneVec[0].Z(), laPlaneVec[1].Z(), laPlaneVec[2].Z(), laPlaneVec[3].Z());
        maSwizzledPlanes[3].Set<rw::math::vpu::VectorAxisW, rw::math::vpu::VectorAxisW,
            rw::math::vpu::VectorAxisW, rw::math::vpu::VectorAxisW>(
            laPlaneVec[0].W(), laPlaneVec[1].W(), laPlaneVec[2].W(), laPlaneVec[3].W());
        maSwizzledPlanes[4].Set<rw::math::vpu::VectorAxisX, rw::math::vpu::VectorAxisX,
            rw::math::vpu::VectorAxisX, rw::math::vpu::VectorAxisX>(
            laPlaneVec[4].X(), laPlaneVec[5].X(), laPlaneVec[4].X(), laPlaneVec[5].X());
        maSwizzledPlanes[5].Set<rw::math::vpu::VectorAxisY, rw::math::vpu::VectorAxisY,
            rw::math::vpu::VectorAxisY, rw::math::vpu::VectorAxisY>(
            laPlaneVec[4].Y(), laPlaneVec[5].Y(), laPlaneVec[4].Y(), laPlaneVec[5].Y());
        maSwizzledPlanes[6].Set<rw::math::vpu::VectorAxisZ, rw::math::vpu::VectorAxisZ,
            rw::math::vpu::VectorAxisZ, rw::math::vpu::VectorAxisZ>(
            laPlaneVec[4].Z(), laPlaneVec[5].Z(), laPlaneVec[4].Z(), laPlaneVec[5].Z());
        maSwizzledPlanes[7].Set<rw::math::vpu::VectorAxisW, rw::math::vpu::VectorAxisW,
            rw::math::vpu::VectorAxisW, rw::math::vpu::VectorAxisW>(
            laPlaneVec[4].W(), laPlaneVec[5].W(), laPlaneVec[4].W(), laPlaneVec[5].W());
    }

    // ------------------------------------------------------------------------
    // CalcVertices @ 0x82840DF8      (r3 = this, r4 = lapVerts; void, no branches)
    //
    // Write the eight frustum corners, each the intersection of a plane triple.
    // Called by BrnWorld::ShadowMap::ComputeTSMMatrix @0x827BFF58,
    // ComputeBoundingBoxMatrix @0x827D91B0 and CalculateShadowMapCameras
    // @0x827DA820 -- the shadow-cascade fitter's only source of frustum corners.
    //
    // STAGE 1 -- de-swizzle. The X360 transposes the SoA batches back into six
    // AoS planes and negates each (VectorToPlane's whole-vector vxor). Which
    // register ends up holding which plane is pinned by the splat word each
    // transpose round selects (lvsl(0/4/8/12) -> vspltw word 0 -> a "select word
    // k" vperm control), and word k of a batch is plane k:
    //     v13 = -lane[0..3].w0 = plane 0 = PlaneLeft
    //     v10 = -lane[0..3].w1 = plane 1 = PlaneTop
    //     v12 = -lane[0..3].w2 = plane 2 = PlaneRight
    //     v11 = -lane[0..3].w3 = plane 3 = PlaneBottom
    //     v7  = -lane[4..7].w0 = plane 4 = PlaneFar
    //     v9  = -lane[4..7].w1 = plane 5 = PlaneNear
    // (planes 6/7, the pad lanes SetFromRwFrustum zeroes, are never read here --
    // a zero plane has no intersection, which is why the corner solve only ever
    // touches the six real ones.)
    //
    // STAGE 2 -- eight solves. Each block's triple is read off UNAMBIGUOUSLY from
    // its distance gather, `vperm vD, <A>, <B>, unk_82CDB450` (= (A.w, B.w, ..))
    // followed by `vrlimi128 vD, <C>, 2, 1` (rotate C left one word, insert into
    // element 2 -> C.w), giving (D_a, D_b, D_c) for exactly the triple whose
    // normals feed that block's column transpose:
    //     r4+0x00 (v13,v11,v9) L,B,N     r4+0x40 (v13,v11,v7) L,B,F
    //     r4+0x10 (v12,v11,v9) R,B,N     r4+0x50 (v12,v11,v7) R,B,F
    //     r4+0x20 (v13,v10,v9) L,T,N     r4+0x60 (v13,v10,v7) L,T,F
    //     r4+0x30 (v12,v10,v9) R,T,N     r4+0x70 (v12,v10,v7) R,T,F
    // -- a clean 2x2x2 product {Left,Right} x {Bottom,Top} x {Near,Far}, i.e. the
    // near quad (BL, BR, TL, TR) then the far quad in the same order. The eight
    // unrolled blocks are re-rolled into the loop below over exactly that table;
    // the emitted store offsets (0x00,0x10,...,0x70) fix the output order.
    // ------------------------------------------------------------------------
    void Frustum::CalcVertices(Vector4* lpPointsOut) const
    {
        using rw::math::vpu::Matrix33;
        using rw::math::vpu::Vector3Plus;

        Vector3Plus lPlaneLeft = GetPlaneVec3Plus(PlaneLeft);
        Vector3Plus lPlaneRight = GetPlaneVec3Plus(PlaneRight);
        Vector3Plus lPlaneBottom = GetPlaneVec3Plus(PlaneBottom);
        Vector3Plus lPlaneTop = GetPlaneVec3Plus(PlaneTop);
        Vector3Plus lPlaneNear = GetPlaneVec3Plus(PlaneNear);
        Vector3Plus lPlaneFar = GetPlaneVec3Plus(PlaneFar);

        lpPointsOut[0].mV = Mult(Vector3(lPlaneLeft.GetPlus(), lPlaneBottom.GetPlus(), lPlaneNear.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneLeft.GetVector3(), lPlaneBottom.GetVector3(), lPlaneNear.GetVector3())))).mV;
        lpPointsOut[1].mV = Mult(Vector3(lPlaneRight.GetPlus(), lPlaneBottom.GetPlus(), lPlaneNear.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneRight.GetVector3(), lPlaneBottom.GetVector3(), lPlaneNear.GetVector3())))).mV;
        lpPointsOut[2].mV = Mult(Vector3(lPlaneLeft.GetPlus(), lPlaneTop.GetPlus(), lPlaneNear.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneLeft.GetVector3(), lPlaneTop.GetVector3(), lPlaneNear.GetVector3())))).mV;
        lpPointsOut[3].mV = Mult(Vector3(lPlaneRight.GetPlus(), lPlaneTop.GetPlus(), lPlaneNear.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneRight.GetVector3(), lPlaneTop.GetVector3(), lPlaneNear.GetVector3())))).mV;
        lpPointsOut[4].mV = Mult(Vector3(lPlaneLeft.GetPlus(), lPlaneBottom.GetPlus(), lPlaneFar.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneLeft.GetVector3(), lPlaneBottom.GetVector3(), lPlaneFar.GetVector3())))).mV;
        lpPointsOut[5].mV = Mult(Vector3(lPlaneRight.GetPlus(), lPlaneBottom.GetPlus(), lPlaneFar.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneRight.GetVector3(), lPlaneBottom.GetVector3(), lPlaneFar.GetVector3())))).mV;
        lpPointsOut[6].mV = Mult(Vector3(lPlaneLeft.GetPlus(), lPlaneTop.GetPlus(), lPlaneFar.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneLeft.GetVector3(), lPlaneTop.GetVector3(), lPlaneFar.GetVector3())))).mV;
        lpPointsOut[7].mV = Mult(Vector3(lPlaneRight.GetPlus(), lPlaneTop.GetPlus(), lPlaneFar.GetPlus()),
                                 Inverse(Transpose(Matrix33(lPlaneRight.GetVector3(), lPlaneTop.GetVector3(), lPlaneFar.GetVector3())))).mV;
    }

    // ------------------------------------------------------------------------
    // Frustum::DebugRender @ 0x82845EC0
    //
    // Solve the eight near/far, bottom/top, left/right plane triples in the
    // call order the X360 uses, draw the four side quads (the near/far caps are
    // intentionally absent), then draw the six face-centre-to-plane-normal
    // arrows in PlaneId order. The target ignores each intersection return and
    // consumes the output slots as-is, so this body does the same.
    // ------------------------------------------------------------------------
    void Frustum::DebugRender() const
    {
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender&   lDebugRender = lDebugInterface.GetRender();

        // Left / right, bottom / top, near / far.
        Vector3 lLBF;
        Vector3 lRBF;
        Vector3 lLTF;
        Vector3 lRTF;

        Vector3 lLBK;
        Vector3 lRBK;
        Vector3 lLTK;
        Vector3 lRTK;

        IntersectionOf3Planes(GetPlane(PlaneLeft), GetPlane(PlaneBottom), GetPlane(PlaneNear), lLBF);
        IntersectionOf3Planes(GetPlane(PlaneRight), GetPlane(PlaneBottom), GetPlane(PlaneNear), lRBF);
        IntersectionOf3Planes(GetPlane(PlaneLeft), GetPlane(PlaneTop), GetPlane(PlaneNear), lLTF);
        IntersectionOf3Planes(GetPlane(PlaneRight), GetPlane(PlaneTop), GetPlane(PlaneNear), lRTF);
        IntersectionOf3Planes(GetPlane(PlaneLeft), GetPlane(PlaneBottom), GetPlane(PlaneFar), lLBK);
        IntersectionOf3Planes(GetPlane(PlaneRight), GetPlane(PlaneBottom), GetPlane(PlaneFar), lRBK);
        IntersectionOf3Planes(GetPlane(PlaneLeft), GetPlane(PlaneTop), GetPlane(PlaneFar), lLTK);
        IntersectionOf3Planes(GetPlane(PlaneRight), GetPlane(PlaneTop), GetPlane(PlaneFar), lRTK);

        lDebugRender.DrawQuad(lLBF, lLTF, lLTK, lLBK, rw::RGBA(255, 255, 255, 255));
        lDebugRender.DrawQuad(lLTF, lRTF, lRTK, lLTK, rw::RGBA(255, 255, 255, 255));
        lDebugRender.DrawQuad(lRTF, lRTK, lRBK, lRBF, rw::RGBA(255, 255, 255, 255));
        lDebugRender.DrawQuad(lRBF, lRBK, lLBK, lLBF, rw::RGBA(255, 255, 255, 255));

        Vector3 laCentrePoints[6];
        laCentrePoints[PlaneTop]    = (lLTF + lRTF + lLTK + lRTK) / 4.0f;
        laCentrePoints[PlaneBottom] = (lLBF + lRBF + lLBK + lRBK) / 4.0f;
        laCentrePoints[PlaneLeft]   = (lLBF + lLTF + lLBK + lLTK) / 4.0f;
        laCentrePoints[PlaneRight]  = (lRBF + lRTF + lRBK + lRTK) / 4.0f;
        laCentrePoints[PlaneNear]   = (lLBF + lRBF + lLTF + lRTF) / 4.0f;
        laCentrePoints[PlaneFar]    = (lLBK + lRBK + lLTK + lRTK) / 4.0f;

        for (u32 luI = 0; luI < 6; luI++)
        {
            Vector3 lLineStart = laCentrePoints[luI];
            Vector3 lLineEnd = lLineStart + GetPlane(static_cast<PlaneId>(luI)).GetNormal();
            lDebugRender.DrawArrow(lLineStart, lLineEnd, rw::RGBA(255, 255, 255, 255));
        }
    }

    // ------------------------------------------------------------------------
    // Frustum::DebugRenderCustomPlanes @ 0x82845BB8
    //
    // Enumerate each ordered pair i<j, then every third plane k, solve that
    // triple, and retain the point only when all other planes contain it (the
    // original byte gate can disable that clipping). The target draws each
    // consecutive pair of retained points for the fixed (i,j) pair; duplicate
    // intersections are not deduplicated.
    // ------------------------------------------------------------------------
    void Frustum::DebugRenderCustomPlanes() const
    {
        CgsDev::DebugInterface lDebugInterface;
        CgsDev::DebugRender&   lDebugRender = lDebugInterface.GetRender();
        Vector3                laIntersectionPoints[42];
        rw::collision::Plane   laPlanes[8];

        s32        liNumIntersectionPoints;
        static u32 suCount;   // 0x830390E4, written once per call and never read

        suCount = 0;

        for (u32 luI = 0; luI < 8; luI++)
        {
            laPlanes[luI] = GetPlaneByIndex(luI);
        }

        // Each edge of the hull: the points where a third plane meets the line of two others, inside every remaining plane.
        for (u32 luI = 0; luI < 8; luI++)
        {
            for (u32 luJ = luI + 1; luJ < 8; luJ++)
            {
                liNumIntersectionPoints = 0;
                for (u32 luK = 0; luK < 8; luK++)
                {
                    if (luK != luI && luK != luJ)
                    {
                        Vector3 lIPoint;
                        if (IntersectionOf3Planes(laPlanes[luI], laPlanes[luJ], laPlanes[luK], lIPoint))
                        {
                            bool lbIsInHull = true;
                            for (u32 luPlane = 0; luPlane < 8; luPlane++)
                            {
                                if (luPlane != luI && luPlane != luJ && luPlane != luK)
                                {
                                    VecFloat lDist = Dot(laPlanes[luPlane].GetNormal(), lIPoint) - laPlanes[luPlane].GetDistance();
                                    if (lDist < VecFloat(-0.001f /* 0x820BBDD0 */))
                                    {
                                        lbIsInHull = false;
                                        break;
                                    }
                                }
                            }

                            static bool sbCheckIfInHull = true;   // 0x82F33088
                            if (lbIsInHull || !sbCheckIfInHull)
                            {
                                laIntersectionPoints[liNumIntersectionPoints] = lIPoint;
                                ++liNumIntersectionPoints;
                            }
                        }
                    }
                }

                for (s32 liLine = 0; liLine < liNumIntersectionPoints - 1; liLine++)
                {
                    lDebugRender.DrawLine(laIntersectionPoints[liLine], laIntersectionPoints[liLine + 1], rw::RGBA(255, 255, 255, 255));
                }
            }
        }
    }

    // ------------------------------------------------------------------------
    // Never called -- layout pins for the swizzled batch every function above
    // indexes by hand. A member function so the body is a complete-class context
    // with private access.
    // ------------------------------------------------------------------------
    void Frustum::_AssertLayout()
    {
        // One 16-byte SIMD lane per plane slot.
        CGS_STATIC_ASSERT((sizeof(Vector4) == 16), "Vector4 must be one 16-byte SIMD lane");
        CGS_STATIC_ASSERT((__alignof(Vector4) == 16), "Vector4 must be 16-byte aligned");

        // 8 lanes = 0x80. This is the size FrustumJobQueryInfo::operator=
        // block-copies per maFrustum[] element, and the +0x40 batch split every
        // accessor here relies on.
        CGS_STATIC_ASSERT((sizeof(((Frustum*)0)->maSwizzledPlanes) == 128), "Frustum plane batch must be 128 bytes");
        CGS_STATIC_ASSERT((sizeof(((Frustum*)0)->maSwizzledPlanes) / sizeof(Vector4) == 8), "Frustum must store exactly 8 swizzled lanes");
        CGS_STATIC_ASSERT((sizeof(Frustum) == 128), "sizeof(CgsGeometric::Frustum) must be 128 (0x80)");
        CGS_STATIC_ASSERT((__alignof(Frustum) == 16), "Frustum must be 16-byte aligned (lvx128/stvx128)");

        // POINTER INVARIANT: maSwizzledPlanes is the SOLE data member and is
        // exactly as large as the whole object, so it is necessarily at offset 0.
        // That is what lets CalcVertices/IsSphereInFrustum address the lanes as
        // `this + 0x00 .. this + 0x70` the way the X360 asm does.
        CGS_STATIC_ASSERT((sizeof(Frustum) == sizeof(((Frustum*)0)->maSwizzledPlanes)), "maSwizzledPlanes must be the whole object (offset 0)");

        // The PlaneId numbering is load-bearing: CalcVertices' de-swizzle reads
        // plane k from float lane (k & 3) of batch (k >= 4), so these values ARE
        // the lane indices, not labels. Pinned by the splat-word order in the
        // @0x82840DF8 transpose.
        CGS_STATIC_ASSERT((PlaneLeft == 0 && PlaneTop == 1 && PlaneRight == 2), "batch 0 lane order");
        CGS_STATIC_ASSERT((PlaneBottom == 3 && PlaneFar == 4 && PlaneNear == 5), "batch 0/1 lane order");
    }

    // DWARF CgsFrustum.cpp:301 `const VecFloat K_VERY_SMALL`. ARTIST's start-up initializer
    // @0x82C6D7F8 (_cinit slot 0x82CD2CD0) splats flt_82013F90 (0.001f) into 0x830393B0, which
    // IntersectionOf3Planes @0x828415E8 loads for its |determinant| test.
    const VecFloat K_VERY_SMALL(0.001f);

    // ------------------------------------------------------------------------
    // Frustum::IntersectionOf3Planes (86 instructions). `this` is not read; the
    // three planes arrive by value in general registers (two doublewords each,
    // spilled and reloaded as vectors), followed by the out reference.
    //   N1 x N2 by the yzx-permute idiom (`vpermwi128 0x63` x2, vmulfp128,
    //   vnmsubfp, `vpermwi128 0x63`); det = vmsum3fp128(N0, N1 x N2);
    //   `vandc` against the sign-bit splat is |det|, and `vcmpgtfp.` of the
    //   epsilon splat against it returns 0 before anything is stored;
    //   then N0 x N1 and N2 x N0 the same way, each D splatted from its plane's
    //   w word, and
    //       p = ((N2 x N0) * D1 + (N1 x N2) * D0 + (N0 x N1) * D2) * (1 / det)
    //   in that accumulation order (vmulfp128, vmaddfp, vmaddfp), the reciprocal
    //   `vrefp` + two Newton-Raphson steps; stvx128 to the out reference; return 1.
    // The epsilon is a 16-byte splat in .bss written at static-init time by a CRT
    // thunk from the rodata float 0x3A83126F (0.001f); the image holds zero there.
    // A NaN determinant fails the epsilon compare and is solved (NaN point, true),
    // as on the console. The native path uses the same fused VMX crosses,
    // accumulation and two reciprocal refinements, including the stored fourth lane.
    // ------------------------------------------------------------------------
    bool Frustum::IntersectionOf3Planes(rw::collision::Plane lPlane0,
                                        rw::collision::Plane lPlane1,
                                        rw::collision::Plane lPlane2,
                                        Vector3&             lIntersectionPointOut) const
    {
        Vector3  lN2xN3       = rw::math::vpu::Cross(lPlane1.GetNormal(), lPlane2.GetNormal());
        VecFloat lDenominator = rw::math::vpu::Dot(lPlane0.GetNormal(), lN2xN3);

        if (rw::math::vpu::Abs(lDenominator) < K_VERY_SMALL)
        {
            return false;
        }

        Vector3 lNumerator = lPlane0.GetDistance() * lN2xN3
                           + lPlane1.GetDistance() * rw::math::vpu::Cross(lPlane2.GetNormal(), lPlane0.GetNormal())
                           + lPlane2.GetDistance() * rw::math::vpu::Cross(lPlane0.GetNormal(), lPlane1.GetNormal());

        lIntersectionPointOut = lNumerator / lDenominator;

        return true;
    }
}
