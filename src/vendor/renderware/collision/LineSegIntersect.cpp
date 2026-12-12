#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "vendor/renderware/collision/TriangleVolume.hpp"
#include "vendor/renderware/collision/GPInstance.hpp"   // TriangleNearestPointRegion (7-param, GPTriangle.cpp)
#include "vendor/renderware/collision/CollisionVolume.hpp"    // SphereVolume / BoxVolume (stage (b) kernels)
#include "vendor/renderware/collision/CapsuleVolume.hpp"      // CapsuleVolume (stage (b) kernel)
#include "vendor/renderware/collision/CylinderVolume.hpp"     // CylinderVolume (stage (c) kernel)
#include "vendor/renderware/collision/AALineClipper.hpp"      // AALineClipper (the fat cylinder's torus clip)
#include "vendor/renderware/collision/LineSegKernelMath.hpp"  // the kernels' console rounding (stage (b))

#include <xtl.h>
#include <xboxmath.h>
#include <cfloat>
#include <cmath>     // sqrt, fabs, powf
#include <cstring>   // memcpy (bit-exact float constant)

// ===========================================================================
// rw::collision line-segment testers -- reconstructed from
// BURNOUT_X360_ARTIST.XEX (dedicated VMX pass).
//
//   rw::collision::FatTriangleLineSegIntersect   @ 0x82BBAD98
//   rw::collision::SolveQuarticRoots             @ 0x82BACA30
//   rw::collision::rwcSphereLineSegIntersect     @ 0x82BA81D8   (wave 2)
//   rw::collision::rwcCylinderLineSegIntersect   @ 0x82BAF8A0   (wave 2)
//   rw::collision::rwcTorusLineSegIntersect      @ 0x82BADAB0   (wave 2)
//   rw::collision::ThinTriangleLineSegIntersect  @ 0x82BB9EB8   (wave 2)
//   rw::collision::TriangleLineSegIntersect      @ 0x82BBB7B8   (wave 2)
//   rw::collision::rwcPlaneLineSegIntersect      @ 0x82BA8818   (2026-09-25, FX-FOLLOWUPS stage (b))
//   rw::collision::SphereVolume::LineSegIntersect  @ 0x82BA82C8 (2026-09-25, stage (b) -- at the foot)
//   rw::collision::BoxVolume::LineSegIntersect     @ 0x82BA9478 (2026-09-25, stage (b) -- at the foot)
//   rw::collision::CapsuleVolume::LineSegIntersect @ 0x82BAFCF8 (2026-09-25, stage (b) -- at the foot)
//   rw::collision::CylinderVolume::ThinLineSegIntersect @ 0x82BADCE0 (2026-09-28, owner's list L2, stage (c))
//   rw::collision::CylinderVolume::FatLineSegIntersect  @ 0x82BAEB10 (2026-09-28, stage (c))
//   rw::collision::CylinderVolume::LineSegIntersect     @ 0x82BAF688 (2026-09-28, stage (c): the dispatcher)
// The stage (b) / (c) bodies do NOT follow the lowering note below: they round per instruction
// (LineSegKernelMath.hpp, scratch ROUNDING_RULE.md) and keep all four lanes.
//
// Every hand-vectorised body is lowered to portable scalar maths per the
// committed Feature / FeatureEdge / AALineClipper precedent; branch polarity,
// early-outs, loop structure and every caller-visible store are preserved.
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    // dot3 of the xyz lanes (vmsum3fp128).
    inline f32 Dot3(const Vec4& a, const Vec4& b)
    {
        return a.x * b.x + a.y * b.y + a.z * b.z;
    }

    // vsubfp / vaddfp: per-lane a -/+ b.
    inline Vec4 Sub(const Vec4& a, const Vec4& b)
    {
        Vec4 r;
        r.x = a.x - b.x;
        r.y = a.y - b.y;
        r.z = a.z - b.z;
        r.w = a.w - b.w;
        return r;
    }

    inline Vec4 Add(const Vec4& a, const Vec4& b)
    {
        Vec4 r;
        r.x = a.x + b.x;
        r.y = a.y + b.y;
        r.z = a.z + b.z;
        r.w = a.w + b.w;
        return r;
    }

    // vmulfp128 against a splat: per-lane a * s.
    inline Vec4 Scale(const Vec4& a, f32 s)
    {
        Vec4 r;
        r.x = a.x * s;
        r.y = a.y * s;
        r.z = a.z * s;
        r.w = a.w * s;
        return r;
    }

    // vmaddfp against a splat multiplier: per-lane a*s + b.
    inline Vec4 MaddScalar(const Vec4& a, f32 s, const Vec4& b)
    {
        Vec4 r;
        r.x = a.x * s + b.x;
        r.y = a.y * s + b.y;
        r.z = a.z * s + b.z;
        r.w = a.w * s + b.w;
        return r;
    }

    // Cross product via the VMX two-permute idiom; the residue w lane is
    // exactly 0.
    inline Vec4 Cross(const Vec4& a, const Vec4& b)
    {
        Vec4 r;
        r.x = a.y * b.z - a.z * b.y;
        r.y = a.z * b.x - a.x * b.z;
        r.z = a.x * b.y - a.y * b.x;
        r.w = a.w * b.w - a.w * b.w;
        return r;
    }

    // Assemble a row from four lanes (the asm's stack-built rows / the
    // vmrghw-interleaved (u, v, ...) parameter stores).
    inline Vec4 MakeVec4(f32 x, f32 y, f32 z, f32 w)
    {
        Vec4 r;
        r.x = x;
        r.y = y;
        r.z = z;
        r.w = w;
        return r;
    }

    // Bit-exact float constant (the epsilon below is a subnormal).
    inline f32 F32FromBits(u32 luBits)
    {
        f32 lfValue;
        std::memcpy(&lfValue, &luBits, sizeof(lfValue));
        return lfValue;
    }

}

// flt_82180A24: raw 0x00200000 == 2^-128 (subnormal). The "effectively
// parallel / degenerate direction" threshold of every fat test below
// (Hex-Rays: COERCE_FLOAT(0x200000)). Initialised via the bit pattern to keep
// it exact; every consumer reads it at call time.
static const f32 KF_PARALLEL_EPSILON_BITS = F32FromBits(0x00200000u);

// ===========================================================================
// rw::collision::FatTriangleLineSegIntersect @ 0x82BBAD98
//
// X360 register map (__fastcall + VMX128 vector args):
//   r3 = lpResult                    f1 = afFatness
//   v1 = aLineStart   v2 = aLineDelta   v3 = aV0   v4 = aV1   v5 = aV2
//
// rodata (all values attested by the extract):
//   flt_82001CC0 = 0.0f    flt_82001C98 = 1.0f    flt_820037C8 = -1.0f
//   flt_82180A24 = raw 0x00200000 (2^-128 subnormal) -- parallel epsilon
//
// Algorithm (fully decoded from the asm):
//   1. Fat Moller-Trumbore prism rejection: det = dot(E1, cross(D,E2)); the
//      u*det / v*det / (u+v)*det interval tests are widened by
//      fatness * L1(pvec|qvec) and run against |det| with a folded sign.
//   2. If not parallel (|det| > 2^-128): slide the start onto the fat plane
//      offset by fatness toward the approach side; a hit whose u/v (at the
//      shifted start) lie inside the face is a face hit; otherwise advance
//      the segment start to that plane crossing and shorten the remaining
//      delta.
//   3. Classify the (possibly advanced) start against the triangle's nearest
//      feature (helper @ 0x82BBA748): inside the fat surface -> immediate
//      hit; face region -> plane hit with side-dependent normal flip; else
//      walk the vertex-sphere / edge-cylinder Voronoi regions for at most 5
//      steps, migrating across cap planes via deferred-division Fractions.
//
// Result block side effects (offsets attested by the r30-relative stores):
//   lineParam (+0x40) is zeroed up front, then written on the offset-plane
//   advance and accumulated by the walk -- INCLUDING on the t'>1 reject path.
//   normal (+0x20) is an INPUT (caller-seeded unit plane normal) before it is
//   overwritten. The two finalize paths that store an unnormalised normal and
//   immediately overwrite it are collapsed to the final store (the committed
//   volume.cpp precedent for redundant re-stores).
//
// VMX lowering notes: vrefp + 2x Newton-Raphson -> exact 1/x; vrsqrtefp + 2x
// NR -> exact 1/sqrt; cntlzw/extrwi feature==k bit tricks + fcfid ->
// (feature == k) ? 1.0f : 0.0f; srawi+addze signed /2 on non-negative values
// -> plain integer /2.
// ===========================================================================
namespace fatmath
{
    inline f32 Dot3(const rw::math::vpu::Vector3& a,const rw::math::vpu::Vector3& b) { return __vmsum3fp(a.mV,b.mV).x; }
    inline rw::math::vpu::Vector3 Sub(const rw::math::vpu::Vector3& a,const rw::math::vpu::Vector3& b) { return rw::math::vpu::Vector3(__vsubfp(a.mV,b.mV)); }
    inline rw::math::vpu::Vector3 Add(const rw::math::vpu::Vector3& a,const rw::math::vpu::Vector3& b) { return rw::math::vpu::Vector3(__vaddfp(a.mV,b.mV)); }
    inline rw::math::vpu::Vector3 Scale(const rw::math::vpu::Vector3& a,f32 s) { const __vector4 v={s,s,s,s};return rw::math::vpu::Vector3(__vmulfp(a.mV,v)); }
    inline rw::math::vpu::Vector3 MaddScalar(const rw::math::vpu::Vector3& a,f32 s,const rw::math::vpu::Vector3& b) { const __vector4 v={s,s,s,s};return rw::math::vpu::Vector3(__vmaddfp(a.mV,v,b.mV)); }
    inline rw::math::vpu::Vector3 Cross(const rw::math::vpu::Vector3& a,const rw::math::vpu::Vector3& b) { return rw::math::vpu::Vector3(__vpermwi(__vnmsubfp(__vpermwi(a.mV,0x63),b.mV,__vmulfp(a.mV,__vpermwi(b.mV,0x63))),0x63)); }
    inline rw::math::vpu::Vector3 Make(f32 x,f32 y,f32 z,f32 w) { const __vector4 v={x,y,z,w};return rw::math::vpu::Vector3(v); }
}

