// GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnReplays::PropSerialiserFrame::GetZone                 @ 0x822BBBB8  (27 insns)
//   BrnReplays::PropSerialiserFrame::WasPropPreviouslyHit    @ 0x822CD920  (66 insns)
//   BrnReplays::PropSerialiserFrame::AllocateLoadedZoneRecord@ 0x822AA150  (63 insns)
//   BrnReplays::PropSerialiserFrame::RemoveLoadedZone        @ 0x822BBB10  (42 insns)
//   BrnReplays::PropSerialiserFrame::SetPropAddedToScene     @ 0x822BBC28  (94 insns)
//
// The loaded-zone table's whole read/write surface -- the two lookups PropZoneManager::
// LoadProp @0x822F2EF0 needs, plus the three bookkeeping bodies PropEntitySerialiser calls
// that share the same table and the same PropLoadedZoneRecord decode.
//
// The rest of the class is bodied further down this file (WriteProp, WritePart,
// GetPropTransform, GetPartTransform, IsCellActive, IsPropAddedToScene, KeyFrameRead) and in
// BrnReplayPropSerialiserFrame_serialise.cpp (Read, Write, KeyFrameWrite).
//
// The class declaration's real console home is BrnReplayPropEntitySerialiser.h (the X360
// assert in SetPropAddedToScene @0x822BBC28 bakes
// "..\..\..\GameSource\Replays/Serialisers/BrnReplayPropEntitySerialiser.h", line 1026); the
// recon splits it into BrnReplayPropSerialiserFrame.h, which that header includes. Kept as-is
// -- other TUs already include the split form.
//
// ---- GetZone @0x822BBBB8 ------------------------------------------------------------------
// asm, register-exact: r3 = this, r4 = liZoneId.
//     lbz  r11, 0x5E8(this)          ; the loaded-zone array's live count
//     beq  -> return 0               ; nothing loaded
//   loop:
//     clrlwi r4, index, 24           ; the accessor takes a u8 index
//     bl   BrnReplayArray<PropLoadedZoneRecord,9>::operator[]   (0x822AA058)
//     lwz  r11, 0(r3)                ; element word 0 == miZoneId
//     cmpw r11, liZoneId ; beq -> hit
//     lbz  r11, 0x5E8(this)          ; count RE-READ every iteration (loop-invariant here)
//     addi index,1 ; cmpw index,count ; blt loop
//     -> return 0
//   hit:  bl operator[](index) again -> return that element
// The console calls the checked accessor twice on a hit (once to compare, once to return);
// semantically one lookup, so it is written as one here. The count re-read is likewise
// hoisted into the loop condition -- `muLength` cannot change inside the loop.
//
// ---- WasPropPreviouslyHit @0x822CD920 ------------------------------------------------------
// asm, register-exact: r3 = this, r4 = liZoneId, r5 = luPropIndex (r28).
//     bl   GetZone                   ; r3/r4 passed straight through, untouched
//     cmplwi r27, 0 ; beq -> return 0
//     cmplwi r28, 0x258 ; blt ok     ; assert propIndex < 600, streamed as
//                                    ;   "invalid index : " << index << " < " << 600
//                                    ;   (CgsBitArray.h:203 -- the BitArray::IsBitSet guard,
//                                    ;    inlined here, so the assert is attributed to the
//                                    ;    container header, not to this file)
//   ok:
//     clrldi r10, r28, 58            ; bit   = index & 63
//     srwi   r11, r28, 6             ; field = index >> 6
//     addi   r11, r11, 0xB           ; +11 fields == +0x58 bytes -> maPropsPreviouslyHit
//     slwi   r11, r11, 3             ; *8
//     ldx    r11, r11, r27           ; load the 64-bit field
//     sld    r10, r3(=1), r10 ; and ; cmpldi ; bne -> return 1 else 0
// The `+11` is the whole decode: 11 * 8 == 0x58, the SECOND bit run in the record. Its sibling
// IsPropAddedToScene @0x822CD818 is the identical body with `+1` (== +0x08, the first run).
//
// NO CONSOLE OFFSET IS TRANSCRIBED BELOW. The field/bit split lives inside
// CgsContainers::BitArray<600>::IsBitSet and the record is indexed by member name, so the
// x64 host recomputes both from the type -- both records are pure fixed-width POD, so
// sizeof stays 168 either way (pinned by PropLoadedZoneRecord::_AssertLayout).
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.h"
#define CGS_ARTIST_PROPS_CPP "..\\..\\..\\GameSource\\Replays/Serialisers/BrnReplayPropEntitySerialiser.cpp"
// ARTIST compiled this unit through the nested CgsBitArray.h include (its BitArray asserts name
// containers\./CgsBitArray.h, e.g. PropSerialiserFrame::SetPropAddedToScene 0x822BBC28): see CgsBitArray.h.
#define CGS_ARTIST_CGSBITARRAY_NESTED_INCLUDE
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"
#include "SharedClasses/Physics/Props/BrnPropConstants.h"   // BrnPhysics::Props::KVF_PROP_FLOOR

// includes folded in from the BrnReplayPropSerialiserFrame_w*.cpp partfiles (2026-09-15)
#include "BrnCommonTypes.h"
#include "rw/math/vpu/matrix44affine_operation.h"
#include "vendor/renderware/physics/JointFrames.hpp"   // rw::math::vpu::QuaternionFromMatrix33
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"

namespace BrnReplays
{
    PropLoadedZoneRecord* PropSerialiserFrame::GetZone(s32 liZoneId)
    {
        // ARTIST 0x822BBBDC..0x822BBC18: an int index narrowed to the u8 accessor argument, the
        // count byte re-read each pass, and the checked accessor called again for the hit.
        for (s32 liIndex = 0; liIndex < maLoadedZones.muLength; ++liIndex)
        {
            if (maLoadedZones[liIndex].miZoneId == liZoneId)
            {
                return &maLoadedZones[liIndex];
            }
        }

        // Zone is not in the replay's loaded set.
        return 0;
    }

