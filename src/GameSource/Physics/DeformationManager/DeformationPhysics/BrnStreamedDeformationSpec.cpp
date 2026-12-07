#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "SharedClasses/Physics/Deformation/BrnBodyPartBBoxSpec.h"   // BodyPartBBoxSpec::HackCheckHandedness (FixUp)
#include "SharedClasses/Physics/Deformation/BrnIKBodyPartSpec.h"     // IKBodyPartSpec::FixUp / FixDown (defined here)
#include "SharedClasses/Physics/Deformation/BrnDeformationJointSpec.h"   // the joint slot's element type
#include "rw/core/base/rwptr/ptrnative.h"                            // rw::RwPtrAddBasePtr / RwPtrSubtractBasePtr
#include "rw/math/vpu/vector3_operation.h"                            // GetVector3_Zero / Min / Max (GetBoundingBox)
#define CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.cpp"
#define CGS_ARTIST_FILE_BRNSTREAMEDDEFORMATIONSPEC_H "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h"
// BrnPhysics::Deformation::StreamedDeformationSpec.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX. This file owns the two checked
// element accessors (GetGlassPaneSpec / GetWheelSpec) plus the four streamed-spec maintenance
// routines:
//
//   FixDown  @ 0x82631118  -- rebase embedded pointers to base-relative offsets (serialise out)
//   FixUp    @ 0x82630E18  -- rebase embedded pointers back to absolute (serialise in) + handedness
//   GetBoundingBox @ 0x825BA9E8 -- AABB over the deformation-sensor spheres
//   TransformToNewCOMSpace @ 0x825E3148 -- re-express all geometry in a new centre-of-mass frame
//
// X360 LAYOUT NOTE (offset authority): the spec's X360 image uses 32-bit pointers, so the asm
// indexes members by raw byte offset. The byte offsets the asm uses map onto this struct's members
// as follows (all proven by the per-function asm; the sensor base @ +272, the sensor count @ +1618,
// mCurrentCOMOffset @ +1632 and mMeshOffset @ +1648 are all internally consistent across the three
// VMX functions):
//
//   +4   maTagPointData        +8   miNumberOfTagPoints     (TagPointSpec stride 80)
//   +12  maDrivenPointData     +16  miNumberOfDrivenPoints  (IKDrivenPointSpec stride 32)
//   +20  maIKPartData          +24  miNumberOfIKParts       (IKBodyPartSpec stride 480)
//   +28  maGlassPaneData       +32  miNumGlassPanes
//   +36  mGenericTags(count@+36, ptr@+40)   +44 mCameraTags(count,ptr)   +52 mLightTags(count,ptr)
//   +272 maDeformationSensorSpecs[20] (SensorSpec stride 64; mInitialOffset @ +0, mfRadius @ +40)
//   +1618 mu8NumDeformationSensors   +1632 mCurrentCOMOffset   +1648 mMeshOffset
//
//   Within one IKBodyPartSpec (stride 480): +64 BodyPartBBoxSpec (HackCheckHandedness target),
//   +448 the embedded joint-spec array pointer (rebased by FixUp/FixDown), +452 the joint count.
//   Each DeformationJointSpec is 64 bytes with its translatable vector at element +0.
//   Within one LocatorPointSpec (stride 80): +68 miIkPartIndex.
//
// Because several sibling spec types (IKBodyPartSpec, DeformationJointSpec) are not yet homed, the
// fix-up / COM-shift code touches their asm-authoritative byte offsets through raw pointer
// arithmetic -- this is the canonical serialisation-fix-up idiom and is store-for-store faithful to
// the X360 control flow (same branches, same null-preserve tests, same strides, same call order).
//
// The asserts are non-gating tripwires: execution continues past a failed assert exactly as the asm
// does (BeginAssert/FireAssert/EndAssert with no early-out).
static const char KAC_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE[] =
    "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.h";

