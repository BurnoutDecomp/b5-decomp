#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT

#include "GameSource/Physics/DeformationManager/DeformationPhysics/BrnDeformationSensor.h"  // SensorSpec / the .w latch the band reads
#define CGS_ARTIST_BRNIKBODYPART_H_FILE "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h"
// BrnPhysics::Deformation::IKBodyPart -- the SKINNING + DETACHMENT side of one deformable
// vehicle panel. Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX (offset authority).
// This TU bodies the declare-only methods of the frozen layout header:
//
//   Construct                         @ 0x825B3EE8  -- wire pools + spec, seed sentinels
//   IsToughenedPart                   @ 0x825B3E60  -- part-type "tough" classifier
//   SetActiveJointIndex               @ 0x825B40A0  -- store active joint (range-asserted)
//   GetActiveJointSpec (DWARF "GetAct") @ 0x825B4110 -- active joint spec ptr (&mpaJointSpecs[idx])
//   DetachablePart                    @ 0x825C13F8  -- any tag point breakable?
//   UpdateSkinningOffsets             @ 0x825C11F0  -- push per-point offset into the skin
//   UpdateSkinningOffsetsWithinBox    @ 0x825C12E8  -- as above, box-clamped
//   CheckSensorForcesForJointDetachment @ 0x825C17F8 -- peak sensor impulse vs detach band
//   FindLeftMostTagPoint              @ 0x825E2410  -- min-X tag point index
//   FindRightMostTagPoint             @ 0x825E24B8  -- max-X tag point index
//   Update                            @ 0x825E76F0  -- re-solve every owned IKDrivenPoint
//
// LAYOUT NOTE (offset authority): the X360 image uses 32-bit pointers, so the asm reaches
// members by raw byte offset. Every access below is BY MEMBER NAME via the frozen header /
// the sibling spec accessors, so the host recomputes addresses and semantic parity is exact:
//   this+0  maDrivenPoints   this+4 maTagPoints   this+8 mpSpec
//   this+0x18(word6) miPartPoolIndex (=-1 in Construct)
//   this+0x38(word14) mu8ActiveJointIndex (=-1/0xFF in Construct, set by SetActiveJointIndex)
//   spec+464 GetNumberOfDrivenPoints   spec+472 GetNumberOfTagPoints
//   spec+476 GetPartType   spec+448 mpaJointSpecs (GetActiveJointSpec)
//   IKDrivenPoint stride 48 (0x30); TagPoint stride 32 (0x20).
//
// The asserts are NON-gating tripwires: in the asm execution continues past a failed
// BeginAssert/FireAssert/EndAssert triple with no early-out, so each CGS_ASSERT here is a
// pure tripwire and the work that follows runs regardless (exactly like the asm).

static const char KAC_ARTIST_BRNIKBODYPART_FILE[] =
    "..\\..\\..\\GameSource\\Physics/DeformationManager/DeformationPhysics/BrnIKBodyPart.h";

namespace BrnPhysics
{
namespace Deformation
{
    // ---------------------------------------------------------------------------------------------
    // FLAGGED-0 PLACEHOLDERS for the three detach-impulse thresholds (extern-declared in the frozen
    // header at DWARF BrnIKBodyPart.h:370-372). CheckSensorForcesForJointDetachment loads these from
    // X360 rodata:
    //   non-toughened band upper  <- &unk_82FB9730  => KVF_MAX_IMPULSE_FOR_DETACHMENT
    //   toughened band upper      <- &unk_82FB9630  => KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH
    //   toughened band lower      <- &unk_82FB9670  => KVF_MIN_IMPULSE_FOR_DETACHMENT
    // The concrete rodata bytes are NOT present in the per-function exports. Per project rule they are
    // carried here as correctly-shaped, zero-initialised placeholders -- NEVER fabricated. The
    // band-selection + comparison SHAPE below is exact; the numeric band stays inert (every panel sees
    // a [0,0]/[0,0] band, so "peak within band" only ever fires at exactly zero peak) until the real
    // XEX rodata is recovered. Replace the zeros with the homed values then.
    // ⭐ RECOVERED 2026-08-03 (static-init splats). The band the comment above predicted is real and
    // self-consistent: [500, 5000] normally, and the TOUGH panels cap at 1200 instead of 5000.
    // ⚠️ The zeros were not inert -- every panel saw a [0,0] band, so "peak within band" could only
    // ever fire at exactly zero peak, i.e. detachment was effectively disabled.
    VecFloat KVF_MIN_IMPULSE_FOR_DETACHMENT(500.0f);  // unk_82FB9670 @82C5B720 <- flt_8200A034
    VecFloat KVF_MAX_IMPULSE_FOR_DETACHMENT(5000.0f);  // unk_82FB9730 @82C5B748 <- flt_82019638
    VecFloat KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH(1200.0f);  // unk_82FB9630 @82C5B770 <- flt_82020A6C

