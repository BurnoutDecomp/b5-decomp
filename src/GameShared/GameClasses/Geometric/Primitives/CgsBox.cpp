#include "GameShared/GameClasses/Geometric/Primitives/CgsBox.h"

#include "GameShared/GameClasses/Numeric/CgsVectorUtilities.h"   // CgsNumeric::IsRightHanded
#include "rw/math/vpu/vector3_operation.h"
#include "rw/math/vpu/vector4_operation.h"
#include "rw/math/vpu/matrix44affine_operation.h"                // IsOrthogonal3x3 / IsNormal3x3

// DecFIGS places these bodies in CgsBox.h (Box::IsValid :119, GetBoxExtentsAlongAxis :143, BoxOverlappingTest :165 and
// :190). They stay in this file so that Box::Set, an inline of that header, does not carry them into every includer.

namespace CgsGeometric
{
    // ARTIST 0x825BEB80. DWARF local lbIsValid :119; its call list names every test below. All of them are evaluated: ARTIST
    // folds the results with `and` at 0x825BEF68..0x825BEF90. The tolerance is 0.1f (0x82004014).
    bool Box::IsValid() const
    {
        bool lbIsValid = true;
        lbIsValid &= rw::math::vpu::IsValid(mDimensionsAndFatness.GetVector3());
        lbIsValid &= rw::math::vpu::IsValid(VecFloat(mDimensionsAndFatness.GetPlus()));
        lbIsValid &= rw::math::vpu::IsValid(mTransform);
        lbIsValid &= rw::math::vpu::IsOrthogonal3x3(mTransform, 0.1f);
        lbIsValid &= rw::math::vpu::IsNormal3x3(mTransform, 0.1f);
        lbIsValid &= CgsNumeric::IsRightHanded(mTransform).GetBool();
        return lbIsValid;
    }

    // DWARF CgsBox.h:143, local lMaxExtent :145. ARTIST has no copy of its own: it expands it twice in the three-argument
    // BoxOverlappingTest. The extent is the largest of the three terms, not their sum.
    inline VecFloat GetBoxExtentsAlongAxis(const Box& lBox, Vector3::InParam lAxis)
    {
        VecFloat lMaxExtent = rw::math::vpu::Abs(rw::math::vpu::Dot(lAxis, lBox.GetTransform().Right())) * lBox.GetDimensions().X();
        lMaxExtent = rw::math::vpu::Max(rw::math::vpu::Abs(rw::math::vpu::Dot(lAxis, lBox.GetTransform().Up())) * lBox.GetDimensions().Y(), lMaxExtent);
        lMaxExtent = rw::math::vpu::Max(rw::math::vpu::Abs(rw::math::vpu::Dot(lAxis, lBox.GetTransform().At())) * lBox.GetDimensions().Z(), lMaxExtent);
        return lMaxExtent;
    }

    // ARTIST 0x825BEFA0, one separating-axis test. DWARF locals :167..:174.
    rw::math::vpu::MaskScalar BoxOverlappingTest(const Box& lBox1, const Box& lBox2, Vector3 lAxis)
    {
        VecFloat lBox1Pos = rw::math::vpu::Dot(lBox1.GetTransform().Pos(), lAxis);
        VecFloat lBox2Pos = rw::math::vpu::Dot(lBox2.GetTransform().Pos(), lAxis);
        VecFloat lBox1Extents = GetBoxExtentsAlongAxis(lBox1, lAxis);
        VecFloat lBox2Extents = GetBoxExtentsAlongAxis(lBox2, lAxis);
        VecFloat lDistance = rw::math::vpu::Abs(lBox1Pos - lBox2Pos);
        lDistance -= lBox1Extents + lBox2Extents;
        rw::math::vpu::MaskScalar lOverlapping = rw::math::vpu::CompLessThan(lDistance, rw::math::vpu::GetVecFloat_Zero());
        return lOverlapping;
    }

