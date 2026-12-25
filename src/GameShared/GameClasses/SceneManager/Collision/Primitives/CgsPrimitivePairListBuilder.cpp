#include "GameShared/GameClasses/SceneManager/Collision/Primitives/CgsPrimitivePairListBuilder.h"

#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"   // CgsMemory::LinearMalloc::Malloc / GetAlignment
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint ([DIAG] block only)
#include "SDKs/EATech/rwcollision/volume_debug_access.h"     // rw::collision::Volume + EVolumeType

#include "rw/math/vpu/vector3_operation.h"
#include <cmath>     // std::sqrt
#include <stdlib.h>  // [DIAG] getenv -- BRN_PROP_DIAG latch only

// CgsSceneManager::CgsCollision::PrimitivePairListBuilder — the writer bodies. Construct/Prepare
// bring up the packed-pair blob; AddCollisionHeader stamps the 16-byte record header; AddPrimitive /
// AddPrimitivePair bump-allocate the primitive payload(s), copy the caller's data in verbatim, and
// bump the record count. AllocateMemory is the bump allocator every append draws from.

static const char KAC_ARTIST_ASSERT_FILE[] =
    "..\\..\\..\\GameShared\\GameClasses\\SceneManager/Collision/Primitives/CgsPrimitivePairListBuilder.cpp";

namespace CgsSceneManager
{
namespace CgsCollision
{
    // -------------------------------------------------------------------------
    // PrimitivePairListBuilder::Construct @ 0x82814330
    //
    // Zero the four inherited PrimitivePairList bookkeeping members. The asm
    // materialises 0 once (li r11,0) and stores it as a word at +0x00 and as
    // halfwords at +0x04/+0x06/+0x08.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::Construct()
    {
        mpaDataStream   = 0;   // +0x00  (stw of 0)
        mu16UsedData    = 0;         // +0x04  (sth of 0)
        mu16NumTests    = 0;         // +0x06  (sth of 0)
        mu16MaxDataSize = 0;         // +0x08  (sth of 0)
    }

    // -------------------------------------------------------------------------
    // PrimitivePairListBuilder::Prepare @ 0x82814348
    //
    // Reserve a packed-pair blob big enough for lu16NumPrimitives pair records:
    // each record is a fixed 96 bytes (16-byte CollisionHeader + up to five
    // 16-byte primitive slots, the box/box worst case). The asm computes
    // 96 * count via ((count * 3) << 5) and bump-allocates it from lpMalloc.
    // -------------------------------------------------------------------------
    bool PrimitivePairListBuilder::Prepare(CgsMemory::LinearMalloc* lpMalloc, u16 lu16NumPrimitives)
    {
        const s32 liRequiredMemory = 96 * lu16NumPrimitives;

        u8* lpMemory = static_cast<u8*>(lpMalloc->Malloc(liRequiredMemory));
        CGS_ASSERT_AT(lpMemory != 0,
            "lpMemory", KAC_ARTIST_ASSERT_FILE, 111 /* ARTIST 0x82814394 */);
        CGS_ASSERT_AT(lpMalloc->GetAlignment() >= 16,
            "lpMalloc->GetAlignment() >= 16", KAC_ARTIST_ASSERT_FILE, 112 /* ARTIST 0x828143BC */);


        mpaDataStream   = lpMemory;
        mu16MaxDataSize = static_cast<u16>(liRequiredMemory);
        mu16UsedData    = 0;
        mu16NumTests    = 0;

        return true;
    }