    namespace
    {
        // The "never detaches" sentinel DetachablePart compares each tag point's detach-threshold
        // against (asm: lfc f0,9995.0; fcmpu >= ). A tag point whose squared detach threshold is at or
        // above this is treated as unbreakable.
        const f32 KF_TAG_POINT_NEVER_DETACHES = 9995.0f;
    }

    // ---------------------------------------------------------------------------------------------
    // Construct @ 0x825B3EE8
    //   Range-assert the spec's pool windows, then point the part at its slices of the owning
    //   DeformableObject's driven-point / tag-point pools and seed the -1 "unset" sentinels.
    //     maDrivenPoints = lpDrivenPointArrayBase + 48*GetStartIndexOfDrivenPoints()   (*v5 = 48*a2[115]+a3)
    //     maTagPoints    = lpTagPointArrayBase    + 32*GetStartIndexOfTagPoints()      (v5[1] = 32*a2[117]+a4)
    //     mpSpec = lpSpec ; miPartPoolIndex = -1 ; mu8ActiveJointIndex = -1 (0xFF)
    // ---------------------------------------------------------------------------------------------
    void IKBodyPart::Construct(const IKBodyPartSpec* lpSpec, IKDrivenPoint* lpDrivenPointArrayBase,
                               TagPoint* lpTagPointArrayBase)
    {
        CGS_ASSERT_AT(lpSpec->GetStartIndexOfDrivenPoints() < 128,
            "lpData->GetStartIndexOfDrivenPoints() < KI_MAX_NUM_DRIVEN_POINTS_PER_DEFORMABLE_OBJECT",
                KAC_ARTIST_BRNIKBODYPART_FILE, 216 /* ARTIST 0x825B3F20 */);

        CGS_ASSERT_AT(lpSpec->GetStartIndexOfDrivenPoints() >= 0,
            "lpData->GetStartIndexOfDrivenPoints() >= 0",
                KAC_ARTIST_BRNIKBODYPART_FILE, 217 /* ARTIST 0x825B3F48 */);

        CGS_ASSERT_AT(lpSpec->GetNumberOfDrivenPoints() >= 0,
            "lpData->GetNumberOfDrivenPoints() >= 0",
                KAC_ARTIST_BRNIKBODYPART_FILE, 218 /* ARTIST 0x825B3F70 */);

        CGS_ASSERT_AT(lpSpec->GetStartIndexOfDrivenPoints() + lpSpec->GetNumberOfDrivenPoints() < 128,
            "lpData->GetStartIndexOfDrivenPoints() + lpData->GetNumberOfDrivenPoints() < KI_MAX_NUM_DRIVEN_POINTS_PER_DEFORMABLE_OBJECT",
                KAC_ARTIST_BRNIKBODYPART_FILE, 219 /* ARTIST 0x825B3FA0 */);

        CGS_ASSERT_AT(lpSpec->GetStartIndexOfTagPoints() < 128,
            "lpData->GetStartIndexOfTagPoints() < KI_MAX_NUM_TAG_POINTS_PER_DEFORMABLE_OBJECT",
                KAC_ARTIST_BRNIKBODYPART_FILE, 220 /* ARTIST 0x825B3FC8 */);

        CGS_ASSERT_AT(lpSpec->GetStartIndexOfTagPoints() >= 0,
            "lpData->GetStartIndexOfTagPoints() >= 0",
                KAC_ARTIST_BRNIKBODYPART_FILE, 221 /* ARTIST 0x825B3FF0 */);

        CGS_ASSERT_AT(lpSpec->GetNumberOfTagPoints() >= 0,
            "lpData->GetNumberOfTagPoints() >= 0",
                KAC_ARTIST_BRNIKBODYPART_FILE, 222 /* ARTIST 0x825B4018 */);

        CGS_ASSERT_AT(lpSpec->GetStartIndexOfTagPoints() + lpSpec->GetNumberOfTagPoints() < 128,
            "lpData->GetStartIndexOfTagPoints() + lpData->GetNumberOfTagPoints() < KI_MAX_NUM_TAG_POINTS_PER_DEFORMABLE_OBJECT",
                KAC_ARTIST_BRNIKBODYPART_FILE, 223 /* ARTIST 0x825B4048 */);


        // *v5 = 48*GetStartIndexOfDrivenPoints() + a3 (pointer stride sizeof(IKDrivenPoint)==48).
        maDrivenPoints = lpDrivenPointArrayBase + lpSpec->GetStartIndexOfDrivenPoints();
        // v5[1] = 32*GetStartIndexOfTagPoints() + a4 (pointer stride sizeof(TagPoint)==32).
        maTagPoints = lpTagPointArrayBase + lpSpec->GetStartIndexOfTagPoints();
        mpSpec = lpSpec;
        miPartPoolIndex = -1;                          // *(v5+6) = -1
        mu8ActiveJointIndex = KU8_NO_ACTIVE_JOINT;     // *(v5+14) = -1 (0xFF)
    }