namespace BrnPhysics
{
namespace Deformation
{
    // ---- byte-offset constants the X360 serialiser/COM code indexes with -------------------------
    namespace
    {
        // IKBodyPartSpec internal offsets / stride (asm-authoritative; type not yet homed).
        static const u32 KU_IK_PART_STRIDE          = 480;   // sizeof(IKBodyPartSpec)
        static const u32 KU_IK_PART_BBOX_OFFSET     = 64;    // &IKBodyPartSpec::mBBoxSpec
        // ⭐⭐ 4-BYTE SERIALISED SLOT (corrected 2026-08-14, deformation-mount wave): the shipped
        // record keeps the console layout -- a u32 slot at +448 with miNumJoints at +452. The
        // three sites below used to read/write it as `char**` (8 bytes): the reads pulled
        // {slot, count} as one pointer (boot-measured AV on 0x00000003_052160D0 -- high dword ==
        // the count), and FixUp's 8-byte write-back survived only because the sum never carried
        // into the high dword. All slot accesses are now u32 (the Ptr32 convention; the low-4GB
        // pool makes the widened deref whole).
        static const u32 KU_IK_PART_JOINTS_PTR      = 448;   // IKBodyPartSpec::mpaJointSpecs (u32 serialised slot)
        static const u32 KU_IK_PART_JOINTS_COUNT    = 452;   // IKBodyPartSpec::miNumberOfJoints
        static const u32 KU_JOINT_STRIDE            = 64;    // sizeof(DeformationJointSpec)

        // Sibling streamed-spec strides (asm-authoritative).
        static const u32 KU_TAG_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC        = 80;    // sizeof(TagPointSpec) (padded)
        static const u32 KU_TAG_POINT_POS_OFFSET    = 32;    // TagPointSpec::mInitialPositionAndDetachThreshold
        static const u32 KU_DRIVEN_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC     = 32;    // sizeof(IKDrivenPointSpec)
        static const u32 KU_LOCATOR_STRIDE          = 80;    // sizeof(LocatorPointSpec)
        static const u32 KU_LOCATOR_IKPART_OFFSET   = 68;    // LocatorPointSpec::miIkPartIndex

        // Deformation-sensor stride / fields (matches SensorSpec; the COM/AABB code uses these).
        static const u32 KU_SENSOR_STRIDE_BRNSTREAMEDDEFORMATIONSPEC           = 64;    // sizeof(SensorSpec)
        static const u32 KU_SENSOR_RADIUS_OFFSET    = 40;    // SensorSpec::mfRadius

        // The epsilon TransformToNewCOMSpace compares |oldCOM - newCOM|^2 against to skip a no-op
        // re-frame. X360 @0x825E3148: 0x825E3164 lvlx v13 <- .rdata stru_8208F620 ; 0x825E3168
        // vspltw v12,v13,0 ; 0x825E3190 vmsum3fp128 |old-new|^2 ; 0x825E3194 vandc (sign mask) ;
        // 0x825E3198 vcmpgtfp (strict >, so NaN skips too) ; 0x825E31AC beqlr. x360rd 0x8208F620 =
        // 0x34000000 = 1.1920929e-07 = FLT_EPSILON; the PS3 twin (DecFIGS 0x6C98D0) loads the same
        // compare constant by name, rw::math::fpu::EPSILON. Crash parity G39-D1 (2026-09-24): this
        // was a FLAGGED PLACEHOLDER 1.0e-6f ("the rodata is not in the exports") -- it is, and the
        // placeholder skipped every COM move of 0.35..1 mm that the console re-frames.
        static const f32 KF_COM_MOVE_EPSILON = 1.1920929e-07f;

        inline void AddVector(Vector3& lAccum, const Vector3& lDelta)
        { lAccum = __vaddfp(lAccum.mV, lDelta.mV); }
        inline void SubVector(Vector3& lAccum, const Vector3& lDelta)
        { lAccum = __vsubfp(lAccum.mV, lDelta.mV); }

    }

    // X360 @ 0x825B32D8 (Hex-Rays emitted the symbol with an empty short-name; identified as
    // GetGlassPaneSpec from BrnStreamedDeformationSpec.h:230 -- stride 112 == sizeof(GlassPaneSpec),
    // bound miNumGlassPanes, asserts at source lines 397/398).
    //   asm: cmpw liIndex, miNumGlassPanes (@+32); blt skip assert "liIndex < miNumGlassPanes" (:18D=397)
    //        cmpwi liIndex, 0; bge skip assert "liIndex >= 0" (:18E=398)
    //        result = 112 * liIndex + maGlassPaneData (@+28)
    const GlassPaneSpec* StreamedDeformationSpec::GetGlassPaneSpec(s32 liIndex) const
    {
        CGS_ASSERT(liIndex < miNumGlassPanes, "liIndex < miNumGlassPanes");   // BrnStreamedDeformationSpec.h:397
        CGS_ASSERT(liIndex >= 0, "liIndex >= 0");                             // BrnStreamedDeformationSpec.h:398
        return &maGlassPaneData[liIndex];
    }