    // ==============================================================================================
    // CgsGeometric::BoxOverlappingTest(const Box&, const Box&) @0x825BF090  (50 insns)
    //
    // ⭐ THE NAME. The export calls this `sub_825BF090` and progress/identity.json has no row for
    // it at all, so it is named from the DWARF, which declares exactly one two-argument overload:
    // `MaskScalar BoxOverlappingTest(const Box &, const Box &)` at CgsBox.h:190, with local
    // `MaskScalar lOverlapping` at :192 (dwarfdump _compile/BrnPhysicsUnity2.cpp:34873). Three
    // independent facts nail the match: the body's ONLY callee is the three-argument overload
    // (`bl CgsGeometric__BoxOverlappingTest` x6), it takes exactly the two box pointers
    // (r3 -> r31, r4 -> r30) and no VMX argument, and its ONLY REAL CALLER in the whole image is
    // BrnPhysics::Vehicle::VehicleManager::EndVehicleContactGeneration @0x8261AC38 -- whose DWARF
    // (BrnVehicleManagerContactGeneration.cpp:356) names `CgsGeometric::BoxOverlappingTest`.
    // ⚠️ "only REAL caller", stated exactly as measured: the dump lists TWO xrefs to 0x825BF090 --
    // 0x8261AFF4, inside EndVehicleContactGeneration, and 0x821CE540, which is a LINKER BRANCH
    // ISLAND, not a caller. Every function in that same dump carries one companion xref in the
    // 0x821B..0x821D range (Box::Set -> 0x821CEBA0, EndVehicleContactGeneration -> 0x821CF2D8,
    // sub_821F0FC0 -> 0x821BB070) and none of those addresses has a per-address IDA export of its
    // own. The identification does not rest on the caller count in any case: the DWARF declaration,
    // the six-`bl` callee set and the r3/r4-no-VMX register shape carry it on their own.
    //
    // SIX FACE AXES, NO EDGE-CROSS AXES. The console tests box 1's three basis rows and then box 2's
    // three, in that order, and ANDs all six results:
    //     0x825BF0AC lvx128 v1, r31+0x00   -> BoxOverlappingTest(b1, b2, b1.Right())  -> v127
    //     0x825BF0C4 lvx128 v0, r31+0x10   ->                        b1.Up()          -> v126
    //     0x825BF0E0 lvx128 v0, r31+0x20   ->                        b1.At()          -> v125
    //     0x825BF0EC lvx128 v0, r30+0x00   ->                        b2.Right()       -> v124
    //     0x825BF104 lvx128 v0, r30+0x10   ->                        b2.Up()          -> v123
    //     0x825BF11C lvx128 v0, r30+0x20   ->                        b2.At()          -> v1
    //     0x825BF134..0x825BF144  vand128 x5 + vand, left-associated in that same order.
    // The +0x30 (centre) rows are never used as axes, and the nine edge-cross axes a real 3D SAT
    // would add are simply not tested -- another place this is deliberately cheaper than the
    // textbook algorithm. All six calls are made unconditionally: there is no early-out, so the
    // named locals below are computed before the fold rather than short-circuited inside it.
    // ==============================================================================================
    rw::math::vpu::MaskScalar BoxOverlappingTest(const Box& lrBox1, const Box& lrBox2)
    {
        const Matrix44Affine lBox1Transform = lrBox1.GetTransform();
        const Matrix44Affine lBox2Transform = lrBox2.GetTransform();

        const rw::math::vpu::MaskScalar lBox1RightTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox1Transform.Right());
        const rw::math::vpu::MaskScalar lBox1UpTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox1Transform.Up());
        const rw::math::vpu::MaskScalar lBox1AtTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox1Transform.At());
        const rw::math::vpu::MaskScalar lBox2RightTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox2Transform.Right());
        const rw::math::vpu::MaskScalar lBox2UpTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox2Transform.Up());
        const rw::math::vpu::MaskScalar lBox2AtTest =
            BoxOverlappingTest(lrBox1, lrBox2, lBox2Transform.At());

        // DWARF lOverlapping :192 -- the five vand128 plus the closing vand, same association.
        const rw::math::vpu::MaskScalar lOverlapping =
            rw::math::vpu::And(rw::math::vpu::And(rw::math::vpu::And(rw::math::vpu::And(rw::math::vpu::And(lBox1RightTest, lBox1UpTest),
                                                lBox1AtTest),
                                       lBox2RightTest),
                              lBox2UpTest),
                     lBox2AtTest);
        return lOverlapping;
    }
}
