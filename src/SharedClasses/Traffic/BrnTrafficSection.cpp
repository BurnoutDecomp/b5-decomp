#include "SharedClasses/Traffic/BrnTrafficSection.h"

#include <cmath>                                          // std::floor (CalcPositionAtParameter)

#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"      // CGS_ASSERT
#include "rw/math/fpu/scalar_operation.h"                   // fpu::Floor<float>
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CGS_ASSERT_STREAM_AT
#include "SharedClasses/Traffic/BrnTrafficHull.h"     // Hull::GetNeighbours (FindNeighbourForRung)
#include "rw/math/vpu/vector3_operation.h"               // operator-, IsZero, Normalize, MultAdd
#define CGS_ARTIST_FILE_BRNTRAFFICSECTION_H "d:\\p4\\b5_main\\burnout\\main\\code\\sharedclasses\\traffic\\BrnTrafficSection.h"

namespace BrnTraffic
{
    namespace
    {
        // CalcParamFromStartParamAndDistanceAlongSection's ship-only fraction clamp,
        // flt_82013F90 / flt_82008984 (0x827102EC / 0x827102FC).
        const f32 KF_LOCAL_PARAM_MIN = 0.001f;
        const f32 KF_LOCAL_PARAM_MAX = 0.99900001f;

        // FindNeighbourForRung's "no neighbour" return (0x82752C98 `li r3, -1` truncated to
        // the u16 return). Distinct from the module's KU_UNKNOWN_NEIGHBOUR (0xFFFE) cache
        // sentinel, which lives in another directory's BrnTrafficConstants.h.
        const u16 KU_NO_NEIGHBOUR = 0xFFFFu;
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section accessor family (@0x821F4B78 / 0x821F4BD8 / 0x821F5068 /
    // 0x82705BC0). Section is homed in BrnTrafficSection.h.
    // -------------------------------------------------------------------------

    // BrnTraffic::Section::GetNumSegments @ 0x821F4B78 is a header-inline member now (BrnTrafficSection.h).

    // BrnTraffic::Section::CalcPositionAtParameter  @ 0x821F4BD8  -> void
    // Interpolate the lane position at the fractional parameter lfParam that lies inside
    // local segment luSegment, from the whole-graph rung table lpaGlobalRungs. The rung pair
    // straddling the segment is lpaGlobalRungs[muRungOffset + luSegment] (A) and the next (B);
    // the section-local fraction is the parameter minus its floor.
    //
    // FLAG (store-for-store VMX): the X360 hand-vectorised inner block is reproduced op for op
    // with the SDK Vector3 helpers (Mult/MultAdd = vmaddfp), NOT re-derived into a named lerp --
    // the 0.5 broadcast and the exact multiply/add/subtract graph are preserved verbatim.
    void Section::CalcPositionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParam,
                                          u32 luSegment, Vector3& lrResult) const
    {
        CGS_ASSERT_AT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 595);
        CGS_ASSERT_AT(luSegment < GetNumSegments(), "luSegment < GetNumSegments()",
                      CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 596);

