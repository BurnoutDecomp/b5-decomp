#ifndef CGS_BOX_H
#define CGS_BOX_H


#include "types.hpp"
#include "BrnCommonTypes.h"   // Matrix44Affine, Vector3, Vector3Plus, VecFloat (rw::math::vpu)
#include "rw/math/vpu/vector3_operation.h"    // Dot / Cross / MagnitudeSquared / GetVector3_?Axis
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Numeric/CgsVectorUtilities.h"   // CgsNumeric::IsRightHanded
#include "rw/math/vpu/matrix44affine_operation.h"                // IsOrthogonal3x3 / IsNormal3x3
#include "GameShared/GameClasses/Development/CgsStrStream.h" // CgsDev::StrStream (Set's streamed diagnostic)

// ============================================================================
// GameShared/GameClasses/Geometric/Primitives/CgsBox.h
//
// CgsGeometric::Box -- the 80-byte packed ORIENTED box primitive: a 64-byte affine
// frame (right/up/at basis rows + the centre row) followed by one Vector3Plus that
// carries the half-dimensions in xyz and the "fatness" (collision skin) in w.
//
// ⭐ HOMED HERE 2026-08-19 (wave Q6, cluster `addprim`). Until then the ONLY complete
// definition of this type in the tree was a LOCAL FORK inside
// GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairListBuilder.h
// (`struct alignas(16) Box { Vector4 maRows[5]; }`, explicitly labelled "provisional
// layout home"), while five other headers only forward-declared `struct Box;`
// (BrnDeformationManager.h:125, BrnDeformableObject.h:67, BrnPhysicalBodyPart.h:41).
// The fork is DELETED in the same commit as this file lands; the builder header now
// includes this one.
//
// ⭐⭐ 2026-08-19, WAVE Q7 CLUSTER `box` -- THE THREE MISSING BODIES LANDED, AND THE ONE
// DOCUMENTED OMISSION IS GONE. Box::IsValid @0x825BEB80 and both BoxOverlappingTest
// overloads (@0x825BEFA0 and @0x825BF090) now have real bodies, in the new sibling
// GameShared/GameClasses/Geometric/Primitives/CgsBox.cpp; the four .rdata constants that
// blocked IsValid for a wave were BYTE-DUMPED from a private .i64 copy (the values and
// the vperm decode are in CgsBox.cpp's head banner). Set's `bl IsValid` and its streamed
// assert are RESTORED below -- read the ⚠️ MOUNT note on Set before touching anything.
//
// THIS FILE IS THE CONSOLE'S OWN HOME, MEASURED -- not a placement choice. The assert
// inside Box::Set @0x825E6918 passes the file string aGamesharedGame_46 @0x82096CA0,
// dumped verbatim from a private .i64 copy in wave Q6 and re-dumped in wave Q7
// (scratchpad/waveQ6/ida_addprim/out.json, scratchpad/waveQ7/ida_box/out.json):
//     "..\..\..\GameShared\GameClasses\Geometric/Primitives/CgsBox.h"   line 0x5F == 95
// i.e. the BODY of Set is in THIS HEADER, at roughly line 95 of the original. That is
// why Set is defined here as an inline. The DWARF puts the rest of the file's contents in
// the same header (Box at :29, its members at :56/:57, IsValid at :53 with its body around
// :119, GetBoxExtentsAlongAxis at :143, BoxOverlappingTest at :165 and :190) -- so the
// console has no CgsBox.cpp. Ours exists purely so that a 264-instruction IsValid is not
// compiled into all 55 translation units that include this header; see CgsBox.cpp.
// (`progress/identity.json` attributes Box::Set to Development/CgsStrStream.h and both
//  IsValid and BoxOverlappingTest to SDKs/EATech/include/rw/math/vpu/detail/
//  vector3_operation_inline.h. Those are the well-known catch-all buckets -- the
//  attribution follows the INLINED assert-stream / SDK-math code, not the functions. The
//  __FILE__ string and the DWARF outrank them.)
//
// LAYOUT -- DWARF-authoritative (references/DecFIGS/dwarfdump/GameShared/GameClasses/
// Geometric/Primitives/CgsBox.h:29, members at :56/:57), corroborated three ways by the
// X360 asm:
//   +0x00  Matrix44Affine mTransform             (rows: right/up/at/centre)
//   +0x40  Vector3Plus    mDimensionsAndFatness  (xyz = half-dimensions, w = fatness)
//   sizeof == 80 == 0x50
//
//   1. PrimitivePairListBuilder::AddPrimitive(Box*) @0x82814570 allocates 0x50 bytes and
//      copies FIVE 16-byte rows (lvx128/stvx128 at 0/0x10/0x20/0x30/0x40).
//   2. PrimitivePairList::KAU16_VOLUME_SIZES[E_VOLUME_TYPE_BOX] == 80 (rodata
//      word_820DA934, already recovered from the image in CgsPrimitivePairList.cpp).
//   3. Box::Set @0x825E6918 stores the caller's four transform rows to +0x00..+0x30 and
//      then read-modify-writes ONLY the +0x40 row twice (xyz from the Vector3, then the
//      w lane from the VecFloat) -- the Vector3Plus SetVector3/SetPlus pair.
//   4. (wave Q7) Both BoxOverlappingTest bodies index the SAME five rows off a bare box
//      pointer -- +0x00/+0x10/+0x20 as the basis, +0x30 as the centre, +0x40 as the
//      dimensions -- with no other offset touched anywhere in their 110 instructions.
//
// ⚠️ TWO COMMITTED FILES STILL MODEL Box::Set BY RAW OFFSET AND SHOULD BE DE-DUPLICATED
// AGAINST THIS HEADER BY THEIR OWNERS (reported, NOT edited by this cluster -- they are
// out of its ownership):
//     GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformableObject_BBox.cpp
//         :269-274 (GetBoundingBox) and :331-336 (GetAlignedDeformedBoundingBox)
//     GameSource/Physics/DeformationManager/DeformationPhysics/BrnPhysicalBodyPart.cpp
//         (GetBoundingBox, the precedent those two cite)
// Both write `*(Vector3*)(lpBox + 0/16/32/48/64)` through a char* and both carry a
// "FLAG: Box layout provisional" note. The layout they guessed is CORRECT -- this header
// confirms it -- so the de-duplication is a mechanical swap to
// `lpBoxOut->Set(lTransform, lvDims, lvfFatness)`, not a behaviour change.
// ============================================================================