s32 FatTriangleLineSegIntersect(VolumeLineSegIntersectResult* lpResult,
                                rw::math::vpu::Vector3 aLineStart,
                                rw::math::vpu::Vector3 aLineDelta,
                                rw::math::vpu::Vector3 aV0,
                                rw::math::vpu::Vector3 aV1,
                                rw::math::vpu::Vector3 aV2,
                                f32  afFatness)
{
    // ---- prism rejection ---------------------------------------------------
    // stfs f31, 0x40(r30): the line parameter accumulates from zero.
    lpResult->lineParam = 0.0f;                                // flt_82001CC0

    const rw::math::vpu::Vector3 lvEdge1 = fatmath::Sub(aV1, aV0);                        // vsubfp128 v124
    const rw::math::vpu::Vector3 lvEdge2 = fatmath::Sub(aV2, aV0);                        // vsubfp128 v122
    rw::math::vpu::Vector3 lvStartRel = fatmath::Sub(aLineStart, aV0);                    // vsubfp128 v0

    // pvec = delta x edge2 (vpermwi128 0x63 / vmulfp128 / vnmsubfp / vpermwi128).
    const rw::math::vpu::Vector3 lvPVec = fatmath::Cross(aLineDelta, lvEdge2);            // v10
    // det = dot3(edge1, pvec) (vmsum3fp128 v12, v124, v10).
    const f32 lfDet = fatmath::Dot3(lvEdge1, lvPVec);

    // Fold the determinant sign: sign = +/-1 (flt_82001C98 / flt_820037C8);
    // all interval tests below run against |det|.
    f32 lfSign   = 1.0f;                                       // f0
    f32 lfAbsDet = lfDet;                                      // f3
    if (lfDet < 0.0f)                                          // fcmpu / bge
    {
        lfAbsDet = -lfDet;                                     // fneg
        lfSign   = -1.0f;
    }
    Fraction lDist;                                            // var_190
    lDist.num = lfSign;                                        // stfs f0, var_190

    // Plane rejection against the caller-seeded unit normal (lvx128 v7, r0, r29):
    // start more than fatness behind the approach side -> miss.
    const rw::math::vpu::Vector3 lvPlaneNormal = lpResult->normal;
    if (fatmath::Dot3(lvPlaneNormal, lvStartRel) * lfSign < -afFatness) // fmuls / fcmpu / blt
    {
        return 0;
    }

    // u*det interval, widened by fatness * L1(pvec) (vandc sign-strip; the
    // fadds chain sums (|y| + |z|) + |x| in that order).
    const f32 lfUDet = fatmath::Dot3(lvStartRel, lvPVec) * lfSign;                     // v145[0]
    const f32 lfMarginU =
        ((std::fabs(lvPVec.mV.y) + std::fabs(lvPVec.mV.z)) + std::fabs(lvPVec.mV.x)) * afFatness;
    if (lfUDet < -lfMarginU)
    {
        return 0;
    }
    if (lfUDet > lfMarginU + lfAbsDet)
    {
        return 0;
    }

    // qvec = edge1 x delta (NOT delta x edge1 -- the polarity rides on lfSign).
    const rw::math::vpu::Vector3 lvQVec = fatmath::Cross(lvEdge1, aLineDelta);            // v8
    const f32 lfVDet = fatmath::Dot3(lvStartRel, lvQVec) * lfSign;                     // v147[0]
    const f32 lfMarginV =
        ((std::fabs(lvQVec.mV.y) + std::fabs(lvQVec.mV.z)) + std::fabs(lvQVec.mV.x)) * afFatness;
    if (lfVDet < -lfMarginV)
    {
        return 0;
    }
    if (lfVDet > lfMarginV + lfAbsDet)
    {
        return 0;
    }
    // (u+v)*det against the summed margins.
    if (lfVDet + lfUDet > (lfMarginU + lfMarginV) + lfAbsDet)
    {
        return 0;
    }

    rw::math::vpu::Vector3 lvCurDelta = aLineDelta;   // var_150 (seeded by the prologue stvx128 v2)

    // ---- offset-plane stage (only when the segment is not parallel) --------
    if (lfAbsDet > KF_PARALLEL_EPSILON_BITS)                   // fcmpu f3 / ble
    {
        // detNormal = edge2 x edge1, oriented so dot3(delta, detNormal) == det.
        const rw::math::vpu::Vector3 lvDetNormal = fatmath::Cross(lvEdge2, lvEdge1);      // v11 -> vpermwi -> v13
        // Slide the start onto the plane offset by fatness toward the approach
        // side (vmulfp128 normal * splat(sign*fatness); vsubfp).
        const rw::math::vpu::Vector3 lvShifted = fatmath::Sub(lvStartRel, fatmath::Scale(lvPlaneNormal, lfSign * afFatness));
        // t*|det| = -(dot3(shifted, detNormal) * sign).
        const f32 lfTNum = -(fatmath::Dot3(lvShifted, lvDetNormal) * lfSign);          // f12
        if (lfTNum > lfAbsDet)      // crossing beyond the segment end -> miss
        {
            return 0;
        }
        if (lfTNum >= 0.0f)         // blt skips the whole stage (start behind the plane)
        {
            // 1/|det|: vrefp estimate + two vnmsubfp/vmaddfp Newton-Raphson
            // steps (@ 0x82BBAFE4..0x82BBB00C), rendered exact.
            const f32 lfRecipAbsDet = linemath::RefinedRecip(lfAbsDet);
            const f32 lfUShift = fatmath::Dot3(lvShifted, lvPVec) * lfSign;            // v71
            const f32 lfT = lfRecipAbsDet * lfTNum;                           // v73
            // stfs f12, 0(r28): stored even when the face test below fails.
            lpResult->lineParam = lfT;

            if (lfUShift >= 0.0f && lfUShift <= lfAbsDet)
            {
                const f32 lfVShift = fatmath::Dot3(lvShifted, lvQVec) * lfSign;        // v75
                if (lfVShift >= 0.0f && lfVShift + lfUShift <= lfAbsDet)
                {
                    // Face hit on the fat offset plane.
                    lpResult->position = fatmath::MaddScalar(aLineDelta, lfT, aLineStart);
                    lpResult->normal   = fatmath::Scale(lpResult->normal, lfSign);   // flip toward approach
                    lpResult->volParam = fatmath::Make(lfRecipAbsDet * lfUShift,
                                                  lfRecipAbsDet * lfVShift,
                                                  0.0f, 0.0f);              // r30+0x30
                    return 1;
                }
            }
            // Clamp: advance the start to the offset-plane crossing and keep
            // only the remaining fraction of the segment.
            lvStartRel = fatmath::MaddScalar(aLineDelta, lfT, lvStartRel);   // vmaddfp v0
            lvCurDelta = fatmath::Scale(aLineDelta, 1.0f - lfT);             // vmulfp128 -> var_150
        }
    }

    // ---- nearest-feature stage ----------------------------------------------
    rw::math::vpu::Vector3 lvPoint = fatmath::Add(lvStartRel, aV0);   // vaddfp128 v1 -> var_1A0 (current point)
    rw::math::vpu::Vector3 lvFocus;                          // var_160: nearest point, later the sphere centre
    f32 lfNearU = 0.0f;                    // var_188
    f32 lfNearV = 0.0f;                    // var_178
    s32 liFeature = TriangleNearestPointRegion(&lvFocus, &lfNearU, &lfNearV,
                                               lvPoint, aV0, aV1, aV2);   // bl loc_82BBA748 (7 params:
                                               // the callee writes f0/f4-f13, never f3 -- there is NO
                                               // plane-distance side channel; see the face arm below)

    const rw::math::vpu::Vector3 lvToPoint = fatmath::Sub(lvPoint, lvFocus);              // vsubfp v0 = v1 - v0
    const f32 lfDistSq  = fatmath::Dot3(lvToPoint, lvToPoint);          // vmsum3fp128 -> var_170
    const f32 lfDepthSq = linemath::ScalarMadd(afFatness, afFatness, -lfDistSq);    // fmsubs
    if (lfDepthSq > 0.0f)
    {
        // The (possibly advanced) start already sits inside the fat surface.
        lpResult->position = lvPoint;                                     // r30+0x10
        lpResult->volParam = fatmath::Make(lfNearU, lfNearV, lfDepthSq, 0.0f); // r30+0x30
        // vrsqrtefp + two Newton-Raphson steps (@ 0x82BBB198..0x82BBB1B8),
        // rendered exact.
        lpResult->normal = fatmath::Scale(lvToPoint, linemath::RefinedRsqrt(lfDistSq));  // r29
        return 1;
    }
    if (liFeature == 6)
    {
        // Face region: keep the caller's plane normal, flipped to the point's
        // side of the plane (the classifier's f3 signed distance).
        lpResult->position = lvPoint;                          // stvx128 v1, r30, 0x10
        // The console's `fcmpu f3, f31 / bge` at 0x82BBB1D4 compares f3 -- which is THIS
        // function's own |det| (lfAbsDet, staged at 0x82BBAE30/0x82BBAE44; the callee never
        // writes f3) -- against 0.0. |det| >= 0 always, so the flip arm below never fires;
        // it is kept in the console's shape rather than deleted (2026-08-18 wave Q5 fix).
        if (lfAbsDet < 0.0f)                                   // fcmpu f3, f31 / bge
        {
            lpResult->normal = fatmath::Scale(lpResult->normal, -1.0f); // flt_820037C8 broadcast
        }
        lpResult->volParam = fatmath::Make(lfNearU, lfNearV, 0.0f, 0.0f);
        return 1;
    }

    // ---- vertex-sphere / edge-cylinder Voronoi walk (at most 5 steps, r27) --
    s32 liStepsLeft = 5;
    for (;;)
    {
        --liStepsLeft;                                         // addi r27, r27, -1
        s32 liHitCode;                                         // r3 of the primitive test

        if (liFeature <= 2)
        {
            // ===== vertex: sphere of radius fatness centred on lvFocus =====
            liHitCode = rwcSphereLineSegIntersect(&lDist, &lvPoint, &lvCurDelta,
                                                  &lvFocus, afFatness);
            if (liHitCode < 0)
            {
                return 0;
            }

            // The two triangle edges leaving this vertex (cmplwi r31, 1 dispatch).
            rw::math::vpu::Vector3 lvEdgeA;
            rw::math::vpu::Vector3 lvEdgeB;
            if (liFeature < 1)
            {
                lvEdgeA = lvEdge1;
                lvEdgeB = lvEdge2;
            }
            else if (liFeature == 1)
            {
                lvEdgeA = fatmath::Sub(aV0, aV1);
                lvEdgeB = fatmath::Sub(aV2, aV1);
            }
            else
            {
                lvEdgeA = fatmath::Sub(aV0, aV2);
                lvEdgeB = fatmath::Sub(aV1, aV2);
            }

            // Voronoi migration: if the segment leaves the vertex region across
            // an edge cap-plane no later than the sphere hit, that edge takes
            // over. Fractions compare cross-multiplied (no division yet).
            Fraction lCandidate;                               // var_180
            lCandidate.den = fatmath::Dot3(lvCurDelta, lvEdgeA);        // v152
            if (lCandidate.den > KF_PARALLEL_EPSILON_BITS)
            {
                lCandidate.num = fatmath::Dot3(fatmath::Sub(lvFocus, lvPoint), lvEdgeA);   // v158
                if (lCandidate.num > 0.0f
                    && (liHitCode == 0
                        || lCandidate.den * lDist.num >= lCandidate.num * lDist.den))
                {
                    liHitCode = (liFeature + 6) / 2;   // srawi+addze: 0,1 -> 3; 2 -> 4
                    lDist = lCandidate;                // 8-byte ld/std Fraction copy
                }
            }
            lCandidate.den = fatmath::Dot3(lvCurDelta, lvEdgeB);        // v157
            if (lCandidate.den > KF_PARALLEL_EPSILON_BITS)
            {
                lCandidate.num = fatmath::Dot3(fatmath::Sub(lvFocus, lvPoint), lvEdgeB);   // v155
                if (lCandidate.num > 0.0f
                    && (liHitCode == 0
                        || lCandidate.den * lDist.num >= lCandidate.num * lDist.den))
                {
                    liHitCode = (liFeature + 9) / 2;   // 0 -> 4; 1,2 -> 5
                    lDist = lCandidate;
                }
            }

            if (liHitCode == 0)
            {
                return 0;
            }
            if (liHitCode <= 2)
            {
                // Direct hit on the vertex sphere: finalize.
                const f32 lfLocalT = lDist.num / lDist.den;                 // fdivs
                lpResult->lineParam = lpResult->lineParam + lfLocalT;       // fadds accumulate
                const rw::math::vpu::Vector3 lvHit = fatmath::MaddScalar(lvCurDelta, lfLocalT, lvPoint);   // vmaddfp v12
                lpResult->position = lvHit;                                 // r30+0x10
                // (hit - centre) / fatness: vrefp + two Newton-Raphson steps
                // (@ 0x82BBB5E8..0x82BBB648), rendered exact. |hit-centre| is
                // the sphere radius, so this is the unit normal.
                lpResult->normal = fatmath::Scale(fatmath::Sub(lvHit, lvFocus), linemath::RefinedRecip(afFatness));   // r29
                // (u,v) = the vertex's barycentric corner (cntlzw/extrwi + fcfid).
                lpResult->volParam = fatmath::Make((liFeature == 1) ? 1.0f : 0.0f,
                                              (liFeature == 2) ? 1.0f : 0.0f,
                                              0.0f, 0.0f);                  // r30+0x30
                return 1;
            }
            liFeature = liHitCode;   // migrated onto an edge -> advance below
        }
        else
        {
            // ===== edge: infinite cylinder of radius fatness around the edge =====
            rw::math::vpu::Vector3 lvAxis;
            rw::math::vpu::Vector3 lvBase;
            if (liFeature == 3)
            {
                lvAxis = lvEdge1;
                lvBase = aV0;
            }
            else if (liFeature == 4)
            {
                lvAxis = lvEdge2;
                lvBase = aV0;
            }
            else
            {
                lvAxis = fatmath::Sub(aV2, aV1);
                lvBase = aV1;
            }
            lvFocus = lvBase;                                  // stvx128 v3 -> var_160
            const f32 lfAxisLenSq = fatmath::Dot3(lvAxis, lvAxis);      // vmsum3fp128 -> var_120

            liHitCode = rwcCylinderLineSegIntersect(&lDist, lfAxisLenSq, afFatness,
                                                    0, 0,      // li r6/r7, 0: abInvert=0, abIgnoreInside=0
                                                    lvPoint, lvCurDelta, lvBase, lvAxis);
            if (liHitCode < 0)
            {
                return 0;
            }

            const f32 lfAxisDen = fatmath::Dot3(lvCurDelta, lvAxis);    // v154
            Fraction lCandidate;                               // var_180
            bool lbMigratedFar = false;

            lCandidate.den = lfAxisDen;
            if (lfAxisDen > KF_PARALLEL_EPSILON_BITS)
            {
                // Far cap: does the segment leave through the plane at base+axis
                // no later than the cylinder hit?
                const rw::math::vpu::Vector3 lvFarEnd = fatmath::Add(lvFocus, lvAxis);    // vaddfp128 v0
                lCandidate.num = fatmath::Dot3(fatmath::Sub(lvFarEnd, lvPoint), lvAxis);   // v156
                if (lCandidate.num > 0.0f
                    && (liHitCode == 0
                        || lCandidate.den * lDist.num >= lCandidate.num * lDist.den))
                {
                    // The far vertex takes over. NOTE: this path skips the
                    // liHitCode==0 rejection below (b loc_82BBB510).
                    lvFocus = lvFarEnd;                        // stvx128 v10 -> var_160
                    liFeature = liFeature / 2;                 // srawi+addze: 3->1, 4->2, 5->2
                    lDist = lCandidate;
                    lbMigratedFar = true;
                }
            }
            if (!lbMigratedFar)
            {
                // Near cap (axis direction negated: fmuls f0, f0, f28).
                const f32 lfNegDen = lfAxisDen * -1.0f;
                lCandidate.den = lfNegDen;
                if (lfNegDen > KF_PARALLEL_EPSILON_BITS)
                {
                    lCandidate.num = fatmath::Dot3(fatmath::Sub(lvPoint, lvFocus), lvAxis);   // v151[0]
                    if (lCandidate.num > 0.0f
                        && (liHitCode == 0
                            || lDist.num * lfNegDen >= lCandidate.num * lDist.den))
                    {
                        liHitCode = 1;                         // li r3, 1
                        liFeature = (liFeature - 3) / 2;       // 3,4 -> 0; 5 -> 1
                        lDist = lCandidate;
                    }
                }
                if (liHitCode == 0)
                {
                    return 0;
                }
            }

            if (liFeature > 2)
            {
                // Direct hit on the edge cylinder: finalize.
                const f32 lfLocalT = lDist.num / lDist.den;                 // fdivs
                lpResult->lineParam = lpResult->lineParam + lfLocalT;       // fadds accumulate
                const rw::math::vpu::Vector3 lvHit = fatmath::MaddScalar(lvCurDelta, lfLocalT, lvPoint);   // vmaddfp v12
                // Axial parameter of the hit along the edge; both reciprocals
                // (1/lenSq, 1/fatness) are vrefp + two interleaved Newton-
                // Raphson steps (@ 0x82BBB6D8..0x82BBB714), rendered exact.
                const f32 lfEdgeLenSq = fatmath::Dot3(lvAxis, lvAxis);   // vmsum3fp128 v9 (recomputed)
                const f32 lfS = fatmath::Dot3(fatmath::Sub(lvHit, lvFocus), lvAxis) * (linemath::RefinedRecip(lfEdgeLenSq));
                const rw::math::vpu::Vector3 lvAxisPoint = fatmath::MaddScalar(lvAxis, lfS, lvFocus);   // vmaddfp128 v10
                lpResult->normal = fatmath::Scale(fatmath::Sub(lvHit, lvAxisPoint), linemath::RefinedRecip(afFatness));   // r29
                lpResult->position = lvHit;                    // stvx128 v12, r30, 0x10
                // Barycentric (u,v) from the axial parameter, per edge id.
                if (liFeature == 3)
                {
                    lpResult->volParam = fatmath::Make(lfS, 0.0f, 0.0f, 0.0f);
                }
                else if (liFeature == 4)
                {
                    lpResult->volParam = fatmath::Make(0.0f, lfS, 0.0f, 0.0f);
                }
                else
                {
                    lpResult->volParam = fatmath::Make(1.0f - lfS, lfS, 0.0f, 0.0f);
                }
                return 1;
            }
            // migrated onto a vertex -> advance below
        }

        // ===== advance the walk start by the pending fraction (loc_82BBB518) =====
        const f32 lfLocalT = lDist.num / lDist.den;            // fdivs -> var_188
        const rw::math::vpu::Vector3 lvNewPoint = fatmath::MaddScalar(lvCurDelta, lfLocalT, lvPoint);   // vmaddfp v1
        // Fold the local fraction into the whole-segment parameter -- stored
        // BEFORE the t'>1 rejection (the asm stores through r28 either way).
        lpResult->lineParam = (1.0f - lpResult->lineParam) * lfLocalT
                            + lpResult->lineParam;             // fmadds / stfs 0(r28)
        lvPoint    = lvNewPoint;                               // stvx128 v1 -> var_1A0
        lvCurDelta = fatmath::Scale(lvCurDelta, 1.0f - lfLocalT);       // vmulfp128 -> var_150
        if (lfLocalT > 1.0f)                                   // fcmpu f0, f29 / bgt
        {
            return 0;
        }
        if (liStepsLeft == 0)   // budget exhausted: report the walked state as a hit
        {
            return 1;          // b loc_82BBB790
        }
    }
}

// ===========================================================================
// rw::collision::SolveQuarticRoots @ 0x82BACA30
// Sole caller: rw::collision::rwcTorusLineSegIntersect (pending).
//
// Damped Newton-Raphson search for one real root of the quartic
//     f(x) = c4*x^4 + c3*x^3 + c2*x^2 + c1*x + c0
// with lafCoefficients[k] = coefficient of x^k (the pre-scaled derivative
// coefficients 4*c4 / 3*c3 / 2*c2 come from the prologue fmuls).
//
// The X360 body is hand-vectorised: each iteration evaluates f(x) and f'(x)
// by inlining the VMX128 vectorised powf FIVE times (exponents 2/3/4 for f,
// then 2/3 for f'), each instance broadcasting the scalar iterate x from the
// stack (lvlx + vspltw) and folding the result back into lane 0. The Newton
// update itself is plain scalar FPU (fdivs / fnmsubs). Per the dedicated-VMX
// pass rules the powf estimate+refine pipeline (vandc sign strip; vlogefp +
// minimax refinement from the unk_82014AC0..AF0 coefficient rows; vrfim/
// vexptefp128 scale; vrefp reciprocal for the negative path; the vcmpeqfp/
// vcmpgtfp/vrfiz + vsel ANSI-specials network) is rendered as the
// mathematically equivalent scalar powf -- the special cases it encodes are
// exactly ANSI powf semantics, so scalar powf is faithful for every input.
//
// Per iteration i (damping factor (50 - i) * 0.02, i.e. 1.0 on the first step
// decaying to 0.02 on the last):
//     x <- x - damping * f(x) / f'(x)                (fdivs / fnmsubs)
// The loop-back test (fcmpu cr6 / bgt) uses the residual evaluated at the
// PRE-update x, so the returned root always carries one extra damped step
// beyond the iterate whose residual passed. That asymmetry is preserved.
// ===========================================================================

namespace
{
    // .rdata scalar constants (values attested by the Hex-Rays literals for
    // the labelled loads in the prologue/epilogue):
    const f32 KF_INITIAL_ROOT     = 0.0f;                    // flt_82001CC0
    const f32 KF_HUGE_RESIDUAL    = FLT_MAX;           // flt_821802D8 (FLT_MAX)
    const f64 KD_ENTRY_GUARD      = 3.402823466385289e38;    // dbl_82180398
    const f32 KF_RESIDUAL_EPSILON = 1.0e-6f;                 // flt_820AD47C
    const f32 KF_ACCEPT_EPSILON   = 0.001f;                  // flt_82013F90
    const f32 KF_DAMPING_SLOPE    = 0.02f;                   // flt_82005574
    const f32 KF_ITERATION_SPAN   = 50.0f;                   // flt_820138DC
    const f32 KF_TWO              = 2.0f;                    // flt_82001D9C
    const f32 KF_THREE            = 3.0f;                    // flt_82004270
    const f32 KF_FOUR             = 4.0f;                    // flt_82004EF4
    const s32 KI_MAX_ITERATIONS   = 50;                      // cmpwi cr6, r7, 0x32

    // The retail sequence is the XDK VMX128 XMVectorPow, including its
    // log/exp polynomial, estimates, refinements and special-value selects.
    inline f32 VmxPowF(f32 base, f32 exponent)
    {
        const __vector4 x={base,base,base,base}, y={exponent,exponent,exponent,exponent};
        return XMVectorPow(x,y).x;
    }
    inline __vector4 QuarticSplat(f32 value)
    { const __vector4 v={value,value,value,value}; return v; }
}