    // ---------------------------------------------------------------------------------------------
    // Update @ 0x825E76F0
    //   Re-solve every owned driven point. Loop count == GetNumberOfDrivenPoints() (spec+464); the
    //   per-iteration assert is the inlined GetDrivenPoint() bounds check (header :236).
    // ---------------------------------------------------------------------------------------------
    void IKBodyPart::Update()
    {
        const s32 liNumDrivenPoints = mpSpec->GetNumberOfDrivenPoints();   // v3 = *(spec+464)
        s32 liIndex = 0;
        if ( liNumDrivenPoints > 0 )
        {
            do
            {
                CGS_ASSERT_AT(liIndex < mpSpec->GetNumberOfDrivenPoints(),
                    "liIndex < GetNumberOfDrivenPoints()",
                        KAC_ARTIST_BRNIKBODYPART_FILE, 236 /* ARTIST 0x825E773C */);

                maDrivenPoints[liIndex].Update();          // IKDrivenPoint::Update(v4 + *v1)
                ++liIndex;
            }
            while ( liIndex < liNumDrivenPoints );
        }
    }

    // ---------------------------------------------------------------------------------------------
    // UpdateSkinningOffsets @ 0x825C11F0
    //   For each driven point write its accumulated deformation into the caller's skinning-offset
    //   buffer (one 16-byte slot per point, the asm strides r31 by 16):
    //       slot.xyz = currentPosition - originalPosition   (vsubfp drivenPoint+0 - *(drivenPoint+32))
    //       slot.w   = drivenPoint.mfScratchAmount          (the +44 float folded into the w lane)
    //   The asm's vrlimi128 first preserves the slot's prior w lane, then the trailing stack dance
    //   overwrites it with mfScratchAmount -- so the NET observable is {offset.xyz, scratch}. Modelled
    //   here through the IKDrivenPoint accessors (members are private): GetOffsetFromInitialPosition()
    //   is exactly currentPos-originalPos, GetScratchAmount() is the w lane. The per-iteration assert
    //   is the inlined GetDrivenPoint() bounds check (header :236).
    // ---------------------------------------------------------------------------------------------
    void IKBodyPart::UpdateSkinningOffsets(Vector3Plus* lpaSkinningOffsets)
    {
        s32 liIndex = 0;
        if ( mpSpec->GetNumberOfDrivenPoints() > 0 )
        {
            do
            {
                const Vector3 lvOffset = maDrivenPoints[liIndex].GetOffsetFromInitialPosition();
                const f32     lfScratch = maDrivenPoints[liIndex].GetScratchAmount();

                CGS_ASSERT(liIndex < mpSpec->GetNumberOfDrivenPoints(),
                           "liIndex < GetNumberOfDrivenPoints()");

                lpaSkinningOffsets[liIndex].SetVector(lvOffset.GetVector());
                lpaSkinningOffsets[liIndex].SetPlus(lfScratch);
                ++liIndex;
            }
            while ( liIndex < mpSpec->GetNumberOfDrivenPoints() );
        }
    }