namespace CgsGeometric
{
    // ------------------------------------------------------------------------
    // The validity tolerance Box::IsValid and Box::Set's diagnostic both load:
    // flt_82004014, image bytes 3D CC CC CD == 0.1f. BYTE-DUMPED this wave from a private
    // .i64 copy (scratchpad/waveQ7/ida_box/out.json, `f32_82004014`), and the SAME constant
    // serves BOTH the orthogonality and the normality test -- the console loads it once
    // (`lfs f0, flt_82004014@l`) and broadcasts it into a VecFloat twice (`stfs` to the
    // stack + `lvlx` + `vspltw v4/v5, ..., 0` at 0x825BEDB8/0x825BEDEC).
    // The validity tolerance below is the literal 0.1f: DWARF names no such constant and no ARTIST unit holds a word for it.

    struct CGS_ALIGN(16) Box
    {
        // --------------------------------------------------------------------
        // Set(Matrix44Affine, Vector3Plus) -- DWARF CgsBox.h:35.
        //
        // ⛔ DECLARED ONLY -- NO BODY HERE AND NO BODY ANYWHERE IN THE TREE.
        // The X360 image exports exactly ONE Box::Set (0x825E6918) and its argument
        // registers are r4 = the Matrix44Affine, v1 = a Vector3, v2 = a VecFloat, i.e.
        // it is the THREE-argument overload below. This two-argument sibling is either
        // never instantiated in the ARTIST build or folded into a caller; nothing in the
        // reconstructed tree calls it. Declared so the DWARF's declaration set stays
        // honest -- calling it is an LNK2019.
        // --------------------------------------------------------------------
        void Set(Matrix44Affine::InParam lTransform, Vector3Plus lDimensionsAndFatness);

        // --------------------------------------------------------------------
        // Set(Matrix44Affine, Vector3, VecFloat) @0x825E6918 -- DWARF CgsBox.h:41, body :80..:96. Stores the four rows, the
        // dimensions and the fatness, then asserts the result (ARTIST line 95); the message works its three verdicts out
        // from the stored transform (r30) and prints the parameters.
        // --------------------------------------------------------------------
        void Set(Matrix44Affine::InParam lTransform, Vector3 lDimensions, VecFloat lFatness)
        {
            mTransform = lTransform;
            mDimensionsAndFatness.SetVector3(lDimensions);
            mDimensionsAndFatness.SetPlus(lFatness);

            CGS_ASSERT_STREAM_AT(IsValid(),
                "Transform: " << lTransform << " Dimensions: " << lDimensions << " Fatness: " << lFatness.GetFloat()
                    << " Orthogonal: " << rw::math::vpu::IsOrthogonal3x3(mTransform, 0.1f)   // 0x82004014
                    << " Normal:" << rw::math::vpu::IsNormal3x3(mTransform, 0.1f)       // 0x82004014
                    << " Righthanded: " << CgsNumeric::IsRightHanded(mTransform).GetBool() << "\n",
                "..\\..\\..\\GameShared\\GameClasses\\Geometric/Primitives/CgsBox.h", 95);
        }