RwBool SolveQuarticRoots(f32 lafCoefficients[5], f32& arRoot)
{
    const f32 lfC4 = lafCoefficients[4];   // lfs f9, 0x10(r3)
    const f32 lfC3 = lafCoefficients[3];   // lfs f8, 0xC(r3)
    const f32 lfC2 = lafCoefficients[2];   // lfs f7, 8(r3)
    const f32 lfC1 = lafCoefficients[1];   // lfs f10, 4(r3)

    // Derivative coefficients, pre-scaled once in the prologue (fmuls f4/f3/f2).
    const f32 lfDerivC3 = lfC4 * KF_FOUR;   // 4*c4
    const f32 lfDerivC2 = lfC3 * KF_THREE;  // 3*c3
    const f32 lfDerivC1 = lfC2 * KF_TWO;    // 2*c2

    f32 lfRoot      = KF_INITIAL_ROOT;      // stfs f0, var_16C -- the iterate slot
    f32 lfResidual  = KF_HUGE_RESIDUAL;     // f11 seed: forces the accept test false
                                            // if the loop never runs
    s32 liConverged = 0;                    // r11
    s32 liIteration = 0;                    // r7

    // fabs(dbl_82180398) > 1e-6: a constant-true guard in the original (the
    // compiler could not fold the memory loads). Kept for control-flow parity.
    if (fabs(KD_ENTRY_GUARD) > static_cast<f64>(KF_RESIDUAL_EPSILON))
    {
        while (liIteration < KI_MAX_ITERATIONS)     // cmpwi/bge at loc_82BACAEC
        {
            // Five inlined VMX powf instances, in asm order (exponent stores
            // to var_170): x^2, x^3, x^4 for f, then x^2, x^3 for f'.
            const f32 lfX2      = VmxPowF(lfRoot, KF_TWO);
            const f32 lfX3      = VmxPowF(lfRoot, KF_THREE);
            const f32 lfX4      = VmxPowF(lfRoot, KF_FOUR);
            const f32 lfDerivX2 = VmxPowF(lfRoot, KF_TWO);
            const f32 lfDerivX3 = VmxPowF(lfRoot, KF_THREE);

            // f(x) fold (lane 0 of the vector chain, stored to var_50):
            //   vmulfp128 v8 = x^3 * c3
            //   vmaddfp   v8 = x^4 * c4 + v8
            //   vmaddfp   v8 = x^2 * c2 + v8
            //   vaddfp    v8 += c1*x   (c1*x precomputed by fmuls into var_70)
            //   vaddfp    v8 += c0     (var_B0)
            __vector4 value = __vmulfp(QuarticSplat(lfX3),QuarticSplat(lfC3));
            value = __vmaddfp(QuarticSplat(lfX4),QuarticSplat(lfC4),value);
            value = __vmaddfp(QuarticSplat(lfX2),QuarticSplat(lfC2),value);
            const f32 linear = lfC1 * lfRoot;
            value = __vaddfp(value,QuarticSplat(linear));
            value = __vaddfp(value,QuarticSplat(lafCoefficients[0]));
            lfResidual = value.x;

            // f'(x) fold (stored to var_30):
            //   vmulfp128 v11 = x^2 * 3c3
            //   vmaddfp   v0  = x^3 * 4c4 + v11
            //   vaddfp    v0 += 2c2*x  (precomputed by fmuls into var_60)
            //   vaddfp    v0 += c1     (var_E0)
            __vector4 slope = __vmulfp(QuarticSplat(lfDerivX2),QuarticSplat(lfDerivC2));
            slope = __vmaddfp(QuarticSplat(lfDerivX3),QuarticSplat(lfDerivC3),slope);
            const f32 linearSlope = lfDerivC1 * lfRoot;
            slope = __vaddfp(slope,QuarticSplat(linearSlope));
            slope = __vaddfp(slope,QuarticSplat(lfC1));
            const f32 lfSlope = slope.x;

            // Damping uses the PRE-increment iteration index (extsw/fcfid of
            // the old r7): 1.0 on iteration 0, 0.02 on iteration 49.
            const f32 lfDamping =
                (KF_ITERATION_SPAN - static_cast<f32>(liIteration)) * KF_DAMPING_SLOPE;
            ++liIteration;                          // addi r7, r7, 1

            const f32 lfStep = lfResidual / lfSlope;        // fdivs f29, f11, f29
            lfRoot = linemath::ScalarNmsub(lfDamping, lfStep, lfRoot);           // fnmsubs f0, f30, f29, f0

            // Loop-back: bgt cr6 on |f(pre-update x)| > 1e-6 (fabs/fcmpu were
            // issued before the update; the branch polarity is preserved).
            if (!(fabsf(lfResidual) > KF_RESIDUAL_EPSILON))
            {
                break;
            }
        }
    }

    arRoot = lfRoot;                                // stfs f0, 0(r4)

    if (fabsf(lfResidual) < KF_ACCEPT_EPSILON)      // fabs f13, f11 / fcmpu
    {
        liConverged = 1;                            // li r11, 1
    }
    return liConverged;                             // mr r3, r11
}

// ===========================================================================
// rw::collision::rwcSphereLineSegIntersect @ 0x82BA81D8
//
// X360 register map (__fastcall):
//   r3 = lpDist   r4 = lpLineStart   r5 = lpLineDelta   r6 = lpCentre
//   f1 = afRadius
//
// rodata: flt_82001CC0 = 0.0f    flt_82001C98 = 1.0f
//
// Deferred-division near-root sphere test. toCentre = centre - start; a
// start strictly inside the sphere -> immediate hit t = 0/1. Otherwise
// require the segment to approach (dot(toCentre, delta) > 0, else -1), form
// the |delta|^2-scaled discriminant
//     disc = |delta|^2 * radius^2 - |cross(toCentre, delta)|^2
// (negative -> the infinite line misses), reject a near root past the
// segment end (proj - |delta|^2 > 0 with its square beyond disc), and return
// the near root as the Fraction (proj - sqrt(disc)) / |delta|^2.
//
// ROUNDING (owner's list 2026-09-27, lane L2 -- the wave-2 scalar lowering rounded every product and sum):
// vmsum3fp128 is linemath::Dot3 (rule 1, one rounding of the f64 sum); the vpermwi128 0x63 / vmulfp128 /
// vnmsubfp / vpermwi128 idiom @ 0x82BA8250..0x82BA8270 is linemath::Cross(toCentre, aLineDelta) (its
// vnmsubfp difference rounded ONCE, rule 3); fmsubs f11,f12,f0,f11 (fD = fA*fC - fB, multiplier SECOND)
// = deltaLenSq*radiusSq - crossSq, ONE rounding (rule 3). Branch
// polarity is preserved exactly, including the unordered (NaN) direction of
// every fcmpu, via the !(...) forms below (the SolveQuarticRoots loop-back
// precedent).
// ===========================================================================
s32 rwcSphereLineSegIntersect(Fraction* lpDist,
                              const rw::math::vpu::Vector3* lpLineStart,
                              const rw::math::vpu::Vector3* lpLineDelta,
                              const rw::math::vpu::Vector3* lpCentre,
                              f32 afRadius)
{
    // ARTIST 0x82BA81E8-0x82BA827C uses the Vector3 subtract, dot and cross
    // operations, extracting the scalar dot products for the fraction tests.
    const rw::math::vpu::Vector3 toCentre = Subtract(*lpCentre, *lpLineStart);
    const f32 radiusSquare = afRadius * afRadius;
    const f32 distanceSquare = Dot(toCentre, toCentre).GetFloat();
    // No DecFIGS body. ARTIST 0x82BA8218 and 0x82BA82B4 feed the same
    // numerator store at 0x82BA82B8 with zero or the calculated result.
    f32 numerator;
    if (distanceSquare < radiusSquare)
    {
        numerator = 0.0f; // 0x82001CC0
        // 0x82001C98
        lpDist->den = 1.0f;
    }
    else
    {
        const rw::math::vpu::Vector3 delta = *lpLineDelta;
        const f32 projection = Dot(toCentre, delta).GetFloat();
        if (!(projection > 0.0f)) return -1; // 0x82001CC0
        const f32 deltaSquare = Dot(delta, delta).GetFloat();
        const rw::math::vpu::Vector3 cross = Cross(toCentre, delta);
        const f32 crossSquare = Dot(cross, cross).GetFloat();
        const f32 discriminant = deltaSquare * radiusSquare - crossSquare;
        if (discriminant < 0.0f) return 0; // 0x82001CC0
        const f32 remaining = projection - deltaSquare;
        if (remaining > 0.0f && remaining * remaining > discriminant) return 0; // 0x82001CC0
        lpDist->den = deltaSquare;
        numerator = projection - static_cast<f32>(std::sqrt(discriminant));
    }
    lpDist->num = numerator;
    return 1;
}

// ===========================================================================
// rw::collision::rwcPlaneLineSegIntersect @ 0x82BA8818 (29 insns) -- canonical rwccore.h (LegacySrc)
//     `int32_t rwcPlaneLineSegIntersect(Fraction *dist, float32_t orig_i, float32_t seg_i, float32_t sign,
//                                       float32_t disp)`
// LANDED 2026-09-25 (crash parity FX-FOLLOWUPS stage (b)): BoxVolume::LineSegIntersect's slab / face test. The PS3
// DecFIGS twin (0xDD49E4) is the same test.
//   0x82BA8818  num = orig*sign - disp (fmsubs f0, f1, f3, f4: ONE rounding)
//   0x82BA8824  NOT > 0.0 (flt_82001CC0; a NaN included): on or past the plane -> {0.0, 1.0 (flt_82001C98)}, 1
//   0x82BA8844  den = -(seg*sign) (fmuls ; fneg); num and den stored
//   0x82BA885C  den < flt_821801B0 (0x00200000, 2^-128) -> -1
//   0x82BA8868  den < num * 2^-128 (fmuls) -> -1
//   0x82BA8870  num < den -> 1 (`bltlr`), else 0
// ===========================================================================
static const f32 KF_PLANE_LINE_EPSILON = (FLT_MIN * 0.25f);   // flt_821801B0 == 0x00200000 (subnormal, exact)

s32 rwcPlaneLineSegIntersect(Fraction* lpDist, f32 afOrig, f32 afSeg, f32 afSign, f32 afDisp)
{
    const f32 lfNum = linemath::ScalarMadd(afOrig, afSign, -afDisp);     // fmsubs f0, f1, f3, f4
    if (!(lfNum > 0.0f))                                      // fcmpu f0, 0.0 ; bgt @0x82BA8828
    {
        lpDist->num = 0.0f;                                   // stfs f13 (flt_82001CC0)
        lpDist->den = 1.0f;                                   // stfs f0  (flt_82001C98)
        return 1;
    }
    const f32 lfDen = -(afSeg * afSign);                      // fmuls f13, f2, f3 ; fneg f13
    lpDist->num = lfNum;                                      // stfs f0, 0(r3)
    lpDist->den = lfDen;                                      // stfs f13, 4(r3)
    if (lfDen < KF_PLANE_LINE_EPSILON)                        // blt @0x82BA8860
    {
        return -1;
    }
    if (lfDen < lfNum * KF_PLANE_LINE_EPSILON)                // fmuls ; blt @0x82BA886C
    {
        return -1;
    }
    return (lfNum < lfDen) ? 1 : 0;                           // bltlr @0x82BA8878
}

// ===========================================================================
// rw::collision::rwcCylinderLineSegIntersect @ 0x82BAF8A0
//
// X360 register map (__fastcall; the vector InParams ride in VMX v1..v4, the
// two scalar floats in f1/f2 shadowing the r4/r5 GPR slots, so the flags
// land in r6/r7 -- exactly the two integers the asm tests):
//   r3 = lpDist         f1 = afAxisLengthSq   f2 = afRadius
//   r6 = abInvert       r7 = abIgnoreInside
//   v1 = aLineStart(orig)  v2 = aLineDelta(seg)  v3 = aBase(center)  v4 = aAxis
//
// rodata: flt_82001CC0 = 0.0f  flt_82001C98 = 1.0f  flt_820037C8 = -1.0f
//
// INFINITE cylinder of radius `radius` around (base, axis), everything
// |axis|^2-scaled so no normalisation is needed. With toBase = base - start:
//   radialSq(t) = |cross(toBase - t*delta, axis)|^2
//               = crossBaseSq - 2t*proj + t^2*crossDeltaSq,
//   proj         = dot3(cross(toBase, axis), cross(delta, axis)),
//   hit when radialSq(t) = |axis|^2 * r^2, i.e.
//   t = (proj -/+ sqrt(disc)) / crossDeltaSq,
//   disc = crossDeltaSq*|axis|^2*r^2 + proj^2 - crossDeltaSq*crossBaseSq.
// abIgnoreInside suppresses the radially-inside immediate accept (t = 0/1);
// abInvert selects the FAR root (exit surface, sign -1, only when the exit
// lies strictly inside the segment) and drops the receding-line -1 abort.
//
// ROUNDING (owner's list 2026-09-27, lane L2): both crosses are the two-permute idiom -> linemath::Cross
// (vnmsubfp, rule 3); vmsum3fp128 -> linemath::Dot3 (rule 1). Scalar tail: fmuls f13,f10,f13 (rounded) /
// fmsubs f13,f11,f11,f13 / fmadds f13,f10,f0,f13 (each ONE rounding, rule 3) build the discriminant in exactly
// the order below; fnmsubs f0,f13,f0,f11 (fD = -(fA*fC - fB)) = proj - sign*sqrt(disc).
// Branch polarity (incl. the unordered direction of every fcmpu) is
// preserved via the !(...) forms.
// STUCK: XDK still schedules the cold constants differently at 0x82BAF8E8-0x82BAF8F4
// and lays out the miss and far-root blocks differently at 0x82BAF95C-0x82BAF9C4.
// ===========================================================================
s32 rwcCylinderLineSegIntersect(Fraction* lpDist, f32 afAxisLengthSq, f32 afRadius,
                                u32 abInvert, u32 abIgnoreInside,
                                rw::math::vpu::Vector3 aLineStart,
                                rw::math::vpu::Vector3 aLineDelta,
                                rw::math::vpu::Vector3 aBase,
                                rw::math::vpu::Vector3 aAxis)
{
    using namespace rw::math::vpu;
    // No DecFIGS body. ARTIST 0x82BAF8A0-0x82BAF8D0 forms Cross(base - start, axis)
    // and its squared length, then compares the full unsigned flags at 0x82BAF8DC/0x82BAF908.
    const Vector3 relative = Subtract(aBase, aLineStart);
    const f32 radiusLimit = (afAxisLengthSq * afRadius) * afRadius;
    const Vector3 cross0 = Cross(relative, aAxis);
    const f32 distanceSquare = Dot(cross0, cross0).GetFloat();
    // Both hit paths feed the numerator store at 0x82BAF99C.
    f32 numerator;
    if (distanceSquare < radiusLimit && !abIgnoreInside)
    {
        lpDist->den = 1.0f; // ARTIST 0x82001C98
        numerator = 0.0f; // ARTIST 0x82001CC0
    }
    else
    {
        const Vector3 crossDelta = Cross(aLineDelta, aAxis);
        const f32 projection = Dot(cross0, crossDelta).GetFloat();
        if (!abInvert && !(projection > 0.0f)) return -1; // ARTIST 0x82001CC0
        const f32 deltaSquare = Dot(crossDelta, crossDelta).GetFloat();
        const f32 product = deltaSquare * distanceSquare;
        const f32 first = projection * projection - product;
        const f32 discriminant = deltaSquare * radiusLimit + first;
        if (discriminant < 0.0f) return 0; // ARTIST 0x82001CC0
        const f32 remaining = projection - deltaSquare;
        // ARTIST's accepted near/far paths load the sign at 0x82BAF98C/0x82BAF9C0.
        f32 sign;
        if (!abInvert)
        {
            if (!(remaining < 0.0f) && !(remaining * remaining < discriminant)) return 0; // ARTIST 0x82001CC0
            sign = 1.0f; // ARTIST 0x82001C98
        }
        else
        {
            if (!(remaining < 0.0f) || !(remaining * remaining > discriminant)) return 0; // ARTIST 0x82001CC0
            sign = -1.0f; // ARTIST 0x820037C8
        }
        const f32 root = static_cast<f32>(std::sqrt(discriminant));
        lpDist->den = deltaSquare;
        numerator = projection - root * sign;
    }
    lpDist->num = numerator;
    return 1;
}

// ===========================================================================
// rw::collision::rwcTorusLineSegIntersect @ 0x82BADAB0
// Sole caller of SolveQuarticRoots (above).
//
// X360 register map (__fastcall):
//   r3 = &arDist   v1 = aLineStart(orig)   v2 = aLineDir(dir)
//   f1 = afMajorRadius   f2 = afMinorRadius
//
// rodata (all valued): flt_82001CC0 = 0.0f, flt_82004EF4 = 4.0f,
//   flt_82001D9C = 2.0f, flt_82004C88 = 8.0f.
//
// Torus centred at the local origin with its axis along local z (the vspltw
// v1/v2 lane-2 broadcasts), major radius R = f1, minor radius r = f2. For
// q(t) = orig + t*dir the implicit surface
//   (|q|^2 - (R^2 + r^2))^2 - 4R^2(r^2 - qz^2) = 0
// expands to the quartic sum(c[k] t^k) with (od = orig.dir, dd = dir.dir,
// oo = orig.orig, C0 = oo - (R^2 + r^2), G0 = r^2 - origZ^2):
//   c4 = dd^2
//   c3 = 4*od*dd
//   c2 = 4*od^2 + 2*C0*dd + 4R^2*dirZ^2
//   c1 = 4*C0*od + 8R^2*origZ*dirZ          <- the KF_EIGHT confirmation
//   c0 = C0^2 - 4R^2*G0
// The coefficients feed the damped-Newton SolveQuarticRoots with &arDist as
// the root slot (mr r4, r3); the return is the solver's converged flag
// normalised to 0/1 (cntlzw/extrwi/xori == `!= 0`).
//
// VMX lowering notes: the body is pure coefficient assembly -- vmsum3fp128
// dot folds (-> Dot3) plus splat/stack round-trips that carry SCALARS through
// vector registers; all are lowered to scalars. Every fmuls/fadds/fsubs/
// fmadds/fmsubs association below transcribes the asm order exactly. The only
// caller-visible stores are *r3 (the up-front 0.0f seed and SolveQuarticRoots'
// unconditional root write) -- both preserved.
// ===========================================================================