    // -------------------------------------------------------------------------
    // AllocateMemory @ 0x82812098
    //
    // Bump allocator over the base list's data stream. Returns the current write
    // cursor (mpaDataStream + mu16UsedData) and advances mu16UsedData by liBytes.
    // The X360 asserts the stream pointer is non-null and that the post-bump used
    // count does not exceed the capacity (a signed 32-bit compare of the zero-
    // extended halfword used-count + liBytes against the halfword capacity).
    // -------------------------------------------------------------------------
    void* PrimitivePairListBuilder::AllocateMemory(s32 liBytes)
    {
        CGS_ASSERT_AT(mpaDataStream != NULL,
            "mpaDataStream != NULL", KAC_ARTIST_ASSERT_FILE, 755 /* ARTIST 0x828120C8 */);
        CGS_ASSERT_AT(static_cast<s32>(mu16UsedData) + liBytes <= static_cast<s32>(mu16MaxDataSize),
            "Trying to use too much memory",
                KAC_ARTIST_ASSERT_FILE, 756 /* ARTIST 0x828120F8 */);


        void* lpMemory = mpaDataStream + mu16UsedData;
        mu16UsedData = static_cast<u16>(mu16UsedData + liBytes);
        return lpMemory;
    }

    // -------------------------------------------------------------------------
    // AddCollisionHeader(EVolumeType, f32, u16) @ 0x828143F0
    //
    // Bump-allocate a 16-byte CollisionHeader for a single-primitive record and
    // stamp it. The X360 sets both type bytes to lePrimType, header-type 0, the
    // checksum byte to 2*lePrimType (== A + B + HeaderType), primitive-A data size
    // to KAU16_VOLUME_SIZES[lePrimType], primitive-B data size 0, tag A to the
    // caller's tag and tag B to 0xFFFF.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddCollisionHeader(EVolumeType lePrimType,
                                                      f32 lfPadding,
                                                      u16 lu16PrimitiveTag)
    {
        CollisionHeader* lpHeader =
            static_cast<CollisionHeader*>(AllocateMemory(sizeof(CollisionHeader)));

        // DWARF CgsPrimitivePairListBuilder.cpp:571..:573 (the dossier's local list: lpHeader only) and its one call,
        // CollisionHeader::SetCheckSum (the checksum byte is A + B + HeaderType, written by the member).
        lpHeader->mu16PrimADataSize         = KAU16_VOLUME_SIZES[lePrimType];
        lpHeader->mu16PrimBDataSize         = 0;
        lpHeader->mu8PrimTypeA              = static_cast<u8>(lePrimType);
        lpHeader->mu8PrimTypeB              = static_cast<u8>(lePrimType);
        lpHeader->mu8HeaderType             = 0;
        lpHeader->mfPadding                 = lfPadding;
        lpHeader->mu16PrimitiveATag         = lu16PrimitiveTag;
        lpHeader->mu16PrimitiveBTag         = 0xFFFF;
        lpHeader->SetCheckSum();
    }

    // -------------------------------------------------------------------------
    // AddCollisionHeader(EVolumeType, EVolumeType, f32, u16, u16) @ 0x82814480
    //
    // ⭐ BODIED 2026-08-06 (big-five #2 wave; it was declared "defined in its own
    // reconstruction" and nothing defined it -- found by the LNK2019 when this TU
    // mounted). Bump-allocate a 16-byte CollisionHeader for a two-primitive PAIR
    // record and stamp it, asm-exact @0x82814480: both type bytes, header-type 1,
    // per-type packed sizes from KAU16_VOLUME_SIZES, both caller tags, checksum
    // byte == typeA + typeB + 1 (== A + B + HeaderType).
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddCollisionHeader(EVolumeType lePrimTypeA,
                                                      EVolumeType lePrimTypeB,
                                                      f32 lfPadding,
                                                      u16 lu16PrimitiveTagA,
                                                      u16 lu16PrimitiveTagB)
    {
        CollisionHeader* lpHeader =
            static_cast<CollisionHeader*>(AllocateMemory(sizeof(CollisionHeader)));

        lpHeader->mu16PrimADataSize         = KAU16_VOLUME_SIZES[lePrimTypeA];
        lpHeader->mu16PrimBDataSize         = KAU16_VOLUME_SIZES[lePrimTypeB];
        lpHeader->mu8PrimTypeA              = static_cast<u8>(lePrimTypeA);
        lpHeader->mu8PrimTypeB              = static_cast<u8>(lePrimTypeB);
        lpHeader->mu8HeaderType             = 1;
        lpHeader->mfPadding                 = lfPadding;
        lpHeader->mu16PrimitiveATag         = lu16PrimitiveTagA;
        lpHeader->mu16PrimitiveBTag         = lu16PrimitiveTagB;
        lpHeader->SetCheckSum();
    }