    // X360 @ 0x822A0328 (GetWheelSpec, BrnStreamedDeformationSpec.h:256). eNumWheels == 4.
    //   asm: cmpwi liWheel, 4; blt skip assert "liWheel < eNumWheels" (:101=257)
    //        result = 48 * liWheel + this + 80   (&maWheelSpecs[liWheel])
    const WheelSpec* StreamedDeformationSpec::GetWheelSpec(s32 liWheel) const
    {
        CGS_ASSERT_AT(liWheel < 4, "liWheel < eNumWheels", CGS_ARTIST_FILE_BRNSTREAMEDDEFORMATIONSPEC_H, 257);   // BrnStreamedDeformationSpec.h:257
        return &maWheelSpecs[liWheel];
    }

    // X360 @ 0x825B3258 -- StreamedDeformationSpec::GetDrivenPartSpec (DWARF
    // BrnStreamedDeformationSpec.h:222, returns const IKBodyPartSpec*). Identified by the caller
    // DeformableObject::PrepareIKPart (DWARF BrnDeformableObject.cpp:822 -> :833 calls
    // StreamedDeformationSpec::GetDrivenPartSpec) and by stride 0x1E0==480==sizeof(IKBodyPartSpec),
    // bound miNumberOfIKParts (@+0x18), base maIKPartData (@+0x14), asserts at source lines 378/379.
    //   asm: cmpw liIndex, miNumberOfIKParts; blt skip assert "liIndex < miNumberOfIKParts" (:17A=378)
    //        cmpwi liIndex, 0; bge skip assert "liIndex >= 0" (:17B=379)
    //        result = 480 * liIndex + maIKPartData
    // IKBodyPartSpec is forward-declared in this TU (full layout not needed to home it), so the
    // element address is computed via KU_IK_PART_STRIDE -- the raw-offset idiom the rest of this TU
    // uses for the un-homed sibling spec types.
    const IKBodyPartSpec* StreamedDeformationSpec::GetDrivenPartSpec(s32 liIndex) const
    {
        CGS_ASSERT(liIndex < miNumberOfIKParts, "liIndex < miNumberOfIKParts");   // BrnStreamedDeformationSpec.h:378
        CGS_ASSERT(liIndex >= 0, "liIndex >= 0");                                  // BrnStreamedDeformationSpec.h:379
        const char* lpBase = reinterpret_cast<const char*>(maIKPartData);
        return reinterpret_cast<const IKBodyPartSpec*>(lpBase + KU_IK_PART_STRIDE * liIndex);
    }

    // ⭐ ADDED 2026-08-14 (walls wave): the two per-index POINT-spec accessors, the exact siblings
    // of GetDrivenPartSpec above (same checked shape, same forward-declared-element stride idiom;
    // strides 80 / 32 are this TU's own banner-attested table strides, the same numbers FixUp's
    // rebase loops walk). They un-block ResetDeformation's tag/driven rebuild loops in
    // BrnDeformableObject_Lifecycle.cpp, whose "spec accessors not exposed" FLAGs were stale --
    // this header/TU has modelled the tables since the spec landed; only these two reads were
    // missing.
    const TagPointSpec* StreamedDeformationSpec::GetTagPointSpec(s32 liIndex) const
    {
        CGS_ASSERT(liIndex < miNumberOfTagPoints, "liIndex < miNumberOfTagPoints");
        CGS_ASSERT(liIndex >= 0, "liIndex >= 0");
        const char* lpBase = reinterpret_cast<const char*>(maTagPointData);
        return reinterpret_cast<const TagPointSpec*>(lpBase + KU_TAG_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC * liIndex);
    }