namespace
{
    // flt_82004C88 -- the 8R^2 factor of the quartic's linear term (label
    // valued twice in the committed tree: BrnBehaviourGameplayExternal.cpp
    // "flt_82004C88 = 8.0f" and SDKs/EATech/eajobs/detail.cpp
    // "flt_82004C88 == 8.0"; independently forced by the torus expansion).
    const f32 KF_EIGHT = 8.0f;
}

s32 rwcTorusLineSegIntersect(f32& arDist,          // r3
                             rw::math::vpu::Vector3 aLineStart,      // v1 (canonical `orig`)
                             rw::math::vpu::Vector3 aLineDir,        // v2 (canonical `dir`)
                             f32 afMajorRadius,    // f1
                             f32 afMinorRadius)    // f2
{
    // stfs f11(flt_82001CC0), 0(r4): the root slot is seeded 0.0f up front
    // (caller-visible; SolveQuarticRoots overwrites it unconditionally).
    arDist = 0.0f;

    const f32 lfMajorSq = afMajorRadius * afMajorRadius;   // fmuls f13, f1, f1
    const f32 lfMinorSq = afMinorRadius * afMinorRadius;   // fmuls f12, f2, f2

    const f32 lfOD = fatmath::Dot3(aLineStart, aLineDir);    // vmsum3fp128 v11 -> var_50
    const f32 lfDD = fatmath::Dot3(aLineDir, aLineDir);      // vmsum3fp128 v10 -> var_20
    const f32 lfOO = fatmath::Dot3(aLineStart, aLineStart);  // vmsum3fp128 v12

    const f32 lfOrigZ = aLineStart.mV.z;               // vspltw v0, v1, 2
    const f32 lfDirZ  = aLineDir.mV.z;                 // vspltw v13, v2, 2

    // C0 = oo - (r^2 + R^2)  (fadds f10, f12, f13 -> var_80 splat ; vsubfp v12).
    const f32 lfC0 = lfOO - (lfMinorSq + lfMajorSq);
    // G0 = r^2 - origZ^2  (vmulfp128 v10, v0, v0 -> var_80 ; fsubs f13, f12, f13).
    const __vector4 zrow = {lfOrigZ,lfOrigZ,lfOrigZ,lfOrigZ};
    const f32 lfG0 = lfMinorSq - __vmulfp(zrow,zrow).x;

    const f32 lfFourMajorSq  = lfMajorSq * KF_FOUR;    // fmuls f11, f13, f0  (4R^2)
    const f32 lfEightMajorSq = lfMajorSq * KF_EIGHT;   // fmuls f13, f13, f10 (8R^2)

    // Quartic coefficients c[k] of t^k, ordered exactly as SolveQuarticRoots'
    // lafCoefficients[5] expects (asm store order: [0] var_40, [4] var_30,
    // [3] var_34, [1] var_3C, [2] var_38).
    f32 lafCoefficients[5];

    // c0 = C0*C0 - G0*4R^2
    // (vmulfp128 v0, v12, v0 -> var_50 ; fmsubs f10, f13, f13, f10).
    lafCoefficients[0] = linemath::ScalarMadd(lfC0, lfC0, -(lfG0 * lfFourMajorSq));

    // c1 = (C0*od)*4 + (dirZ*8R^2)*origZ
    // (vmulfp128 v11, v13, v11 ; vmulfp128 v0, v11, v0 -> var_40 = f9 ;
    //  fmuls f10, f13, f12 ; fmadds f10, f10, f0, f9 -> var_8C).
    const __vector4 dz = {lfDirZ,lfDirZ,lfDirZ,lfDirZ};
    const __vector4 oz = {lfOrigZ,lfOrigZ,lfOrigZ,lfOrigZ};
    const __vector4 eight = {lfEightMajorSq,lfEightMajorSq,lfEightMajorSq,lfEightMajorSq};
    const f32 zProduct = __vmulfp(__vmulfp(dz,eight),oz).x;
    lafCoefficients[1] = linemath::ScalarMadd(lfC0 * lfOD, KF_FOUR, zProduct);

    // c2 = (od*od)*4 + (C0*dd)*2 + (dirZ*4R^2)*dirZ
    // (fmuls f9, f12, f12 ; fmuls f10, f13, f11 ; fmuls f13, f10, f13(2.0) ;
    //  fmadds f0, f9, f0(4.0), f13 ; vmulfp128 v0, v13, v0 ;
    //  vmulfp128 v0, v0, v13 ; fadds f0, f0, f13).
    const __vector4 four = {lfFourMajorSq,lfFourMajorSq,lfFourMajorSq,lfFourMajorSq};
    const f32 zSquaredProduct = __vmulfp(__vmulfp(dz,four),dz).x;
    const f32 otherTerms = linemath::ScalarMadd(lfOD * lfOD, KF_FOUR, (lfC0 * lfDD) * KF_TWO);
    const __vector4 zPart={zSquaredProduct,zSquaredProduct,zSquaredProduct,zSquaredProduct};
    const __vector4 other={otherTerms,otherTerms,otherTerms,otherTerms};
    lafCoefficients[2] = __vaddfp(other,zPart).x;

    // c3 = (od*dd)*4  (fmuls f12, f12, f11 ; fmuls f12, f12, f0 -> var_34).
    lafCoefficients[3] = (lfOD * lfDD) * KF_FOUR;

    // c4 = dd*dd  (fmuls f13, f11, f11 -> var_30).
    lafCoefficients[4] = lfDD * lfDD;

    // bl SolveQuarticRoots (r3 = &coefficients, r4 = the original r3 = &dist);
    // cntlzw/extrwi/xori normalise the converged flag to exactly 0/1.
    return SolveQuarticRoots(lafCoefficients, arDist) != 0;
}

// ===========================================================================
// rw::collision::ThinTriangleLineSegIntersect @ 0x82BB9EB8
//
// rodata (all values attested by the extract's literals):
//   flt_8200D5F0 = 0.0000000099999999  == 1.0e-8f   (backface/degeneracy gate)
//   flt_82180AA4 = -0.0000099999997    == -1.0e-5f  (relative tolerance factor)
//   flt_82001CC0 = 0.0f                             (volParam z lane)
//
// VMX lowering notes: both cross products are the committed two-permute
// idiom; vmsum3fp128 == Dot3; 1/det is vrefp + TWO vnmsubfp/vmaddfp Newton-
// Raphson steps (@ 0x82BB9FCC..0x82BB9FE8), rendered exact per the wave-1
// precedent. The final position is vmaddfp v0, v2, v1, v0 == delta * splat(t)
// + start, where the t splat is lvlx'd back from the just-stored lineParam
// field (identical value).
//
// Caller-visible store contract (preserved exactly): lineParam (+0x40)
// receives the RAW t*det dot BEFORE the t interval test -- a miss on that
// final test still leaves t*det in the caller's lineParam field. On a hit it
// is overwritten with t, then volParam (+0x30) = (u, v, 0, 0) and position
// (+0x10) are stored. normal (+0x20) is never touched here.
// ===========================================================================

// flt_8200D5F0: the one-sided determinant gate. det <= 1e-8 rejects backfacing
// AND near-parallel segments in one compare (no fabs -- the test is one-sided).
static const f32 KF_THIN_DET_EPSILON = 1.0e-8f;

// flt_82180AA4: the relative interval tolerance factor. Multiplied by the
// (positive) determinant it widens every barycentric interval test by
// det*1e-5 on both sides: low bound = det * -1e-5, high bound = det - low.
static const f32 KF_THIN_TOLERANCE = -1.0e-5f;

s32 ThinTriangleLineSegIntersect(VolumeLineSegIntersectResult* lpResult,
                                 rw::math::vpu::Vector3 aLineStart,
                                 rw::math::vpu::Vector3 aLineDelta,
                                 rw::math::vpu::Vector3 aV0,
                                 rw::math::vpu::Vector3 aV1,
                                 rw::math::vpu::Vector3 aV2)
{
    using namespace rw::math::vpu;
    // No DecFIGS body. ARTIST 0x82BB9EB8-0x82BB9EDC supplies the two edges,
    // first Cross and determinant Dot, and 0x82BB9EFC-0x82BB9F6C supplies
    // the start offset and the remaining cross/dot products.
    const Vector3 e2 = Subtract(aV2, aV0);
    const Vector3 e1 = Subtract(aV1, aV0);
    const Vector3 q = Cross(aLineDelta, e2);
    const f32 det = Dot(e1, q).GetFloat();
    if (!(det > 1.0e-8f)) return 0; // ARTIST 0x8200D5F0
    const Vector3 tvec = Subtract(aLineStart, aV0);
    const f32 lower = det * -1.0e-5f; // ARTIST 0x82180AA4
    const f32 upper = det - lower;
    const f32 u = Dot(tvec, q).GetFloat();
    if (u < lower || u > upper) return 0;
    const Vector3 q2 = Cross(tvec, e1);
    const f32 v = Dot(aLineDelta, q2).GetFloat();
    if (v < lower || v + u > upper) return 0;
    lpResult->lineParam = Dot(e2, q2).GetFloat();
    if (lpResult->lineParam < lower || lpResult->lineParam > upper) return 0;
    // ARTIST 0x82BB9FD4-0x82BB9FE4 expands Reciprocal's two Newton steps.
    const f32 inv = Reciprocal(VecFloat(det)).GetFloat();
    lpResult->lineParam *= inv;
    // Load the normalised parameter at 0x82BB9FF8 and hold the position
    // computed at 0x82BBA018 across the volume-parameter store.
    // Statement order: the position is written before the volume parameter. ARTIST's two index registers for the final
    // stvx128 pair (li r7,0x30 at 0x82BB9FB4, li r8,0x10 at 0x82BB9FC4) come out in this order only when the position
    // store is the first of the two (the other order swaps the two li); the stores themselves are unchanged.
    const VecFloat time(lpResult->lineParam);
    lpResult->position = MultAdd(aLineDelta, Vector3(time.mV), aLineStart);
    lpResult->volParam = Vector3(inv * u, inv * v, 0.0f); // ARTIST 0x82001CC0
    return 1;
}

// ===========================================================================
// rw::collision::TriangleLineSegIntersect @ 0x82BBB7B8
// Called by: rw::collision::TriangleKDTreeProcedural::LineIntersectionQueryThis,
//            rw::collision::TriangleVolume::LineSegIntersect (both pending).
//
// rodata: flt_82001CC0 = 0.0f (the fatness == 0 dispatch compare).
//
// VMX lowering notes: the prologue's v125/v126/v127 saves are the callee-
// saved VMX128 bank spill (keeping V0/V1/V2 across the calls); they lower to
// ordinary by-value parameters. The unit-normal block is emitted TWICE by the
// compiler (thin-hit path @ 0x82BBB818, fat prologue @ 0x82BBB884) with
// identical instructions; it is factored into the TU-local helper below. Its
// vrsqrtefp + TWO Newton-Raphson steps are rendered exact; no zero guard is
// emitted (degenerate triangles propagate INF exactly as the console does in
// this scalar form). The fat-hit position pull-back is a splat(fatness)
// vmulfp128 + vsubfp over all four lanes.
// ===========================================================================