    // =========================================================================
    // AddPrimitive(const rw::collision::Volume*, Matrix44Affine, f32, u16) @0x82814AB8
    // (140 insns, 0x82814AB8..0x82814CE4)
    //
    // ⭐⭐ BODIED 2026-08-19 (wave Q6 round 2, cluster `addprim`). This REPLACES the loud
    // conductor gate that stood here from 2026-08-19 round 1 -- the gate was the sole
    // definition, so there is no second definition to retire and no LNK2005 risk.
    //
    // WHY IT MATTERS AT RUNTIME: this is the function that turns a prop's (or a part's)
    // rwcollision volumes into packed CgsGeometric collision primitives. While it was a
    // gate the pair list every prop handed the contact generator was EMPTY, so a smashed
    // prop's parts had nothing to collide the world with and fell forever
    // ("Warning!! prop fell out of the world", PropManager_wQ2_01.cpp:930).
    //
    // ITS ONLY TWO CALLERS in the whole image are PropManager::DoPartWorldContactGeneration
    // (bl @0x82611F44) and ::DoPropInstanceWorldContactGeneration (bl @0x826124A0) --
    // measured xrefs; both were landed in round 1 in PropManager_wQ2_03.cpp.
    //
    // SIGNATURE, off the prologue (raw `assembly`, 0x82814AB8.json):
    //     r3 = this        (`mr r31, r3` @0x82814AD8)
    //     r4 = the volume  (`mr r11, r4` @0x82814AD0)
    //     r5 = the transform -- a by-value Matrix44Affine riding a hidden pointer; every
    //          arm reads it as four 16-byte rows at +0x00/+0x10/+0x20/+0x30
    //     f1 = the padding (`fmr f31, f1` @0x82814AD4, saved because the arms clobber f1)
    //     r7 = the tag     (`mr r30, r7` @0x82814ADC, forwarded as r6 to every leaf)
    // ⚠️ GOTCHA 3: the f32 rides f1 AND consumes r6's GPR slot, so the u16 tag lands in
    // r7. FOUR parameters, not five -- a signature read off the GPRs alone would invent a
    // dead fifth.
    //
    // THE DISPATCH (`lwz r10,0x40(volume)` -> the per-TYPE descriptor, `lwz r10,0(r10)`
    // -> its typeID, `addi r10,r10,-1`, `cmplwi r10,4`, `bgt default`, then the 5-entry
    // jump table jpt_82814B08). The table was READ OUT OF THE IMAGE on a private .i64 copy
    // twice (round 1 and again this wave, scratchpad/waveQ6/ida_addprim/out.json):
    //     jpt_82814B08 = { 0x82814C04, 0x82814B88, 0x82814CAC, 0x82814B20, 0x82814C48 }
    // indexed by typeID-1, i.e.
    //     1 SPHERE   -> 0x82814C04 -> AddPrimitive(Sphere*)   @0x82814508
    //     2 CAPSULE  -> 0x82814B88 -> AddPrimitive(Capsule*)  sub_82814600
    //     3 TRIANGLE -> 0x82814CAC == THE DEFAULT LABEL: the console REFUSES it
    //     4 BOX      -> 0x82814B20 -> Box::Set @0x825E6918 then AddPrimitive(Box*)
    //                                 sub_82814570
    //     5 CYLINDER -> 0x82814C48 -> AddPrimitive(Cylinder*) sub_82814678
    // typeID 0 (NULL) and 6 (AGGREGATE) take the `bgt` out to the same default label --
    // 0-1 wraps to 0xFFFFFFFF and 6-1 == 5, both > 4 unsigned. So EVERY volume kind the
    // console has is covered here: four build a primitive, everything else asserts. No arm
    // is silently omitted.
    //
    // THE VOLUME FIELDS EACH ARM READS (console offsets; the names are
    // SDKs/EATech/rwcollision/volume_debug_access.h's, whose layout is the DWARF's):
    //     +0x00..+0x3F  the volume's own relative transform -- NOT used here; every arm
    //                   uses the CALLER's lTransform (the volume's frame times the prop's
    //                   pose, already composed by the two callers)
    //     +0x44         the 12-byte type-specific union: BoxSpecificData{hx,hy,hz} for
    //                   BOX; its x lane doubles as the capsule/cylinder half-height
    //     +0x50         float32_t radius (sphere / capsule / cylinder)
    // =========================================================================
    void PrimitivePairListBuilder::AddPrimitive(const ::rw::collision::Volume* lpVolume,
                                                Matrix44Affine::InParam lTransform,
                                                f32 lfPadding,
                                                u16 lu16PrimitiveTag)
    {
        switch (lpVolume->GetType())
        {
        case ::rw::collision::VOLUMETYPEBOX:   // ARTIST 0x82814B20
        {
            CgsGeometric::Box lBox;
            lBox.Set(lTransform, Vector3(lpVolume->mBoxData.mfHx, lpVolume->mBoxData.mfHy, lpVolume->mBoxData.mfHz), 0.0f);
            AddPrimitive(&lBox, lfPadding, lu16PrimitiveTag);
            break;
        }
        case ::rw::collision::VOLUMETYPECAPSULE:   // ARTIST 0x82814B88
        {
            CgsGeometric::Capsule lCapsule;
            lCapsule.Set(lTransform.Pos(), lTransform.At(), lpVolume->GetRadius(), lpVolume->mCapsuleData.mfHalfHeight);
            AddPrimitive(&lCapsule, lfPadding, lu16PrimitiveTag);
            break;
        }
        case ::rw::collision::VOLUMETYPESPHERE:   // ARTIST 0x82814C04
        {
            CgsGeometric::Sphere lSphere;
            lSphere.Set(lTransform.Pos(), lpVolume->GetRadius());
            AddPrimitive(&lSphere, lfPadding, lu16PrimitiveTag);
            break;
        }
        case ::rw::collision::VOLUMETYPECYLINDER:   // ARTIST 0x82814C48
        {
            CgsGeometric::Cylinder lCylinder;
            lCylinder.Set(lTransform, lpVolume->GetRadius(), lpVolume->mCylinderData.mfHalfHeight);
            AddPrimitive(&lCylinder, lfPadding, lu16PrimitiveTag);
            break;
        }
        default:
            CGS_FAIL_AT("Tried to add a RW volume that wasn't a box, capsule, sphere or cylinder (only these are supported)", KAC_ARTIST_ASSERT_FILE, 319);
            break;
        }
    }