        // --------------------------------------------------------------------
        // Trivial accessors -- DWARF CgsBox.h:44/:47/:50. None has a standalone X360
        // body (the compiler folds them at every call site), so their bodies live here,
        // and each is FORCED by the member it names: there is exactly one member of the
        // right type and nothing to choose. Same treatment the tree already gives
        // CgsGeometric::Sphere::GetPosition / ::GetRadius (CgsSphere.cpp).
        // --------------------------------------------------------------------
        Matrix44Affine GetTransform() const { return mTransform; }

        Vector3 GetDimensions() const { return mDimensionsAndFatness.GetVector3(); }

        VecFloat GetFatness() const { return VecFloat(mDimensionsAndFatness.GetPlus()); }

        // --------------------------------------------------------------------
        // IsValid @0x825BEB80 (264 instructions, 0x825BEB80..0x825BEF98) -- DWARF
        // CgsBox.h:53, body around :119 (DWARF local `bool lbIsValid`).
        //
        // ⭐ BODIED 2026-08-19 (wave Q7, cluster `box`) in CgsBox.cpp. Nine predicates:
        // a per-lane NaN screen over all five rows, orthogonality and normality of the
        // 3x3 against flt_82004014 == 0.1f, and a right-handedness sign test. The four
        // .rdata constants that made this a park last wave (unk_82CDA350, unk_82181510,
        // unk_82181520, rw::math::vpu::detail::gIVector) were all byte-dumped; see
        // CgsBox.cpp for the bytes, the vperm decode and the SDK helper names.
        // Its ONLY caller in the whole image is Box::Set (xrefs MEASURED: exactly one,
        // 0x825E6990) -- which is why the mount note on Set matters.
        // --------------------------------------------------------------------
        bool IsValid() const;

    private:
        Matrix44Affine mTransform;             // +0x00 (DWARF :56) right/up/at/centre rows
        Vector3Plus    mDimensionsAndFatness;  // +0x40 (DWARF :57) xyz = half-dims, w = fatness
    };

    // ========================================================================
    // The three free OBB-overlap functions the DWARF declares in this header --
    // references/DecFIGS/dwarfdump/GameShared/GameClasses/Geometric/Primitives/CgsBox.h
    // :62/:65/:68, verbatim:
    //     extern VecFloat   GetBoxExtentsAlongAxis(const Box &, Vector3);      // :143
    //     extern MaskScalar BoxOverlappingTest(const Box &, const Box &, Vector3);  // :165
    //     extern MaskScalar BoxOverlappingTest(const Box &, const Box &);      // :190
    // (The same DWARF also gives `typedef const Box & BoxArg;` at CgsBox.h:60, which is
    //  how the intersection headers spell the parameter; it is not needed here.)
    //
    // All three are BODIED in CgsBox.cpp. MaskScalar is spelled fully qualified because
    // BrnCommonTypes.h aliases Vector3/Vector4/VecFloat but not MaskScalar; the type
    // itself is the committed vendor one (rw/math/vpu/types.h:115).
    //
    // ⭐ THE TWO-ARGUMENT OVERLOAD IS `sub_825BF090` IN THE EXPORT -- unnamed there and
    // absent from progress/identity.json entirely. It is named from the DWARF; the match
    // is nailed by its callee set (six calls to the three-argument overload and nothing
    // else), its argument registers (r3/r4, no VMX argument) and its only REAL caller,
    // BrnPhysics::Vehicle::VehicleManager::EndVehicleContactGeneration @0x8261AC38, whose
    // own DWARF names CgsGeometric::BoxOverlappingTest.
    // ⚠️ "only REAL caller": the dump lists TWO xrefs to 0x825BF090 -- 0x8261AFF4 (inside
    // EndVehicleContactGeneration) and 0x821CE540, which is a LINKER BRANCH ISLAND rather
    // than a caller. Every function in that dump carries one companion xref in 0x821B..0x821D
    // (Box::Set -> 0x821CEBA0, EndVehicleContactGeneration -> 0x821CF2D8, sub_821F0FC0 ->
    // 0x821BB070), and none of those addresses has a per-address export of its own.
    //
    // ⚠️ FOR THE `carcar` OWNER: the banner in BrnVehicleManagerContactGeneration.cpp that
    // said "CgsGeometric::Box / Box::Set @0x825E6918 / BoxOverlappingTest (PS3 0x7A7B18) are
    // also absent from the tree; reconstruct them WITH this tail" is corrected. All three now
    // exist, so the HIDE_ONLINE unhide tail's remaining blocker is the network path itself,
    // not these primitives.
    // ========================================================================
    VecFloat GetBoxExtentsAlongAxis(const Box& lrBox, Vector3 lAxis);

    rw::math::vpu::MaskScalar BoxOverlappingTest(const Box& lrBox1, const Box& lrBox2,
                                                 Vector3 lAxis);

    rw::math::vpu::MaskScalar BoxOverlappingTest(const Box& lrBox1, const Box& lrBox2);
}

#endif // CGS_BOX_H
