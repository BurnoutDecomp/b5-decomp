// ============================================================================
// GameShared/GameClasses/Geometric/Intersection/CgsLineTests.cpp
//
// CgsGeometric line/box intersection free functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX: TestLineStartEndAxisAlignedBox 0x82812498 and the two
// tests it expands. The tests ARTIST expands in other units are in the header.
// ============================================================================

#include "GameShared/GameClasses/Geometric/Intersection/CgsLineTests.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // the streamed assert messages
#include "GameShared/GameClasses/Numeric/CgsReciprocal.h"      // CgsNumeric::NewtonRaphsonReciprocal3
#include "rw/math/vpu/vector3_operation.h"                      // GetVector3_Zero / GetVector3_One
#include "types.hpp"

namespace CgsGeometric
{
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

    // ============================================================================================
    // THE LOOSE OCTREE'S FOUR-LANE LINE TESTS (2026-09-25, crash parity FX-FOLLOWUPS).
    // Inlined on the X360 into LooseOctree::LineTestRecursive @0x828BCF50; the addresses below are
    // the inlined copies there. Per-lane lowering of the VMX, in the console's operation order.
    // ============================================================================================
}