    // -------------------------------------------------------------------------
    // AddPrimitive(Sphere*) @ 0x82814508
    //
    // Append a single-sphere record: stamp a sphere CollisionHeader (padding/tag
    // forwarded), bump-allocate 16 bytes for the sphere payload, copy the caller's
    // sphere verbatim (one 16-byte vector; the asm does a two-dword ld/std copy),
    // and bump the record count.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitive(CgsGeometric::Sphere* lpSphere,
                                                f32 lfPadding,
                                                u16 lu16PrimitiveTag)
    {
        AddCollisionHeader(E_VOLUME_TYPE_SPHERE, lfPadding, lu16PrimitiveTag);

        CgsGeometric::Sphere* lpPrimitive =
            static_cast<CgsGeometric::Sphere*>(AllocateMemory(sizeof(CgsGeometric::Sphere)));
        *lpPrimitive = *lpSphere;

        ++mu16NumTests;
    }

    // -------------------------------------------------------------------------
    // AddPrimitive(Box*) @ 0x82814570 (35 insns, 0x82814570..0x828145F8)
    //
    // ⭐ BODIED 2026-08-19 (wave Q6, cluster `addprim`). IDA leaves it `sub_82814570` and
    // it has NO per-address export JSON at all -- an export-run gap, not a missing
    // function (AGENTS gotcha 6). Boundaries and disassembly came from a targeted headless
    // idat run on a PRIVATE .i64 copy (scratchpad/waveQ6/ida_worldc/out.json
    // `asm_82814570`, re-confirmed this wave in ida_addprim/out.json `leaves`).
    //
    // Append a single-box record, asm line for line:
    //     0x82814588  li r4,4                       E_VOLUME_TYPE_BOX
    //     0x82814590  bl AddCollisionHeader         (f1 padding + r6 tag pass straight
    //                                                through -- neither is touched)
    //     0x82814594  li r4,0x50                    == sizeof(CgsGeometric::Box)
    //     0x8281459C  bl AllocateMemory
    //     0x828145A8..0x828145D4  five lvx128/stvx128 pairs at 0/0x10/0x20/0x30/0x40
    //     0x828145D8  lhz r11,6(this) ; addi r11,r11,1 ; sth r11,6(this)   ++mu16NumTests
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitive(CgsGeometric::Box* lpBox,
                                                f32 lfPadding,
                                                u16 lu16PrimitiveTag)
    {
        AddCollisionHeader(E_VOLUME_TYPE_BOX, lfPadding, lu16PrimitiveTag);

        CgsGeometric::Box* lpPrimitive =
            static_cast<CgsGeometric::Box*>(AllocateMemory(sizeof(CgsGeometric::Box)));
        *lpPrimitive = *lpBox;   // the five 16-byte rows

        ++mu16NumTests;
    }

    // -------------------------------------------------------------------------
    // AddPrimitive(Capsule*) @ 0x82814600 (29 insns, 0x82814600..0x82814670)
    //
    // ⭐ BODIED 2026-08-19 (wave Q6, cluster `addprim`); IDA leaves it `sub_82814600`.
    // Identical shape to the Box overload with the capsule's type and size:
    //     0x82814618  li r4,2                       E_VOLUME_TYPE_CAPSULE
    //     0x82814620  bl AddCollisionHeader
    //     0x82814624  li r4,0x20                    == sizeof(CgsGeometric::Capsule)
    //     0x8281462C  bl AllocateMemory
    //     0x82814630..0x8281464C  four ld/std doubleword pairs at 0/8/0x10/0x18 -- the
    //                             whole 32-byte record, moved as GPR doublewords rather
    //                             than VMX rows because 32 bytes is only two vectors and
    //                             the payload is not required to be 16-aligned here
    //     0x82814650  ++mu16NumTests
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitive(CgsGeometric::Capsule* lpCapsule,
                                                f32 lfPadding,
                                                u16 lu16PrimitiveTag)
    {
        AddCollisionHeader(E_VOLUME_TYPE_CAPSULE, lfPadding, lu16PrimitiveTag);

        CgsGeometric::Capsule* lpPrimitive =
            static_cast<CgsGeometric::Capsule*>(AllocateMemory(sizeof(CgsGeometric::Capsule)));
        *lpPrimitive = *lpCapsule;   // the two packed 16-byte lanes

        ++mu16NumTests;
    }

    // -------------------------------------------------------------------------
    // AddPrimitive(Cylinder*) @ 0x82814678 (36 insns, 0x82814678..0x82814704)
    //
    // ⭐ BODIED 2026-08-19 (wave Q6, cluster `addprim`); IDA leaves it `sub_82814678`.
    //     0x82814690  li r4,5                       E_VOLUME_TYPE_CYLINDER
    //     0x82814698  bl AddCollisionHeader
    //     0x8281469C  li r4,0x50                    == sizeof(CgsGeometric::Cylinder)
    //     0x828146A4  bl AllocateMemory
    //     0x828146B0..0x828146D0  FOUR lvx128/stvx128 pairs at 0/0x10/0x20/0x30
    //     0x828146D4..0x828146E0  two lfs/stfs pairs at 0x40 and 0x44
    //     0x828146E4  ++mu16NumTests
    // ⚠️ The console copies 72 of the 80 allocated bytes and leaves +0x48..+0x4F (the
    // record's tail padding) as whatever the bump allocator last held. The C++ assignment
    // below copies the three named members, which is the same live data; the padding is
    // not part of the value either way, and KAU16_VOLUME_SIZES[CYLINDER] == 80 is what
    // the iterator strides by. Documented so nobody "fixes" the eight bytes.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitive(CgsGeometric::Cylinder* lpCylinder,
                                                f32 lfPadding,
                                                u16 lu16PrimitiveTag)
    {
        AddCollisionHeader(E_VOLUME_TYPE_CYLINDER, lfPadding, lu16PrimitiveTag);

        CgsGeometric::Cylinder* lpPrimitive =
            static_cast<CgsGeometric::Cylinder*>(AllocateMemory(sizeof(CgsGeometric::Cylinder)));
        *lpPrimitive = *lpCylinder;   // four rows + the two scalars

        ++mu16NumTests;
    }

    // -------------------------------------------------------------------------
    // AddPrimitivePair(Box*, Box*) @ 0x82814708
    //
    // Append a box-vs-box pair record. First (debug) the two boxes are tested for
    // near-identity across all five 16-byte rows of the packed box: the three
    // orientation-basis rows (0/16/32) are near-identical when dot(rowA,rowB)
    // exceeds a near-1 threshold (flt_82005450), and the position row (48) and
    // half-dimensions row (64) are near-identical when |rowA - rowB| < 0.1
    // (flt_82004014). If all five agree the asm fires an assert. Then it stamps a
    // two-type (BOX/BOX) CollisionHeader, bump-allocates two 80-byte box payloads,
    // copies box A and box B verbatim, and bumps the record count.
    //
    // ⭐ CORRECTED 2026-08-19 (wave Q6, cluster `addprim`) -- TWO REAL DEFECTS, both from
    // the same cause: the two thresholds were GUESSED when this body landed, and both
    // guesses were wrong. They are now IMAGE BYTES, dumped from a private .i64 copy
    // (scratchpad/waveQ6/ida_addprim/out.json):
    //     flt_82005450 = 3F666666 = 0.9f   (was written as 0.999f, with a note saying it
    //                                       was "not recoverable from the dossier rodata")
    //     flt_82004014 = 3DCCCCCD = 0.1f   (guessed 0.1f -- this one happened to be right,
    //                                       and is now measured rather than assumed; the
    //                                       same constant is the tolerance CgsGeometric::
    //                                       Box::IsValid @0x825BEB80 uses)
    // 0.999f vs 0.9f is a ~26x difference in the admitted angle (cos-1 0.999 = 2.6 deg,
    // cos-1 0.9 = 25.8 deg), so the old value made this debug assert far too strict about
    // what counts as "the same box" -- it would have stayed silent on genuinely duplicated
    // near-aligned box pairs. Debug-only, but a wrong constant is a wrong constant.
    //
    // ⭐ The Box member names below moved with the type to its real home
    // (GameShared/GameClasses/Geometric/Primitives/CgsBox.h): the five 16-byte rows the
    // old local fork spelled `maRows[0..4]` are `mTransform.xAxis/.yAxis/.zAxis/.wAxis`
    // and `mDimensionsAndFatness`. Members are private there (as the DWARF has them), so
    // the rows are read through the DWARF's own GetTransform()/GetDimensions() accessors.
    // Same five rows, same order, same test -- a rename, not a behaviour change.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitivePair(CgsGeometric::Box* lpBoxA,
                                                    CgsGeometric::Box* lpBoxB,
                                                    f32 lfPadding,
                                                    u16 lu16PrimitiveTagA,
                                                    u16 lu16PrimitiveTagB)
    {
        // DWARF cpp:469. ARTIST 0x82005450 is 0.9f and 0x82004014 is 0.1f; the five tests are all evaluated and folded.
        bool lbSameBox = true;
        lbSameBox &= rw::math::vpu::Dot(lpBoxA->GetTransform().Right(), lpBoxB->GetTransform().Right()) > 0.9f;   // 0x82005450
        lbSameBox &= rw::math::vpu::Dot(lpBoxA->GetTransform().Up(), lpBoxB->GetTransform().Up()) > 0.9f;   // 0x82005450
        lbSameBox &= rw::math::vpu::Dot(lpBoxA->GetTransform().At(), lpBoxB->GetTransform().At()) > 0.9f;   // 0x82005450
        lbSameBox &= rw::math::vpu::Magnitude(lpBoxA->GetDimensions() - lpBoxB->GetDimensions()) < 0.1f;   // 0x82004014
        lbSameBox &= rw::math::vpu::Magnitude(lpBoxA->GetTransform().Pos() - lpBoxB->GetTransform().Pos()) < 0.1f;   // 0x82004014
        CGS_ASSERT_AT(!lbSameBox, "Attempting to collide two near-identical boxes\n", KAC_ARTIST_ASSERT_FILE, 475);

        // Two-type (BOX/BOX) header for the pair record.
        AddCollisionHeader(E_VOLUME_TYPE_BOX, E_VOLUME_TYPE_BOX,
                           lfPadding, lu16PrimitiveTagA, lu16PrimitiveTagB);

        CgsGeometric::Box* lpPrimitiveA =
            static_cast<CgsGeometric::Box*>(AllocateMemory(sizeof(CgsGeometric::Box)));
        *lpPrimitiveA = *lpBoxA;

        CgsGeometric::Box* lpPrimitiveB =
            static_cast<CgsGeometric::Box*>(AllocateMemory(sizeof(CgsGeometric::Box)));
        *lpPrimitiveB = *lpBoxB;

        ++mu16NumTests;
    }

    // -------------------------------------------------------------------------
    // AddPrimitivePair(Cylinder*, Box*) @ 0x828149F8 (46 insns; IDA leaves it `sub_828149F8`)
    //
    // ⭐ BODIED 2026-09-23 (crash parity G22-D1) -- the leaf whose absence gated
    // DeformationManager::AddRaceCarWheelPair, i.e. every torn-off wheel vs car contact.
    //     0x82814A0C/10  li r5,4 ; li r4,5         header types: A = CYLINDER, B = BOX
    //     0x82814A18     bl AddCollisionHeader(5, 4, f1, r7, r8)   (f1 burns r6)
    //     0x82814A1C     li r4,0x50 ; bl AllocateMemory             the cylinder slot
    //     0x82814A30..A6C  four lvx128/stvx128 rows 0..0x30 + two lfs/stfs at 0x40 / 0x44
    //                     (the same 72-of-80-byte copy AddPrimitive(Cylinder*) makes)
    //     0x82814A70     bl AllocateMemory (r4 still 0x50)          the box slot
    //     0x82814A74..A9C  five lvx128/stvx128 rows 0..0x40         (the whole 80-byte box)
    //     0x82814AA0..A8  lhz/addi/sth 6(this)                      ++mu16NumTests
    // No near-identical assert: that block is the box/box overload's alone.
    // -------------------------------------------------------------------------
    void PrimitivePairListBuilder::AddPrimitivePair(CgsGeometric::Cylinder* lpCylinder,
                                                    CgsGeometric::Box* lpBox,
                                                    f32 lfPadding,
                                                    u16 lu16PrimitiveTagA,
                                                    u16 lu16PrimitiveTagB)
    {
        AddCollisionHeader(E_VOLUME_TYPE_CYLINDER, E_VOLUME_TYPE_BOX,
                           lfPadding, lu16PrimitiveTagA, lu16PrimitiveTagB);

        CgsGeometric::Cylinder* lpPrimitiveA =
            static_cast<CgsGeometric::Cylinder*>(AllocateMemory(sizeof(CgsGeometric::Cylinder)));
        *lpPrimitiveA = *lpCylinder;   // four rows + the two scalars

        CgsGeometric::Box* lpPrimitiveB =
            static_cast<CgsGeometric::Box*>(AllocateMemory(sizeof(CgsGeometric::Box)));
        *lpPrimitiveB = *lpBox;

        ++mu16NumTests;
    }
}
}