    // [2026-08-18] The non-const GetZone cv-forwarder MOVED to the header as an inline. There
    // is exactly ONE console GetZone (@0x822BBBB8), so the class must carry exactly one
    // out-of-line definition of that name -- a second one made coverage_check report a
    // (spurious) ODR duplicate, because it keys on (class, leaf) with no arity or cv.
    // Behaviour is unchanged: the forwarder is the same two lines, now inline.

    bool PropSerialiserFrame::WasPropPreviouslyHit(s32 liZoneId, u32 luPropIndex)
    {
        const PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        if (lpZone == 0)
        {
            return false;
        }


        return lpZone->maPropsPreviouslyHit.IsBitSet(luPropIndex);
    }

    // ---- AllocateLoadedZoneRecord @0x822AA150 (sub_822AA150, 63 insns) --------------------
    // [round-3: the count was 41 in both places above; RECOUNTED from the per-address JSON
    //  `assembly` -- 63 address lines, extent 0x822AA150..0x822AA248 inclusive.]
    // The loaded-zone array's "append uninitialised" accessor (BrnReplayArray.h:103), reached
    // through the frame because the array base IS the frame base:
    //     lbz    r11, 0x5E8(this) ; cmplwi r11, 9 ; blt ok
    //     <assert "Length: " << muLength << " is over max length: " << 9>
    //   ok:
    //     lbz r11,0x5E8 ; mulli r10,r11,0xA8 ; addi r11,r11,1 ; add r3,r10,this
    //     stb r11,0x5E8 ; return r3
    // The capacity assert is a NON-GATING tripwire, exactly like every other assert in this
    // family -- the console falls through and hands out the out-of-range slot anyway. Kept
    // faithful; do not "fix" it into a null return.
    PropLoadedZoneRecord* PropSerialiserFrame::AllocateLoadedZoneRecord()
    {
        // ARTIST 0x822AA16C..0x822AA22C: streamed "Length: " << muLength << " is over max length: " << 9 << "\n"
        // (strings 0x82017E18 / 0x82017E00 / 0x82001CC4), file 0x82017DC4 (BrnReplayArray.h), line 0x67.
        CGS_ASSERT_STREAM_AT(maLoadedZones.muLength < KU_MAX_LOADED_ZONES,
                             "Length: " << maLoadedZones.muLength << " is over max length: " << KU_MAX_LOADED_ZONES << "\n",
                             "..\\..\\..\\GameSource\\Replays/BrnReplayArray.h", 103);

        PropLoadedZoneRecord* lpRecord = &maLoadedZones.maElements[maLoadedZones.muLength];
        ++maLoadedZones.muLength;
        return lpRecord;
    }

    // ---- RemoveLoadedZone @0x822BBB10 (42 insns) -----------------------------------------
    // GetZone's search open-coded, then a SWAP-REMOVE: decrement the count and block-copy the
    // (new) last record over the removed slot.
    //     beq/loop identical to GetZone
    //   hit:
    //     lbz r10,0x5E8 ; mulli r11,index,0xA8 ; addi r10,r10,0xFF (== -1) ; clrlwi (u8)
    //     stb newLength,0x5E8 ; memcpy(this + 0xA8*index, this + 0xA8*newLength, 0xA8)
    //   miss (or empty):
    //     assert "Zone not loaded" (BrnReplayPropEntitySerialiser.h:952) and do nothing.
    // When the hit IS the last slot the console memcpy's the record onto itself; expressed
    // here as a struct assignment, which is well-defined for that case (and is the same
    // 168-byte copy).
    void PropSerialiserFrame::RemoveLoadedZone(s32 liZoneId)
    {
        // Same search as GetZone (ARTIST 0x822BBB34..58: int index, count re-read per pass).
        for (s32 liIndex = 0; liIndex < maLoadedZones.muLength; ++liIndex)
        {
            if (maLoadedZones[liIndex].miZoneId == liZoneId)
            {
                --maLoadedZones.muLength;
                maLoadedZones.maElements[liIndex] =
                    maLoadedZones.maElements[maLoadedZones.muLength];
                return;
            }
        }

        CGS_FAIL_AT("Zone not loaded", CGS_ARTIST_FILE, 952);
    }

    // ---- SetPropAddedToScene @0x822BBC28 (94 insns) --------------------------------------
    //     bl GetZone ; cmplwi r31,0 ; bne ok
    //     <assert "lpZone != NULL" (BrnReplayPropEntitySerialiser.h:1026)>   -- NON-GATING:
    //     the console falls through and dereferences anyway, so this reconstruction does too.
    //   ok:
    //     addi r27, r31, 8                 ; &maPropsAddedToScene (the FIRST bit run)
    //     if (liAddedToScene != 0)   -- the console tests only the low byte (clrlwi r11,r30,24)
    //         <assert index < 600: "Index: " << i << ", Number of bits: " << 600,
    //          CgsBitArray.h:222 == the inlined BitArray::SetBit guard>
    //         ldx/or/stdx  -> SetBit
    //     else
    //         <assert index < 600: "luIndex < NUMBITS", CgsBitArray.h:241 == UnSetBit's guard>
    //         ldx/andc/stdx -> UnSetBit
    // Both asserts belong to the inlined container, which is why their file is CgsBitArray.h;
    // the bit math itself is BitArray<600>'s, so it is called, not transcribed.
    void PropSerialiserFrame::SetPropAddedToScene(s32 liZoneId, u32 luPropIndex, s32 liAddedToScene)
    {
        PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        CGS_ASSERT_AT(lpZone != 0, "lpZone != NULL", CGS_ARTIST_FILE, 1026);

        // ARTIST takes the bit array's address once, before the branch (0x822BBC70 addi r27,r31,8),
        // and both arms work through it.
        CgsContainers::BitArray<KU_PROPS_PER_ZONE>& lrPropsAddedToScene = lpZone->maPropsAddedToScene;
        if (static_cast<u8>(liAddedToScene) != 0)
        {
            lrPropsAddedToScene.SetBit(luPropIndex);
        }
        else
        {
            lrPropsAddedToScene.UnSetBit(luPropIndex);
        }
    }
}