        // fctidz -> truncate the parameter's first lane toward zero; the segment index must
        // equal that whole part.
        const f32 lfParamScalar = lfParam.GetFloat();
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamScalar),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamScalar,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 597);

        // DWARF BrnTrafficSection.h:599..603 locals: luRungId, lRung0Pt, lRung1Pt, lfSegmentParam.
        const u32 luRungId = muRungOffset + luSegment;
        const VecFloat lfSegmentParam(__vsubfp(lfParam.mV, __vrfim(lfParam.mV)));   // vrfim128 = round toward -inf
        const Vector3 lvHalf(__vcfsx(__vspltisw(1), 1));

        // The rung pair straddling this segment (32-byte LaneRung stride).
        const LaneRung& lrRungA = lpaGlobalRungs[luRungId];
        const LaneRung& lrRungB = lpaGlobalRungs[luRungId + 1];

        const Vector3 lvSpanA = lrRungA.maPoints[1] - lrRungA.maPoints[0];  // vsubfp v10
        const Vector3 lvSpanB = lrRungB.maPoints[1] - lrRungB.maPoints[0];  // vsubfp v9

        // ⚠️ OPERAND ROLES CORRECTED 2026-07-29 (bug class (c): a fused-multiply-add's operands
        // read in the wrong roles). This body used to compute
        //     lvA = MultAdd(spanA, A.p0, half)  ==  spanA * A.p0 + 0.5
        //     lrResult = MultAdd(delta, lvA, frac) == (B-A) * A + frac
        // -- i.e. it MULTIPLIED two positions and ADDED a constant, which is not a geometric
        // operation at all, and it never used `frac` as an interpolation weight. Measured
        // consequence on real shipped lane data: the first lane seat the fly-by took came back
        // with position.y == 0.000000 exactly.
        //
        // The correct roles are pinned by the SIBLING CalcDirectionAtParameter @0x821F4DB8,
        // which loads the SAME four points and computes the SAME two intermediates with the
        // VMX128 `vmaddcfp128 vD, vA, vB` form (vD = vD*vA + vB) -- unambiguously
        // `span * 0.5 + p0`, i.e. the rung MIDPOINT. So:
        //     midpoint = span * 0.5 + p0                (vmaddfp: A=span, C=half,  B=p0)
        //     result   = (midB - midA) * frac + midA    (vmaddfp: A=delta, C=frac, B=midA)
        // Both are the standard midpoint + lerp the lane sampler must produce, and MultAdd's
        // committed contract is MultAdd(a,b,c) == a*b + c.
        const Vector3 lRung0Pt = rw::math::vpu::MultAdd(lvSpanA, lvHalf, lrRungA.maPoints[0]);
        const Vector3 lRung1Pt = rw::math::vpu::MultAdd(lvSpanB, lvHalf, lrRungB.maPoints[0]);

        // vsubfp v0 = B - A ; vmaddfp -> A + frac*(B - A) ; stvx128 -> lResult
        const Vector3 lvDelta = lRung1Pt - lRung0Pt;
        lrResult = rw::math::vpu::MultAdd(lvDelta, Vector3(lfSegmentParam.mV), lRung0Pt);
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section::CalcDirectionAtParameter  @ 0x821F4DB8  -> void
    //
    // The lane's FORWARD direction across local segment luSegment: the normalised vector from
    // the segment's first rung MIDPOINT to its second rung MIDPOINT. It does NOT interpolate by
    // the fractional parameter -- the asm computes no frac at all; lfParam only feeds the
    // "segment matches the truncated parameter" assert (the same one CalcPositionAtParameter
    // fires at line 0x271).
    //
    // ASM walk-through (r22 = this, r21 = lpaGlobalRungs, r29 = luSegment, r20 = &lrDirection):
    //   asserts: lpaGlobalRungs != NULL (:0x26F) / muNumRungs > 0 (:0x170) /
    //            luSegment < GetNumSegments() (:0x270) / "Mismatched segment & param" (:0x271)
    //   r11 = ((*(this+0) /*muRungOffset*/ + luSegment) << 5) + lpaGlobalRungs  -> &rungA
    //   r10 = r11 + 0x20                                                       -> &rungB
    //   v0  = rungA.maPoints[0]   v10 = rungA.maPoints[1]
    //   v13 = rungB.maPoints[0]   v9  = rungB.maPoints[1]
    //   v127 = vcsxwfp128(1,1) == 0.5
    //   v125 = v10 - v0                       ; spanA
    //   v124 = v9  - v13                      ; spanB
    //   vmaddcfp128 v125, v127, v125, v0      ; v125 = v125*v127 + v0  == A midpoint
    //   vmaddcfp128 v124, v127, v124, v13     ; v124 = v124*v127 + v13 == B midpoint
    //   |v125 - v124| vs flt_82001740 -> assert "Zero length rung " (:0x278)
    //   v13 = v124 - v125                     ; B midpoint - A midpoint
    //   vrsqrtefp + 2 Newton-Raphson, vmulfp  ; Normalize(v13)
    //   stvx128 -> lrDirection
    //
    // FLAG (VMX->portable): the rsqrt estimate + two Newton-Raphson refinement steps are the
    //   committed rw::math::vpu::Normalize (exact 1/sqrt) -- numerically tighter than the
    //   console estimate, the same substitution LaneRung::GetRightVector above documents.
    // FLAG (IsZero epsilon): flt_82001740 is an un-valued .rdata float; rw::math::vpu::IsZero's
    //   committed default supplies the small-epsilon test the vandc+vcmpgtfp pair computes.
    //
    // THIS BODY IS WHAT PINNED A REAL BUG IN ITS SIBLING. CalcPositionAtParameter above used
    //   to read the same fused-multiply-add's operands as `span * p0 + 0.5` (position times
    //   position, plus a constant) and never used the fractional weight; the vmaddcfp128 form
    //   here is unambiguously `span * 0.5 + p0` == the rung midpoint. The sibling is corrected
    //   -- see its own note.
    // -------------------------------------------------------------------------
    void Section::CalcDirectionAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParam,
                                           u32 luSegment, Vector3& lrDirection) const
    {
        CGS_ASSERT_AT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 623);
        CGS_ASSERT_AT(luSegment < GetNumSegments(), "luSegment < GetNumSegments()",
                      CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 624);
        const f32 lfParamScalar = lfParam.GetFloat();
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamScalar),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamScalar,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 625);

        const Vector3 lvHalf(__vcfsx(__vspltisw(1), 1));

        const LaneRung& lrRungA = lpaGlobalRungs[muRungOffset + luSegment];
        const LaneRung& lrRungB = lpaGlobalRungs[muRungOffset + luSegment + 1];

        const Vector3 lvSpanA = lrRungA.maPoints[1] - lrRungA.maPoints[0];   // vsubfp128 v125
        const Vector3 lvSpanB = lrRungB.maPoints[1] - lrRungB.maPoints[0];   // vsubfp128 v124

        // vmaddcfp128: vD = vD*vA + vB  -> the two rung midpoints.
        const Vector3 lRung0Pt = rw::math::vpu::MultAdd(lvSpanA, lvHalf, lrRungA.maPoints[0]);
        const Vector3 lRung1Pt = rw::math::vpu::MultAdd(lvSpanB, lvHalf, lrRungB.maPoints[0]);

        CGS_ASSERT_STREAM_AT(!rw::math::vpu::IsZero(lRung0Pt - lRung1Pt), "Zero length rung " << luSegment,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 632);

        lrDirection = rw::math::vpu::Normalize(lRung1Pt - lRung0Pt);
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section::CalcTransformAtParameter  -> void
    //
    // Recovered from the console's TWO-function split:
    //   sub_82219030   -- the LaneRung* overload (this signature). Asserts lpaGlobalRungs,
    //                     resolves the global rung id with GetGlobalRungForSegment, COPIES the
    //                     two 32-byte rungs onto its own stack (`ld`/`std` x4 each) and calls:
    //   sub_82207998   -- the by-value overload that does the arithmetic.
    // Only the outer symbol has callers, so the pair is joined here (a de-inlining split, not
    // two semantics); the inner's own asserts are reproduced in place.
    //
    // THE ARITHMETIC IS NOT A SPLINE. The inner body's assert literals say "DoSplineInterp
    // gave us zero vector for " / "DoSplineInterp gave us invalid vector: " -- the shipped
    // interpolation is straight linear, exactly the sampler CalcPositionAtParameter and
    // CalcDirectionAtParameter above already implement. Walked op for op (r21 = &rungA,
    // r20 = &rungB, v121 = the section-local fraction, v127 = 0.5, r18/r16/r17 = the outs):
    //
    //   0x82207BE4  v123 = rungA.maPoints[1] - rungA.maPoints[0]        spanA
    //   0x82207BE8  v122 = rungB.maPoints[1] - rungB.maPoints[0]        spanB
    //   0x82207BF4  vmaddcfp128 v123, 0.5, v123, A.p0                   midA
    //   0x82207BF8  vmaddcfp128 v122, 0.5, v122, B.p0                   midB
    //   0x82207BFC  v0  = LaneRung::GetRightVector(rungA)
    //   0x82207C08  v13 = LaneRung::GetRightVector(rungB)
    //   0x82207C3C  vmaddcfp128 v126, frac, (v13 - v0), v0              lerped right
    //   0x82207C90  v122 = midB - midA
    //   0x82207CA0  vmaddfp128 v123, v122, frac, v123                   POSITION  -> *out1 (r18)
    //   0x82207CDC  v0 = v126 * rsqrt(|v126|^2)  (2 NR)                 RIGHT     -> *out3 (r17)
    //   0x82207DA4  v0 = v122 * rsqrt(|v122|^2)  (2 NR)                 DIRECTION -> *out2 (r16)
    //   0x82207F38  the direction is re-normalised once more after its validity asserts
    //
    // FLAG (VMX->portable): every rsqrt-estimate + two-Newton-Raphson refinement is the
    // committed rw::math::vpu::Normalize (exact 1/sqrt) -- the same substitution the two
    // samplers above already document. The second (idempotent) re-normalisation of the
    // direction at 0x82207F38 collapses into the first.
    // -------------------------------------------------------------------------
    void Section::CalcTransformAtParameter(const LaneRung* lpaGlobalRungs, VecFloat lfParam,
                                           u32 luSegment, Vector3& lrPosition,
                                           Vector3& lrDirection, Vector3& lrUp) const
    {
        CGS_ASSERT(lpaGlobalRungs != NULL, "lpaGlobalRungs != NULL");

        const s32       liGlobalRung = GetGlobalRungForSegment(lfParam, luSegment);
        const LaneRung& lrRungA      = lpaGlobalRungs[liGlobalRung];
        const LaneRung& lrRungB      = lpaGlobalRungs[liGlobalRung + 1];

        const f32 lfParamScalar = lfParam.GetFloat();
        CGS_ASSERT(luSegment == static_cast<u32>(static_cast<s32>(lfParamScalar)),
                   "Mismatched segment & param values: seg=");

        const Vector3 lvFrac(__vsubfp(lfParam.mV, __vrfim(lfParam.mV)));
        const Vector3 lvHalf(__vcfsx(__vspltisw(1), 1));

        const Vector3 lvSpanA = lrRungA.maPoints[1] - lrRungA.maPoints[0];
        const Vector3 lvSpanB = lrRungB.maPoints[1] - lrRungB.maPoints[0];

        const Vector3 lvMidA = rw::math::vpu::MultAdd(lvSpanA, lvHalf, lrRungA.maPoints[0]);
        const Vector3 lvMidB = rw::math::vpu::MultAdd(lvSpanB, lvHalf, lrRungB.maPoints[0]);

        const Vector3 lvRightA = lrRungA.GetRightVector();
        const Vector3 lvRightB = lrRungB.GetRightVector();
        const Vector3 lvRight  = rw::math::vpu::MultAdd(lvRightB - lvRightA, lvFrac, lvRightA);

        CGS_ASSERT(!rw::math::vpu::IsZero(lvRight), "DoSplineInterp gave us zero vector for ");

        const Vector3 lvDelta = lvMidB - lvMidA;

        lrPosition = rw::math::vpu::MultAdd(lvDelta, lvFrac, lvMidA);
        lrUp       = rw::math::vpu::Normalize(lvRight);

        CGS_ASSERT(!rw::math::vpu::IsZero(lvDelta), "DoSplineInterp gave us zero vector for ");

        lrDirection = rw::math::vpu::Normalize(lvDelta);

        CGS_ASSERT(rw::math::vpu::IsValid(lrDirection),
                   "DoSplineInterp gave us invalid vector: ");
    }

    // BrnTraffic::Section::GetGlobalRungForSegment  @ 0x821F5068  -> int32_t
    // Map a section-local segment index to its whole-graph rung id: muRungOffset + luSegment.
    // The truncated parameter must agree with the segment, the segment must be in range, and
    // the resulting rung id must not run past this section's last rung.
    s32 Section::GetGlobalRungForSegment(VecFloat lfParam, u32 luSegment) const
    {
        // ARTIST 0x821F50C8 / 0x821F5190 (lines 648 / 649): both stream the parameter's float lane (f31, fctidz
        // for the compare) and the second streams the inlined GetNumSegments() (0x821F51F0, muNumRungs - 1).
        const f32 lfParamScalar = lfParam.GetFloat();
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParamScalar),
                             "Mismatched segment & param values: seg=" << luSegment << ", parm=" << lfParamScalar,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 648);

        CGS_ASSERT_STREAM_AT(luSegment < GetNumSegments(),
                             "Out-of-range segment index: luSegment=" << luSegment << ", num segs=" << GetNumSegments()
                                 << ", param=" << lfParamScalar,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 649);

        const s32 liRungId = static_cast<s32>(muRungOffset + luSegment);

        CGS_ASSERT_AT(liRungId <= (static_cast<s32>(GetNumSegments() + muRungOffset) - 1),
                   "liRungId <= ( (int32_t)( GetNumSegments() + muRungOffset ) - 1 )",
                   CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 653);

        return liRungId;
    }

    // BrnTraffic::Section::CalcSignedDistanceAlongSection  @ 0x82705BC0  -> float32_t
    // Signed arc-length from (A) to (B) along this section: the distance of B from the section
    // start minus the distance of A from the section start, so B ahead of A is positive. Both
    // legs share the cumulative rung-length table lpafRungLengths.
    f32 Section::CalcSignedDistanceAlongSection(f32 lfParamA, u32 luSegmentA,
                                                f32 lfParamB, u32 luSegmentB,
                                                const f32* lpafRungLengths) const
    {
        const f32 lfDistB = CalcDistanceAlongSection(lfParamB, luSegmentB, lpafRungLengths);
        const f32 lfDistA = CalcDistanceAlongSection(lfParamA, luSegmentA, lpafRungLengths);
        return lfDistB - lfDistA;
    }

    // BrnTraffic::Section::CalcDistanceAlongSection  @ 0x82705900  -> float32_t
    // Arc-length from the section start to (lfParam, luSegment). The table is SECTION-LOCAL:
    // 0x82705B5C indexes it with luSegment alone, where the LegacySrc body (BrnTrafficSection.h)
    // adds muRungOffset. Its inline caller CalcSignedDistanceAlongSection @0x82705BC0 passes
    // the pointer straight through, so both take Hull::GetRungLengthsForSection's slice.
    f32 Section::CalcDistanceAlongSection(f32 lfParam, u32 luSegment,
                                          const f32* lpafRungLengths) const
    {
        // Locals are DWARF BrnTrafficSection.h:391..395 (luRung, lfLength, lfSegmentLength, lfLocalParam).
        // ARTIST 0x827059A4 / 0x82705A6C stream the failing values; the muNumRungs > 0 assert (:368) is the
        // header-inline GetNumSegments()'s own, hit at 0x82705968 and 0x82705B04.
        CGS_ASSERT_STREAM_AT(lfParam >= 0.0f && lfParam <= static_cast<f32>(GetNumSegments()),
                             "Out-of-range param: " << lfParam << ". Num rungs: " << muNumRungs,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 386);
        CGS_ASSERT_AT(lpafRungLengths != NULL, "lpafCumulativeLengths != NULL",
                      CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 387);
        CGS_ASSERT_STREAM_AT(luSegment == static_cast<u32>(lfParam),
                             "Mismatched segment & param: s=" << luSegment << ", p=" << lfParam,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 388);

        // 0x82705B1C..0x82705B34: the shipped table's last entry must be the section length.
        CGS_ASSERT_AT(lpafRungLengths[GetNumSegments()] == mfLength,
                      "lpafCumulativeLengths[GetNumSegments()] == mfLength", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 389);

        const f32 lfLength        = lpafRungLengths[luSegment];
        const f32 lfSegmentLength = lpafRungLengths[luSegment + 1] - lfLength;
        // DWARF calls rw::math::fpu::Floor<float> (the double-precision fsel floor, 0x82705B74..0x82705BA4).
        const f32 lfLocalParam    = lfParam - rw::math::fpu::Floor(lfParam);

        return lfLocalParam * lfSegmentLength + lfLength;   // 0x82705BAC fmadds
    }

    // BrnTraffic::Section::CalcParamFromStartParamAndDistanceAlongSection  @ 0x8270FF58
    //   -> float32_t (f1), args f1 = lfStartParam, f2 = lfDistanceForward, r6 = the table.
    // LegacySrc counterpart: BrnTrafficSection.h. THREE SHIP DIVERGENCES from it:
    //   * the table is section-local, so the console indexes it with no muRungOffset;
    //   * the forward walk stops one rung earlier (`luRung + 1 < GetNumSegments()`, 0x82710174);
    //   * the local fraction is CLAMPED to [0.001, 0.999] (flt_82013F90 / flt_82008984,
    //     0x827102EC..0x82710304) instead of only asserted about.
    // The asserts' [-0.001, 1.001] window is flt_820BBDD0 / flt_820BBDCC.
    f32 Section::CalcParamFromStartParamAndDistanceAlongSection(
            f32 lfStartParam, f32 lfDistanceForward, const f32* lpafCumulativeLengths) const
    {
        // Locals are DWARF BrnTrafficSection.h:430..445 / :483. Every failure path streams its values, as ARTIST
        // does at 0x82710000 (434), 0x82710204 (459), 0x8271032C (472), 0x8271042C (478), 0x82710528 (498) and
        // 0x82710650 (511); the muNumRungs > 0 asserts (:368) belong to the header-inline GetNumSegments().
        CGS_ASSERT_STREAM_AT(lfStartParam >= 0.0f && lfStartParam < static_cast<f32>(GetNumSegments()),
                             "Out-of-range param: " << lfStartParam << ". Num rungs: " << muNumRungs,
                             CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 434);
        CGS_ASSERT_AT(lpafCumulativeLengths != NULL, "lpafCumulativeLengths != NULL",
                      CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 435);

        // 0x827100BC fctidz + the double-precision Floor idiom at 0x827100E0..0x82710118.
        const u32 luStartRung  = static_cast<u32>(lfStartParam);
        f32 lfLocalParam = lfStartParam - rw::math::fpu::Floor(lfStartParam);

        f32 lfSegmentLength = lpafCumulativeLengths[luStartRung + 1] - lpafCumulativeLengths[luStartRung];
        f32 lfReturnParam;

        if (lfDistanceForward > 0.0f)
        {
            u32 luRung   = luStartRung + 1;
            f32 lfLength = (1.0f - lfLocalParam) * lfSegmentLength;

            while (lfLength < lfDistanceForward)
            {
                if ((luRung + 1) >= GetNumSegments())
                {
                    break;
                }
                lfSegmentLength = lpafCumulativeLengths[luRung + 1] - lpafCumulativeLengths[luRung];
                lfLength += lfSegmentLength;
                ++luRung;
            }

            lfReturnParam = static_cast<f32>(luRung);
            CGS_ASSERT_STREAM_AT(lfReturnParam <= static_cast<f32>(GetNumSegments()),
                                 "Estimation off the end (F): " << lfReturnParam << " vs " << GetNumSegments(),
                                 CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 459);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 460);

            if (lfLength > lfDistanceForward)
            {
                lfLocalParam = (lfLength - lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 466);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, KF_LOCAL_PARAM_MIN, KF_LOCAL_PARAM_MAX);

                lfReturnParam -= lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FNL): " << lfReturnParam << " vs " << GetNumSegments()
                                         << ", luStartRung=" << luStartRung << ", lfDistanceForward=" << lfDistanceForward
                                         << ", lfLength=" << lfLength << ", lfLocalParam=" << lfLocalParam,
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 472);
            }
            else
            {
                lfReturnParam -= KF_LOCAL_PARAM_MIN;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (FL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 478);
            }
        }
        else
        {
            s32 liRung        = static_cast<s32>(luStartRung) - 1;
            f32 lfLength      = lfLocalParam * lfSegmentLength;
            const f32 lfBack  = -lfDistanceForward;

            while (lfLength < lfBack)
            {
                if (liRung < 0)
                {
                    break;
                }
                lfSegmentLength = lpafCumulativeLengths[liRung + 1] - lpafCumulativeLengths[liRung];
                lfLength += lfSegmentLength;
                --liRung;
            }

            lfReturnParam = static_cast<f32>(static_cast<u32>(liRung + 1));
            CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                 "Estimation off the end (B): " << lfReturnParam << " vs " << GetNumSegments(),
                                 CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 498);
            CGS_ASSERT_AT(lfReturnParam >= 0.0f, "lfReturnParam >= 0.0f", CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 499);

            if (lfLength > lfBack)
            {
                lfLocalParam = (lfLength + lfDistanceForward) / lfSegmentLength;
                // -0.001f = 0x820BBDD0, 1.001f = 0x820BBDCC (the window ARTIST compares at 0x827102AC / 0x827102BC).
                CGS_ASSERT_AT(lfLocalParam >= -0.001f && lfLocalParam <= 1.001f,
                              "lfLocalParam >= -0.001f && lfLocalParam <= 1.001f",
                              CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 505);

                lfLocalParam = rw::math::fpu::Clamp(lfLocalParam, KF_LOCAL_PARAM_MIN, KF_LOCAL_PARAM_MAX);

                lfReturnParam += lfLocalParam;
                CGS_ASSERT_STREAM_AT(lfReturnParam < static_cast<f32>(GetNumSegments()),
                                     "Estimation off the end (BL): " << lfReturnParam << " vs " << GetNumSegments(),
                                     CGS_ARTIST_FILE_BRNTRAFFICSECTION_H, 511);
            }
        }

        return lfReturnParam;
    }

    // BrnTraffic::Section::FindNeighbourForRung  @ 0x82752B70  -> uint16_t
    // The first neighbour record whose shared rung span covers luRung on the given side, as an
    // index into the hull's neighbour array, or 0xFFFF when the side has none. Callers:
    // WorldMap::WalkLaneLeft, UpdateParams_UpdateNeighbours, UpdateParams_UpdatePlan.
    //
    // SHIP DIVERGENCE from the LegacySrc twin: that version starts
    // the E_RIGHT scan at muNeighbourOffset + muLeftNeighbourCount. The console does not --
    // 0x82752C4C loads muNeighbourOffset once and 0x82752C54 adds only the per-side COUNT, so
    // both sides scan from the same base. Kept as the console has it.
    u16 Section::FindNeighbourForRung(u32 luRung, Side leSide, const Hull* lpHull) const
    {
        static const char KAC_ARTIST_SOURCE_FILE[] = "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Traffic/BrnTrafficSection.cpp";
        CGS_ASSERT_AT(static_cast<u32>(leSide) < E_SIDE_COUNT, "(uint32_t)leSide < E_SIDE_COUNT",
                      KAC_ARTIST_SOURCE_FILE, 170);
        CGS_ASSERT_AT(luRung <= muNumRungs, "luRung <= muNumRungs", KAC_ARTIST_SOURCE_FILE, 172);
        CGS_ASSERT_AT(lpHull != NULL, "lpHull", KAC_ARTIST_SOURCE_FILE, 173);

        u32 luNeighbourCount;
        if (leSide == E_RIGHT)
            luNeighbourCount = muRightNeighbourCount;
        else
            luNeighbourCount = muLeftNeighbourCount;

        if (luNeighbourCount == 0)
        {
            return KU_NO_NEIGHBOUR;
        }

        const Neighbour* lpaNeighbours = lpHull->GetNeighbours();
        const u32 luMaxNeighbour = muNeighbourOffset + luNeighbourCount;

        for (u32 luNeighbour = muNeighbourOffset; luNeighbour < luMaxNeighbour; ++luNeighbour)
        {
            const Neighbour& lrNeighbour = lpaNeighbours[luNeighbour];

            if (luRung >= lrNeighbour.muOurStartRung &&
                luRung < static_cast<u32>(lrNeighbour.muOurStartRung + lrNeighbour.muSharedLength))
            {
                return static_cast<u16>(luNeighbour);
            }
        }

        return KU_NO_NEIGHBOUR;
    }

    // -------------------------------------------------------------------------
    // BrnTraffic::Section::FindNextStopLineIndex  @ 0x82752A38   (DWARF :118)
    //
    // Two passes over this section's slice of the hull stop-line table. Pass one just
    // asks "is there one at all ahead of us"; pass two picks the NEAREST one ahead.
    // Returns the HULL-WIDE index (muStopLineOffset + local), so it feeds
    // Hull::GetStopLine and HullRuntime::IsStoplineRed unchanged.
    // -------------------------------------------------------------------------
    const u32 Section::FindNextStopLineIndex(f32 lfParamAlong, const Hull* lpOwningHull) const
    {
        const u16 luParamFixed = StopLine::ConvertToFixed(lfParamAlong);   // 0x82752A4C

        // 0x82752A74..0x82752AC0 -- any stop line at all ahead of us?
        for (u32 luStopLine = 0; luStopLine < muNumStopLines; ++luStopLine)
        {
            const StopLine* lpStopLine = lpOwningHull->GetStopLine(muStopLineOffset + luStopLine);
            if (lpStopLine->GetParameterAlongSection() <= luParamFixed)
            {
                continue;
            }
            // 0x82752AD0 -- 255 is the sentinel, so a stop line that lands on it is unusable.
            if (muStopLineOffset + luStopLine == KU_INVALID_STOPLINE)
            {
                break;
            }

            // 0x82752AF8..0x82752B60 -- nearest one ahead (smallest param strictly greater).
            u32 luOutStopline = KU_INVALID_STOPLINE;
            u16 luNearestLine = 0xFFFFu;
            for (u32 luTestStopline = 0; luTestStopline < muNumStopLines; ++luTestStopline)
            {
                const StopLine* lpStopLine = lpOwningHull->GetStopLine(muStopLineOffset + luTestStopline);
                if (lpStopLine->GetParameterAlongSection() > luParamFixed
                    && lpStopLine->GetParameterAlongSection() < luNearestLine)
                {
                    luNearestLine = lpStopLine->GetParameterAlongSection();
                    luOutStopline = muStopLineOffset + luTestStopline;
                }
            }
            return luOutStopline;
        }

        return KU_INVALID_STOPLINE;
    }
}

#undef CGS_ARTIST_FILE_BRNTRAFFICSECTION_H
