// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.cpp
//
// CgsGeometric line/box intersection free functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. The X360 bodies are dense hand-vectorised VMX; these
// are semantic per-lane lowerings (the project's established VMX precedent --
// see CgsTriangleBox.cpp / CgsAxisAlignedBox::ContainsPoint).
//
// This batch bodies the two verified functions:
//   TestAxisAlignedBoxAxisAlignedBox @ 0x82812460  (store-for-store)
//   TestLineStartEndAxisAlignedBox   @ 0x82812498  (DWARF's TestLineAxisAlignedBox :431 on
//                                                   rw::math::vpu Mask3 / MaskScalar, 2026-12-08)
// and the loose octree's three four-lane line tests, inlined on the X360 into
// LooseOctree::LineTestRecursive @0x828BCF50 (2026-09-25, FX-FOLLOWUPS):
//   TestLineSphere4 (:172 Mask4 / :305 int32_t results), TestLineBoundingBoxAgainstAxisAlignedBox4 (:766)
// ============================================================================

#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"      // CgsNumeric::NewtonRaphsonReciprocal3
#include "rw/math/vpu/vector3_operation.h"                      // GetVector3_Zero / GetVector3_One
#include <xtl.h>
#include <xboxmath.h>
#include "types.hpp"   // uintptr_t (TestLineSphere4's :308 alignment assert)
#include <cstring>   // std::memcpy (the Mask4 lanes)
#define CGS_ARTIST_CGSLINETESTS_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\geometric\\intersection\\CgsLineTests.cpp"
namespace CgsGeometric
{
    // ARTIST 0x82812460 compares the bounds as VMX masks. The x lane of the
    // two permutes carries the y and z comparisons for the three-axis test.
    rw::math::vpu::MaskScalar TestAxisAlignedBoxAxisAlignedBox(const AxisAlignedBox& lrBoxA, const AxisAlignedBox& lrBoxB)
    {
        const rw::math::vpu::VectorIntrinsic lvMinB = lrBoxB.mMin.mV;
        const rw::math::vpu::VectorIntrinsic lvMinA = lrBoxA.mMin.mV;
        const rw::math::vpu::VectorIntrinsic lvMaxA = lrBoxA.mMax.mV;
        const rw::math::vpu::VectorIntrinsic lvMaxB = lrBoxB.mMax.mV;
        const rw::math::vpu::VectorIntrinsic lvOverlap = __vand(__vcmpgefp(lvMaxB, lvMinA), __vcmpgefp(lvMaxA, lvMinB));
        const rw::math::vpu::VectorIntrinsic lvYOverlap = __vpermwi(lvOverlap, 0x4B);
        const rw::math::vpu::VectorIntrinsic lvZOverlap = __vpermwi(lvOverlap, 0x87);
        const rw::math::vpu::VectorIntrinsic lvAll = __vand(__vand(lvOverlap, lvYOverlap), lvZOverlap);
        return rw::math::vpu::MaskScalar(__vspltw(lvAll, 0));
    }

    namespace
    {
        // These are native VMX instructions, also when the surrounding source
        // carries one lane in an f32. Keep each original rounding boundary.
        __forceinline f32 LineVmxMul(f32 a, f32 b)
        {
            return __vmulfp(XMVectorReplicate(a), XMVectorReplicate(b)).x;
        }
        __forceinline f32 LineVmxSub(f32 a, f32 b)
        {
            return __vsubfp(XMVectorReplicate(a), XMVectorReplicate(b)).x;
        }
        __forceinline f32 LineVmxMadd(f32 a, f32 b, f32 c)
        {
            return __vmaddfp(XMVectorReplicate(a), XMVectorReplicate(b), XMVectorReplicate(c)).x;
        }
        __forceinline bool LineVmxGE(f32 a, f32 b)
        {
            const __vector4 lMask = __vcmpgefp(XMVectorReplicate(a), XMVectorReplicate(b));
            u32 luMask;
            std::memcpy(&luMask, &lMask, sizeof(luMask));
            return luMask != 0;
        }
        __forceinline bool LineVmxGT(f32 a, f32 b)
        {
            const __vector4 lMask = __vcmpgtfp(XMVectorReplicate(a), XMVectorReplicate(b));
            u32 luMask;
            std::memcpy(&luMask, &lMask, sizeof(luMask));
            return luMask != 0;
        }
    }