// ============================================================================
// FOLDED FROM BrnReplayPropSerialiserFrame_wQ2_owner.cpp (wave Q2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame_wQ2_owner.cpp
//
// Wave Q round 2 -- the six PropSerialiserFrame record/playback accessors that the frame
// interior decode unblocked. Partfile of the BrnReplayPropSerialiserFrame TU (the sibling
// BrnReplayPropSerialiserFrame.cpp owns the loaded-zone half).
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (per-address JSON `assembly`, read instruction
// by instruction -- never the pseudocode, which renders every VMX op as inline __asm):
//   BrnReplays::PropSerialiserFrame::WriteProp          @ 0x822BB528  (124 insns)
//   BrnReplays::PropSerialiserFrame::WritePart          @ 0x822BB718  (129 insns)
//   BrnReplays::PropSerialiserFrame::GetPropTransform   @ 0x822BB920  ( 62 insns)
//   BrnReplays::PropSerialiserFrame::GetPartTransform   @ 0x822BBA18  ( 62 insns)
//   BrnReplays::PropSerialiserFrame::IsCellActive       @ 0x822BBDA0  ( 26 insns)
//   BrnReplays::PropSerialiserFrame::IsPropAddedToScene @ 0x822CD818  ( 66 insns)
// (Instruction counts MEASURED: IDA function extent / 4 for each of the six.)
//
// NO CONSOLE OFFSET IS TRANSCRIBED BELOW. Every frame array is reached by member name; the
// header's _AssertLayout pins the nineteen offsets the console's absolute forms use.
//
// =================================================================================================
// THE FOUR TRANSFORM BODIES ARE ONE ALGORITHM AND ITS INVERSE
// =================================================================================================
// The frame stores a transform SPLIT: the position row verbatim in one array, and the rotation as
// a unit quaternion in another. So Write{Prop,Part} runs matrix->quaternion and Get{Prop,Part}
// Transform runs quaternion->matrix. The console inlines each direction identically into its two
// callers.
//
// BOTH DIRECTIONS ALREADY HAVE A REAL HOME IN THE TREE. [2026-08-18 round-3 correction: an
// earlier revision of this banner claimed "no symbol names either helper at these two sites, so
// they stay TU-local rather than inventing an rwmath entry point". That was FALSE in both
// directions and it is the reason the sign/lane table below was presented as derived when a
// third, decisive pin -- the original rwmath source -- was sitting in the tree. It is corrected
// here, and the matrix->quaternion re-implementation it justified has been deleted.]
//   * matrix -> quaternion  ==  rw::math::vpu::QuaternionFromMatrix33
//     (b5-decomp/src/vendor/renderware/physics/JointFrames.hpp:64, a header inline). That body is
//     recovered from the LegacySrc rwmath 1.02.00 headers
//     (rw/math/vpu/detail/quaternion_operation_inline.h:282-382 for the VMX form,
//     fpu/quaternion_operation.h:802-853 for the scalar branch twin) and its own banner already
//     names the very constants this site uses -- the three gQuatFromMat_{x,y,z}Signs vxor masks
//     unk_8327F120/F100/F0F0 and the unk_82CDA360..430 lane controls. THAT SOURCE IS THE
//     STRONGEST PIN for the sign/lane table, stronger than either of the two derivations the old
//     banner offered. It is CALLED here (see the adapter below); nothing is re-derived.
//     The console's compare operand is lane 0 of unk_8201444C, dumped == 0x00000000 == 0.0f,
//     which is exactly QuaternionFromMatrix33's DEFAULTED epsilon -- so it is passed explicitly
//     as 0.0f rather than relying on the default. Existing users of the same entry point:
//     rw::physics::RigidBody::SetTransform (RigidBody.cpp:259) and the three JointFrames setters.
//   * quaternion -> matrix  ==  rw::physics::Quaternion::UnitQuaternionToMatrix
//     (b5-decomp/vendor/renderware/include/rw/physics/quaternion.h:36). ⚠️ NOT CALLED HERE, and
//     the reason is behavioural, not "no symbol exists": that entry point takes
//     `Quaternion*` (non-const) and NORMALISES IT IN PLACE, writing all four components back
//     through the caller's storage. Get{Prop,Part}Transform has no vrsqrtefp at all and never
//     writes back into the frame (see the next block), so calling it would invent a store into
//     the replay record. The nine terms are still taken verbatim from that committed body; the
//     file-local ExpandUnitQuaternionRows below is the same expansion MINUS the normalise.
//
// ---- quaternion -> rotation rows (Get{Prop,Part}Transform @0x822BB944..0x822BB9F8) --------------
// MEASURED, and it is the SAME CODE as the committed vendor body
// b5-decomp/vendor/renderware/src/rw/physics/Quaternion.cpp (UnitQuaternionToMatrix). I compared
// the two listings register by register against DynamicUpdate's inlined copy at
// 0x82BC2C94..0x82BC2D14:
//     * same scale constant  `lvx128 <c>, rw::math::vpu::detail::gSqrt2s` then `vmulfp128 s, c, q`
//     * same diagonal term   `vnmsubfp d, s, half, s`  ==  d = 0.5 - s*s
//       (IDA prints the A-form operands in RAW FIELD ORDER vD,vA,vB,vC and the semantic is
//        vD = -(vA*vC - vB); pinned independently by the two-step Newton-Raphson in WriteProp,
//        which only reduces to the standard refinement under that reading. Do NOT "fix" it to
//        the ISA's vD,vA,vC,vB assembly spelling -- that would corrupt correct math.)
//     * same off-diagonal pair  `vpermwi128 .yzxx (0x60)` / `.zxyx (0x84)` + `vspltw s.w`
//     * same three permute constants unk_82CDA3D0 / unk_82CDA450 / unk_82CDA410 and the same
//       `vrlimi128 mask=2` rotates 0 / 3 / 2 that route them into the three rows.
// The ONE difference: DynamicUpdate normalises first (vmsum4fp128 + vrsqrtefp + 2 NR + a
// write-back of the normalised quaternion); Get{Prop,Part}Transform has NO vrsqrtefp at all, so
// it assumes the stored quaternion is unit and never writes back into the frame. Reproduced
// exactly -- adding a normalise here would be inventing a store into the replay record.
// The nine terms are therefore taken verbatim from the committed vendor body.
//
// ---- rotation rows -> quaternion (Write{Prop,Part} @0x822BB54C..0x822BB6F8) ---------------------
// THIS SITE NO LONGER CARRIES AN IMPLEMENTATION. It calls rw::math::vpu::QuaternionFromMatrix33
// (JointFrames.hpp:64), whose body is the ORIGINAL rwmath source for exactly this routine -- see
// the block above. What is recorded here is only the IDENTIFICATION: why that committed helper is
// the function the console inlined at 0x822BB54C, read out of the asm instruction by instruction.
//   * the console computes ALL FOUR cases of the classic largest-component extraction in parallel
//     lanes and picks with `vsel`; the committed helper is the SDK's own scalar branch twin of
//     that network (its banner cites fpu/quaternion_operation.h:802-853), so the de-optimisation
//     is the SDK's, not a project invention.
//   * the four trace variants ride the four lanes of one vector: `vxor` against three sign-mask
//     constants (unk_8327F120 on m00, unk_8327F100 on m11, unk_8327F0F0 on m22) then
//     `vaddfp ... + 1.0`. Those three masks live in a RUNTIME-INITIALISED data segment, so the
//     image bytes read all-zero and they cannot be dumped -- they are the rwmath source's
//     gQuatFromMat_{x,y,z}Signs, named as such by JointFrames.hpp's banner. THE SOURCE IS THE PIN.
//   * `vrsqrtefp` + two Newton-Raphson steps, then `vmulfp128 t*rsqrt` = sqrt(t) and
//     `vmulfp128 0.5*rsqrt` = 0.5/sqrt(t), per lane -- the helper's `s` / `s2`, de-optimised to
//     std::sqrt there per the standing precedent.
//   * the two operand vectors, decoded from the permute constants dumped out of the image
//     (unk_82CDA3D0 / 3F0 / 370 / 3A0 plus the `vsldoi ...,8` pair):
//         v9  = ( m12, m20, m01, 0.5 )      v10 = ( m21, m02, m10, 0.0 )
//         diff = v9 - v10 = ( m12-m21, m20-m02, m01-m10, 0.5 )
//         sum  = v9 + v10 = ( m12+m21, m20+m02, m01+m10, 0.5 )
//     which is term-for-term the helper's four branches (Q0 uses diff0/1/2 with w = 0.5s;
//     Q1 uses 0.5s / sum2 / sum1 / diff0; Q2 sum2 / 0.5s / sum0 / diff1; Q3 sum1 / sum0 / 0.5s /
//     diff2). The lane->component routing came from the four remaining permute constants
//     (unk_82CDA390 / 3E0 / 3B0 / 380 selecting from diff|sum, and unk_82CDA360 / 420 / 430 / 390
//     selecting sqrt(t)|0.5/sqrt(t)), and lane 0/1/2/3 is the trace/m00/m11/m22 branch.
//   * the selection cascade and its priority, from the `vcmpgtfp`/`vand`/`vsel` chain:
//         vsel(m22case, m11case, m11 > m22) -> vsel(that, m00case, m00 > m11 && m00 > m22)
//                                           -> vsel(that, tracecase, trace > 0)
//     so trace wins, then m00, then m11, else m22 -- exactly the helper's if / if / if / else.
//     `vcmpgtfp` is a strict, unordered-false ">" so the helper's C++ `>` is exact (gotcha 4).
//     The trace test is against 0.0f: it splats lane 0 of (+-m00 +- m11 + m22), and the compare
//     operand is lane 0 of unk_8201444C, dumped == 0x00000000 == 0.0f == the epsilon passed below.
// The console evaluates sqrt() on all four lanes including the negative ones (NaN, discarded by
// the vsel); the helper's branch form simply does not compute them. Same selected value.
// =================================================================================================


namespace BrnReplays
{
    // ---- WriteProp @0x822BB528 -----------------------------------------------------------------
    // asm, register-exact: r3 = this (r30), r4 = the transform (r31), r5 = the type id (r29).
    //     addi r3, r30, 0x610 ; addi r4, r31, 0x30 ; bl <PushBack>   ; maPropPositions += Pos()
    //     <the 41-instruction matrix->quaternion block, result staged in var_30>
    //     addi r3, r30, 0x1600 ; addi r4, sp+var_30 ; bl <PushBack>  ; maPropOrientations += quat
    //     sth r29, var_40 ; addi r3, r30, 0x25F0 ; addi r4, sp+var_40 ; bl <PushBack> ; maTypes
    // The three PushBacks carry the console's own capacity tripwire ("muLength < MaxLength",
    // BrnReplayArray.h:98) -- non-gating there and non-gating here.
    void PropSerialiserFrame::WriteProp(const Matrix44Affine& lrTransform, u16 lu16TypeId)
    {
        maPropPositions.PushBack(lrTransform.Pos());

        // The matrix->quaternion block the console inlined at 0x822BB54C IS
        // rw::math::vpu::QuaternionFromMatrix33; epsilon 0.0f == lane 0 of unk_8201444C.
        rw::math::vpu::Matrix33 lBasis;
        lBasis.xAxis = lrTransform.xAxis;
        lBasis.yAxis = lrTransform.yAxis;
        lBasis.zAxis = lrTransform.zAxis;
        maPropOrientations.PushBack(rw::math::vpu::QuaternionFromMatrix33(lBasis, 0.0f));

        maTypes.PushBack(lu16TypeId);
    }

    // ---- WritePart @0x822BB718 -----------------------------------------------------------------
    // Same shape with the part arrays and one extra id: r3 this (r31), r4 transform (r30),
    // r5 type id (r29), r6 part id (r28). Bases 0x27F0 / 0x3000 / 0x3810 / 0x3912, and the last
    // two PushBacks are literally the same instantiation (sub_822AAB98), which is how the two
    // u16 part arrays are known to share T and N.
    void PropSerialiserFrame::WritePart(const Matrix44Affine& lrTransform,
                                        u16                   lu16TypeId,
                                        u16                   lu16PartId)
    {
        maPartPositions.PushBack(lrTransform.Pos());

        // Same helper, same epsilon -- WritePart inlines the identical block WriteProp does.
        rw::math::vpu::Matrix33 lBasis;
        lBasis.xAxis = lrTransform.xAxis;
        lBasis.yAxis = lrTransform.yAxis;
        lBasis.zAxis = lrTransform.zAxis;
        maPartOrientations.PushBack(rw::math::vpu::QuaternionFromMatrix33(lBasis, 0.0f));

        maPartTypes.PushBack(lu16TypeId);
        maPartIds.PushBack(lu16PartId);
    }

    // ARTIST 822BB920: the affine builder stores all three basis rows, then
    // the checked position accessor supplies the fourth row.
    Matrix44Affine PropSerialiserFrame::GetPropTransform(u8 lu8Index) const
    {
        Matrix44Affine lTransform;
        lTransform = Matrix44AffineFromQuaternion(maPropOrientations[lu8Index]);
        lTransform.Pos() = maPropPositions[lu8Index];
        return lTransform;
    }

    // ARTIST 822BBA18: same expansion with the part arrays.
    Matrix44Affine PropSerialiserFrame::GetPartTransform(u8 lu8Index) const
    {
        Matrix44Affine lTransform;
        lTransform = Matrix44AffineFromQuaternion(maPartOrientations[lu8Index]);
        lTransform.Pos() = maPartPositions[lu8Index];
        return lTransform;
    }

    // ---- IsCellActive @0x822BBDA0 --------------------------------------------------------------
    // asm: r3 = this (r28), r4 = the packed cell word (r29).
    //     lbz r11, 0x600(r28) ; beq -> return 0        ; empty array
    //   loop:
    //     clrlwi r4, index, 24 ; bl <operator[]>       ; maRecordedCells[index]
    //     lwz r11, 0(r3) ; cmplw r11, r29 ; beq -> return 1
    //     lbz r11, 0x600(r28) ; addi index,1 ; cmpw ; blt loop
    //     -> return 0
    // The count is re-read every iteration on the console; it cannot change inside the loop, so
    // it is hoisted into the loop condition here (same treatment as the sibling GetZone).
    bool PropSerialiserFrame::IsCellActive(u32 luPackedCellId)
    {
        for (s32 liIndex = 0; liIndex < maRecordedCells.muLength; ++liIndex)
        {
            if (maRecordedCells[liIndex] == luPackedCellId)
            {
                return true;
            }
        }

        return false;
    }

    // ---- IsPropAddedToScene @0x822CD818 --------------------------------------------------------
    // The sibling of WasPropPreviouslyHit @0x822CD920 (see BrnReplayPropSerialiserFrame.cpp),
    // identical instruction for instruction except the bit-run offset:
    //     bl GetZone ; cmplwi r27, 0 ; beq -> return 0
    //     cmplwi r28, 0x258 ; blt ok                   ; assert index < 600, streamed as
    //                                                  ;   "invalid index : " << i << " < " << 600
    //                                                  ;   (CgsBitArray.h:203, the inlined
    //                                                  ;    BitArray::IsBitSet guard)
    //   ok:
    //     srwi r11, r28, 6 ; addi r11, r11, 1 ; slwi r11, r11, 3 ; ldx ; sld ; and
    // `addi r11, r11, 1` == +8 bytes == maPropsAddedToScene, where WasPropPreviouslyHit has
    // `addi r11, r11, 0xB` == +0x58 == maPropsPreviouslyHit. Nothing else differs.
    // No console offset is transcribed: the field/bit split lives inside BitArray<600>::IsBitSet
    // and the record is indexed by member name.
    bool PropSerialiserFrame::IsPropAddedToScene(s32 liZoneId, u32 luPropIndex)
    {
        const PropLoadedZoneRecord* lpZone = GetZone(liZoneId);
        if (lpZone == 0)
        {
            return false;
        }


        return lpZone->maPropsAddedToScene.IsBitSet(luPropIndex);
    }
}

// ============================================================================
// FOLDED FROM BrnReplayPropSerialiserFrame_wQ2_keyframe.cpp (wave Q2) on 2026-09-15 by tools/work/fold_partfiles.py.
// The partfile's own header follows verbatim (its address annotations are the
// evidence trail); its bodies come after it.
// ============================================================================
// GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame_wQ2_keyframe.cpp
//
// Partfile of the BrnReplayPropSerialiserFrame TU: PropSerialiserFrame::KeyFrameRead, the
// key-frame (non-delta) playback path. Its three siblings -- Read, Write and KeyFrameWrite --
// live in BrnReplayPropSerialiserFrame_serialise.cpp.
//
// =================================================================================================
// WHAT IT DOES
// =================================================================================================
// Unlike the four u16/u32 sub-arrays -- which are read through BrnReplayArray<T,N>::Read -- the
// position+orientation pairs are NOT stored on the wire as two arrays. They ride ONE 12-byte
// QuantisedQuatPos record per element, which this function unpacks and splits back into the two
// arrays:
//
//   Read(count)   [Read(u8&)]
//   maPropPositions.muLength    = count    ; BOTH lengths come from the ONE count byte, and both
//   maPropOrientations.muLength = count    ; are set BEFORE the loop -- which is what makes the
//                                          ; indexed writes below pass operator[]'s bounds check
//   for i in [0, count):
//       Read(packed, 12)
//       UnPack(working, packed)
//       maPropPositions[i]    = { working[4], working[5], working[6], 0.0f }
//       maPropOrientations[i] = { working[0], working[1], working[2], working[3] }
//   <the same block again for the PART arrays>
//   maLoadedZones.Read()  maTypes.Read()  maPartTypes.Read()  maPartIds.Read()
//   maRecordedCells.Read()
//   assert(maPropPositions.GetLength() == maTypes.GetLength())
//   assert(maPropPositions.GetLength() == maPropOrientations.GetLength())
//
// The working buffer's float layout (quaternion in floats 0..3, position in floats 4..6) is read
// straight off the load pairs, and the w lane of the position is an explicit zero store. This is
// the same 8-float working set the committed BrnReplayQuantisedQuatPos.h banner describes for the
// traffic serialiser's ReadAsQuatPos, and the exact set the sibling KeyFrameWrite fills.
//
// THE TWO ASSERTS ARE THE SOURCE OF THREE MEMBER NAMES. Their streamed message fragments are, in
// the image, "maPropPositions.GetLength(): ", " maTypes.GetLength(): " and
// " maPropOrientations.GetLength(): " -- that is what pinned those three names in the header.
// Each streamed message collapses to one CGS_ASSERT carrying BOTH of that site's literals (only
// the streamed VALUE between them is dropped) -- the leading literal alone is shared by the two
// sites and would make them indistinguishable in the host log. Both asserts are NON-GATING on the
// console (it falls through and returns), and so here.
//
// NOTE (faithful, not a bug): the assert compares maPropPositions against maTypes even though
// maTypes was filled by its own Read a few lines earlier -- the console really does cross-check
// the two independently-streamed lengths.
//
// NO CONSOLE OFFSET IS TRANSCRIBED: every array is reached by member name.
// =================================================================================================


namespace BrnReplays
{
    namespace
    {
        // One packed orientation+position record on the wire (12 bytes at both Read sites).
        const s32 KI_QUANTISED_QUATPOS_BYTES = 12;
        // The unpacked working set UnPack fills: 8 floats, quaternion in 0..3, position in 4..6.
        const s32 KI_QUATPOS_WORKING_FLOATS = 8;

    }

    void PropSerialiserFrame::KeyFrameRead(BaseSerialiser* lpSerialiser)
    {
        u8 lu8Length;
        u8 lau8Packed[KI_QUANTISED_QUATPOS_BYTES];
        f32 lafWorking[KI_QUATPOS_WORKING_FLOATS];

        // ARTIST 826586CC..82658874 reads one byte count for each position/orientation pair.
        lpSerialiser->Read(lu8Length);
        maPropPositions.muLength = lu8Length;
        maPropOrientations.muLength = lu8Length;
        for (s32 liIndex = 0; liIndex < lu8Length; ++liIndex)
        {
            lpSerialiser->Read(lau8Packed, KI_QUANTISED_QUATPOS_BYTES);
            const f32* lpfQuatPos = QuantisedQuatPos::UnPack(lafWorking, lau8Packed);

            const Vector3 lPosition(lpfQuatPos[4], lpfQuatPos[5], lpfQuatPos[6]);
            const f32 lfQx = lpfQuatPos[0];
            const f32 lfQy = lpfQuatPos[1];
            const f32 lfQz = lpfQuatPos[2];
            const f32 lfQw = lpfQuatPos[3];
            maPropPositions[static_cast<u8>(liIndex)] = lPosition;
            const rw::math::vpu::Quaternion lqOrientation(lfQx, lfQy, lfQz, lfQw);
            maPropOrientations[static_cast<u8>(liIndex)] = lqOrientation.mV;
        }

        lpSerialiser->Read(lu8Length);
        maPartPositions.muLength = lu8Length;
        maPartOrientations.muLength = lu8Length;
        for (s32 liIndex = 0; liIndex < lu8Length; ++liIndex)
        {
            lpSerialiser->Read(lau8Packed, KI_QUANTISED_QUATPOS_BYTES);
            const f32* lpfQuatPos = QuantisedQuatPos::UnPack(lafWorking, lau8Packed);

            const Vector3 lPosition(lpfQuatPos[4], lpfQuatPos[5], lpfQuatPos[6]);
            const f32 lfQx = lpfQuatPos[0];
            const f32 lfQy = lpfQuatPos[1];
            const f32 lfQz = lpfQuatPos[2];
            const f32 lfQw = lpfQuatPos[3];
            maPartPositions[static_cast<u8>(liIndex)] = lPosition;
            const rw::math::vpu::Quaternion lqOrientation(lfQx, lfQy, lfQz, lfQw);
            maPartOrientations[static_cast<u8>(liIndex)] = lqOrientation.mV;
        }

        maLoadedZones.Read(lpSerialiser);
        maTypes.Read(lpSerialiser);
        maPartTypes.Read(lpSerialiser);
        maPartIds.Read(lpSerialiser);
        maRecordedCells.Read(lpSerialiser);

        // ARTIST 826588FC and 82658A24 stream both lengths on mismatch.
        if (maPropPositions.muLength != maTypes.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOtherLength = maTypes.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength
                << " maTypes.GetLength(): " << luOtherLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 420));
            CgsDev::Assert::EndAssert();
        }
        if (maPropPositions.muLength != maPropOrientations.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOtherLength = maPropOrientations.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength
                << " maPropOrientations.GetLength(): " << luOtherLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 421));
            CgsDev::Assert::EndAssert();
        }
    }
}