    // ---------------------------------------------------------------------------------------------
    // UpdateSkinningOffsetsWithinBox @ 0x825C12E8
    //   As UpdateSkinningOffsets, but each driven point's world position is first clamped into
    //   lpClampBox before the offset-from-original is taken:
    //       clamped = vminfp( vmaxfp(currentPos, box.mMin), box.mMax )
    //       slot.xyz = clamped - originalPosition
    //       slot.w   = drivenPoint.mfScratchAmount
    //   (asm: lvx box+0=min, box+16=max; vmaxfp v0=max(pos,min); vminfp v0=min(v0,max); vsubfp
    //    v0=clamped-spec[0]; vrlimi128 preserves the slot w, the stack dance then writes scratch.)
    //   Keeps detached/loose panels from skinning outside the panel's allowed volume.
    // ---------------------------------------------------------------------------------------------
    void IKBodyPart::UpdateSkinningOffsetsWithinBox(Vector3Plus* lpaSkinningOffsets,
                                                    const CgsGeometric::AxisAlignedBox* lpClampBox)
    {
        s32 liIndex = 0;
        if ( mpSpec->GetNumberOfDrivenPoints() > 0 )
        {
            const Vector3& lvBoxMin = lpClampBox->mMin;   // lvx r27 (box+0)
            const Vector3& lvBoxMax = lpClampBox->mMax;   // lvx r26 (box+16)
            do
            {
                const Vector3& lvCurrentPos = maDrivenPoints[liIndex].GetPosition();
                const Vector3  lvOriginalPos = maDrivenPoints[liIndex].GetOriginalPosition();
                const f32      lfScratch = maDrivenPoints[liIndex].GetScratchAmount();

                const Vector3 lvClamped(__vminfp(__vmaxfp(lvCurrentPos.mV, lvBoxMin.mV), lvBoxMax.mV));
                CGS_ASSERT(liIndex < mpSpec->GetNumberOfDrivenPoints(),
                           "liIndex < GetNumberOfDrivenPoints()");
                lpaSkinningOffsets[liIndex].SetVector(__vsubfp(lvClamped.mV, lvOriginalPos.mV));
                lpaSkinningOffsets[liIndex].SetPlus(lfScratch);
                ++liIndex;
            }
            while ( liIndex < mpSpec->GetNumberOfDrivenPoints() );
        }
    }