    const IKDrivenPointSpec* StreamedDeformationSpec::GetDrivenPointSpec(s32 liIndex) const
    {
        CGS_ASSERT(liIndex < miNumberOfDrivenPoints, "liIndex < miNumberOfDrivenPoints");
        CGS_ASSERT(liIndex >= 0, "liIndex >= 0");
        const char* lpBase = reinterpret_cast<const char*>(maDrivenPointData);
        return reinterpret_cast<const IKDrivenPointSpec*>(lpBase + KU_DRIVEN_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC * liIndex);
    }

    // ⭐ ADDED 2026-08-14 (deformation-mount wave). Checked per-sensor spec accessor (DWARF
    // BrnStreamedDeformationSpec.h:200). ResetSensors @0x82623D60 inlines it per iteration:
    //   asm: lbz r11, 0x652(spec); cmplw liSensorIndex, r11; blt skip
    //        assert "liSensorIndex < mu8NumDeformationSensors" (:C9=201, non-gating tripwire)
    //        result = 64 * liSensorIndex + spec + 272   (&maDeformationSensorSpecs[liSensorIndex])
    const SensorSpec* StreamedDeformationSpec::GetDeformationSensorSpec(s32 liSensorIndex) const
    {
        CGS_ASSERT_AT(liSensorIndex < static_cast<s32>(mu8NumDeformationSensors),
                   "liSensorIndex < mu8NumDeformationSensors", CGS_ARTIST_FILE_BRNSTREAMEDDEFORMATIONSPEC_H, 201);   // BrnStreamedDeformationSpec.h:201
        return &maDeformationSensorSpecs[liSensorIndex];
    }

    // ---- LocatorPointSpecList batch accessors ---------------------------------------------------

    // X360 @ 0x825E32F0. Return-by-value copy of the locator at luTag (X360 hidden struct-return:
    // dest ptr in r3, this in r4, luTag in r5). Bounds-asserts luTag < muNumLocators
    // (BrnStreamedDeformationSpec.cpp:481, non-gating tripwire), then copies the 64-byte matrix
    // followed by the three trailing scalar members store-for-store (the 9 padding bytes 71..79 of
    // the 80-byte stride are not copied, matching the asm which only touches +0..+70).
    LocatorPointSpec LocatorPointSpecList::CreateLo(u32 luTag) const
    {
        CGS_ASSERT_AT(luTag < muNumLocators, "luTag < muNumLocators", "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Physics/DeformationManager/DeformationPhysics/BrnStreamedDeformationSpec.cpp", 481);   // BrnStreamedDeformationSpec.cpp:481

        const LocatorPointSpec& lSrc = mpaLocatorPoints[luTag];

        LocatorPointSpec lResult;
        lResult.mLocatorMatrix = lSrc.mLocatorMatrix;   // 4x lvx128/stvx128 (64 bytes)
        lResult.meTagPointType = lSrc.meTagPointType;   // lwz/stw @+0x40 (u32)
        lResult.miIkPartIndex  = lSrc.miIkPartIndex;    // lhz/sth @+0x44 (s16)
        lResult.mu8SkinPoint   = lSrc.mu8SkinPoint;     // lbz/stb @+0x46 (u8)
        return lResult;
    }

    // X360 @ 0x82704930. Return the locator's tag-point type. Bounds-asserts luTag < muNumLocators
    // (BrnStreamedDeformationSpec.h:94, non-gating tripwire), then loads meTagPointType (element +64).
    ETagPointType LocatorPointSpecList::GetLocatorTy(u32 luTag) const
    {
        CGS_ASSERT_AT(luTag < muNumLocators,
            "luTag < muNumLocators", KAC_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE, 94 /* ARTIST 0x82704960 */);   // BrnStreamedDeformationSpec.h:94
        return mpaLocatorPoints[luTag].meTagPointType;
    }

    // X360 @ 0x825B31E0. Return a pointer to the locator's 4x4 affine transform. The matrix is the
    // first member, so the element address IS the matrix address (asm returns the element base, no
    // added offset). Bounds-asserts luTag < muNumLocators (BrnStreamedDeformationSpec.h:98).
    const Matrix44Affine* LocatorPointSpecList::GetLocatorXf(u32 luTag) const
    {
        CGS_ASSERT_AT(luTag < muNumLocators,
            "luTag < muNumLocators", KAC_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE, 98 /* ARTIST 0x825B3210 */);   // BrnStreamedDeformationSpec.h:98
        return &mpaLocatorPoints[luTag].mLocatorMatrix;
    }