// FOLDED FROM BrnReplayPropSerialiserFrame_serialise.cpp
// GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame_serialise.cpp
//
// Partfile of the BrnReplayPropSerialiserFrame TU: the three of the frame's four stream entry
// points that are NOT the key-frame reader (that one keeps its own partfile, the sibling
// BrnReplayPropSerialiserFrame_wQ2_keyframe.cpp).
//
//   PropSerialiserFrame::Read           the delta playback path
//   PropSerialiserFrame::Write          the delta record path
//   PropSerialiserFrame::KeyFrameWrite  the full (non-delta) record path
//
// All three are thin: the frame is nine BrnReplayArray members and nothing else, so Read and
// Write are nine per-array calls plus the pair of cross-check asserts, and KeyFrameWrite is the
// mirror image of KeyFrameRead -- the position+orientation pairs ride ONE 12-byte quantised
// record per element instead of two arrays, and only the remaining five arrays go through the
// array serialiser.
//
// NO CONSOLE OFFSET IS TRANSCRIBED HERE: every array is reached by member name. The frame
// header's _AssertLayout pins the offsets the console's absolute forms use.
//
// ================================================================================================
// THE TWO CROSS-CHECK ASSERTS
// ================================================================================================
// All four entry points carry the same pair, built at two adjacent lines of the prop entity
// serialiser: maPropPositions.GetLength() against maTypes.GetLength(), then against
// maPropOrientations.GetLength(). On mismatch the diagnostic prints both lengths.
//
// Read runs them AFTER its nine reads (it is checking what it just played back); Write and
// KeyFrameWrite run them BEFORE recording anything (they are checking what the frame holds).
// That ordering difference is in the image and is reproduced. Both asserts are non-gating --
// the console falls through and carries on -- and so are these.
//
// ================================================================================================
// WHAT lpStaticLayout IS
// ================================================================================================
// The static-layout buffer holds two frames: the "previous" frame at its base and the live frame
// after it. The prop entity serialiser calls these methods on the LIVE frame and passes the
// buffer base, so the argument the header declares as lpStaticLayout is, at every call site, the
// PREVIOUS frame -- which is exactly what the per-array delta writer wants for its
// (previous data, previous length) pair.