    // ------------------------------------------------------------------------
    // InternalTestPointAxisAlignedBox -- DWARF CgsLineTests.cpp:401 (locals lLE :406, lGE :407, lResult :410).
    // No out-of-line copy in ARTIST: inlined twice into TestLineStartEndAxisAlignedBox 0x82812498 (the start at
    // 0x82812720 / 0x82812730, the end at 0x82812724 / 0x82812734: vcmpgefp against the minimum, vcmpgtfp against
    // the maximum and its complement, then the three lanes and-ed as MaskScalars).
    // ------------------------------------------------------------------------
    const rw::math::vpu::MaskScalar InternalTestPointAxisAlignedBox(Vector3 lBoxMin, Vector3 lBoxMax, Vector3 lPoint)
    {
        rw::math::vpu::Mask3 lLE = CompLessEqual(lPoint, lBoxMax);
        rw::math::vpu::Mask3 lGE = CompGreaterEqual(lPoint, lBoxMin);

        rw::math::vpu::Mask3 lResult = And(lLE, lGE);
        return And(And(lResult.GetX(), lResult.GetY()), lResult.GetZ());
    }

    // ------------------------------------------------------------------------
    // TestLineAxisAlignedBox -- DWARF CgsLineTests.cpp:431 (the PS3 keeps it out of line, DecFIGS 0xB13058; ARTIST
    // inlines it into TestLineStartEndAxisAlignedBox 0x82812498, its only X360 user). Locals from
    // _compile/CgsCollisionUnity.cpp:1187: lResult :435, the Mask3s :437 / :438, lInf :446, lSup :447,
    // lDisplacement :448, lStartInBox :451, lEndInBox :452, lEitherInBox :453, lSourceParam0 :456,
    // lSourceParam1 :457, the six crossing points :468..:473, the six face tests :481..:511 and the three axis
    // tests :546..:548. The three streamed asserts are ARTIST's (0x82812578 / 0x82812614 / 0x828126B0, lines
    // 441..443, operator!=<VectorAxisX/Y/Z>(VecFloatRef, const float&) against 0.0f from 0x82001CC0).
    // ------------------------------------------------------------------------
    const rw::math::vpu::MaskScalar TestLineAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart, Vector3 lLineEnd,
                                                           Vector3 lLineReciprocal)
    {
        rw::math::vpu::MaskScalar lResult;

        rw::math::vpu::Mask3 lLE, lGE, lSourceParam0InRange, lSourceParam1InRange;
        rw::math::vpu::Mask3 lX0InRange, lX1InRange, lY0InRange, lY1InRange, lZ0InRange, lZ1InRange;

        CGS_ASSERT_STREAM_AT(lLineReciprocal.X() != 0.0f, "Line reciprocal X is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 441);
        CGS_ASSERT_STREAM_AT(lLineReciprocal.Y() != 0.0f, "Line reciprocal Y is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 442);
        CGS_ASSERT_STREAM_AT(lLineReciprocal.Z() != 0.0f, "Line reciprocal Z is 0\n", CGS_ARTIST_CGSLINETESTS_FILE, 443);

        Vector3 lInf = lBox.GetMin();
        Vector3 lSup = lBox.GetMax();
        Vector3 lDisplacement = lLineEnd - lLineStart;

        rw::math::vpu::MaskScalar lStartInBox = InternalTestPointAxisAlignedBox(lInf, lSup, lLineStart);
        rw::math::vpu::MaskScalar lEndInBox = InternalTestPointAxisAlignedBox(lInf, lSup, lLineEnd);
        rw::math::vpu::MaskScalar lEitherInBox = Or(lStartInBox, lEndInBox);

        Vector3 lSourceParam0 = lLineReciprocal * (lInf - lLineStart);
        Vector3 lSourceParam1 = lLineReciprocal * (lSup - lLineStart);

        lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lSourceParam0);
        lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lSourceParam0);
        lSourceParam0InRange = And(lGE, lLE);
        lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lSourceParam1);
        lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lSourceParam1);
        lSourceParam1InRange = And(lGE, lLE);

        Vector3 lX0Pos = lLineStart + lDisplacement * lSourceParam0.X();
        Vector3 lX1Pos = lLineStart + lDisplacement * lSourceParam1.X();
        Vector3 lY0Pos = lLineStart + lDisplacement * lSourceParam0.Y();
        Vector3 lY1Pos = lLineStart + lDisplacement * lSourceParam1.Y();
        Vector3 lZ0Pos = lLineStart + lDisplacement * lSourceParam0.Z();
        Vector3 lZ1Pos = lLineStart + lDisplacement * lSourceParam1.Z();

        lLE = CompLessEqual(lX0Pos, lSup);
        lGE = CompGreaterEqual(lX0Pos, lInf);
        lX0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lX0Intersect = And(lSourceParam0InRange.GetX(), And(lX0InRange.GetY(), lX0InRange.GetZ()));

        lLE = CompLessEqual(lX1Pos, lSup);
        lGE = CompGreaterEqual(lX1Pos, lInf);
        lX1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lX1Intersect = And(lSourceParam1InRange.GetX(), And(lX1InRange.GetY(), lX1InRange.GetZ()));

        lLE = CompLessEqual(lY0Pos, lSup);
        lGE = CompGreaterEqual(lY0Pos, lInf);
        lY0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lY0Intersect = And(lSourceParam0InRange.GetY(), And(lY0InRange.GetX(), lY0InRange.GetZ()));

        lLE = CompLessEqual(lY1Pos, lSup);
        lGE = CompGreaterEqual(lY1Pos, lInf);
        lY1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lY1Intersect = And(lSourceParam1InRange.GetY(), And(lY1InRange.GetX(), lY1InRange.GetZ()));

        lLE = CompLessEqual(lZ0Pos, lSup);
        lGE = CompGreaterEqual(lZ0Pos, lInf);
        lZ0InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lZ0Intersect = And(lSourceParam0InRange.GetZ(), And(lZ0InRange.GetX(), lZ0InRange.GetY()));

        lLE = CompLessEqual(lZ1Pos, lSup);
        lGE = CompGreaterEqual(lZ1Pos, lInf);
        lZ1InRange = And(lGE, lLE);
        rw::math::vpu::MaskScalar lZ1Intersect = And(lSourceParam1InRange.GetZ(), And(lZ1InRange.GetX(), lZ1InRange.GetY()));

        rw::math::vpu::MaskScalar lXIntersect = Or(lX0Intersect, lX1Intersect);
        rw::math::vpu::MaskScalar lYIntersect = Or(lY0Intersect, lY1Intersect);
        rw::math::vpu::MaskScalar lZIntersect = Or(lZ0Intersect, lZ1Intersect);

        lResult = Or(lEitherInBox, Or(lXIntersect, Or(lYIntersect, lZIntersect)));
        return lResult;
    }

    // ------------------------------------------------------------------------
    // TestLineStartEndAxisAlignedBox @ 0x82812498 -- DWARF CgsLineTests.cpp:567 (no locals): the slab test of
    // TestLineAxisAlignedBox with the reciprocal of the displacement, CgsNumeric::NewtonRaphsonReciprocal3
    // (CgsReciprocal.h:152; ARTIST 0x828124FC..0x82812538). r3 = the box, v1 = start, v2 = end; the result is
    // returned in v1. X360 callers: PolygonSoupTesterJob::LineTestNearestSS @0x829165D8 out of line, and the same
    // body inlined in PolygonSoupListSpatialMap::RunQuery(const Line&) @0x82843E98 and in the long arm of the three
    // BaseCollisionGenerator line generators.
    //
    // Remaining difference (2026-12-08, core r39): ARTIST inlines TestLineAxisAlignedBox here (no out-of-line
    // copy; its three streamed asserts sit at 0x82812578 / 0x82812614 / 0x828126B0), and the XDK keeps it a call
    // (56 B tail call: 1.4) under plain and `inline` linkage alike, in CgsCollisionUnity.cpp too: the D9 inliner
    // rule (a callee whose cold branches hold the assert calls is not inlined). Forced inline (measured only, not
    // kept) the body is ARTIST's size (1,084 B) and every instruction up to 0x82812744 is identical (81.5); what is
    // left is the scheduling of the six crossing points (ARTIST X0, Y1, X1, Z1, Y0, Z0; ours X0, Y0, Z0, ...).
    // ------------------------------------------------------------------------
    const rw::math::vpu::MaskScalar TestLineStartEndAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart, Vector3 lLineEnd)
    {
        return TestLineAxisAlignedBox(lBox, lLineStart, lLineEnd, CgsNumeric::NewtonRaphsonReciprocal3(lLineEnd - lLineStart));
    }

    // ------------------------------------------------------------------------
    // TestLineBoundingBoxAgainstAxisAlignedBox -- DWARF CgsLineTests.cpp:688 (_compile/CgsSceneManagerUnity.cpp:15011). Each
    // axis on its own: the box's two faces as line parameters (reciprocal * (corner - start)), `parameter range reaches
    // [0, 1]` per lane (lParamMin <= 1 and lParamMax >= 0), the three lanes and-ed. ARTIST inlines it into
    // LooseOctree::TestLineAgainstNodeBoundingBox 0x828B0FC8 (no out-of-line copy, no asserts).
    // ------------------------------------------------------------------------
    const rw::math::vpu::MaskScalar TestLineBoundingBoxAgainstAxisAlignedBox(const AxisAlignedBox& lBox, Vector3 lLineStart,
                                                                             Vector3 lLineEnd, Vector3 lLineReciprocal)
    {
        Vector3 lInf = lBox.GetMin();                                                // :688
        Vector3 lSup = lBox.GetMax();                                                // :689

        Vector3 lSourceParam1 = lLineReciprocal * (lSup - lLineStart);               // :692
        Vector3 lSourceParam2 = lLineReciprocal * (lInf - lLineStart);               // :693
        Vector3 lParamMin = Min(lSourceParam1, lSourceParam2);                       // :694
        Vector3 lParamMax = Max(lSourceParam1, lSourceParam2);

        rw::math::vpu::Mask3 lLE = CompLessEqual(rw::math::vpu::GetVector3_Zero(), lParamMax);     // :701
        rw::math::vpu::Mask3 lGE = CompGreaterEqual(rw::math::vpu::GetVector3_One(), lParamMin);   // :702

        rw::math::vpu::Mask3 lResult = And(lLE, lGE);                                // :705
        return And(And(lResult.GetX(), lResult.GetY()), lResult.GetZ());
    }

    // ============================================================================================
    // THE LOOSE OCTREE'S FOUR-LANE LINE TESTS (2026-09-25, crash parity FX-FOLLOWUPS).
    // Inlined on the X360 into LooseOctree::LineTestRecursive @0x828BCF50; the addresses below are
    // the inlined copies there. Per-lane lowering of the VMX, in the console's operation order.
    // ============================================================================================
    namespace
    {
        // A VMX compare-result lane: all ones where the predicate holds, zero where it does not.
        inline void SetMask4Lane(rw::math::vpu::Mask4& lrMask, s32 liLane, bool lbPassed)
        {
            const u32 luBits = lbPassed ? 0xFFFFFFFFu : 0u;
            std::memcpy(&(&lrMask.mV.x)[liLane], &luBits, sizeof(u32));
        }

        // One lane of TestLineSphere4 (the banner below has the addresses).
        inline bool LineSphereLaneHit(const Sphere& lrSphere, const Vector3& lrStart,
                                      const Vector3& lrDirection, f32 lfLength)
        {
            const Vector3Plus& lrCentre = lrSphere.mData;
            const f32      lfRadius2 = LineVmxMul(lrCentre.mV.w, lrCentre.mV.w);

            // ROUNDING (ROUNDING_RULE.md rule 3, 2026-09-25 -- REVIEW-J on 335639ce): every `vmaddfp` here rounds
            // ONCE; the native VMX intrinsics retain this while vmulfp128/vsubfp round separately. All eleven fused sites
            // of the :172 copy are below (the :305 copy at 0x828BD3AC.. is the same sequence); until this
            // change each was written a*b + c, rounding the product first.

            // The far end of the segment, e = L * d + s.
            const f32 lfEndX = LineVmxMadd(lfLength, lrDirection.mV.x, lrStart.mV.x);
            const f32 lfEndY = LineVmxMadd(lfLength, lrDirection.mV.y, lrStart.mV.y);
            const f32 lfEndZ = LineVmxMadd(lfLength, lrDirection.mV.z, lrStart.mV.z);

            // The centre relative to the start, and its projection on the unit direction.
            const f32 lfDx = LineVmxSub(lrCentre.mV.x, lrStart.mV.x);
            const f32 lfDy = LineVmxSub(lrCentre.mV.y, lrStart.mV.y);
            const f32 lfDz = LineVmxSub(lrCentre.mV.z, lrStart.mV.z);
            const f32 lfT  = LineVmxMadd(lrDirection.mV.z, lfDz,
                             LineVmxMadd(lrDirection.mV.x, lfDx,
                                         LineVmxMul(lrDirection.mV.y, lfDy)));

            // The perpendicular offset (C - s) - t * d (vmulfp128 0x828BD1D0..0x828BD1D8, then vsubfp
            // 0x828BD1E4 / 0x828BD1EC / 0x828BD1F0 -- NOT fused), and the three squared distances, each
            // y*y (vmulfp128) then x*x + that, then z*z + that (two vmaddfp).
            const f32 lfTx = LineVmxMul(lfT, lrDirection.mV.x);
            const f32 lfTy = LineVmxMul(lfT, lrDirection.mV.y);
            const f32 lfTz = LineVmxMul(lfT, lrDirection.mV.z);
            const f32 lfPx = LineVmxSub(lfDx, lfTx);
            const f32 lfPy = LineVmxSub(lfDy, lfTy);
            const f32 lfPz = LineVmxSub(lfDz, lfTz);
            const f32 lfPerpendicular2 = LineVmxMadd(lfPz, lfPz, LineVmxMadd(lfPx, lfPx, LineVmxMul(lfPy, lfPy)));
            const f32 lfStart2 = LineVmxMadd(lfDz, lfDz, LineVmxMadd(lfDx, lfDx, LineVmxMul(lfDy, lfDy)));
            const f32 lfEx = LineVmxSub(lrCentre.mV.x, lfEndX);
            const f32 lfEy = LineVmxSub(lrCentre.mV.y, lfEndY);
            const f32 lfEz = LineVmxSub(lrCentre.mV.z, lfEndZ);
            const f32 lfEnd2 = LineVmxMadd(lfEz, lfEz, LineVmxMadd(lfEx, lfEx, LineVmxMul(lfEy, lfEy)));

            // vcmpgefp128 (t >= 0) AND vnot(vcmpgtfp t > L): the foot of the perpendicular lies on the
            // segment. Each distance term is vnot(vcmpgtfp d2 > R2), so a NaN distance reads as inside.
            const bool lbOnSegment = LineVmxGE(lfT, 0.0f) && !LineVmxGT(lfT, lfLength);
            return (lbOnSegment && !LineVmxGT(lfPerpendicular2, lfRadius2))
                || !LineVmxGT(lfStart2, lfRadius2)
                || !LineVmxGT(lfEnd2, lfRadius2);
        }

        // `vmaxfp` / `vminfp` of the two slab parameters of one axis (0x828BD99C / 0x828BD9A4 / 0x828BD9B8 and
        // 0x828BD9A0 / 0x828BD9A8 / 0x828BD9BC) -- the VMX result, not a C select's: a NaN operand gives a NaN
        // (vA's when both are), and +0 orders above -0. A NaN slab parameter therefore makes far AND near NaN,
        // and the axis's `1 >= near` lane (vcmpgefp128 0x828BD9B0) fails, as on the console. (Until 2026-09-25
        // these were `a > b ? a : b` / `a < b ? a : b`, which answer the OTHER operand for a NaN vA.)
        inline f32 SlabFar(f32 lfA, f32 lfB)
        {
            return __vmaxfp(XMVectorReplicate(lfA), XMVectorReplicate(lfB)).x;
        }
        inline f32 SlabNear(f32 lfA, f32 lfB)
        {
            return __vminfp(XMVectorReplicate(lfA), XMVectorReplicate(lfB)).x;
        }
    }

    // ------------------------------------------------------------------------
    // TestLineSphere4 -- DWARF CgsLineTests.cpp:172 (`const Mask4`), inlined in LooseOctree::
    // LineTestRecursive's full-batch arm at 0x828BD114..0x828BD238.
    //
    // The four spheres are transposed to structure-of-arrays (vmrghw128 / vmrglw128 pairs), the start
    // and direction splatted per axis, and the length lane rebuilt by vperm128 (unk_82CDA3C0 /
    // unk_82CDA400) + vsldoi 8 into {L.x, L.y, L.z, L.w} -- lane k tests with lane k of the length.
    // Per lane, with C the centre, R the radius, s the start, d the unit direction, L the length:
    //   e     = L * d + s                                        0x828BD1A8..0x828BD1B0  vmaddfp
    //   t     = (d.y * (C.y - s.y) + d.x * (C.x - s.x)) + d.z * (C.z - s.z)   0x828BD1B4..0x828BD1CC
    //   p     = (C - s) - t * d                                  0x828BD1D0..0x828BD1F0
    //   hit   = ((t >= 0) & !(t > L) & !(|p|^2 > R^2))            0x828BD1DC / 0x828BD1E0 / 0x828BD220
    //         | !(|C - s|^2 > R^2)                               0x828BD218 (the start inside)
    //         | !(|C - e|^2 > R^2)                               0x828BD21C (the end inside)
    // i.e. the segment's closest point to the centre lies within R, taken at the foot of the
    // perpendicular when that falls on the segment and otherwise at whichever end point is inside.
    // Every squared length is summed y + x first, then z, as the fused multiply-adds do.
    // ------------------------------------------------------------------------
    const rw::math::vpu::Mask4 TestLineSphere4(const Sphere& lrSphere0, const Sphere& lrSphere1,
                                  const Sphere& lrSphere2, const Sphere& lrSphere3,
                                  Vector3 lLineStart, Vector3 lLineDirection, VecFloat lLineLength)
    {
        const Sphere* const lapSpheres[4] = { &lrSphere0, &lrSphere1, &lrSphere2, &lrSphere3 };

        rw::math::vpu::Mask4 lResult;
        for (s32 liLane = 0; liLane < 4; ++liLane)
        {
            SetMask4Lane(lResult, liLane,
                         LineSphereLaneHit(*lapSpheres[liLane], lLineStart, lLineDirection,
                                           (&lLineLength.mV.x)[liLane]));
        }
        return lResult;
    }

    // ------------------------------------------------------------------------
    // TestLineSphere4 -- DWARF CgsLineTests.cpp:305 (`void`, int32_t* results), inlined in
    // LineTestRecursive's remainder arm at 0x828BD334..0x828BD4B8. The alignment assert comes first
    // (0x828BD334..0x828BD3A8: `srawi 4 ; addze ; slwi 4 ; subf.` is the address modulo 16,
    // "Results must be 16 byte aligned\n", :308 == 0x134); the lane math at 0x828BD3AC..0x828BD4B4 is
    // the :172 form's instruction for instruction (other registers), and `stvx128 v0` at 0x828BD4B8
    // stores the four masks.
    // ------------------------------------------------------------------------
    void TestLineSphere4(const Sphere& lrSphere0, const Sphere& lrSphere1,
                         const Sphere& lrSphere2, const Sphere& lrSphere3,
                         Vector3 lLineStart, Vector3 lLineDirection, VecFloat lLineLength,
                         s32* lpiResults)
    {
        CGS_ASSERT((reinterpret_cast<uintptr_t>(lpiResults) & 15u) == 0,
                   "Results must be 16 byte aligned\n");                                   // :308

        const rw::math::vpu::Mask4 lMask = TestLineSphere4(lrSphere0, lrSphere1, lrSphere2, lrSphere3,
                                              lLineStart, lLineDirection, lLineLength);
        std::memcpy(lpiResults, &lMask, 4 * sizeof(s32));                                 // stvx128 v0
    }

    // ------------------------------------------------------------------------
    // TestLineBoundingBoxAgainstAxisAlignedBox4 -- DWARF CgsLineTests.cpp:766 (`const Mask4`), inlined
    // in LineTestRecursive's child walk at 0x828BD700..0x828BD9E8.
    //
    //   0x828BD700..0x828BD904  per axis, the reciprocal lane splatted and compared (`vcmpeqfp.`) with
    //                           0.0 (flt_82001CC0): "Line reciprocal X is 0\n" :769 (0x301), Y :770
    //                           (0x302), Z :771 (0x303). Non-gating.
    //   0x828BD908..0x828BD998  the four boxes transposed to SoA; per box and axis
    //                           t_max = r * (max - s), t_min = r * (min - s)       (vmulfp128)
    //   0x828BD99C..0x828BD9BC  far = vmaxfp(t_max, t_min), near = vminfp(t_max, t_min)
    //   0x828BD9AC..0x828BD9E8  axis ok = vnot(vcmpgtfp128 0 > far) AND vcmpgefp128 (1 >= near);
    //                           lane = X ok AND Y ok AND Z ok
    // The axes are tested INDEPENDENTLY -- there is no max(near) <= min(far) -- so a lane passes when
    // the segment's bounding box meets the box, whether or not the segment itself does (the same
    // per-axis form as TestLineAgainstNodeBoundingBox @0x828B0FC8). A segment that merely touches a
    // face (far == 0 or near == 1) counts. Only the start (the
    // caller's `lvx128 v127, r0, r20`, params +0x00) and the reciprocal (`lvx128 v12, r20, 0x30`)
    // reach the body; the middle vector is part of the signature and is not read.
    // (vmaxfp / vminfp answer NaN for a NaN operand; SlabFar / SlabNear keep that, so a NaN t fails its axis.)
    // ------------------------------------------------------------------------
    const rw::math::vpu::Mask4 TestLineBoundingBoxAgainstAxisAlignedBox4(const AxisAlignedBox& lrBox0,
                                                            const AxisAlignedBox& lrBox1,
                                                            const AxisAlignedBox& lrBox2,
                                                            const AxisAlignedBox& lrBox3,
                                                            Vector3 lLineStart, Vector3 /*lLineEnd*/,
                                                            Vector3 lLineReciprocal)
    {
        CGS_ASSERT(!(lLineReciprocal.mV.x == 0.0f), "Line reciprocal X is 0\n");   // :769
        CGS_ASSERT(!(lLineReciprocal.mV.y == 0.0f), "Line reciprocal Y is 0\n");   // :770
        CGS_ASSERT(!(lLineReciprocal.mV.z == 0.0f), "Line reciprocal Z is 0\n");   // :771

        const AxisAlignedBox* const lapBoxes[4] = { &lrBox0, &lrBox1, &lrBox2, &lrBox3 };
        const f32 lafStart[3]      = { lLineStart.mV.x, lLineStart.mV.y, lLineStart.mV.z };
        const f32 lafReciprocal[3] = { lLineReciprocal.mV.x, lLineReciprocal.mV.y, lLineReciprocal.mV.z };

        rw::math::vpu::Mask4 lResult;
        for (s32 liLane = 0; liLane < 4; ++liLane)
        {
            const AxisAlignedBox& lrBox = *lapBoxes[liLane];
            const f32 lafMin[3] = { lrBox.mMin.mV.x, lrBox.mMin.mV.y, lrBox.mMin.mV.z };
            const f32 lafMax[3] = { lrBox.mMax.mV.x, lrBox.mMax.mV.y, lrBox.mMax.mV.z };

            bool lbCrosses = true;
            for (s32 liAxis = 0; liAxis < 3; ++liAxis)
            {
                const f32 lfTMax = LineVmxMul(lafReciprocal[liAxis], LineVmxSub(lafMax[liAxis], lafStart[liAxis]));
                const f32 lfTMin = LineVmxMul(lafReciprocal[liAxis], LineVmxSub(lafMin[liAxis], lafStart[liAxis]));
                const f32 lfFar  = SlabFar(lfTMax, lfTMin);
                const f32 lfNear = SlabNear(lfTMax, lfTMin);
                lbCrosses = lbCrosses && !LineVmxGT(0.0f, lfFar) && LineVmxGE(1.0f, lfNear);
            }
            SetMask4Lane(lResult, liLane, lbCrosses);
        }
        return lResult;
    }
}