    // ---------------------------------------------------------------------------------------------
    // CheckSensorForcesForJointDetachment @ 0x825C17F8
    //   1) Tough-check early-out: when lbIsToughCheck and the part type is 14 or 15, return false.
    //   2) Reduce the panel's peak sensor impulse: for every tag point, max-fold the w lane of each of
    //      its two sensors' impulse vectors (sensor+0x10) into a running peak (accumulator starts 0).
    //   3) Select the detach band by toughness and compare:
    //        toughened  -> band = [KVF_MIN_IMPULSE_FOR_DETACHMENT, KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH]
    //        otherwise  -> band = [0, KVF_MAX_IMPULSE_FOR_DETACHMENT]
    //      Detach (return true) iff  lower <= peak <= upper, i.e. NOT(peak > upper) AND NOT(lower > peak).
    //
    //   asm decode of the two vcmpgtfp128. tests (all lanes equal because each operand is a w-splat):
    //     vcmpgtfp128. v0, v127(peak), v0(upper) ; if all-true (peak>upper) goto no-detach(result 0)
    //     result = 1
    //     vcmpgtfp128. v0, v13(lower), v127(peak); if all-true (lower>peak) result = 0
    //   The per-tag index asserts (liIndex>=0 / liIndex<GetNumberOfTagPoints()) are the inlined
    //   GetTagPoint() bounds checks (header :264/:265).
    //
    //   The peak fold reads each sensor's impulse vector by name (GetDeformationSensorA/B ->
    //   GetMaxSensorImpulse(), the w lane the vspltw,3 broadcasts). See FLAG below.
    // ---------------------------------------------------------------------------------------------
    bool IKBodyPart::CheckSensorForcesForJointDetachment(bool lbIsToughCheck) const
    {
        // Tough-check exhaust-ish early-out (part types 14 / 15).
        if ( lbIsToughCheck )
        {
            const s32 liPartType = static_cast<s32>(mpSpec->GetPartType());
            if ( liPartType == 14 || liPartType == 15 )
            {
                return false;   // goto LABEL_31 (result = 0)
            }
        }

        // vspltisw v126,0 ; vmr v127,v126 -- peak accumulator starts at the zero vector (w lane == 0).
        f32 lfPeakImpulse = 0.0f;

        const s32 liNumTagPoints = mpSpec->GetNumberOfTagPoints();   // *(spec+472)
        s32 liIndex = 0;
        if ( liNumTagPoints > 0 )
        {
            do
            {
                CGS_ASSERT_AT(liIndex >= 0, "liIndex >= 0", CGS_ARTIST_BRNIKBODYPART_H_FILE, 264);
                CGS_ASSERT_AT(liIndex < mpSpec->GetNumberOfTagPoints(),
                           "liIndex < GetNumberOfTagPoints()", CGS_ARTIST_BRNIKBODYPART_H_FILE, 257);

                const TagPoint& lTagPoint = maTagPoints[liIndex];
                // sensor+0x10 vector, w lane (vspltw v0,v0,3) -- max-folded across both sensors.
                const f32 lfImpulseA = lTagPoint.GetDeformationSensorA()->GetMaxSensorImpulse().GetVector().v[3];
                const f32 lfImpulseB = lTagPoint.GetDeformationSensorB()->GetMaxSensorImpulse().GetVector().v[3];

                // vmaxfp128 v0 = max(peak, A) ; vmaxfp128 peak = max(v0, B).
                f32 lfStep = lfPeakImpulse > lfImpulseA ? lfPeakImpulse : lfImpulseA;
                lfPeakImpulse = lfStep > lfImpulseB ? lfStep : lfImpulseB;

                ++liIndex;
            }
            while ( liIndex < liNumTagPoints );
        }

        // Band selection by part-type toughness: the member IsToughenedPart (ARTIST inlines its compare chain here,
        // 0x825C1938; it keeps an out-of-line copy at 0x825B3E60 too).
        const bool lbToughened = IsToughenedPart();

        f32 lfLowerBound;
        f32 lfUpperBound;
        if ( lbToughened )
        {
            lfUpperBound = KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH.GetFloat();   // v0  <- &unk_82FB9630
            lfLowerBound = KVF_MIN_IMPULSE_FOR_DETACHMENT.GetFloat();         // v13 <- &unk_82FB9670
        }
        else
        {
            lfLowerBound = 0.0f;                                     // v13 <- v126 (zero vector)
            lfUpperBound = KVF_MAX_IMPULSE_FOR_DETACHMENT.GetFloat();         // v0  <- &unk_82FB9730
        }

        // vcmpgtfp128. peak > upper -> no detach.
        if ( lfPeakImpulse > lfUpperBound )
        {
            return false;   // goto LABEL_31 (result = 0)
        }
        // result = 1 ; vcmpgtfp128. lower > peak -> result = 0.
        bool lbDetach = true;
        if ( lfLowerBound > lfPeakImpulse )
        {
            lbDetach = false;
        }
        return lbDetach;
    }

    // ---------------------------------------------------------------------------------------------
    // DetachablePart @ 0x825C13F8
    //   True if at least one of this part's tag points can actually break: scan the tag points and
    //   return true as soon as a tag point's joint/detach threshold drops below the "never detaches"
    //   sentinel (9995.0). If every tag point is at/above the sentinel (or there are none) -> false.
    //     asm: while ( *(*(tagPoint+16)+56) >= 9995.0 ) advance; ...
    //          tagPoint+16 = TagPoint::mpSpec ; spec+56 = TagPointSpec::mfDetachThresholdSquared.
    //   Read by name via TagPoint::GetDetachThresholdSquared().
    // ---------------------------------------------------------------------------------------------
    bool IKBodyPart::DetachablePart()
    {
        s32 liIndex = 0;
        if ( mpSpec->GetNumberOfTagPoints() <= 0 )
        {
            return false;   // LABEL_5 (result = 0)
        }

        while ( maTagPoints[liIndex].GetDetachThresholdSquared() >= KF_TAG_POINT_NEVER_DETACHES )
        {
            ++liIndex;
            if ( liIndex >= mpSpec->GetNumberOfTagPoints() )
            {
                return false;   // LABEL_5 (result = 0)
            }
        }
        return true;
    }