namespace
{
    // The unit geometric normal of (V0, V1, V2): normalize(Cross(V0-V1, V0-V2)).
    // Emitted twice inline on the X360 (see the lowering notes above); the
    // subtraction ORDER (V0 - V1, V0 - V2) is the asm's.
    inline __vector4 TriangleUnitNormal(const rw::math::vpu::Vector3& p0,
                                        const rw::math::vpu::Vector3& p1,
                                        const rw::math::vpu::Vector3& p2)
    {
        const __vector4 e2 = __vsubfp(p0.mV, p2.mV);
        const __vector4 e1 = __vsubfp(p0.mV, p1.mV);
        const __vector4 cross = __vpermwi(__vnmsubfp(__vpermwi(e1, 0x63), e2,
            __vmulfp(e1, __vpermwi(e2, 0x63))), 0x63);
        const __vector4 square = __vmsum3fp(cross, cross);
        const __vector4 one = __vcfsx(__vspltisw(1), 0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        __vector4 estimate = __vrsqrtefp(square);
        __vector4 correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
        estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
        correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
        estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
        return __vmulfp(cross, estimate);
    }
}

s32 TriangleLineSegIntersect(VolumeLineSegIntersectResult* lpResult,
                             rw::math::vpu::Vector3 aLineStart,
                             rw::math::vpu::Vector3 aLineDelta,
                             rw::math::vpu::Vector3 aV0,
                             rw::math::vpu::Vector3 aV1,
                             rw::math::vpu::Vector3 aV2,
                             f32 afFatness)
{
    s32 hit;
    if (afFatness == 0.0f)
    {
        hit = ThinTriangleLineSegIntersect(lpResult, aLineStart, aLineDelta, aV0, aV1, aV2);
        if (hit) lpResult->normal.mV = TriangleUnitNormal(aV0, aV1, aV2);
    }
    else
    {
        lpResult->normal.mV = TriangleUnitNormal(aV0, aV1, aV2);
        hit = FatTriangleLineSegIntersect(lpResult, aLineStart, aLineDelta, aV0, aV1, aV2, afFatness);
        if (hit)
        {
            const __vector4 fatness = __vspltw(__lvlx(&afFatness, 0), 0);
            lpResult->position.mV = __vsubfp(lpResult->position.mV, __vmulfp(lpResult->normal.mV, fatness));
        }
    }
    return hit;
}


// ---------------------------------------------------------------------------
// TriangleVolume::LineSegIntersect @ 0x82BBB970
//
// Fetch the three (optionally transformed) triangle points via GetPoints, then
// dispatch to TriangleLineSegIntersect with the segment start (v1), the segment
// delta (aLineEnd - aLineStart) and the fatness. GetPoints is an external
// call here, as at 0x82BBB9B4, with all three inputs preserved across it.
// ---------------------------------------------------------------------------
RwBool TriangleVolume::LineSegIntersect(rw::math::vpu::Vector3 aLineStart, rw::math::vpu::Vector3 aLineEnd,
                                        const rw::math::vpu::Matrix44Affine* lpTransform,
                                        VolumeLineSegIntersectResult& lrResult, f32 afFatness) const
{
    rw::math::vpu::Vector3 p0, p1, p2;
    GetPoints(p0, p1, p2, lpTransform);
    const rw::math::vpu::Vector3 delta = rw::math::vpu::Subtract(aLineEnd, aLineStart);
    return TriangleLineSegIntersect(&lrResult, aLineStart, delta, p0, p1, p2, afFatness);
}

// ===========================================================================
// SphereVolume::LineSegIntersect @ 0x82BA82C8 (136 insns) -- DWARF sphere.h:90
//     `RwBool LineSegIntersect(const Vector3&, const Vector3&, const Matrix44Affine*,
//                              VolumeLineSegIntersectResult&, float32_t) const`
// LANDED 2026-09-25 (crash parity FX-FOLLOWUPS stage (b)); the descriptor slot was parked NULL. Homed here, beside
// the rwc* kernels it calls, rather than in BoxVolume.cpp (see that file's LANDED note).
// r3 = this, r4 = &pt1, r5 = &pt2, r6 = tm, r7 = &result, f1 = fatness. Rounding: LineSegKernelMath.hpp.
//   0x82BA82EC  the centre is the frame's translation row, put through tm when there is one (three fused
//               vmaddfp: row0*c.x + row3, then row1*c.y, row2*c.z) -- else the row as it is (0x82BA8324)
//   0x82BA8328  result.v = this, BEFORE the test (a miss leaves it written and nothing else)
//   0x82BA8338  seg = pt2 - pt1 (vsubfp); R = radius + fatness (fadds 0x82BA8344)
//   0x82BA8360  rwcSphereLineSegIntersect(&dist, &pt1, &seg, &centre, R); not > 0 -> return 0
//   0x82BA8384  lineParam = num / den (fdivs); position = seg*t + pt1 (vmaddfp 0x82BA83AC);
//               normal = position - centre (vsubfp 0x82BA83B0)
//   0x82BA83BC  `fcmpu num, flt_82001CC0 (0.0) ; ble`: only a num that IS > 0 (ordered) scales the
//               normal by the refined 1/R (vrefp + 2 steps, 0x82BA83E0..0x82BA83F4); `ble` is TAKEN on an unordered
//               compare, so a NaN num takes the inside arm below;
//               else (the start was inside) the guarded length |n| (vmsum3fp128, rsqrt + 2 steps, the vcmpeqfp /
//               vsel that maps |n|^2 == 0 to 0) is compared `vcmpgtfp.` against unk_821800C0 (0x00800000,
//               FLT_MIN): all-true normalises n by the refined 1/sqrt(|n|^2) -- the console recomputes the same
//               value (0x82BA8468..0x82BA8498); otherwise n stays as it is
//   0x82BA84CC  position = position - normal * fatness (vmulfp128, vsubfp); return 1. volParam is not written.
// ===========================================================================
RwBool SphereVolume::LineSegIntersect(const Vector3& arPt1, const Vector3& arPt2,
                                      const Matrix44Affine* lpTransform,
                                      VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    __vector4 centre = mTransform.wAxis.mV;
    if (lpTransform)
    {
        __vector4 result = __vmaddfp(lpTransform->xAxis.mV, __vspltw(centre, 0), lpTransform->wAxis.mV);
        result = __vmaddfp(lpTransform->yAxis.mV, __vspltw(centre, 1), result);
        centre = __vmaddfp(lpTransform->zAxis.mV, __vspltw(centre, 2), result);
    }
    arResult.v = this;
    const Vector3 delta(__vsubfp(arPt2.mV, arPt1.mV));
    const Vector3 centreValue(centre);
    const f32 radius = mfRadius + afFatness;
    Fraction fraction;
    if (rwcSphereLineSegIntersect(&fraction, &arPt1, &delta, &centreValue, radius) <= 0) return 0;
    arResult.lineParam = fraction.num / fraction.den;
    const __vector4 time = __vspltw(__lvlx(&arResult.lineParam, 0), 0);
    const __vector4 position = __vmaddfp(delta.mV, time, arPt1.mV);
    __vector4 normal = __vsubfp(position, centre);
    arResult.position.mV = position;
    arResult.normal.mV = normal;
    const __vector4 one = __vcfsx(__vspltisw(1), 0);
    if (fraction.num > 0.0f)
    {
        const __vector4 rad = __vspltw(__lvlx(&radius, 0), 0);
        __vector4 estimate = __vrefp(rad);
        __vector4 correction = __vnmsubfp(estimate, rad, one);
        estimate = __vmaddfp(estimate, correction, estimate);
        correction = __vnmsubfp(estimate, rad, one);
        estimate = __vmaddfp(estimate, correction, estimate);
        normal = __vmulfp(normal, estimate);
        arResult.normal.mV = normal;
    }
    else
    {
        const __vector4 zero = __vspltisw(0);
        const __vector4 half = __vcfsx(__vspltisw(1), 1);
        const __vector4 square = __vmsum3fp(normal, normal);
        const __vector4 equalZero = __vcmpeqfp(zero, square);
        __vector4 estimate = __vrsqrtefp(square);
        __vector4 correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
        estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
        correction = __vnmsubfp(square, __vmulfp(estimate, estimate), one);
        estimate = __vmaddfp(__vmulfp(estimate, half), correction, estimate);
        const __vector4 magnitude = __vsel(__vmulfp(square, estimate), zero, equalZero);
        const f32 threshold = FLT_MIN;
        unsigned int comparison = 0;
        __vcmpgtfpR(magnitude, __vspltw(__lvlx(&threshold, 0), 0), &comparison);
        if ((comparison & 0x80u) != 0)
        {
            const __vector4 square2 = __vmsum3fp(normal, normal);
            __vector4 inverse = __vrsqrtefp(square2);
            correction = __vnmsubfp(square2, __vmulfp(inverse, inverse), one);
            inverse = __vmaddfp(__vmulfp(inverse, half), correction, inverse);
            correction = __vnmsubfp(square2, __vmulfp(inverse, inverse), one);
            inverse = __vmaddfp(__vmulfp(inverse, half), correction, inverse);
            normal = __vmulfp(normal, inverse);
            arResult.normal.mV = normal;
        }
    }
    const __vector4 fatness = __vspltw(__lvlx(&afFatness, 0), 0);
    arResult.position.mV = __vsubfp(arResult.position.mV, __vmulfp(arResult.normal.mV, fatness));
    return 1;
}

// ===========================================================================
// BoxVolume::LineSegIntersect @ 0x82BA9478 (723 insns) -- DWARF box.h:176, same signature as the sphere's.
// LANDED 2026-09-25 (crash parity FX-FOLLOWUPS stage (b)); the descriptor slot was parked NULL. Homed here, beside
// the rwc* kernels it calls, rather than in BoxVolume.cpp (see that file's LANDED note).
// r3 = this (r29), r4 = &pt1, r5 = &pt2, r6 = tm (r26), r7 = &result (r27), f1 = fatness (f20).
// The line is walked through the box's Voronoi regions in the box's frame (the PS3 DecFIGS twin
// 0xDD4FA4 has the same structure). R = radius + fatness (fadds 0x82BA94D4) is the rounding of every edge,
// corner and face.
//   0x82BA9508  the frame: this->transform composed with tm (LineSegKernelMath ComposeFrame), or as it is
//   0x82BA95FC  pt1 / pt2 into the frame (InvertFrame / ToLocal); delta = end - start
//   0x82BA9694  per axis i: dir[i] = fsel(delta[i]) (+1 / -1); the separations -h - p and p - h keep the
//               largest (`ble` skips the update -- a NaN takes the skip; starting value flt_82035570 == -FLT_MAX)
//               with its axis and sign;
//               region[i] = -1 below the slab (`bge` falls through only on an ORDERED p < -h), +1 above (`ble`
//               falls through only on an ORDERED p > h), else 0 and counted -- a NaN point is inside; the first inside
//               axis is remembered, the second turns it into the third axis (`subf r31, r31, 3 - i`)
//   0x82BA9750  lineParam = 0, result.v = this
//   loop, at most six steps (li r19, 6 ; addic. -1 @0x82BA9C70):
//     3 inside axes (0x82BA9E98): the start is inside -> normal = the largest separation's axis * its sign
//     2 (a face, 0x82BA9B28): the fattened face plane (h + R, fadds) -- a receding line (-1) misses; a start on
//       it hits at once; else the two in-face axes' exits (sign -dir, disp -h) may come first (the earlier or
//       equal wins): the face plane first is the hit, an exit makes that axis +/-dir and the region an edge
//     0 or 1 (0x82BA9774): the feature point is region * h per axis (w 0)
//     0 (a corner, 0x82BA97C0): the corner sphere (radius R; not R > 0 counts as no hit) -- a receding line
//       misses, a start inside hits at once; else the faces the line moves toward (dir * region < 0) may be
//       crossed first (the earlier or equal wins): the sphere first is the hit, a face makes that axis inside
//       (an edge)
//     1 (an edge, 0x82BA98C4): the infinite cylinder along the edge axis e (|axis|^2 1, radius R, no invert, no
//       ignore-inside) -- a receding line misses, a start inside hits at once; else the end cap along e
//       (h - p*sign(delta) fused, over delta*sign, the den set to 1 when not >= FLT_MIN flt_8218017C, valid
//       while num <= den) and the other axes' faces compete (the earlier or equal wins): the cylinder earlier
//       or equal is the hit; the cap makes e +/-dir (a corner), a face makes that axis inside (a face region)
//     each step: t = num / den, start = delta*t + start (fused), lineParam += t, delta = end - start
//   the hits: position (in the frame) and normal --
//     corner  immediate: the start, (start - corner) * rsqrt|.|^2 (no zero guard)
//             sphere:    delta*t + start, (hit - corner) * refined 1/R, lineParam += t
//     edge    immediate: the start, the radial part (axis e zeroed) * rsqrt|.|^2
//             cylinder:  delta*t + start, the radial part * refined 1/R, lineParam += t
//     face    immediate: the start;  plane: delta*t + start, lineParam += t -- normal = axis * region
//   0x82BA9EB4  position / normal back out of the frame (FramePoint / FrameDirection), volParam = (region, 0),
//               position -= normal * fatness; return 1.
// lineParam SUMS the step fractions, each taken over the remaining segment -- the console's accumulation
// (the fat triangle walk accumulates the same way).
// ===========================================================================
RwBool BoxVolume::LineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                   VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace linemath;
    using linemath::Dot3; using linemath::MakeVec4; using linemath::Sub;   // this TU has helpers of these names

    const f32 lafHalf[3] = { mBoxData.mfHx, mBoxData.mfHy, mBoxData.mfHz };   // lfs 0x44 / 0x48 / 0x4C
    const f32 lfRadius   = mfRadius + afFatness;                                // fadds @0x82BA94D4

    rw::math::vpu::Vector3 lavFrame[4];
    if (lpTransform != 0)
    {
        rw::math::vpu::Vector3 ownRows[4];
        ownRows[0]=mTransform.xAxis; ownRows[1]=mTransform.yAxis; ownRows[2]=mTransform.zAxis; ownRows[3]=mTransform.wAxis;
        rw::math::vpu::Vector3 transformRows[4];
        transformRows[0]=lpTransform->xAxis; transformRows[1]=lpTransform->yAxis; transformRows[2]=lpTransform->zAxis; transformRows[3]=lpTransform->wAxis;
        ComposeFrame(ownRows, transformRows, lavFrame);                       // 0x82BA9508..0x82BA95A4
    }
    else
    {
        lavFrame[0] = mTransform.xAxis;
        lavFrame[1] = mTransform.yAxis;
        lavFrame[2] = mTransform.zAxis;
        lavFrame[3] = mTransform.wAxis;
    }
    const LocalFrame lLocal = InvertFrame(lavFrame);
    const rw::math::vpu::Vector3 lvEnd  = ToLocal(lLocal, arPt2);                                 // v126
    rw::math::vpu::Vector3 lvPoint      = ToLocal(lLocal, arPt1);                                 // var_270
    rw::math::vpu::Vector3 lvDelta      = Sub(lvEnd, lvPoint);                                    // var_300

    // ---- classify the start (0x82BA9694..0x82BA974C) -----------------------------------------------------
    f32 lafRegion[3];                       // var_2F0
    f32 lafDir[3];                          // var_2A0
    f32 lfMaxSeparation = KF_LINE_NEG_FLT_MAX;
    u32 luMaxAxis       = 0;                // r20
    f32 lfMaxSign       = 1.0f;             // f25
    u32 luInside        = 0;                // r6
    u32 luAxis          = 0;                // r31
    for (u32 luI = 0; luI < 3u; ++luI)
    {
        const f32 lfHalf    = lafHalf[luI];
        const f32 lfNegHalf = -lfHalf;
        const f32 lfPoint   = Lane(lvPoint, luI);
        lafDir[luI] = (Lane(lvDelta, luI) >= 0.0f) ? 1.0f : -1.0f;              // fsel @0x82BA96B4

        f32 lfSeparation = lfNegHalf - lfPoint;                                 // fsubs @0x82BA96BC
        if (lfSeparation > lfMaxSeparation)                                     // fcmpu ; ble @0x82BA96C4 (NaN: skip)
        {
            lfMaxSeparation = lfSeparation; luMaxAxis = luI; lfMaxSign = -1.0f;
        }
        lfSeparation = lfPoint - lfHalf;                                        // fsubs @0x82BA96D4
        if (lfSeparation > lfMaxSeparation)                                     // fcmpu ; ble @0x82BA96DC (NaN: skip)
        {
            lfMaxSeparation = lfSeparation; luMaxAxis = luI; lfMaxSign = 1.0f;
        }

        if (lfPoint < lfNegHalf)                                                // fcmpu ; bge @0x82BA96F0 (NaN: next test)
        {
            lafRegion[luI] = -1.0f;
        }
        else if (lfPoint > lfHalf)                                              // fcmpu ; ble @0x82BA9704 (NaN: inside)
        {
            lafRegion[luI] = 1.0f;
        }
        else
        {
            ++luInside;
            if (luInside == 1u)
            {
                luAxis = luI;
            }
            else if (luInside == 2u)
            {
                luAxis = (3u - luI) - luAxis;                                   // subf r31, r31, r7
            }
            lafRegion[luI] = 0.0f;
        }
    }
    arResult.lineParam = KF_LINE_ZERO;                                          // stfs @0x82BA9750
    arResult.v         = this;                    // stw  @0x82BA9754