    // X360 @ 0x825BA9E8 (DWARF BrnStreamedDeformationSpec.cpp:576..586). Fill an axis-aligned bounding box that
    // encloses every deformation-sensor sphere: both accumulators start at GetVector3_Zero(); each sensor expands
    // them by its offset +/- its radius (vaddfp / vsubfp, then vmaxfp / vminfp); min -> box+0, max -> box+16.
    // The sensor index is DWARF's `uint8_t lu8Index` (ARTIST re-masks it `clrlwi 24` and addresses the sensor by
    // index * 64), so the loop is not strength-reduced to a pointer walk.
    void StreamedDeformationSpec::GetBoundingBox(CgsGeometric::AxisAlignedBox& lBoxOut) const
    {
        const u8 lu8NumSensors = mu8NumDeformationSensors;                    // DWARF :576
        Vector3 lvMaxPositions = rw::math::vpu::GetVector3_Zero();            // DWARF :579
        Vector3 lvMinPositions = rw::math::vpu::GetVector3_Zero();            // DWARF :580

        for ( u8 lu8Index = 0; lu8Index < lu8NumSensors; ++lu8Index )         // DWARF :582
        {
            const SensorSpec& lSensor = maDeformationSensorSpecs[lu8Index];
            const VecFloat lfSensorRadius = lSensor.GetRadius();              // DWARF :586 (SensorSpec.h:102, by value)
            const Vector3 lvSensorMaxValue = lSensor.GetInitialOffset() + lfSensorRadius;   // DWARF :585
            const Vector3 lvSensorMinValue = lSensor.GetInitialOffset() - lfSensorRadius;   // DWARF :584
            lvMaxPositions = rw::math::vpu::Max( lvMaxPositions, lvSensorMaxValue );
            lvMinPositions = rw::math::vpu::Min( lvMinPositions, lvSensorMinValue );
        }

        // stvx128 v11 -> box+0 (min) ; stvx128 v12 -> box+16 (max)
        lBoxOut.mMin = lvMinPositions;
        lBoxOut.mMax = lvMaxPositions;
    }

