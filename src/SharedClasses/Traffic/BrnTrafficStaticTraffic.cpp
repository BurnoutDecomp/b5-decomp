// =============================================================================
// BrnTrafficStaticTraffic.cpp -- owning .cpp for BrnTraffic::StaticTrafficVehicle.
// A plain serialised value type; the only out-of-line content is the never-called
// layout pin below.
//
// The DWARF endian shims FixUp (cpp:43) / FixDown (cpp:58) are empty on the console: the
// DWARF dump lists no statement for either, ARTIST has no standalone symbol for them and
// Hull::FixUp 0x827620A0 / FixDown 0x827622E0 walk the vehicles and emit no code, so the
// bodies below are the inline empties the XDK folds away (BrnTrafficUnity2 member).
// =============================================================================

#include "SharedClasses/Traffic/BrnTrafficStaticTraffic.h"
#include <cstddef>   // offsetof

namespace BrnTraffic
{
    void StaticTrafficVehicle::FixUp(const void* lpBaseData)
    {
    }

    void StaticTrafficVehicle::FixDown(const void* lpBaseData)
    {
    }

    // ------------------------------------------------------------------------
    // Never called. Pins the serialised record so a math-type width change or a
    // member reorder is a compile error, not a silent parked-car garble. Every
    // number is X360-attested:
    //   80  -- Hull::GetStaticVehicle @0x82705C90: `80 * luIndex + *(hull + 36)`
    //   64  -- FillNewHull @0x82743600 reads mFlowTypeID as *(record + 64)
    //   66  -- FillNewHull compares `rng % 100 + 1` against *(record + 66)
    //   67  -- FillNewHull tests *(record + 67) with & 2 then & 1
    //   48  -- FillNewHull's `lvx128 v12, r11, r24` (_R24 == 48) loads the
    //          transform's translation row for the proximity cull
    // The record contains no pointers, so console and host footprints are identical
    // and pinning absolute offsets here is safe (contrast Hull, whose pointer block
    // is pinned by member order only).
    // ------------------------------------------------------------------------
    void StaticTrafficVehicle::_AssertLayout()
    {
        CGS_STATIC_ASSERT((sizeof(Matrix44Affine) == 64), "Matrix44Affine must be four 16-byte rows");
        CGS_STATIC_ASSERT((__alignof(Matrix44Affine) == 16), "Matrix44Affine must be 16-byte aligned");

        CGS_STATIC_ASSERT((offsetof(StaticTrafficVehicle, mTransform)         == 0x00),
                      "StaticTrafficVehicle::mTransform @+0x00");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficVehicle, mFlowTypeID)        == 0x40),
                      "StaticTrafficVehicle::mFlowTypeID @+0x40 (FillNewHull *(rec+64))");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficVehicle, mExistsAtAllChance) == 0x42),
                      "StaticTrafficVehicle::mExistsAtAllChance @+0x42 (FillNewHull *(rec+66))");
        CGS_STATIC_ASSERT((offsetof(StaticTrafficVehicle, muFlags)            == 0x43),
                      "StaticTrafficVehicle::muFlags @+0x43 (FillNewHull *(rec+67))");

        // The proximity cull loads the translation row at +0x30 out of the record.
        CGS_STATIC_ASSERT((offsetof(StaticTrafficVehicle, mTransform) + 0x30 == 0x30),
                      "StaticTrafficVehicle transform translation row @+0x30 (FillNewHull lvx +48)");

        // The stride the whole array walk depends on.
        CGS_STATIC_ASSERT((sizeof(StaticTrafficVehicle) == 80),
                      "StaticTrafficVehicle stride 80 (Hull::GetStaticVehicle @0x82705C90)");
        CGS_STATIC_ASSERT((__alignof(StaticTrafficVehicle) == 16),
                      "StaticTrafficVehicle inherits the transform's 16-byte alignment");
    }
}