    // ---------------------------------------------------------------------------------------------
    // IsToughenedPart @ 0x825B3E60
    //   True for the "toughened" structural/chassis part types (1,2,26-29,108-115); else false.
    // ---------------------------------------------------------------------------------------------
    bool IKBodyPart::IsToughenedPart() const
    {
        // ARTIST 0x825B3E60 is a chain of 14 equality tests in this order (cmpwi / beq, then `li 0 / li 1 / clrlwi`):
        // one bool expression, not a switch (the XDK turns a switch over these values into a range / table test). The
        // body-part enumerators are not in DWARF's dump (the enum has no listed members), so the values stay numeric.
        return static_cast<s32>(GetPartType()) == 1 || static_cast<s32>(GetPartType()) == 2 ||
               static_cast<s32>(GetPartType()) == 26 || static_cast<s32>(GetPartType()) == 27 ||
               static_cast<s32>(GetPartType()) == 29 || static_cast<s32>(GetPartType()) == 28 ||
               static_cast<s32>(GetPartType()) == 108 || static_cast<s32>(GetPartType()) == 109 ||
               static_cast<s32>(GetPartType()) == 110 || static_cast<s32>(GetPartType()) == 111 ||
               static_cast<s32>(GetPartType()) == 112 || static_cast<s32>(GetPartType()) == 113 ||
               static_cast<s32>(GetPartType()) == 114 || static_cast<s32>(GetPartType()) == 115;
    }

    // ---------------------------------------------------------------------------------------------
    // SetActiveJointIndex @ 0x825B40A0
    //   Range-assert 0 <= liActiveJointIndex < 256, then store into mu8ActiveJointIndex (*(v3+14)=a2).
    // ---------------------------------------------------------------------------------------------
    void IKBodyPart::SetActiveJointIndex(s32 liActiveJointIndex)
    {
        CGS_ASSERT_AT(liActiveJointIndex < 256,
            "liActiveJointIndex < 256", KAC_ARTIST_BRNIKBODYPART_FILE, 553 /* ARTIST 0x825B40CC */);

        CGS_ASSERT_AT(liActiveJointIndex >= 0,
            "liActiveJointIndex >= 0", KAC_ARTIST_BRNIKBODYPART_FILE, 554 /* ARTIST 0x825B40F0 */);

        mu8ActiveJointIndex = static_cast<u8>(liActiveJointIndex);
    }

    // ---------------------------------------------------------------------------------------------
    // GetActiveJointSpec @ 0x825B4110 (DWARF truncated symbol "GetAct")
    //   Assert an active joint is set, then return the active deformation-joint spec POINTER:
    //     return *(spec+448) + (mu8ActiveJointIndex ROL 6)   == &mpaJointSpecs[mu8ActiveJointIndex]
    //   (__ROL4__(index,6) == index*64 == index*sizeof(DeformationJointSpec); spec+448 == mpaJointSpecs).
    //   The Hex-Rays "int" return is the pointer-typed-as-int trap: 0x825B4110 returns a
    //   const DeformationJointSpec*, NOT the raw index. Reached by name via the spec's GetJointSpec,
    //   which is exactly *(mpSpec+448)[mu8ActiveJointIndex] (PhysicalBodyPart::TestJointForBreaking /
    //   UpdateJoint call this through mpIKPart->GetActiveJointSpec()).
    // ---------------------------------------------------------------------------------------------
    const DeformationJointSpec* IKBodyPart::GetActiveJointSpec() const
    {
        CGS_ASSERT_AT(mu8ActiveJointIndex != KU8_NO_ACTIVE_JOINT,
                      "mu8ActiveJointIndex != KU8_NO_ACTIVE_JOINT", CGS_ARTIST_BRNIKBODYPART_H_FILE, 566);   // h:566
        // *(mpSpec+448) + mu8ActiveJointIndex*sizeof(DeformationJointSpec) == &mpaJointSpecs[idx].
        return mpSpec->GetJointSpec(static_cast<s32>(mu8ActiveJointIndex));
    }

    // ---------------------------------------------------------------------------------------------
    // GetActiveJointIndex — trivial raw-index accessor (NOT the 0x825B4110 body; that is
    //   GetActiveJointSpec above). Returns mu8ActiveJointIndex as s32. PhysicalBodyPart uses this
    //   for the GetActiveJointIndex() != KU8_NO_ACTIVE_JOINT tripwire.
    // ---------------------------------------------------------------------------------------------
    s32 IKBodyPart::GetActiveJointIndex() const
    {
        return static_cast<s32>(mu8ActiveJointIndex);
    }