    // X360 @ 0x825E3148. Re-express every streamed geometry point in a new centre-of-mass frame.
    //
    // The asm first tests whether the COM actually moved: it forms (mCurrentCOMOffset - lCOMOffset),
    // takes its squared magnitude (vmsum3fp128), masks the sign bit (vandc) and compares it against the
    // splatted .rdata FLT_EPSILON (KF_COM_MOVE_EPSILON, vcmpgtfp). That predicate == !RwMath::IsZero(|old - new|^2). Only when
    // the COM moved does it apply the shift; otherwise it leaves the spec untouched.
    //
    // delta = lCOMOffset - mCurrentCOMOffset  (vsubfp v0 = v1 - v13).
    //   mMeshOffset            -= delta
    //   each sensor.mInitialOffset            += delta
    //   each tag-point initial position xyz   += delta   (w detach-threshold lane preserved, vrlimi128)
    //   each driven-point position            += delta
    //   each IK-part joint vector             += delta
    //   mCurrentCOMOffset                      = lCOMOffset   (stvx128 v1 -> +1632)
    void StreamedDeformationSpec::TransformToNewCOMSpace(Vector3 lCOMOffset)
    {
        // lOldToNewCOMOffset = mCurrentCOMOffset - lCOMOffset ; IsZero(|.|^2) test.
        const Vector3 lOldMinusNew(__vsubfp(mCurrentCOMOffset.mV, lCOMOffset.mV));
        const f32 lfMagnitudeSquared =
            lOldMinusNew.mV.v[0] * lOldMinusNew.mV.v[0] +
            lOldMinusNew.mV.v[1] * lOldMinusNew.mV.v[1] +
            lOldMinusNew.mV.v[2] * lOldMinusNew.mV.v[2];

        // back_chain[0] = (magSq > FLT_EPSILON)  ->  the COM moved (vcmpgtfp @0x825E3198, beqlr @0x825E31AC).
        if ( lfMagnitudeSquared > KF_COM_MOVE_EPSILON )
        {
            // delta = lCOMOffset - mCurrentCOMOffset (v0 = v1 - v13).
            const Vector3 lDelta(__vsubfp(lCOMOffset.mV, mCurrentCOMOffset.mV));

            // mMeshOffset -= delta.
            SubVector(mMeshOffset, lDelta);

            // Every deformation sensor's initial offset += delta.
            if ( mu8NumDeformationSensors )
            {
                s32 liIndex = 0;
                do
                {
                    AddVector(maDeformationSensorSpecs[liIndex].mInitialOffset, lDelta);
                    ++liIndex;
                }
                while ( liIndex < mu8NumDeformationSensors );
            }

            // Every tag-point initial position xyz += delta; the w (detach-threshold) lane is
            // preserved (the asm reloads the original vector and vrlimi128's the xyz back in).
            if ( miNumberOfTagPoints > 0 )
            {
                s32 liIndex = 0;
                char* lpTagBase = reinterpret_cast<char*>(maTagPointData);
                do
                {
                    f32* lpPos = reinterpret_cast<f32*>(
                        lpTagBase + KU_TAG_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC * liIndex + KU_TAG_POINT_POS_OFFSET);
                    lpPos[0] += lDelta.mV.v[0];
                    lpPos[1] += lDelta.mV.v[1];
                    lpPos[2] += lDelta.mV.v[2];
                    // lpPos[3] (detach threshold) intentionally left unchanged (vrlimi128 w-preserve).
                    ++liIndex;
                }
                while ( liIndex < miNumberOfTagPoints );
            }

            // Every driven-point position += delta.
            if ( miNumberOfDrivenPoints > 0 )
            {
                s32 liIndex = 0;
                char* lpDrivenBase = reinterpret_cast<char*>(maDrivenPointData);
                do
                {
                    f32* lpPos = reinterpret_cast<f32*>(lpDrivenBase + KU_DRIVEN_POINT_STRIDE_BRNSTREAMEDDEFORMATIONSPEC * liIndex);
                    lpPos[0] += lDelta.mV.v[0];
                    lpPos[1] += lDelta.mV.v[1];
                    lpPos[2] += lDelta.mV.v[2];
                    lpPos[3] += lDelta.mV.v[3];
                    ++liIndex;
                }
                while ( liIndex < miNumberOfDrivenPoints );
            }

            // Every joint vector of every IK part += delta.
            if ( miNumberOfIKParts > 0 )
            {
                s32 liPart = 0;
                char* lpPartBase = reinterpret_cast<char*>(maIKPartData);
                do
                {
                    char* lpPart      = lpPartBase + KU_IK_PART_STRIDE * liPart;
                    const s32 liNumJoints = *reinterpret_cast<const s32*>(lpPart + KU_IK_PART_JOINTS_COUNT);
                    if ( liNumJoints > 0 )
                    {
                        // u32 serialised slot -> host pointer (low-4GB pool; see the slot note above).
                        char* lpJointBase = reinterpret_cast<char*>(static_cast<uintptr_t>(
                            *reinterpret_cast<const u32*>(lpPart + KU_IK_PART_JOINTS_PTR)));
                        s32 liJoint = 0;
                        do
                        {
                            f32* lpJoint = reinterpret_cast<f32*>(lpJointBase + KU_JOINT_STRIDE * liJoint);
                            lpJoint[0] += lDelta.mV.v[0];
                            lpJoint[1] += lDelta.mV.v[1];
                            lpJoint[2] += lDelta.mV.v[2];
                            lpJoint[3] += lDelta.mV.v[3];
                            ++liJoint;
                        }
                        while ( liJoint < liNumJoints );
                    }
                    ++liPart;
                }
                while ( liPart < miNumberOfIKParts );
            }

            // mCurrentCOMOffset = lCOMOffset (stvx128 v1 -> +1632).
            mCurrentCOMOffset = lCOMOffset;
        }
    }