    Fraction lDist = { 0.0f, 0.0f };        // var_310
    rw::math::vpu::Vector3 lvFeature = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);   // var_260: the corner / edge point
    rw::math::vpu::Vector3 lvPosition;
    rw::math::vpu::Vector3 lvNormal;
    for (u32 luSteps = KU_BOX_LINE_STEPS; ; )
    {
        if ((luInside & 2u) != 0)
        {
            if (luInside != 2u)
            {
                // ---- 3: the start is inside the box (0x82BA9E98) ----
                lvNormal = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);
                Lane(lvNormal, luMaxAxis) = lfMaxSign;
                lvPosition = lvPoint;
                break;
            }

            // ---- 2: a face region, luAxis the outside axis (0x82BA9B28) ----
            const u32 luFace = luAxis;
            s32 liHit = rwcPlaneLineSegIntersect(&lDist, Lane(lvPoint, luFace), Lane(lvDelta, luFace),
                                                 lafRegion[luFace], lafHalf[luFace] + lfRadius);
            if (liHit < 0)
            {
                return 0;
            }
            if (liHit > 0 && lDist.num == 0.0f)                                 // 0x82BA9B84
            {
                lvNormal = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);
                Lane(lvNormal, luFace) = lafRegion[luFace];
                lvPosition = lvPoint;
                break;
            }
            u32 luExit = luFace;                                                // r9
            for (u32 luJ = NextAxis(luFace); luJ != luFace; luJ = NextAxis(luJ))
            {
                if (lafDir[luJ] == 0.0f)                                        // fcmpu ; beq @0x82BA9BA0
                {
                    continue;
                }
                Fraction lPlane;
                const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, Lane(lvPoint, luJ), Lane(lvDelta, luJ),
                                                             -lafDir[luJ], -lafHalf[luJ]);
                if (liPlane <= 0)
                {
                    continue;
                }
                if (liHit > 0 && lPlane.den * lDist.num < lPlane.num * lDist.den)   // blt @0x82BA9C04
                {
                    continue;
                }
                lDist = lPlane; luExit = luJ; liHit = liPlane;
            }
            if (liHit <= 0)
            {
                return 0;
            }
            if (luExit == luFace)                                               // beq @0x82BA9C38
            {
                const f32 lfT = lDist.num / lDist.den;                          // fdivs @0x82BA9E58
                lvPosition = MaddSplat(lvDelta, lfT, lvPoint);                  // vmaddfp @0x82BA9E80
                arResult.lineParam = arResult.lineParam + lfT;                  // fadds @0x82BA9E84
                lvNormal = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);
                Lane(lvNormal, luFace) = lafRegion[luFace];
                break;
            }
            lafRegion[luExit] = lafDir[luExit];
            luAxis   = (3u - luExit) - luAxis;
            luInside = 1u;
        }
        else
        {
            lvFeature = MakeVec4(lafRegion[0] * lafHalf[0], lafRegion[1] * lafHalf[1],
                                 lafRegion[2] * lafHalf[2], 0.0f);              // fmuls @0x82BA9778..0x82BA9788

            if (luInside == 0u)
            {
                // ---- 0: a corner region (0x82BA97B0) ----
                s32 liHit = rwcSphereLineSegIntersect(&lDist, &lvPoint, &lvDelta, &lvFeature, lfRadius);
                if (liHit < 0)
                {
                    return 0;
                }
                if (!(lfRadius > KF_LINE_ZERO))                                 // fcmpu ; bgt @0x82BA97D0
                {
                    liHit = 0;
                }
                if (liHit > 0 && lDist.num == 0.0f)                             // 0x82BA97E8
                {
                    const rw::math::vpu::Vector3 lvOut = Sub(lvPoint, lvFeature);                 // vsubfp @0x82BA9CC4
                    lvNormal   = MulSplat(lvOut, RefinedRsqrt(Dot3(lvOut, lvOut)));
                    lvPosition = lvPoint;
                    break;
                }
                s32 liCross = -1;                                               // r31
                for (u32 luI = 0; luI < 3u; ++luI)
                {
                    if (!(lafDir[luI] * lafRegion[luI] < 0.0f))                 // fmuls ; bge @0x82BA9820
                    {
                        continue;
                    }
                    Fraction lPlane;
                    const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, Lane(lvPoint, luI), Lane(lvDelta, luI),
                                                                 lafRegion[luI], lafHalf[luI]);
                    if (liPlane <= 0)
                    {
                        continue;
                    }
                    if (liHit > 0 && lPlane.den * lDist.num < lPlane.num * lDist.den)   // blt @0x82BA987C
                    {
                        continue;
                    }
                    lDist = lPlane; liCross = static_cast<s32>(luI); liHit = liPlane;
                }
                if (liHit <= 0)
                {
                    return 0;
                }
                if (liCross < 0)                                                // the sphere came first
                {
                    const f32 lfT = lDist.num / lDist.den;                      // fdivs @0x82BA9D08
                    lvPosition = MaddSplat(lvDelta, lfT, lvPoint);              // vmaddfp @0x82BA9D30
                    const rw::math::vpu::Vector3 lvOut = Sub(lvPosition, lvFeature);              // vsubfp  @0x82BA9D34
                    arResult.lineParam = arResult.lineParam + lfT;              // fadds   @0x82BA9D40
                    lvNormal = MulSplat(lvOut, RefinedRecip(lfRadius));         // 0x82BA9D50..0x82BA9D64
                    break;
                }
                lafRegion[liCross] = 0.0f;                                      // stfsx @0x82BA98BC
                luAxis   = static_cast<u32>(liCross);
                luInside = 1u;                                                  // mr r6, r28 @0x82BA9C58
            }
            else
            {
                // ---- 1: an edge region along luAxis (0x82BA98C4) ----
                const u32 luEdge = luAxis;
                const rw::math::vpu::Vector3 lvAxis = MakeVec4((luEdge == 0u) ? 1.0f : 0.0f, (luEdge == 1u) ? 1.0f : 0.0f,
                                             (luEdge == 2u) ? 1.0f : 0.0f, 0.0f);   // cntlzw ; fcfid @0x82BA98CC
                s32 liHit = rwcCylinderLineSegIntersect(&lDist, KF_LINE_ONE, lfRadius, 0, 0,
                                                        lvPoint, lvDelta, lvFeature, lvAxis);
                if (liHit < 0)
                {
                    return 0;
                }
                if (!(lfRadius > KF_LINE_ZERO))                                 // fcmpu ; bgt @0x82BA9954
                {
                    liHit = 0;
                }
                if (liHit > 0 && lDist.num == 0.0f)                             // 0x82BA996C
                {
                    rw::math::vpu::Vector3 lvRadial = Sub(lvPoint, lvFeature);                    // vsubfp @0x82BA9D90
                    Lane(lvRadial, luEdge) = 0.0f;                              // stfsx @0x82BA9D9C
                    lvNormal   = MulSplat(lvRadial, RefinedRsqrt(Dot3(lvRadial, lvRadial)));
                    lvPosition = lvPoint;
                    break;
                }

                // The end cap along the edge, then the faces the line moves toward (0x82BA9970..0x82BA9AA8).
                const f32 lfCapSign = (Lane(lvDelta, luEdge) > 0.0f) ? 1.0f : -1.0f;   // fcmpu ; ble @0x82BA9990
                Fraction lEvent;
                lEvent.den = Lane(lvDelta, luEdge) * lfCapSign;                  // fmuls   @0x82BA99C0
                lEvent.num = linemath::ScalarNmsub(Lane(lvPoint, luEdge), lfCapSign, lafHalf[luEdge]);   // fnmsubs @0x82BA99DC
                if (lEvent.den < KF_LINE_FLT_MIN)                               // bge @0x82BA99E8 (NaN: den kept)
                {
                    lEvent.den = 1.0f;
                }
                s32 liEvent = (lEvent.num > lEvent.den) ? 0 : 1;                // ble @0x82BA99FC (NaN: valid)
                u32 luEventAxis = luEdge;                                       // r30
                for (u32 luJ = NextAxis(luEdge); luJ != luEdge; luJ = NextAxis(luJ))
                {
                    if (!(lafDir[luJ] * lafRegion[luJ] < 0.0f))                 // fmuls ; bge @0x82BA9A28
                    {
                        continue;
                    }
                    Fraction lPlane;
                    const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, Lane(lvPoint, luJ), Lane(lvDelta, luJ),
                                                                 lafRegion[luJ], lafHalf[luJ]);
                    if (liPlane <= 0)
                    {
                        continue;
                    }
                    if (liEvent > 0 && lPlane.den * lEvent.num < lPlane.num * lEvent.den)   // blt @0x82BA9A80
                    {
                        continue;
                    }
                    lEvent = lPlane; luEventAxis = luJ; liEvent = liPlane;
                }

                if (liHit > 0
                    && (!(liEvent > 0) || !(lEvent.num * lDist.den < lEvent.den * lDist.num)))   // bge @0x82BA9ACC (NaN: hit)
                {
                    const f32 lfT = lDist.num / lDist.den;                      // fdivs @0x82BA9DE0
                    lvPosition = MaddSplat(lvDelta, lfT, lvPoint);              // vmaddfp @0x82BA9E14
                    rw::math::vpu::Vector3 lvRadial = Sub(lvPosition, lvFeature);                 // vsubfp  @0x82BA9E18
                    Lane(lvRadial, luEdge) = 0.0f;                              // stfsx   @0x82BA9E20
                    arResult.lineParam = arResult.lineParam + lfT;              // fadds (the shared tail)
                    lvNormal = MulSplat(lvRadial, RefinedRecip(lfRadius));
                    break;
                }
                if (liEvent <= 0)
                {
                    return 0;
                }
                if (luEventAxis == luEdge)                                      // bne @0x82BA9AE0
                {
                    lafRegion[luEdge] = lafDir[luEdge];                         // off the end: a corner
                    luInside = 0u;
                }
                else
                {
                    luInside = 2u;                                              // onto a face
                    luAxis   = (3u - luEventAxis) - luEdge;
                    lafRegion[luEventAxis] = 0.0f;
                }
                lDist = lEvent;
            }
        }

        // ---- the step (0x82BA9C5C..0x82BA9C9C) ----
        const f32 lfT = lDist.num / lDist.den;                                  // fdivs @0x82BA9C64
        lvPoint = MaddSplat(lvDelta, lfT, lvPoint);                             // vmaddfp @0x82BA9C80
        arResult.lineParam = arResult.lineParam + lfT;                          // fadds @0x82BA9C84
        lvDelta = Sub(lvEnd, lvPoint);                                          // vsubfp128 @0x82BA9C8C
        if (--luSteps == 0u)                                                    // addic. ; bne @0x82BA9C9C
        {
            return 0;
        }
    }

    // ---- the hit, back out of the frame (0x82BA9EB4..0x82BA9FA8) ----
    const rw::math::vpu::Vector3 lvWorldPosition = FramePoint(lavFrame, lvPosition);
    const rw::math::vpu::Vector3 lvWorldNormal   = FrameDirection(lavFrame, lvNormal);
    arResult.normal   = lvWorldNormal;
    arResult.volParam = MakeVec4(lafRegion[0], lafRegion[1], lafRegion[2], 0.0f);
    arResult.position = Sub(lvWorldPosition, MulSplat(lvWorldNormal, afFatness));
    return 1;
}

// ===========================================================================
// CapsuleVolume::LineSegIntersect @ 0x82BAFCF8 (428 insns) -- DWARF capsule.h:144
//     `RwBool LineSegIntersect(const Vector3&, const Vector3&, const Matrix44Affine*,
//                              VolumeLineSegIntersectResult&, float32_t) const`
// LANDED 2026-09-25 (crash parity FX-FOLLOWUPS stage (b)); the BLOCKED note in CapsuleVolume.hpp predates it.
// Homed here, beside the rwc* kernels it calls, rather than in CapsuleVolume.cpp.
// r3 = this (r30), r4 = &pt1, r5 = &pt2, r6 = tm (r28), r7 = &result (r29), f1 = fatness (f21). Rounding:
// LineSegKernelMath.hpp. The PS3 DecFIGS twin 0xDD79BC has the same structure.
// The capsule is the segment z in [-hh, +hh] of its frame (hh = +0x44), rounded by R = radius + fatness
// (fadds 0x82BAFE74); the barrel is the infinite cylinder of radius R around the frame's z axis.
//   0x82BAFD60  result.v = this, first
//   0x82BAFD90  the frame: this->maFrame composed with tm, or as it is; pt1 / pt2 into it; delta = end - start
//   0x82BAFEE0  the cap the start is beyond: +1 when start.z > hh, -1 when start.z < -hh (both ORDERED: the
//               `ble` / `bge` are taken on an unordered compare), else 0 (the barrel) -- a NaN start.z is the barrel
//   0x82BAFF18  lineParam = 0; the walk keeps its current point IN result.position (0x82BAFF28)
//   loop, at most three steps (li r24, 3 ; addic. -1 @0x82BB0088), delta.z reloaded each time:
//     a cap c (0x82BAFF48): the sphere at (0, 0, c*hh) -- a start inside it hits at once; if the line moves back
//       toward the barrel (delta.z*c NOT >= 0) the cap plane is an event {c*z - hh (fnmsubs), -(delta.z*c)},
//       valid while num <= den; the sphere strictly earlier (or no event) is the hit, the plane first steps into
//       the barrel, neither misses. A sphere that recedes (-1) is just no hit here.
//     the barrel (0x82BB0008): the cylinder test (|axis|^2 1, radius R, no invert, no ignore-inside) -- not > 0
//       misses, a start inside hits at once; else the cap it moves toward, c = fsel(delta.z) (+1 / -1), is an
//       event {hh - z*c (fmadds), delta.z*c}: an event past the segment (num > den), or no earlier than the
//       cylinder (cyl.den*num >= cyl.num*den), leaves the cylinder the hit; else the line steps into that cap
//     each step: t = num / den, lineParam += t, start = delta*t + start (fused), delta = end - start
//   the hits (position and normal in the frame):
//     cap     immediate: position = the ORIGINAL local start (the console stores v127, the frame-local pt1,
//                        not the current point -- reproduced), normal = (start - cap centre) * rsqrt|.|^2
//             sphere:    delta*t + start, (hit - cap centre) * refined 1/R, lineParam += t
//     barrel  immediate: the current point, its radial part (p - axis*(p.axis), fused) * rsqrt|.|^2
//             cylinder:  delta*t + start, the radial part * refined 1/R, lineParam += t, c = 0
//   0x82BB02AC  position / normal back out of the frame; volParam = (c, delta.z of the last step, the local
//               start's z, 0) -- the three words the console stores (0x82BB0364..0x82BB0380);
//               position -= normal * fatness; return 1.
// A miss leaves result.position holding the last point and lineParam the steps taken, as on the console.
// ===========================================================================
RwBool CapsuleVolume::LineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                       VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace linemath;
    using linemath::Dot3; using linemath::MakeVec4; using linemath::Sub;   // this TU has helpers of these names

    const rw::math::vpu::Vector3 lvBarrelBase = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);   // var_1A0 (v124)
    const rw::math::vpu::Vector3 lvBarrelAxis = MakeVec4(0.0f, 0.0f, 1.0f, 0.0f);   // var_1B0 (v126): flt_82001CC0 x2, flt_82001C98
    arResult.v = this;                // stw r30, 0(r29) @0x82BAFD60

    rw::math::vpu::Vector3 lavFrame[4];
    if (lpTransform != 0)
    {
        rw::math::vpu::Vector3 ownRows[4];
        ownRows[0]=mTransform.xAxis; ownRows[1]=mTransform.yAxis; ownRows[2]=mTransform.zAxis; ownRows[3]=mTransform.wAxis;
        rw::math::vpu::Vector3 transformRows[4];
        transformRows[0]=lpTransform->xAxis; transformRows[1]=lpTransform->yAxis; transformRows[2]=lpTransform->zAxis; transformRows[3]=lpTransform->wAxis;
        ComposeFrame(ownRows, transformRows, lavFrame);              // 0x82BAFD90..0x82BAFE18
    }
    else
    {
        lavFrame[0] = mTransform.xAxis;
        lavFrame[1] = mTransform.yAxis;
        lavFrame[2] = mTransform.zAxis;
        lavFrame[3] = mTransform.wAxis;
    }
    const LocalFrame lLocal = InvertFrame(lavFrame);
    const rw::math::vpu::Vector3 lvStart = ToLocal(lLocal, arPt1);                   // v127
    const rw::math::vpu::Vector3 lvEnd   = ToLocal(lLocal, arPt2);                   // v125
    const f32  lfRadius     = mfRadius + afFatness;                // fadds @0x82BAFE74 (var_1DC)
    const f32  lfHalfHeight = mCapsuleData.mfHalfHeight;                        // f27 (+0x44)
    rw::math::vpu::Vector3 lvDelta = Sub(lvEnd, lvStart);                            // vsubfp128 @0x82BAFED8 (var_190)
    const f32  lfStartZ = lvStart.mV.z;                               // f22

    f32 lfCap;                                                     // f31
    if (lfStartZ > lfHalfHeight)                                   // fcmpu ; ble @0x82BAFEF0 (NaN: next test)
    {
        lfCap = 1.0f;
    }
    else if (lfStartZ < -lfHalfHeight)                             // fcmpu ; bge @0x82BAFF04 (NaN: the barrel)
    {
        lfCap = -1.0f;                                             // flt_820037C8
    }
    else
    {
        lfCap = 0.0f;
    }
    arResult.lineParam = KF_LINE_ZERO;                             // stfs @0x82BAFF18
    arResult.position  = lvStart;                                  // stvx128 v127 @0x82BAFF28

    f32 lfDeltaZ = 0.0f;                                           // f26
    rw::math::vpu::Vector3 lvPosition;
    rw::math::vpu::Vector3 lvNormal;
    for (u32 luSteps = KU_CAPSULE_LINE_STEPS; ; )
    {
        lfDeltaZ = lvDelta.mV.z;                                      // lfs var_188 @0x82BAFF30
        Fraction lEvent = { 0.0f, 0.0f };                          // f29 / f30 (fmr f28 @0x82BAFF34)
        if (lfCap != 0.0f)                                         // fcmpu ; beq @0x82BAFF44
        {
            // ---- a cap (0x82BAFF48) ----
            const rw::math::vpu::Vector3 lvCapCentre = MakeVec4(0.0f, 0.0f, lfCap * lfHalfHeight, 0.0f);   // fmuls @0x82BAFF4C
            Fraction lDist;
            const s32 liHit = rwcSphereLineSegIntersect(&lDist, &arResult.position, &lvDelta, &lvCapCentre,
                                                        lfRadius);
            if (liHit > 0 && lDist.num == 0.0f)                    // 0x82BAFF98
            {
                arResult.position = lvStart;                       // stvx128 v127 @0x82BB00E0
                const rw::math::vpu::Vector3 lvOut = Sub(lvStart, lvCapCentre);      // vsubfp128 @0x82BB00F0
                lvNormal   = MulSplat(lvOut, RefinedRsqrt(Dot3(lvOut, lvOut)));
                lvPosition = lvStart;
                break;
            }
            s32 liEvent = 0;
            const f32 lfToward = lfDeltaZ * lfCap;                 // fmuls @0x82BAFF9C
            if (lfToward < 0.0f)                                   // bge @0x82BAFFA4 (NaN: no event)
            {
                liEvent    = 1;
                lEvent.den = -lfToward;                            // fneg @0x82BAFFB8
                lEvent.num = linemath::ScalarNmsub(-arResult.position.mV.z, lfCap, -lfHalfHeight);   // fnmsubs @0x82BAFFBC
                if (lEvent.num > lEvent.den)                       // ble @0x82BAFFC4 (NaN: valid)
                {
                    liEvent = 0;
                }
            }
            if (liHit > 0
                && (!(liEvent > 0) || lDist.num * lEvent.den < lDist.den * lEvent.num))   // 0x82BAFFD8..0x82BAFFEC
            {
                const f32 lfT = lDist.num / lDist.den;             // fdivs @0x82BB0130
                arResult.lineParam = arResult.lineParam + lfT;     // fadds @0x82BB016C
                lvPosition = MaddSplat(lvDelta, lfT, arResult.position);   // vmaddfp @0x82BB0178
                arResult.position = lvPosition;
                lvNormal = MulSplat(Sub(lvPosition, lvCapCentre), RefinedRecip(lfRadius));   // 0x82BB0190..0x82BB01A8
                break;
            }
            if (liEvent <= 0)                                      // ble @0x82BAFFF4
            {
                return 0;
            }
            lfCap = 0.0f;                                          // fmr f31, f28 @0x82BAFFFC -- into the barrel
        }
        else
        {
            // ---- the barrel (0x82BB0008) ----
            Fraction lDist;
            const s32 liHit = rwcCylinderLineSegIntersect(&lDist, KF_LINE_ONE, lfRadius, 0, 0, arResult.position,
                                                          lvDelta, lvBarrelBase, lvBarrelAxis);
            if (liHit <= 0)                                        // ble @0x82BB0030
            {
                return 0;
            }
            if (lDist.num == 0.0f)                                 // beq @0x82BB003C
            {
                const rw::math::vpu::Vector3 lvOffset = Sub(arResult.position, lvBarrelBase);                     // vsubfp128 @0x82BB01B8
                const rw::math::vpu::Vector3 lvRadial = MaddSplat(lvBarrelAxis, -Dot3(lvOffset, lvBarrelAxis), lvOffset);   // vxor ; vmaddfp128
                lvNormal   = MulSplat(lvRadial, RefinedRsqrt(Dot3(lvRadial, lvRadial)));
                lvPosition = arResult.position;
                break;
            }
            const f32 lfAlong = Dot3(arResult.position, lvBarrelAxis);   // vmsum3fp128 @0x82BB0040
            lfCap      = (lfDeltaZ >= 0.0f) ? 1.0f : -1.0f;              // fsel @0x82BB0048
            lEvent.den = lfDeltaZ * lfCap;                               // fmuls @0x82BB004C
            lEvent.num = linemath::ScalarMadd(-lfAlong, lfCap, lfHalfHeight);        // fneg ; fmadds @0x82BB005C
            if (lEvent.num > lEvent.den                                  // bgt @0x82BB0068
                || !(lDist.den * lEvent.num < lDist.num * lEvent.den))   // bge @0x82BB0078 (NaN: hit)
            {
                const f32 lfT = lDist.num / lDist.den;                   // fdivs @0x82BB0218
                lfCap = 0.0f;                                            // fmr f31, f28 @0x82BB0238
                arResult.lineParam = arResult.lineParam + lfT;           // fadds @0x82BB0254
                lvPosition = MaddSplat(lvDelta, lfT, arResult.position); // vmaddfp @0x82BB0260
                arResult.position = lvPosition;
                const rw::math::vpu::Vector3 lvOffset = Sub(lvPosition, lvBarrelBase);     // vsubfp128 @0x82BB0270
                const rw::math::vpu::Vector3 lvRadial = MaddSplat(lvBarrelAxis, -Dot3(lvOffset, lvBarrelAxis), lvOffset);   // 0x82BB0290
                lvNormal = MulSplat(lvRadial, RefinedRecip(lfRadius));   // vmulfp128 @0x82BB02A4
                break;
            }
            // the cap plane comes first: step into cap lfCap
        }

        // ---- the step (0x82BB007C..0x82BB00B8) ----
        const f32 lfT = lEvent.num / lEvent.den;                   // fdivs @0x82BB007C
        arResult.lineParam = arResult.lineParam + lfT;             // fadds @0x82BB009C
        arResult.position  = MaddSplat(lvDelta, lfT, arResult.position);   // vmaddfp @0x82BB00A8
        lvDelta = Sub(lvEnd, arResult.position);                   // vsubfp128 @0x82BB00AC
        if (--luSteps == 0u)                                       // addic. ; bne @0x82BB00B8
        {
            return 0;
        }
    }

    // ---- the hit, back out of the frame (0x82BB02A8..0x82BB03A0) ----
    const rw::math::vpu::Vector3 lvWorldPosition = FramePoint(lavFrame, lvPosition);
    const rw::math::vpu::Vector3 lvWorldNormal   = FrameDirection(lavFrame, lvNormal);
    arResult.normal   = lvWorldNormal;
    arResult.volParam = MakeVec4(lfCap, lfDeltaZ, lfStartZ, 0.0f);   // stfs f31 / f26 / f22 @0x82BB0364..0x82BB0370
    arResult.position = Sub(lvWorldPosition, MulSplat(lvWorldNormal, afFatness));
    return 1;
}