    // ---------------------------------------------------------------------------------------------
    // FindLeftMostTagPoint @ 0x825E2410
    //   Index of the tag point with the smallest X (left-most). Seed at +100.0; -1 if no tag points.
    //     asm: v3=100.0; for i in [0,GetNumberOfTagPoints()): x = *(maTagPoints[i]) (mPos.x);
    //          if ( x < v3 ) { best=i; v3=x; }
    //   (The shown pseudocode has no per-iteration assert -- GetTagPoint()'s bounds check is provably
    //    in range here and was elided; read directly via maTagPoints[i].GetPosition().GetX() to match.)
    // ---------------------------------------------------------------------------------------------
    s32 IKBodyPart::FindLeftMostTagPoint()
    {
        s32 liLeftMostIndex = -1;            // v1 = -1
        s32 liTagPointIndex = 0;             // v2 = 0
        f32 lfLeftMostPos = 100.0f;          // v3 = 100.0
        if ( mpSpec->GetNumberOfTagPoints() > 0 )
        {
            do
            {
                const f32 lfXDist = maTagPoints[liTagPointIndex].GetPosition().GetX();
                if ( lfXDist < lfLeftMostPos )
                {
                    liLeftMostIndex = liTagPointIndex;
                    lfLeftMostPos = lfXDist;
                }
                ++liTagPointIndex;
            }
            while ( liTagPointIndex < mpSpec->GetNumberOfTagPoints() );
        }
        return liLeftMostIndex;
    }

    // ---------------------------------------------------------------------------------------------
    // FindRightMostTagPoint @ 0x825E24B8
    //   Index of the tag point with the largest X (right-most). Seed at -100.0; -1 if no tag points.
    //   Mirror of FindLeftMostTagPoint with the comparison flipped (x > v3) and seed -100.0.
    // ---------------------------------------------------------------------------------------------
    s32 IKBodyPart::FindRightMostTagPoint()
    {
        s32 liRightMostIndex = -1;           // v1 = -1
        s32 liTagPointIndex = 0;             // v2 = 0
        f32 lfRightMostPos = -100.0f;        // v3 = -100.0
        if ( mpSpec->GetNumberOfTagPoints() > 0 )
        {
            do
            {
                const f32 lfXDist = maTagPoints[liTagPointIndex].GetPosition().GetX();
                if ( lfXDist > lfRightMostPos )
                {
                    liRightMostIndex = liTagPointIndex;
                    lfRightMostPos = lfXDist;
                }
                ++liTagPointIndex;
            }
            while ( liTagPointIndex < mpSpec->GetNumberOfTagPoints() );
        }
        return liRightMostIndex;
    }

    // =============================================================================================
    // CheckForDetachment @0x825C14B0 (209) -- ⭐ 2026-08-14 (walls leg 4). Scan this part's tag
    // points; decide whether the accumulated sensor impulse should detach the part, and hand back
    // the tag index whose joint should hinge. Store for store:
    //   * per tag point i: fold the two sensors' biggest-impulse magnitudes (each sensor's
    //     mPointDisplacement_BiggestImpulseThisFrame.GetPlus() lane, vmaxfp chain) into lvfMaxImpulse;
    //     lfDeform = |tagPos - spec initial pos|^2 - spec detach-threshold^2;
    //     track the LARGEST lfDeform (fsel fold, FP31) and the tag with the SMALLEST lfDeform
    //     among tags that HAVE a joint (spec joint index != 255) -> the hinge candidate;
    //   * if the largest deformation excess <= 0: out = candidate, return false (nothing has
    //     stretched past its detach threshold -- the at-rest early-out);
    //   * asserts :409 (candidate has a joint) / :412 (joint index < spec joint count, streamed);
    //   * band test (only when no candidate OR part type in {1,2,3}): detach iff
    //     KVF_MIN_IMPULSE_FOR_DETACHMENT < maxImpulse <= (IsToughenedPart() ?
    //     KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH : KVF_MAX_IMPULSE_FOR_DETACHMENT).
    // The three thresholds are DYNAMIC-INIT on both consoles; RECOVERED from the PS3 static
    // initializer (__static_init_22): MIN = 500.0, MAX = 5000.0, MAX_TOUGH = 1200.0.
    // =============================================================================================
    // (The three detachment thresholds already live at this TU's top as the REAL namespace
    // VecFloat globals -- 500/5000/1200, X360-initializer-recovered there and INDEPENDENTLY
    // re-derived from the PS3 static initializer this wave: a value cross-witness.)