    // DWARF BrnStreamedDeformationSpec.cpp:546 / :521 (header declarations :136 / :132): the list's relocation. ARTIST has no
    // out-of-line copy (StreamedDeformationSpec::FixUp / FixDown inline them: 0x82630E5C.. / 0x82631160..). FixDown walks the
    // array first (every element's FixDown, an empty body, still leaves the strided count loop that reloads the count,
    // 0x82631168..0x82631188) and then moves the array pointer back to an offset; FixUp moves the pointer first. The pointer
    // is rebased only when set (`bne` over `li 0`), the offsets of the other tables are not.
    void LocatorPointSpecList::FixDown(void* lpBaseAddress)
    {
        for (u32 luIndex = 0; luIndex < muNumLocators; ++luIndex)
            mpaLocatorPoints[luIndex].FixDown(lpBaseAddress);
        mpaLocatorPoints = (mpaLocatorPoints != 0) ? rw::RwPtrSubtractBasePtr<LocatorPointSpec>(mpaLocatorPoints, lpBaseAddress) : 0;
    }

    void LocatorPointSpecList::FixUp(void* lpBaseAddress)
    {
        mpaLocatorPoints = (mpaLocatorPoints != 0) ? rw::RwPtrAddBasePtr<LocatorPointSpec>(mpaLocatorPoints, lpBaseAddress) : 0;
        for (u32 luIndex = 0; luIndex < muNumLocators; ++luIndex)
            mpaLocatorPoints[luIndex].FixUp(lpBaseAddress);
    }

    // The members of the shared spec classes StreamedDeformationSpec's relocation calls (DWARF declares each on its class; the
    // shared lane's declarations stay as landed). ARTIST has no out-of-line copy of any of them: the joint-slot rebase of an
    // IK part (BrnIKBodyPartSpec.h:302/:303 and :320/:324, guarded by a set slot) and the body-part box's handedness re-check
    // (the one `bl` StreamedDeformationSpec::FixUp makes, in 0x82630F44..0x82630F6C) are inlined into the loops below, and the
    // sensor relocation is empty.
    //
    // OPEN (physnd r25, STUCK 37.7 / 61.2, both from 22.9 / 26.4): ARTIST keeps the three locator lists' element walks as empty
    // strided count loops (`li r10,0 ; addi r10,r10,0x50 ; cmplw ; blt`, count reloaded; 0x82630E8C.., 0x82631178..) which
    // this build deletes (tried: LocatorPointSpec::FixUp / FixDown in-class empty, and bodied in the file before or after
    // their uses); and FixDown's IK element address is `add r9,r10,r11` where ours is `add r9,r11,r10` (D18).
    void IKBodyPartSpec::FixUp(void* lpBaseAddress)
    {
        mpaJointSpecs = (mpaJointSpecs != 0) ? rw::RwPtrAddBasePtr<DeformationJointSpec>(mpaJointSpecs, lpBaseAddress) : 0;
        mBBoxSkinData.FixUp(lpBaseAddress);
    }

    void IKBodyPartSpec::FixDown(void* lpBaseAddress)
    {
        mpaJointSpecs = (mpaJointSpecs != 0) ? rw::RwPtrSubtractBasePtr<DeformationJointSpec>(mpaJointSpecs, lpBaseAddress) : 0;
        mBBoxSkinData.FixDown(lpBaseAddress);
    }

    void BodyPartBBoxSpec::FixUp(void*)
    {
        HackCheckHandedness();
    }

    void BodyPartBBoxSpec::FixDown(void*)
    {
    }

    void SensorSpec::FixUp(void*)
    {
    }

    void SensorSpec::FixDown(void*)
    {
    }