// ===========================================================================
// rw::collision::CylinderVolume::ThinLineSegIntersect @ 0x82BADCE0 (441 insns) -- LANDED 2026-09-28 (owner's list,
// lane L2 CAMCOLLIDE, stage (c)). The zero-fatness arm of the cylinder's line kernel: the dispatcher
// CylinderVolume::LineSegIntersect @0x82BAF688 tail-calls it when mfFatness + the caller's fatness is exactly 0 (the
// fat arm @0x82BAEB10 is the next stage; the descriptor slot stays parked until both exist). The cylinder is the
// frame's z axis, |z| <= mfHalfHeight (+0x44), radius mfRadius (+0x48); read in the frame (composed with
// lpTransform when given), the answer written back out of it.
//   0x82BADD48              result.v = this (hit or not)
//   0x82BADD70..0x82BADDFC  the frame composed with lpTransform (ComposeFrame); 0x82BADE28..0x82BADEC0 its inverse,
//                           the two points into it, delta = end - start
//   0x82BADEEC / 0x82BADF24 both points beyond +mfHalfHeight: a miss (vcmpgtfp. "all": a NaN compares false)
//   0x82BADF64 / 0x82BADF9C both points beyond -mfHalfHeight: a miss
//   0x82BADFD8..0x82BAE044  the start radially outside (x^2 + y^2 of (x, y, 0), vmsum3fp128, > r^2 fmuls) and moving
//                           away: (T - start) . delta < 0 with T = the volume's OWN translation row mTransform.wAxis (vsubfp
//                           v12, v8, v1 -- v8 is `lvx128 v8, this + 0x30` @0x82BADD68, never composed, not the local
//                           origin; z lane zeroed) -- CONSOLE QUIRK, reproduced: for a cylinder whose frame has a
//                           translation the test is taken against the wrong point
//   0x82BAE06C..0x82BAE1A0  the start beyond a cap: the cap plane n . p = mfHalfHeight with n = the axis, negated
//                           (vxor 0x80000000, every lane) when delta.z > 0; t = (h - n.start) * RefinedRecip(n.delta)
//                           (vrefp + 2 steps), p = delta * t + start (vmaddfp), and a hit when p.x^2 + p.y^2
//                           (vmulfp128 y*y, vmaddfp x*x + .) < r^2 (`fcmpu ; bge 0x82BAE1BC` @0x82BAE1A0: bge is
//                           TAKEN on an unordered compare, so a NaN goes on to the barrel): lineParam t, position p,
//                           normal n
//   0x82BAE1BC..0x82BAE288  the barrel: rwcCylinderLineSegIntersect(1.0, mfRadius, invert 0, ignoreInside 0, start,
//                           delta, base 0, axis z) must answer 1; t = num / den (fdivs), p = delta * t + start
//                           (vmaddfp), and a hit only while h > p.z > -h (vcmpgtfp.): lineParam t, position p,
//                           normal (p.x, p.y, 0, p.w) * RefinedRsqrt of its x^2 + y^2 (vmsum3fp128, vrsqrtefp + 2 steps)
//   0x82BAE304..0x82BAE3A0  position / normal back out of the frame (the composed one, or the volume's own rows)
// volParam is never written. The caller's fatness is not read: the console reloads f1 with 1.0 (the axis' |a|^2) at
// 0x82BADD28.
// ===========================================================================
RwBool CylinderVolume::ThinLineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                            VolumeLineSegIntersectResult& arResult) const
{
    using namespace linemath;
    using linemath::Dot3; using linemath::MakeVec4; using linemath::Sub;   // this TU has helpers of these names

    const rw::math::vpu::Vector3 lvBase = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);          // var_130
    const rw::math::vpu::Vector3 lvAxis = MakeVec4(0.0f, 0.0f, 1.0f, 0.0f);          // var_120: flt_82001CC0 x2, flt_82001C98, 0
    arResult.v = this;                // stw r30, 0(r28) @0x82BADD48

    rw::math::vpu::Vector3 lavFrame[4];
    rw::math::vpu::Vector3 ownRows[4];
    ownRows[0]=mTransform.xAxis; ownRows[1]=mTransform.yAxis; ownRows[2]=mTransform.zAxis; ownRows[3]=mTransform.wAxis;
    if (lpTransform != 0)
    {
        rw::math::vpu::Vector3 transformRows[4];
        transformRows[0]=lpTransform->xAxis; transformRows[1]=lpTransform->yAxis; transformRows[2]=lpTransform->zAxis; transformRows[3]=lpTransform->wAxis;
        ComposeFrame(ownRows, transformRows, lavFrame);              // 0x82BADD70..0x82BADDFC
    }
    else
    {
        lavFrame[0] = ownRows[0];
        lavFrame[1] = ownRows[1];
        lavFrame[2] = ownRows[2];
        lavFrame[3] = ownRows[3];
    }
    const LocalFrame lLocal = InvertFrame(lavFrame);               // 0x82BADE28..0x82BADE9C
    const rw::math::vpu::Vector3 lvStart = ToLocal(lLocal, arPt1);                   // v1 (var_100)
    const rw::math::vpu::Vector3 lvEnd   = ToLocal(lLocal, arPt2);                   // v0 (var_F0)
    const rw::math::vpu::Vector3 lvDelta = Sub(lvEnd, lvStart);                      // vsubfp v2 @0x82BADEC0 (var_110)
    const f32  lfHalfHeight    = mCylinderData.mfHalfHeight;                     // f31 (+0x44)
    const f32  lfNegHalfHeight = -lfHalfHeight;                    // fneg f29 @0x82BADF40
    const f32  lfRadiusSq      = mCylinderData.mfInnerRadius * mCylinderData.mfInnerRadius;              // fmuls f13 @0x82BADE74

    if (lvStart.mV.z > lfHalfHeight && lvEnd.mV.z > lfHalfHeight)        // 0x82BADEEC / 0x82BADF24
    {
        return 0;
    }
    if (lfNegHalfHeight > lvStart.mV.z && lfNegHalfHeight > lvEnd.mV.z)  // 0x82BADF64 / 0x82BADF9C
    {
        return 0;
    }

    const rw::math::vpu::Vector3 lvStartRadial = MakeVec4(lvStart.mV.x, lvStart.mV.y, 0.0f, lvStart.mV.w);   // stfs f30, var_148
    if (Dot3(lvStartRadial, lvStartRadial) > lfRadiusSq)          // vmsum3fp128 @0x82BADFD8 ; vcmpgtfp. @0x82BADFF8
    {
        const rw::math::vpu::Vector3 lvToAxis = Sub(ownRows[3], lvStart);            // vsubfp v12, v8, v1 @0x82BADFB0 (the quirk)
        const rw::math::vpu::Vector3 lvToAxisRadial = MakeVec4(lvToAxis.mV.x, lvToAxis.mV.y, 0.0f, lvToAxis.mV.w);   // stfs f30, var_138
        if (0.0f > Dot3(lvToAxisRadial, lvDelta))                  // vmsum3fp128 @0x82BAE020 ; vcmpgtfp. @0x82BAE038
        {
            return 0;
        }
    }

    rw::math::vpu::Vector3 lvPosition;
    rw::math::vpu::Vector3 lvNormal;
    bool lbHit = false;
    if (lvStart.mV.z > lfHalfHeight || lfNegHalfHeight > lvStart.mV.z)   // 0x82BAE06C / 0x82BAE0A8
    {
        // ---- the cap the start is beyond (0x82BAE0B8) ----
        const rw::math::vpu::Vector3 lvCapNormal = (lvDelta.mV.z > 0.0f)                // vcmpgtfp. @0x82BAE0E4
                               ? MakeVec4(-lvAxis.mV.x, -lvAxis.mV.y, -lvAxis.mV.z, -lvAxis.mV.w)   // vxor 0x80000000 @0x82BAE0FC
                               : lvAxis;
        const f32 lfStartDistance = Dot3(lvCapNormal, lvStart);    // vmsum3fp128 v12 @0x82BAE104
        const f32 lfApproach      = Dot3(lvCapNormal, lvDelta);    // vmsum3fp128 v0 @0x82BAE118
        const f32 lfT = RefinedRecip(lfApproach) * (lfHalfHeight - lfStartDistance);   // fsubs @0x82BAE124; vmulfp128 @0x82BAE154
        const rw::math::vpu::Vector3 lvCapPoint = MaddSplat(lvDelta, lfT, lvStart);  // vmaddfp @0x82BAE180
        const f32 lfCapRadialSq = linemath::CapRadialSquared(lvCapPoint);   // @0x82BAE190
        if (lfCapRadialSq < lfRadiusSq)                            // fcmpu ; bge @0x82BAE1A0 (NaN: the barrel)
        {
            arResult.lineParam = lfT;                              // stfs f0, 0x40(r28) @0x82BAE1A8
            lvPosition = lvCapPoint;                               // stvx128 v0 @0x82BAE1B0
            lvNormal   = lvCapNormal;                              // stvx128 v11 @0x82BAE1B4
            lbHit = true;
        }
    }

    if (!lbHit)
    {
        // ---- the barrel (0x82BAE1BC) ----
        Fraction lDist;
        if (rwcCylinderLineSegIntersect(&lDist, KF_LINE_ONE, mCylinderData.mfInnerRadius, 0, 0, lvStart, lvDelta, lvBase, lvAxis) != 1)
        {
            return 0;                                              // cmpwi r3, 1 ; bne @0x82BAE1DC
        }
        const f32 lfT = lDist.num / lDist.den;                     // fdivs @0x82BAE1F0
        const rw::math::vpu::Vector3 lvPoint = MaddSplat(lvDelta, lfT, lvStart);     // vmaddfp @0x82BAE228
        if (!(lfHalfHeight > lvPoint.mV.z))                           // vcmpgtfp. @0x82BAE248
        {
            return 0;
        }
        if (!(lvPoint.mV.z > lfNegHalfHeight))                        // vcmpgtfp. @0x82BAE27C
        {
            return 0;
        }
        arResult.lineParam = lfT;                                  // stfs f0, 0x40(r28) @0x82BAE298
        const rw::math::vpu::Vector3 lvRadial = MakeVec4(lvPoint.mV.x, lvPoint.mV.y, 0.0f, lvPoint.mV.w);   // stfs f30, var_148 @0x82BAE2B8
        lvPosition = lvPoint;                                      // stvx128 v13, result+0x10 @0x82BAE2B0
        lvNormal   = MulSplat(lvRadial, RefinedRsqrt(Dot3(lvRadial, lvRadial)));   // 0x82BAE2CC..0x82BAE2FC
    }

    // ---- out of the frame (0x82BAE304): the composed frame (v124..v127) or the volume's own rows ----
    if (lpTransform != 0)
    {
        arResult.position = FramePoint(lavFrame, lvPosition);      // vmaddfp128 chain @0x82BAE324..0x82BAE33C
        arResult.normal   = FrameDirection(lavFrame, lvNormal);    // vmulfp128 / vmaddfp128 @0x82BAE32C..0x82BAE340
    }
    else
    {
        arResult.position = FramePoint(ownRows, lvPosition);       // 0x82BAE370..0x82BAE380
        arResult.normal   = FrameDirection(ownRows, lvNormal);     // 0x82BAE38C..0x82BAE39C
    }
    return 1;                                                      // li r3, 1 @0x82BAE3A4
}