    bool IKBodyPart::CheckForDetachment(f32 lfImpulse, s32& lriDetachJointIndexOut) const
    {
        s32 liCandidate       = -1;         // v7
        f32 lfSmallestExcess  = 100000.0f;  // v8
        f32 lfLargestExcess   = -100000.0f; // FP31
        f32 lfMaxImpulse      = 0.0f;       // v127 (vspltisw 0 seed)

        const s32 liNumTagPoints = GetNumberOfTagPoints();
        for ( s32 li = 0; li < liNumTagPoints; ++li )
        {
            CGS_ASSERT_AT(li >= 0, "liIndex >= 0", CGS_ARTIST_BRNIKBODYPART_H_FILE, 264);                          // h:264
            CGS_ASSERT_AT(li < liNumTagPoints, "liIndex < GetNumberOfTagPoints()", CGS_ARTIST_BRNIKBODYPART_H_FILE, 257);   // h:257 (the header line ARTIST bakes)

            const TagPoint* lpTag  = GetTagPoint(li);
            const TagPointSpec* lpSpec = const_cast<TagPoint*>(lpTag)->GetSpec();

            const f32 lfImpA = lpTag->GetDeformationSensorA()
                                   ->mPointDisplacement_BiggestImpulseThisFrame.GetPlus();
            const f32 lfImpB = lpTag->GetDeformationSensorB()
                                   ->mPointDisplacement_BiggestImpulseThisFrame.GetPlus();
            f32 lfPair = (lfImpA > lfMaxImpulse) ? lfImpA : lfMaxImpulse;   // vmaxfp fold
            lfMaxImpulse = (lfImpB > lfPair) ? lfImpB : lfPair;

            const Vector3& lrPos     = lpTag->GetPosition();
            const Vector3& lrInitial = lpSpec->GetInitialPosition();
            const f32 lfDx = lrPos.GetX() - lrInitial.GetX();
            const f32 lfDy = lrPos.GetY() - lrInitial.GetY();
            const f32 lfDz = lrPos.GetZ() - lrInitial.GetZ();
            const f32 lfExcess = (lfDx * lfDx + lfDy * lfDy + lfDz * lfDz)
                               - lpSpec->GetDetachThresholdSquared();      // spec +56

            if ( lfExcess > lfLargestExcess )
            {
                lfLargestExcess = lfExcess;                                // the fsel fold
            }
            if ( lfExcess < lfSmallestExcess && lpSpec->GetJointIndex() != -1
                 && static_cast<u8>(lpSpec->GetJointIndex()) != 255u )
            {
                lfSmallestExcess = lfExcess;
                liCandidate = li;
            }
        }

        if ( lfLargestExcess <= 0.0f )   // nothing stretched past its threshold (the at-rest exit)
        {
            lriDetachJointIndexOut = liCandidate;
            return false;
        }

        if ( liCandidate != -1 )
        {
            const TagPointSpec* lpCandSpec =
                const_cast<TagPoint*>(GetTagPoint(liCandidate))->GetSpec();
            CGS_ASSERT_AT(static_cast<u8>(lpCandSpec->GetJointIndex()) != 255u,
                       "liLowestDeformedTagIndex == -1 || GetTagPoint( liLowestDeformedTagIndex )->HasJoint()", CGS_ARTIST_BRNIKBODYPART_H_FILE, 409);   // h:409
            CGS_ASSERT_AT(lpCandSpec->GetJointIndex() < GetNumberOfJoints(),
                       "GetTagPoint( liLowestDeformedTagIndex )->GetJointIndex() < GetNumberOfJoints()", CGS_ARTIST_BRNIKBODYPART_H_FILE, 412);          // h:412
        }
        lriDetachJointIndexOut = liCandidate;

        const f32 lfMaxBand = IsToughenedPart() ? KVF_MAX_IMPULSE_FOR_DETACHMENT_TOUGH.GetFloat()
                                                : KVF_MAX_IMPULSE_FOR_DETACHMENT.GetFloat();

        const s32 liPartType = static_cast<s32>(GetPartType());   // spec +476

        if ( liCandidate == -1 || liPartType == 1 || liPartType == 2 || liPartType == 3 )
        {
            if ( KVF_MIN_IMPULSE_FOR_DETACHMENT.GetFloat() > lfMaxImpulse )
            {
                return false;
            }
            if ( lfMaxImpulse > lfMaxBand )
            {
                return false;
            }
        }

        (void)lfImpulse;   // the X360-dropped trailing scalar (the caller's impulse; unused here)
        return true;
    }

}
}