    // X360 @ 0x82631118 (DWARF BrnStreamedDeformationSpec.cpp:370; PS3 0x6C1630, lines :370..:421): the sensors and the IK parts
    // and the glass panes relocate themselves, the three locator lists follow (Generic, Light, Camera), and the four table
    // pointers go back to offsets last, tag / IK / driven / glass (PS3 :418..:421; ARTIST stores them in the order
    // 0x82631230.. the scheduler picks).
    void StreamedDeformationSpec::FixDown(void* lpBaseAddress)
    {
        int32_t liIndex;
        for (liIndex = 0; liIndex < mu8NumDeformationSensors; ++liIndex)
            maDeformationSensorSpecs[liIndex].FixDown(lpBaseAddress);
        for (liIndex = 0; liIndex < miNumberOfIKParts; ++liIndex)
            maIKPartData[liIndex].FixDown(lpBaseAddress);
        for (liIndex = 0; liIndex < miNumGlassPanes; ++liIndex)
            maGlassPaneData[liIndex].FixDown(lpBaseAddress);
        mGenericTags.FixDown(lpBaseAddress);
        mLightTags.FixDown(lpBaseAddress);
        mCameraTags.FixDown(lpBaseAddress);
        maTagPointData = rw::RwPtrSubtractBasePtr<TagPointSpec>(maTagPointData, lpBaseAddress);
        maIKPartData = rw::RwPtrSubtractBasePtr<IKBodyPartSpec>(maIKPartData, lpBaseAddress);
        maDrivenPointData = rw::RwPtrSubtractBasePtr<IKDrivenPointSpec>(maDrivenPointData, lpBaseAddress);
        maGlassPaneData = rw::RwPtrSubtractBasePtr<GlassPaneSpec>(maGlassPaneData, lpBaseAddress);
    }

    // X360 @ 0x82630E18 (DWARF BrnStreamedDeformationSpec.cpp:262; PS3 0x6D9530, lines :262..:354): the four table pointers
    // become absolute first (tag / IK / driven / glass, :287..:290), then the sensors, the three locator lists (:299..:301),
    // and the IK parts (:312..:326, each re-checking its box's handedness); the three streamed asserts that follow (DWARF
    // local lpSpecList :336, loops :338 / :345 / :352) test every locator's IK part index against the part count. They are
    // non-gating tripwires: nothing returns early.
    void StreamedDeformationSpec::FixUp(void* lpBaseAddress)
    {
        int32_t liIndex;
        maTagPointData = rw::RwPtrAddBasePtr<TagPointSpec>(maTagPointData, lpBaseAddress);
        maIKPartData = rw::RwPtrAddBasePtr<IKBodyPartSpec>(maIKPartData, lpBaseAddress);
        maDrivenPointData = rw::RwPtrAddBasePtr<IKDrivenPointSpec>(maDrivenPointData, lpBaseAddress);
        maGlassPaneData = rw::RwPtrAddBasePtr<GlassPaneSpec>(maGlassPaneData, lpBaseAddress);
        for (liIndex = 0; liIndex < mu8NumDeformationSensors; ++liIndex)
            maDeformationSensorSpecs[liIndex].FixUp(lpBaseAddress);
        mGenericTags.FixUp(lpBaseAddress);
        mLightTags.FixUp(lpBaseAddress);
        mCameraTags.FixUp(lpBaseAddress);
        for (liIndex = 0; liIndex < miNumberOfIKParts; ++liIndex)
            maIKPartData[liIndex].FixUp(lpBaseAddress);

        LocatorPointSpecList* lpSpecList = &mGenericTags;
        for (u32 liLoop = 0; liLoop < lpSpecList->GetNumLocatorPoints(); ++liLoop)
        {
            CGS_ASSERT_AT(lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts,
                          "lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts",
                          CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE, 340);
        }
        lpSpecList = &mLightTags;
        for (u32 liLoop = 0; liLoop < lpSpecList->GetNumLocatorPoints(); ++liLoop)
        {
            CGS_ASSERT_AT(lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts,
                          "lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts",
                          CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE, 347);
        }
        lpSpecList = &mCameraTags;
        for (u32 liLoop = 0; liLoop < lpSpecList->GetNumLocatorPoints(); ++liLoop)
        {
            CGS_ASSERT_AT(lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts,
                          "lpSpecList->GetLocatorSpec(liLoop)->miIkPartIndex < miNumberOfIKParts",
                          CGS_ARTIST_BRNSTREAMEDDEFORMATIONSPEC_FILE, 354);
        }
    }

    // The locator record's own members follow every use in the unit (the list walks above see them as calls).
    void LocatorPointSpec::FixUp(void*)
    {
    }

    void LocatorPointSpec::FixDown(void*)
    {
    }
}
}

#undef CGS_ARTIST_FILE_BRNSTREAMEDDEFORMATIONSPEC_H