// ===========================================================================
// rw::collision::CylinderVolume::FatLineSegIntersect @ 0x82BAEB10 (733 insns) -- LANDED 2026-09-28 (owner's list,
// lane L2 CAMCOLLIDE, stage (c)). The fattened arm of the cylinder's line kernel (the dispatcher below sends every
// call whose mfFatness + afFatness is not exactly 0 here): the cylinder |z| <= h, radius r, grown by
// fat = mfFatness + afFatness (fadds @0x82BAEC94), its cap edges rounded by a torus of major radius r, minor fat.
//   0x82BAEB68             result.v = this; the frame composed / inverted / the points into it, as the thin arm
//   0x82BAED38 / ED70       both points above h + fat: a miss;  0x82BAEDB4 / EDEC  both below -h - fat: a miss
//   0x82BAEE00..0x82BAEE84  the start radially outside -- x^2 + y^2 > fat + r^2 (fadds f0 = f31 + f13: NOT
//                           (r + fat)^2, CONSOLE QUIRK) -- and moving away: (T - start) . delta < 0, T the volume's
//                           OWN translation row (vsubfp v0, v8, v1) with ALL THREE lanes dotted (the thin arm zeroes
//                           z; this one does not) -- CONSOLE QUIRK, reproduced
//   0x82BAEE88..0x82BAEFA4  the entry cap plane, whatever the start's height (no slab test here, unlike the thin
//                           arm): n = the axis, negated in every lane when delta.z > 0; t = RefinedRecip(n.delta) *
//                           ((h + fat) - n.start); p = delta * t + start; a flat-cap hit when p.x^2 + p.y^2
//                           (vmulfp128 / vmaddfp) < r^2 * 1.001 -- the bound is `fmul f12, f13, f0` against the
//                           DOUBLE dbl_821803A8 == 0x3FF004189374BC6A (1.001) and stays a double; `fcmpu ; bge`
//                           (0x82BAEFA4) is TAKEN on an unordered compare. Hit: lineParam t, position p, normal n
//   0x82BAEFB8..0x82BAEFCC  the torus is wanted (r28) when that radius is also < (r + fat)^2 (fadds / fmuls)
//   0x82BAEFD0..0x82BAF198  the barrel of radius r + fat (rwcCylinderLineSegIntersect, 1.0, invert 0,
//                           ignoreInside 0): t = num / den, p = delta * t + start; h > p.z > -h is a barrel hit
//                           (position p, lineParam t, normal the radial (p.x, p.y, 0, p.w) through RefinedRsqrt);
//                           h + fat > p.z > -h - fat wants the torus, on the cap side of p.z (the axis when
//                           p.z > 0, else its negation)
//   0x82BAF1E4..0x82BAF584  the torus: an AALineClipper over the box 1.5 * (-(r + fat), -(r + fat), -fat) ..
//                           1.5 * (r + fat, r + fat, fat) about the cap centre n * h; its clip interval
//                           [max(tlo.x, tlo.y, tlo.z, 0), min(thi.x, thi.y, thi.z, 1)] by the console's fsel
//                           chains; rwcTorusLineSegIntersect on the clipped segment (start delta * t0 + rel, a
//                           vmaddcfp128; direction delta * (t1 - t0)); taken when its root u is below the result's
//                           CURRENT lineParam (the memory as it stands -- `lfs f13, 0x40(r29)` @0x82BAF3E4) or no hit
//                           was made yet; t = (t1 - t0) * u + t0 (fmadds); p = delta * t + start; the normal
//                           from the ring point r * radial / |radial| (|radial| by vrsqrtefp + 2 steps, 0 when the
//                           radial is 0 -- vsel; its reciprocal by vrefp + 2 steps) to p, normalised
//   0x82BAF58C..0x82BAF668  ALWAYS on the way out (hit or not): position / normal out of the frame -- read from the
//                           result record as it stands -- then position -= normal * afFatness
// FLAG (PC-platform): rwcTorusLineSegIntersect's SolveQuarticRoots evaluates its five inlined VMX powf cascades as
// powf (the tree's standing convention, see VmxPowF), so its damped Newton walk can stop on a neighbouring iterate:
// the torus arm agrees with the console to < 1e-4 on well-conditioned rows and ~2e-3 on a line tangent to the tube
// (tests/run_l2_cylinder_line.py, check T); the early-outs, the flat cap, the barrel and the way out are bit for bit
// (AALineClipper is the console's since 8b2adf55). FLAG (rule 6): the VMX denormal flush is not modelled.
// ===========================================================================
RwBool CylinderVolume::FatLineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                           VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace linemath;
    using linemath::Dot3; using linemath::MakeVec4; using linemath::Sub;   // this TU has helpers of these names

    const rw::math::vpu::Vector3 lvBase = MakeVec4(0.0f, 0.0f, 0.0f, 0.0f);          // var_230
    const rw::math::vpu::Vector3 lvAxis = MakeVec4(0.0f, 0.0f, 1.0f, 0.0f);          // var_220
    arResult.v = this;                // stw r30, 0(r29) @0x82BAEB68

    rw::math::vpu::Vector3 lavFrame[4];
    rw::math::vpu::Vector3 ownRows[4];
    ownRows[0]=mTransform.xAxis; ownRows[1]=mTransform.yAxis; ownRows[2]=mTransform.zAxis; ownRows[3]=mTransform.wAxis;
    if (lpTransform != 0)
    {
        rw::math::vpu::Vector3 transformRows[4];
        transformRows[0]=lpTransform->xAxis; transformRows[1]=lpTransform->yAxis; transformRows[2]=lpTransform->zAxis; transformRows[3]=lpTransform->wAxis;
        ComposeFrame(ownRows, transformRows, lavFrame);              // 0x82BAEB9C..0x82BAEC30
    }
    else
    {
        lavFrame[0] = ownRows[0];
        lavFrame[1] = ownRows[1];
        lavFrame[2] = ownRows[2];
        lavFrame[3] = ownRows[3];
    }
    const LocalFrame lLocal = InvertFrame(lavFrame);               // 0x82BAEC68..0x82BAECE8
    const rw::math::vpu::Vector3 lvStart = ToLocal(lLocal, arPt1);                   // v1 (var_210)
    const rw::math::vpu::Vector3 lvEnd   = ToLocal(lLocal, arPt2);                   // v0 (var_1A0)
    const rw::math::vpu::Vector3 lvDelta = Sub(lvEnd, lvStart);                      // vsubfp v2 @0x82BAED0C (var_200)
    const f32  lfFat           = mfRadius + afFatness;            // fadds f31 @0x82BAEC94
    const f32  lfHalfHeight    = mCylinderData.mfHalfHeight;                     // f28 (+0x44)
    const f32  lfRadiusSq      = mCylinderData.mfInnerRadius * mCylinderData.mfInnerRadius;              // fmuls f13 @0x82BAECBC
    const f32  lfCapHeight     = lfFat + lfHalfHeight;             // fadds f30 @0x82BAECCC
    const f32  lfNegHalfHeight = -lfHalfHeight;                    // fneg f26 @0x82BAED88
    const f32  lfNegCapHeight  = lfNegHalfHeight - lfFat;          // fsubs f0 @0x82BAED94

    if (lvStart.mV.z > lfCapHeight && lvEnd.mV.z > lfCapHeight)          // 0x82BAED38 / 0x82BAED70
    {
        return 0;
    }
    if (lfNegCapHeight > lvStart.mV.z && lfNegCapHeight > lvEnd.mV.z)    // 0x82BAEDB4 / 0x82BAEDEC
    {
        return 0;
    }

    const rw::math::vpu::Vector3 lvStartRadial = MakeVec4(lvStart.mV.x, lvStart.mV.y, 0.0f, lvStart.mV.w);   // stfs f29, var_258
    if (Dot3(lvStartRadial, lvStartRadial) > lfFat + lfRadiusSq)  // fadds @0x82BAEE00 ; vcmpgtfp. @0x82BAEE3C
    {
        if (0.0f > Dot3(Sub(ownRows[3], lvStart), lvDelta))       // vsubfp v0, v8, v1 @0x82BAEE4C ; @0x82BAEE78
        {
            return 0;
        }
    }

    RwBool lbHit = 0;                                              // r27
    bool   lbTorus = false;                                        // r28
    rw::math::vpu::Vector3   lvCapNormal = (lvDelta.mV.z > 0.0f)                        // vcmpgtfp. @0x82BAEEC4 -> v126
                       ? MakeVec4(-lvAxis.mV.x, -lvAxis.mV.y, -lvAxis.mV.z, -lvAxis.mV.w)   // vxor128 0x80000000 @0x82BAEEDC
                       : lvAxis;
    const f32 lfApproach      = Dot3(lvCapNormal, lvDelta);        // vmsum3fp128 v0 @0x82BAEEE0
    const f32 lfStartDistance = Dot3(lvCapNormal, lvStart);        // vmsum3fp128 v13 @0x82BAEEE8
    static const f64 KD_CAP_DISC_SLACK = 1.001;                    // dbl_821803A8 == 0x3FF004189374BC6A
    const f64 ldCapDiscLimit = static_cast<f64>(lfRadiusSq) * KD_CAP_DISC_SLACK;   // fmul f12, f13, f0 (double)
    const f32 lfCapT = RefinedRecip(lfApproach) * (lfCapHeight - lfStartDistance);   // fsubs @0x82BAEF24 ; vmulfp128 @0x82BAEF50
    const rw::math::vpu::Vector3 lvCapPoint = MaddSplat(lvDelta, lfCapT, lvStart);   // vmaddfp @0x82BAEF7C
    const f32 lfCapRadialSq = linemath::CapRadialSquared(lvCapPoint);   // @0x82BAEF94
    if (static_cast<f64>(lfCapRadialSq) < ldCapDiscLimit)          // fcmpu ; bge @0x82BAEFA4 (NaN: on)
    {
        arResult.lineParam = lfCapT;                               // stfs f0, 0x40(r29) @0x82BAEFA8
        arResult.position  = lvCapPoint;                           // stvx128 v0 @0x82BAEFAC
        arResult.normal    = lvCapNormal;                          // stvx128 v126 @0x82BAEFB0
        lbHit = 1;                                                 // li r27, 1 @0x82BAF588
    }
    else
    {
        const f32 lfFatRadius = mCylinderData.mfInnerRadius + lfFat;                  // fadds @0x82BAEFBC
        if (lfCapRadialSq < lfFatRadius * lfFatRadius)             // fmuls ; fcmpu ; bge @0x82BAEFC8
        {
            lbTorus = true;                                        // li r28, 1
        }

        Fraction lDist;
        if (rwcCylinderLineSegIntersect(&lDist, KF_LINE_ONE, mCylinderData.mfInnerRadius + lfFat, 0, 0, lvStart, lvDelta, lvBase,
                                        lvAxis) == 1)              // @0x82BAEFF4 ; cmpwi r3, 1 ; bne @0x82BAF00C
        {
            const f32 lfT = lDist.num / lDist.den;                 // fdivs @0x82BAF020
            const rw::math::vpu::Vector3 lvPoint = MaddSplat(lvDelta, lfT, lvStart); // vmaddfp @0x82BAF058
            if (lfHalfHeight > lvPoint.mV.z && lvPoint.mV.z > lfNegHalfHeight)   // 0x82BAF068 / 0x82BAF09C
            {
                arResult.position  = lvPoint;                      // stvx128 v0, r29, r25 @0x82BAF0B0
                arResult.lineParam = lfT;                          // stfs f0, 0x40(r29) @0x82BAF0B8
                lbHit = 1;                                         // li r27, 1 @0x82BAF0C4
                const rw::math::vpu::Vector3 lvRadial = MakeVec4(lvPoint.mV.x, lvPoint.mV.y, 0.0f, lvPoint.mV.w);   // stfs f29, var_258
                arResult.normal = MulSplat(lvRadial, RefinedRsqrt(Dot3(lvRadial, lvRadial)));   // 0x82BAF0E4..0x82BAF11C
            }
            else if (lfCapHeight > lvPoint.mV.z && lvPoint.mV.z > -lfCapHeight)   // 0x82BAF148 / 0x82BAF180 (fneg f0, f30)
            {
                lbTorus = true;                                    // li r28, 1 @0x82BAF198
                lvCapNormal = (lvPoint.mV.z > 0.0f)                   // vcmpgtfp. @0x82BAF1B8
                            ? lvAxis                               // vmr128 v126, v124
                            : MakeVec4(-lvAxis.mV.x, -lvAxis.mV.y, -lvAxis.mV.z, -lvAxis.mV.w);   // vxor128 @0x82BAF1D8
            }
        }

        if (lbTorus)                                               // cmplwi r28, 0 ; beq @0x82BAF1E0
        {
            // ---- the rounded cap edge (0x82BAF1E4) ----
            const rw::math::vpu::Vector3 lvCapCentre = MulSplat(lvCapNormal, lfHalfHeight);   // vmulfp128 @0x82BAF278
            const f32  lfBoxScale  = 1.5f;                         // flt_82004D04 == 0x3FC00000
            const f32  lfFatR      = mCylinderData.mfInnerRadius + lfFat;             // fadds f11 / f13 @0x82BAF260 / 0x82BAF26C
            const f32  lfNegFatR   = -mCylinderData.mfInnerRadius - lfFat;            // fneg ; fsubs @0x82BAF290 / 0x82BAF29C
            const rw::math::vpu::Vector3 lvBoxMax = MulSplat(MakeVec4(lfFatR, lfFatR, lfFat, 0.0f), lfBoxScale);        // v123
            const rw::math::vpu::Vector3 lvBoxMin = MulSplat(MakeVec4(lfNegFatR, lfNegFatR, -lfFat, 0.0f), lfBoxScale); // v122
            const rw::math::vpu::Vector3 lvRelStart = Sub(lvStart, lvCapCentre);     // vsubfp128 v124 @0x82BAF2B4
            const rw::math::vpu::Vector3 lvRelEnd   = MakeVec4(lvRelStart.mV.x + lvDelta.mV.x, lvRelStart.mV.y + lvDelta.mV.y,
                                             lvRelStart.mV.z + lvDelta.mV.z, lvRelStart.mV.w + lvDelta.mV.w);   // vaddfp128 @0x82BAF2D0

            AABBox lBox;
            lBox.mMin = lvBoxMin;
            lBox.mMax = lvBoxMax;
            const AALineClipper lClipper(lvRelStart, lvRelEnd, lBox);

            // 0x82BAF2DC..0x82BAF310: the box's slab parameters -- ((min - pad) - clipMin) * recip and
            // ((max + pad) - clipMin) * recip, per lane, then lane-wise min / max.
            const rw::math::vpu::Vector3 lvPad = lClipper.m_padding;
            const rw::math::vpu::Vector3 lvOrg = lClipper.m_origin;
            const rw::math::vpu::Vector3 lvRecip = lClipper.m_recip;
            const rw::math::vpu::Vector3 lvLo = Sub(Sub(lvBoxMin, lvPad), lvOrg);
            const rw::math::vpu::Vector3 lvHi = Sub(fatmath::Add(lvBoxMax, lvPad), lvOrg);
            const rw::math::vpu::Vector3 lvTa(__vmulfp(lvRecip.mV,lvLo.mV));
            const rw::math::vpu::Vector3 lvTb(__vmulfp(lvRecip.mV,lvHi.mV));
            const rw::math::vpu::Vector3 lvTlo(__vminfp(lvTa.mV,lvTb.mV));
            const rw::math::vpu::Vector3 lvThi(__vmaxfp(lvTa.mV,lvTb.mV));

            // 0x82BAF320..0x82BAF368: the entry = max(tlo.x, tlo.y, tlo.z, 0), the exit = min(thi.x, thi.y,
            // thi.z, 1), each step an fsubs + fsel (fsel d, a, b, c == a >= 0 ? b : c; a NaN takes c).
            f32 lfEnter = Fsel(lvTlo.mV.x - lvTlo.mV.y, lvTlo.mV.x, lvTlo.mV.y);
            f32 lfExit  = Fsel(lvThi.mV.x - lvThi.mV.y, lvThi.mV.y, lvThi.mV.x);
            lfEnter = Fsel(lfEnter - lvTlo.mV.z, lfEnter, lvTlo.mV.z);
            lfExit  = Fsel(lfExit - lvThi.mV.z, lvThi.mV.z, lfExit);
            lfEnter = Fsel(-lfEnter, KF_LINE_ZERO, lfEnter);       // fneg ; fsel f30, f12, f29, f0
            lfExit  = Fsel(KF_LINE_ONE - lfExit, lfExit, KF_LINE_ONE);   // fsubs ; fsel f0, f11, f13, f27

            if (lfEnter < lfExit)                                  // fcmpu ; bge @0x82BAF370 (NaN: none)
            {
                const f32 lfSpan = lfExit - lfEnter;               // fsubs f27 @0x82BAF378
                const rw::math::vpu::Vector3 lvClipDirection = MulSplat(lvDelta, lfSpan);                 // vmulfp128 @0x82BAF3CC
                const rw::math::vpu::Vector3 lvClipStart = MaddSplat(lvDelta, lfEnter, lvRelStart);       // vmaddcfp128 @0x82BAF3D4
                f32 lfRoot = KF_LINE_ZERO;                         // stfs f29, var_250
                if (rwcTorusLineSegIntersect(lfRoot, lvClipStart, lvClipDirection, mCylinderData.mfInnerRadius, lfFat) == 1   // @0x82BAF3D8
                    && (lfRoot < arResult.lineParam || lbHit == 0))   // fcmpu ; blt @0x82BAF3F0 ; cmplwi r27 @0x82BAF3F4
                {
                    const f32 lfT = linemath::ScalarMadd(lfSpan, lfRoot, lfEnter);                   // fmadds @0x82BAF408
                    arResult.lineParam = lfT;                      // stfs f0, 0x40(r29) @0x82BAF418
                    const rw::math::vpu::Vector3 lvPoint = MaddSplat(lvDelta, lfT, lvStart);              // vmaddfp @0x82BAF46C
                    arResult.position = lvPoint;                   // stvx128 v11, r29, r25 @0x82BAF474
                    const rw::math::vpu::Vector3 lvRel = Sub(lvPoint, lvCapCentre);  // vsubfp @0x82BAF470
                    const rw::math::vpu::Vector3 lvRadial = MakeVec4(lvRel.mV.x, lvRel.mV.y, 0.0f, lvRel.mV.w);    // stfs f29, var_208
                    const f32 lfRadialSq = Dot3(lvRadial, lvRadial);                    // vmsum3fp128 @0x82BAF4A0
                    f32 lfRadialLength = lfRadialSq * RefinedRsqrt(lfRadialSq);         // vmulfp128 @0x82BAF508
                    if (lfRadialSq == 0.0f)                        // vcmpeqfp128 @0x82BAF4C4 ; vsel @0x82BAF50C
                    {
                        lfRadialLength = 0.0f;
                    }
                    const rw::math::vpu::Vector3 lvRingOffset = MulSplat(MulSplat(lvRadial, RefinedRecip(lfRadialLength)), mCylinderData.mfInnerRadius);   // 0x82BAF51C..0x82BAF540
                    const rw::math::vpu::Vector3 lvTube = Sub(Sub(lvPoint, lvCapCentre), lvRingOffset);   // vsubfp @0x82BAF504 / 0x82BAF548
                    arResult.normal = MulSplat(lvTube, RefinedRsqrt(Dot3(lvTube, lvTube)));   // 0x82BAF54C..0x82BAF580
                    lbHit = 1;                                     // li r27, 1 @0x82BAF588
                }
            }
        }
    }

    // ---- out of the frame, hit or not (0x82BAF58C): the result record as it stands ----
    if (lpTransform != 0)
    {
        arResult.position = FramePoint(lavFrame, arResult.position);   // vmaddfp128 chain @0x82BAF5B4..0x82BAF5CC
        arResult.normal   = FrameDirection(lavFrame, arResult.normal);
    }
    else
    {
        arResult.position = FramePoint(ownRows, arResult.position);    // 0x82BAF600..0x82BAF610
        arResult.normal   = FrameDirection(ownRows, arResult.normal);  // 0x82BAF618..0x82BAF62C
    }
    arResult.position = Sub(arResult.position, MulSplat(arResult.normal, afFatness));   // 0x82BAF660 / 0x82BAF664
    return lbHit;
}

// ===========================================================================
// rw::collision::CylinderVolume::LineSegIntersect @ 0x82BAF688 (8 insns) -- the descriptor's lineSegIntersect slot
// (VolumeVTables.cpp, unparked 2026-09-28): `lfs f0, 0x50(r3) ; fadds f13, f0, f1 ; fcmpu f13, 0.0 (flt_82001CC0) ;
// bne` -- a total fatness of exactly 0 tail-calls the thin arm, anything else (a NaN included: bne is taken on an
// unordered compare) the fat arm, with the arguments untouched.
// ===========================================================================
RwBool CylinderVolume::LineSegIntersect(const Vector3& arPt1, const Vector3& arPt2,
                                        const Matrix44Affine* lpTransform,
                                        VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    if (mfRadius + afFatness != 0.0f)
        return FatLineSegIntersect(arPt1, arPt2, lpTransform, arResult, afFatness);
    return ThinLineSegIntersect(arPt1, arPt2, lpTransform, arResult);
}

} // namespace collision
} // namespace rw