#include "types.hpp"
#include "BrnCommonTypes.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameSource/Replays/BrnReplayBaseSerialiser.h"
#include "GameSource/Replays/BrnReplayQuantisedQuatPos.h"
#include "GameSource/Replays/Serialisers/BrnReplayPropSerialiserFrame.h"

namespace BrnReplays
{
    void PropSerialiserFrame::Read(BaseSerialiser* lpSerialiser)
    {
        maLoadedZones.Read(lpSerialiser);
        maPropPositions.Read(lpSerialiser);
        maPropOrientations.Read(lpSerialiser);
        maTypes.Read(lpSerialiser);
        maPartPositions.Read(lpSerialiser);
        maPartOrientations.Read(lpSerialiser);
        maPartTypes.Read(lpSerialiser);
        maPartIds.Read(lpSerialiser);
        maRecordedCells.Read(lpSerialiser);

        // ARTIST 826531DC and 82653290.
        if (maPropPositions.muLength != maTypes.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            // Both lengths are sampled under the assert lock before the first append.
            const u8 luTypeLength = maTypes.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength << " maTypes.GetLength(): " << luTypeLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 253));
            CgsDev::Assert::EndAssert();
        }
        if (maPropPositions.muLength != maPropOrientations.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOrientationLength = maPropOrientations.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength << " maPropOrientations.GetLength(): " << luOrientationLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 254));
            CgsDev::Assert::EndAssert();
        }
    }

    void PropSerialiserFrame::Write(BaseSerialiser* lpSerialiser,
                                    PropSerialiserFrame* lpStaticLayout)
    {
        // ARTIST 8265803C and 826580F0.
        if (maPropPositions.muLength != maTypes.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luTypeLength = maTypes.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength << " maTypes.GetLength(): " << luTypeLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 185));
            CgsDev::Assert::EndAssert();
        }
        if (maPropPositions.muLength != maPropOrientations.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOrientationLength = maPropOrientations.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength << " maPropOrientations.GetLength(): " << luOrientationLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 186));
            CgsDev::Assert::EndAssert();
        }

        maLoadedZones.Write(lpSerialiser,
                            lpStaticLayout->maLoadedZones.maElements,
                            lpStaticLayout->maLoadedZones.muLength);
        maPropPositions.Write(lpSerialiser,
                              lpStaticLayout->maPropPositions.maElements,
                              lpStaticLayout->maPropPositions.muLength);
        maPropOrientations.Write(lpSerialiser,
                                 lpStaticLayout->maPropOrientations.maElements,
                                 lpStaticLayout->maPropOrientations.muLength);
        maTypes.Write(lpSerialiser,
                      lpStaticLayout->maTypes.maElements,
                      lpStaticLayout->maTypes.muLength);
        maPartPositions.Write(lpSerialiser,
                              lpStaticLayout->maPartPositions.maElements,
                              lpStaticLayout->maPartPositions.muLength);
        maPartOrientations.Write(lpSerialiser,
                                 lpStaticLayout->maPartOrientations.maElements,
                                 lpStaticLayout->maPartOrientations.muLength);
        maPartTypes.Write(lpSerialiser,
                          lpStaticLayout->maPartTypes.maElements,
                          lpStaticLayout->maPartTypes.muLength);
        maPartIds.Write(lpSerialiser,
                        lpStaticLayout->maPartIds.maElements,
                        lpStaticLayout->maPartIds.muLength);
        maRecordedCells.Write(lpSerialiser,
                              lpStaticLayout->maRecordedCells.maElements,
                              lpStaticLayout->maRecordedCells.muLength);
    }

    void PropSerialiserFrame::KeyFrameWrite(BaseSerialiser* lpSerialiser,
                                            PropSerialiserFrame* lpStaticLayout)
    {
        // ARTIST 826582B4 and 82658368.
        if (maPropPositions.muLength != maTypes.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOtherLength = maTypes.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength
                << " maTypes.GetLength(): " << luOtherLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 266));
            CgsDev::Assert::EndAssert();
        }
        if (maPropPositions.muLength != maPropOrientations.muLength)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            const u8 luOtherLength = maPropOrientations.muLength;
            const u8 luPositionLength = maPropPositions.muLength;
            lStrStream << "maPropPositions.GetLength(): " << luPositionLength
                << " maPropOrientations.GetLength(): " << luOtherLength << "\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_PROPS_CPP, 267));
            CgsDev::Assert::EndAssert();
        }

        u8 lu8Length;
        u8 lau8Packed[KI_QUANTISED_QUATPOS_BYTES];
        f32 lafWorking[KI_QUATPOS_WORKING_FLOATS];
        // ARTIST 82658440..82658638 clamps the Y coordinate with vmaxfp before packing, against 0x82FFA6A0: this unity's
        // KVF_PROP_FLOOR, filled with -1000.0f at start-up (table slot 0x82CD1A34).
        lu8Length = maPropPositions.muLength;
        lpSerialiser->Write(lu8Length);
        for (s32 liIndex = 0; liIndex < lu8Length; ++liIndex)
        {
            const u8 lu8Index = static_cast<u8>(liIndex);
            const VecFloat lfY = Max(VecFloat(maPropPositions[lu8Index].Y()), BrnPhysics::Props::KVF_PROP_FLOOR);
            const f32 lfZ = maPropPositions[lu8Index].Z();
            const f32 lfX = maPropPositions[lu8Index].X();
            const f32 lfQw = maPropOrientations[lu8Index].W();
            const f32 lfQz = maPropOrientations[lu8Index].Z();
            const f32 lfQy = maPropOrientations[lu8Index].Y();
            const f32 lfQx = maPropOrientations[lu8Index].X();
            lafWorking[0] = lfQx;
            lafWorking[1] = lfQy;
            lafWorking[2] = lfQz;
            lafWorking[3] = lfQw;
            lafWorking[4] = lfX;
            lafWorking[5] = lfY.GetFloat();
            lafWorking[6] = lfZ;
            QuantisedQuatPos::Pack(lau8Packed, lafWorking);
            lpSerialiser->Write(lau8Packed, KI_QUANTISED_QUATPOS_BYTES);
        }

        lu8Length = maPartPositions.muLength;
        lpSerialiser->Write(lu8Length);
        for (s32 liIndex = 0; liIndex < lu8Length; ++liIndex)
        {
            const u8 lu8Index = static_cast<u8>(liIndex);
            const VecFloat lfY = Max(VecFloat(maPartPositions[lu8Index].Y()), BrnPhysics::Props::KVF_PROP_FLOOR);
            const f32 lfZ = maPartPositions[lu8Index].Z();
            const f32 lfX = maPartPositions[lu8Index].X();
            const f32 lfQw = maPartOrientations[lu8Index].W();
            const f32 lfQz = maPartOrientations[lu8Index].Z();
            const f32 lfQy = maPartOrientations[lu8Index].Y();
            const f32 lfQx = maPartOrientations[lu8Index].X();
            lafWorking[0] = lfQx;
            lafWorking[1] = lfQy;
            lafWorking[2] = lfQz;
            lafWorking[3] = lfQw;
            lafWorking[4] = lfX;
            lafWorking[5] = lfY.GetFloat();
            lafWorking[6] = lfZ;
            QuantisedQuatPos::Pack(lau8Packed, lafWorking);
            lpSerialiser->Write(lau8Packed, KI_QUANTISED_QUATPOS_BYTES);
        }

        // The four position/orientation arrays went out quantised above; the remaining five
        // still go through the array serialiser, which takes its own key-frame branch.
        maLoadedZones.Write(lpSerialiser,
                            lpStaticLayout->maLoadedZones.maElements,
                            lpStaticLayout->maLoadedZones.muLength);
        maTypes.Write(lpSerialiser,
                      lpStaticLayout->maTypes.maElements,
                      lpStaticLayout->maTypes.muLength);
        maPartTypes.Write(lpSerialiser,
                          lpStaticLayout->maPartTypes.maElements,
                          lpStaticLayout->maPartTypes.muLength);
        maPartIds.Write(lpSerialiser,
                        lpStaticLayout->maPartIds.maElements,
                        lpStaticLayout->maPartIds.muLength);
        maRecordedCells.Write(lpSerialiser,
                              lpStaticLayout->maRecordedCells.maElements,
                              lpStaticLayout->maRecordedCells.muLength);
    }
}

#undef CGS_ARTIST_FILE
#undef CGS_ARTIST_PROPS_CPP
