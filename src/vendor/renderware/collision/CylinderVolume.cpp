#include "vendor/renderware/collision/CylinderVolume.hpp"
#include "vendor/renderware/collision/AALineClipper.hpp"
#include "vendor/renderware/collision/LineSegIntersect.hpp"
#include "SDKs/EATech/include/rw/math/vpu/detail/scalar_operation_inline.h"   // Pow, Sqrt
#include "SDKs/EATech/rwcollision/volume_debug_access.h"   // rw::collision::VEC_EPSILON (DWARF volume.h:37), filled by 0x82C73C10 (slot 0x82CD3C44)

#include "vendor/renderware/collision/AABBox.hpp"       // AABBox + math::vpu::Vector3 -- moved OUT of
                                                        //   CylinderVolume.hpp on 2026-08-27 so game
                                                        //   TUs can include the header; see its banner
#include <new>
#include "rw/rwcore_structs.h"
#include "rw/math/vpu/matrix44affine_operation.h"   // Mult (CreateGPInstance)
#include "vendor/renderware/collision/GPInstance.hpp"   // GPInstance + g_aGPVolumeMethods

#include <cmath>     // sqrt, fabs
#include "types.hpp"   // uintptr_t (the console 32-bit mVolumeTag pointer image)
#include <cstring>   // memcpy (GetMaximumFeature edge copy)

// ===========================================================================
// rw::collision::CylinderVolume -- reconstructed from BURNOUT_X360_ARTIST.XEX.
//
// The X360 bodies are hand-vectorised VMX/AltiVec. Following this directory's
// precedent (TriangleVolume.cpp / GPCylinder.cpp), these are SEMANTIC
// reconstructions lowered to portable scalar float maths, preserving the store
// order, offsets and every side effect. The VMX reciprocal-sqrt idiom
// (vrsqrtefp + two Newton-Raphson refines, then x * rsqrt(x)) de-optimises to
// the exact sqrt it approximates; the vcmpeqfp/vsel zero-guard is kept.
//
// CreateGPInstance @ 0x82BAC7F8 IS HOMED HERE as of 2026-08-19 (wave Q6
// cluster C4). Its former park reason -- "un-homed GP VolumeMethods table
// unk_82F918F0[5] (runtime dispatch rodata)" -- was stale: that table is
// rw::collision::g_aGPVolumeMethods, defined in GPRegistration.cpp since
// 2026-08-18 and re-dumped from the image again this cluster
// (scratchpad/waveQ6/ida_vt2/out.json).
//
// The line tests, at the foot of this file with the torus test and its quartic solver (0x82BACA30..0x82BAF688 in ARTIST):
//   LineSegIntersect     @ 0x82BAF688 --   8 insns, the tail-call dispatcher
//   FatLineSegIntersect  @ 0x82BAEB10 -- 733 insns
//   ThinLineSegIntersect @ 0x82BADCE0 -- 441 insns
// ===========================================================================

namespace rw
{
namespace collision
{

// --- Initialize's +0x40 stamp: NOT a .rdata constant -----------------------
// dword_8327EEF4 -- module-scope word stamped at +0x40, loaded via
// `lis/addi dword_8327EEE0 ; lwz +0x14`.
//
// CORRECTED 2026-08-18 (waveQ5 C1, headless IDA on a private .i64 copy). The
// old comment here called this an "un-recovered .rdata Initialize stamp", i.e.
// a compile-time constant whose value the export happened not to carry. It is
// neither: dword_8327EEE0 is the SEVEN-ENTRY RUNTIME Volume descriptor table
// (rw::collision::gVolumeVTable, defined in SDKs/EATech/rwcollision/volume.cpp
// and filled by rw::collision::Volume::InitializeVTable @ 0x82BB03A8), and
// +0x14 is slot 5 == VOLUMETYPECYLINDER. So the stamp is a RUNTIME READ of
// gVolumeVTable[5] -- the cylinder Volume descriptor POINTER -- exactly the
// value PrimitiveIntersect.cpp's GetVolumeVTable reads back from Volume+0x40.
// The image bytes at 0x8327EEE0..0x8327EEFC are all ZERO (they are .data, not
// .rdata) -- AGENTS gotcha 13: a zero there is "not written yet", not a value.
//
// HOST REPRESENTATION (2026-08-18, wave Q5 integration): the +0x40 slot holds
// the 4-byte VolumeType enum for the record's whole lifetime (an x64 pointer
// would overlap +0x44, and the 96-byte serialised record cannot grow); every
// reader recovers the console pointer as gVolumeVTable[enum]. So Initialize
// stamps VOLUMETYPECYLINDER (5, the index the console pointer sits at).
// Derivation: scratchpad/waveQ5/rwc3.owner.md section 7 / volume.cpp foot.
static const u32 KU_CYLINDER_VOLUME_TYPE = 5u;   // gVolumeVTable[5] = &unk_82F91894

// --- Initialize's default local-frame seed rows ----------------------------
// RECOVERED 2026-08-18 (waveQ5 C1, headless IDA on a private .i64 copy). These
// were three `extern const Vec4` declarations FLAGGED as "un-recovered axis
// seeds", i.e. three permanent link holes standing in for values that were in
// the image all along. They are the three IDENTITY BASIS ROWS of the SDK's
// I/J/K run, and the .rdata carries them verbatim:
//   0x82181500  w::math::vpu::detail::gIVector  3F800000 00000000 00000000 00000000
//   0x82181510  unk_82181510                    00000000 3F800000 00000000 00000000
//   0x82181520  unk_82181520                    00000000 00000000 3F800000 00000000
// (The IDA symbol is TRUNCATED to `w::math::vpu::detail::gIVector` -- AGENTS
// gotcha 6; the real name is rw::math::vpu::detail::gIVector.)
//
// Spelled as file-scope constants here, not as a new global, for the same
// reason GameSource/Director/Camera/Utils/CameraUtils.cpp:136 spells gIVector
// as a local KV_AXIS_X: the SDK's rw::math::vpu::detail basis run has no home
// TU anywhere in this tree, and inventing `rw::collision::g_vIVector` to
// satisfy three reads would be a second definition of a name that belongs to
// rw::math::vpu::detail (AGENTS gotcha 7). When that home lands, these three
// become references to it.
namespace
{
    const Vec4 KV_BASIS_X = { 1.0f, 0.0f, 0.0f, 0.0f };   // gIVector     @0x82181500
    const Vec4 KV_BASIS_Y = { 0.0f, 1.0f, 0.0f, 0.0f };   // unk_82181510 @0x82181510
    const Vec4 KV_BASIS_Z = { 0.0f, 0.0f, 1.0f, 0.0f };   // unk_82181520 @0x82181520
}

namespace
{
    // vspltisw(-1)/vslw sign-mask abs + the vmulfp/rsqrt fold: |1 - c^2| forced
    // to 0 by the vcmpeqfp/vsel guard, otherwise its true square root.
    inline f32 GuardedSqrt(f32 afValue)
    {
        return (afValue == 0.0f) ? 0.0f : afValue * (1.0f / std::sqrt(afValue));
    }

    // --- CreateGPInstance's transform prologue ------------------------------
    // vmaddfp vD,vA,vB,vC == vA*vC + vB in this family's asm. All FOUR VMX
    // lanes are computed: for an affine matrix the w column is 0, but the
    // console does not special-case it, so neither does this. (The same two
    // shapes CapsuleVolume.cpp uses -- each TU translates its OWN asm, which is
    // this directory's precedent, cf. TriangleVolume.cpp's TransformPoint /
    // TransformDirection pair.)

    // Rotate a direction row by the transform's 3x3, in the asm's accumulation
    // order: dir.x*row0, then += dir.y*row1, then += dir.z*row2.
    inline Vec4 RotateByTransform3x3(const Vec4& arDir, const Vec4* lapRows)
    {
        Vec4 lvOut;
        lvOut.x = arDir.x * lapRows[0].x;
        lvOut.y = arDir.x * lapRows[0].y;
        lvOut.z = arDir.x * lapRows[0].z;
        lvOut.w = arDir.x * lapRows[0].w;

        lvOut.x = arDir.y * lapRows[1].x + lvOut.x;
        lvOut.y = arDir.y * lapRows[1].y + lvOut.y;
        lvOut.z = arDir.y * lapRows[1].z + lvOut.z;
        lvOut.w = arDir.y * lapRows[1].w + lvOut.w;

        lvOut.x = arDir.z * lapRows[2].x + lvOut.x;
        lvOut.y = arDir.z * lapRows[2].y + lvOut.y;
        lvOut.z = arDir.z * lapRows[2].z + lvOut.z;
        lvOut.w = arDir.z * lapRows[2].w + lvOut.w;
        return lvOut;
    }

    // Transform a point by the full affine matrix. ACCUMULATION ORDER is the
    // asm's: row3 is folded in FIRST (`vmaddfp v0, v2, v7, v0` == point.x*row0
    // + row3), then point.y*row1, then point.z*row2.
    inline Vec4 TransformPointByTransform(const Vec4& arPoint, const Vec4* lapRows)
    {
        Vec4 lvOut;
        lvOut.x = arPoint.x * lapRows[0].x + lapRows[3].x;
        lvOut.y = arPoint.x * lapRows[0].y + lapRows[3].y;
        lvOut.z = arPoint.x * lapRows[0].z + lapRows[3].z;
        lvOut.w = arPoint.x * lapRows[0].w + lapRows[3].w;

        lvOut.x = arPoint.y * lapRows[1].x + lvOut.x;
        lvOut.y = arPoint.y * lapRows[1].y + lvOut.y;
        lvOut.z = arPoint.y * lapRows[1].z + lvOut.z;
        lvOut.w = arPoint.y * lapRows[1].w + lvOut.w;

        lvOut.x = arPoint.z * lapRows[2].x + lvOut.x;
        lvOut.y = arPoint.z * lapRows[2].y + lvOut.y;
        lvOut.z = arPoint.z * lapRows[2].z + lvOut.z;
        lvOut.w = arPoint.z * lapRows[2].w + lvOut.w;
        return lvOut;
    }
}

// ---------------------------------------------------------------------------
// CylinderVolume::Initialize @ 0x82BAD3F0
//
//   lwz r11, 0(r3) ; beq -> return 0          ; volume = *appVolume, NULL guard
//   stfs flt_82001CC0(0.0), 0x50              ; mfFatness = 0 (pre-clear)
//   stw  0, 0x54 / 0x58                        ; mu54 / mu58 = 0
//   stw  1, 0x5C                               ; muFlags = 1
//   stw  dword_8327EEF4, 0x40                  ; mInitWord = <module word>
//   stfs f3, 0x50 ; stfs f1, 0x48 ; stfs f2, 0x44   ; fatness / radius / half-h
//   stvx128 gIVector,     r11(0x00)            ; maFrame[0]
//   stvx128 0,            r11(0x30)            ; maFrame[3]
//   stvx128 unk_82181510, r11(0x10)            ; maFrame[1]
//   stvx128 unk_82181520, r11(0x20)            ; maFrame[2]
//   returns the volume pointer.
// ---------------------------------------------------------------------------
inline CylinderVolume::CylinderVolume(f32 afRadius, f32 afHalfHeight, f32 afFatness)
    : Volume(VOLUMETYPECYLINDER)
{
    mfRadius = afFatness;
    mCylinderData.mfInnerRadius = afRadius;
    mCylinderData.mfHalfHeight = afHalfHeight;
}

CylinderVolume* CylinderVolume::Initialize(const ::rw::Resource& arResource,
                                           f32 afRadius, f32 afHalfHeight, f32 afFatness)
{
    void* lpMemory = arResource.GetMemoryResource();
    return lpMemory ? new (lpMemory) CylinderVolume(afRadius, afHalfHeight, afFatness) : 0;
}

// ---------------------------------------------------------------------------
// CylinderVolume::GetBBoxDiag @ 0x82BAC7B8
//
//   lfs f0, 0x48(r4)  ; radius       lfs f13, 0x44(r4)  ; half-height
//   diag lane quad = { radius, radius, half-height, 0 }
//   vcfsx(vspltisw 2) = 2.0 ; diag *= 2.0 ; stvx128 -> r3 (return slot)
// X360 struct-return convention: r3 = the 16-byte return slot, r4 = this.
// ---------------------------------------------------------------------------
math::vpu::Vector3 CylinderVolume::GetBBoxDiag() const
{
    const Vector3 dimensions(mCylinderData.mfInnerRadius, mCylinderData.mfInnerRadius,
                             mCylinderData.mfHalfHeight);
    return Vector3(__vmulfp(dimensions.mV, __vcfsx(__vspltisw(2), 0)));
}

// ---------------------------------------------------------------------------
// CylinderVolume::CreateGPInstance @ 0x82BAC7F8  (98 instructions)
//
// r3 = this, r4 = &arInst, r5 = lpTransform (may be NULL). No null guard on r4
// -- the console dereferences it unconditionally.
//
//   cmplwi cr6, r5, 0 ; beq -> loc_82BAC89C (local path)
//   [transform path] all FOUR frame rows are transformed at once, the first
//     three as DIRECTIONS (3x3 only) and the fourth as a POINT (row3 folded in
//     first). The four results live in v0 = frame[0], v13 = frame[1],
//     v11 = frame[2], v12 = frame[3].
//   [local path]     the same four registers loaded straight from +0x00/+0x10/
//                    +0x20/+0x30 -- identical register assignment, which is why
//                    the store block below is shared.
//
//   then, in STORE ORDER:
//     stw     r11, 0x84(r4)      mVolumeTag         = (console 32-bit) this
//     stvx128 v12, r0,  r4       mPos       (+0x00) = frame[3]  (all 4 lanes)
//     stb     1,   0x8C(r4)      mNumFaceNormals    = 1
//     stw     5,   0x90(r4)      mVolumeType        = 5 (GPInstance::CYLINDER)
//     stb     1,   0x8D(r4)      mNumEdgeDirections = 1
//     stw     0,   0x88(r4)      mUserTag           = 0
//     stvx128 v13, r4, 0x20      mFaceNormals[1]    = frame[1]
//     stvx128 v0,  r4, 0x30      mFaceNormals[2]    = frame[0]
//     stvx128 v11, r4, 0x40      mEdgeDirections[0] = frame[2]
//     stvx128 v11, r4, 0x10      mFaceNormals[0]    = frame[2]   (the SAME row
//                                                     as the edge direction)
//     [+0x70 read-modify-write #1] mDimensions.x = mfHalfHeight (+0x44)
//     [+0x70 read-modify-write #2] mDimensions.y = mfRadius     (+0x48)
//     lwz     r10, 0x90(r4)      (the type is RE-READ from the instance, not
//                                 reused from the immediate in r3)
//     stw     r6,  0x94(r4)      mFlags   = this->muFlags (+0x5C)
//     stfs    f0,  0x80(r4)      mFatness = this->mfFatness (+0x50)
//     mMethods (+0xA4) = unk_82F918F0[type]   (4 words on console)
//     li r3, 1 ; blr
//
// TWO CONSOLE FACTS WORTH KEEPING, because both look like bugs and are not:
//
//  1. mNumFaceNormals is 1 while THREE face-normal rows are written. The
//     console stores the whole frame into +0x10/+0x20/+0x30 and then declares
//     only one of them live. GPCylinder's SAT callbacks
//     (g_aGPVolumeMethods[5], @0x82BAE430 / 0x82BAD7F8 / 0x82BAD938) read the
//     cylinder as "one face axis + one edge axis", so rows [1] and [2] are
//     carried but not enumerated. Reproduced exactly, not tidied.
//
//  2. The +0x70 stores are two separate READ-MODIFY-WRITE round trips through
//     a stack scratch quadword (`lvx128 +0x70 ; stvx128 stack ; stfs lane ;
//     lvx128 stack ; stvx128 +0x70`), lane x first and then lane y. Lanes z
//     and w of mDimensions are therefore left EXACTLY as the caller's buffer
//     had them -- NOT zeroed. Same treatment CapsuleVolume::CreateGPInstance
//     gets for its single lane-x write.
//
// CHECKLIST A (console literals vs host values): the console copies the
// VolumeMethods row with four lwz/stw pairs after `slwi r11, r10, 4` (its
// VolumeMethods is 4 x 4-byte pointers = 0x10 bytes). Those literals are
// CONSOLE-ONLY and stay in this comment: GPInstance::mMethods is
// pointer-widened on x64 (GPInstance.hpp), so the copy below is a whole-struct
// assignment and the index is a typed array index -- never a byte base +
// (type << 4).
// ---------------------------------------------------------------------------
RwBool CylinderVolume::CreateGPInstance(GPInstance& arInst, const Matrix44Affine* lpTransform) const
{
    Matrix44Affine lTransform;
    if (lpTransform)
    {
        lTransform = math::vpu::Mult(mTransform, *lpTransform);
    }
    else
    {
        lTransform = mTransform;
    }
    static_cast<GPCylinder&>(arInst).Initialize(lTransform.GetW(), lTransform.GetZ(), lTransform.GetY(), lTransform.GetX(),
                                                mCylinderData.mfHalfHeight, mCylinderData.mfInnerRadius,
                                                mfRadius, reinterpret_cast<u32>(this), 0, muFlags);
    return 1;
}

// ---------------------------------------------------------------------------
// CylinderVolume::GetBBox @ 0x82BAD490
//
// Three paths (asm-attested):
//   1. lpTransform == NULL: local axis-aligned box, half-extent
//      { radius+fatness, radius+fatness, halfHeight+fatness }, centred at the
//      origin -> min = -extent, max = +extent.
//   2. lpTransform != NULL, !abTight: loose bounding-sphere half-extent
//      splat( sqrt( (fatness+halfHeight)^2 + (fatness+radius)^2 ) ) about the
//      transform translation (row 3).
//   3. lpTransform != NULL, abTight: tight oriented half-extent per world axis
//      i, with the cylinder axis = the transform's row-2 (lvx128 [r4+0x20]):
//        extent[i] = |axis[i]| * (fatness+halfHeight)
//                  + sqrt(|1 - axis[i]^2|) * (fatness+radius)
//      about the transform translation (row 3).
// All paths: min = centre - extent, max = centre + extent; returns 1.
// ---------------------------------------------------------------------------
static __vector4 CylinderSqrt(__vector4 value)
{
    const __vector4 zero = __vspltisw(0);
    const __vector4 one = __vcfsx(__vspltisw(1), 0);
    const __vector4 half = __vcfsx(__vspltisw(1), 1);
    const __vector4 isZero = __vcmpeqfp(zero, value);
    __vector4 estimate = __vrsqrtefp(value);
    __vector4 square = __vmulfp(estimate, estimate);
    __vector4 scale = __vmulfp(estimate, half);
    __vector4 correction = __vnmsubfp(value, square, one);
    estimate = __vmaddfp(scale, correction, estimate);
    square = __vmulfp(estimate, estimate);
    scale = __vmulfp(estimate, half);
    correction = __vnmsubfp(value, square, one);
    estimate = __vmaddfp(scale, correction, estimate);
    return __vsel(__vmulfp(value, estimate), zero, isZero);
}

static __vector4 CylinderAxisExtent(__vector4 axis, __vector4 height, __vector4 radius)
{
    const __vector4 ones = __vspltisw(-1);
    const __vector4 sign = __vslw(ones, ones);
    const __vector4 sq = __vmulfp(axis, axis);
    const f32 square = sq.x;
    const f32 difference = 1.0f - square;
    const __vector4 absDifference = __vandc(__vspltw(__lvlx(&difference, 0), 0), sign);
    const __vector4 axial = __vmulfp(__vandc(axis, sign), height);
    return __vmaddfp(CylinderSqrt(absDifference), radius, axial);
}

RwBool CylinderVolume::GetBBox(const Matrix44Affine* lpTransform, RwBool abTight, AABBox& arResult) const
{
    const f32 radial = mfRadius + mCylinderData.mfInnerRadius;
    const f32 axial = mfRadius + mCylinderData.mfHalfHeight;
    if (!lpTransform)
    {
        const Vector3 extent(radial, radial, axial);
        const __vector4 ones = __vspltisw(-1);
        const __vector4 sign = __vslw(ones, ones);
        arResult.mMax = extent;
        arResult.mMin.mV = __vxor(extent.mV, sign);
        return 1;
    }
    __vector4 extent;
    if (!abTight)
    {
        volatile f32 radiusSquare = radial * radial;
        const f32 distanceSquare = axial * axial + radiusSquare;
        const __vector4 distance = CylinderSqrt(__vspltw(__lvlx(&distanceSquare, 0), 0));
        const f32 d = distance.x;
        extent = Vector3(d, d, d).mV;
    }
    else
    {
        const __vector4 axis = lpTransform->zAxis.mV;
        const __vector4 height = __vspltw(__lvlx(&axial, 0), 0);
        const __vector4 radius = __vspltw(__lvlx(&radial, 0), 0);
        const __vector4 x = CylinderAxisExtent(__vspltw(axis, 0), height, radius);
        const __vector4 y = CylinderAxisExtent(__vspltw(axis, 1), height, radius);
        const __vector4 z = CylinderAxisExtent(__vspltw(axis, 2), height, radius);
        // The original builds this row from the spilled axis-x square; its W
        // lane survives the three component inserts.
        const __vector4 axisX = __vspltw(axis, 0);
        extent = __vrlimi(__vmulfp(axisX, axisX), x, 8, 0);
        extent = __vrlimi(extent, y, 4, 0);
        extent = __vrlimi(extent, z, 2, 0);
    }
    const __vector4 centre = lpTransform->wAxis.mV;
    arResult.mMin.mV = __vsubfp(centre, extent);
    arResult.mMax.mV = __vaddfp(centre, extent);
    return 1;
}

// ---------------------------------------------------------------------------
// CylinderVolume::GetMaximumFeature @ 0x82BAC988
//
//   axis   = maFrame[1] (+0x10)   centre = maFrame[3] (+0x30)
//   h      = mfHalfHeight (+0x44, splat)
//   P0     = centre + axis*h      (vmaddfp: axis*h + centre)
//   P1     = centre - axis*h      (vsubfp:  centre - axis*h)
//   FeatureEdge(edge, P0, P1) ; memcpy(feature+0x10, edge, 0x40) ; numedges = 1
// abCcw (r4) / arDir (r5) are dead in the asm.
// ---------------------------------------------------------------------------
RwBool CylinderVolume::GetMaximumFeature(RwBool /*abCcw*/, const Vector3& /*arDir*/, Feature& arResult) const
{
    // As CapsuleVolume's, with GetHalfHeight() returned by value: each VecFloat(const float&) splats a stack
    // copy (ARTIST stfs 0x50 + lvlx at 0x82BAC9A0 / 0x82BAC9C4); the edge is assigned from the constructor's this.
    arResult.edges[0] = FeatureEdge(mTransform.wAxis + mTransform.yAxis * VecFloat(GetHalfHeight()),
                                    mTransform.wAxis - mTransform.yAxis * VecFloat(GetHalfHeight()));
    arResult.numedges = 1;
    return 1;
}

// ===========================================================================
// rw::collision::SolveQuarticRoots @ 0x82BACA30
// Called by rwcTorusLineSegIntersect. A damped Newton search for one root of c4 x^4 + c3 x^3 + c2 x^2 + c1 x + c0, lafCoefficients[k] the factor
// of x^k. The powers are rwmath's Pow, five times a step (0x82BACAF4..0x82BAD37C). The damping falls from 1 to 0.02 over the fifty steps. The
// test at the foot reads the value taken before the last step, so the root returned is one step beyond the one tested.
// Constants: 4.0 0x82004EF4, 3.0 0x82004270, 2.0 0x82001D9C, FLT_MAX 0x821802D8 (as a double 0x82180398), 1e-6 0x820AD47C, 50.0 0x820138DC,
// 0.02 0x82005574, 0.001 0x82013F90. No build at hand has the locals; their names are ours.
// ===========================================================================

RwBool SolveQuarticRoots(f32 lafCoefficients[5], f32& arRoot)
{
    using namespace rw::math::vpu;


    f32 lfRoot = 0.0f;
    f32 lfValue = FLT_MAX;   // 0x821802D8
    const f32 lfDerivative3 = lafCoefficients[4] * 4.0f;   // 0x82004EF4
    const f32 lfDerivative2 = lafCoefficients[3] * 3.0f;   // 0x82004270
    const f32 lfDerivative1 = lafCoefficients[2] * 2.0f;
    const f32 lfDerivative0 = lafCoefficients[1];
    s32 liIteration = 0;

    while (fabs(lfValue) > 1.0e-6f && liIteration < 50)   // 0x820AD47C
    {
        lfValue = Pow(VecFloat(lfRoot), 4.0f) * lafCoefficients[4] + Pow(VecFloat(lfRoot), 3.0f) * lafCoefficients[3]
                + Pow(VecFloat(lfRoot), 2.0f) * lafCoefficients[2] + lafCoefficients[1] * lfRoot + lafCoefficients[0];
        const f32 lfSlope = Pow(VecFloat(lfRoot), 3.0f) * lfDerivative3 + Pow(VecFloat(lfRoot), 2.0f) * lfDerivative2
                          + lfDerivative1 * lfRoot + lfDerivative0;
        const f32 lfDamping = (50.0f - liIteration) * 0.02f;   // 0x820138DC, 0x82005574
        lfRoot -= lfDamping * (lfValue / lfSlope);
        ++liIteration;
    }

    arRoot = lfRoot;
    RwBool lbConverged = 0;
    if (fabs(lfValue) < 0.001f)   // 0x82013F90
    {
        lbConverged = 1;
    }
    return lbConverged;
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

// ===========================================================================
// rw::collision::rwcTorusLineSegIntersect @ 0x82BADAB0
// Called by CylinderVolume::FatLineSegIntersect. The line start + t * dir against a torus round the z axis: the squared distances give a quartic
// in t. Two of its coefficients and the constant term pass through a VecFloat (0x82BADBFC, 0x82BADC2C, 0x82BADCA8). 8.0 is 0x82004C88.
// ===========================================================================
s32 rwcTorusLineSegIntersect(f32& arDist,          // r3
                             rw::math::vpu::Vector3 aLineStart,      // v1 (canonical `orig`)
                             rw::math::vpu::Vector3 aLineDir,        // v2 (canonical `dir`)
                             f32 afMajorRadius,    // f1
                             f32 afMinorRadius)    // f2
{
    using namespace rw::math::vpu;

    arDist = 0.0f;

    const f32 lfMajorSquare = afMajorRadius * afMajorRadius;
    const f32 lfMinorSquare = afMinorRadius * afMinorRadius;
    const f32 lfDirectionSquare = Dot(aLineDir, aLineDir);
    const f32 lfStartDotDirection = Dot(aLineStart, aLineDir);
    const f32 lfDistance = Dot(aLineStart, aLineStart) - (lfMinorSquare + lfMajorSquare);
    const f32 lfFourMajor = lfMajorSquare * 4.0f;   // 0x82004EF4
    const VecFloat lHeight = lfMinorSquare - aLineStart.Z() * aLineStart.Z();

    f32 lafCoefficients[5];
    lafCoefficients[0] = lfDistance * lfDistance - lHeight * lfFourMajor;
    lafCoefficients[1] = lfDistance * lfStartDotDirection * 4.0f + aLineDir.Z() * (lfMajorSquare * 8.0f) * aLineStart.Z();
    lafCoefficients[2] = lfStartDotDirection * lfStartDotDirection * 4.0f + lfDistance * lfDirectionSquare * 2.0f + aLineDir.Z() * lfFourMajor * aLineDir.Z();
    lafCoefficients[3] = lfStartDotDirection * lfDirectionSquare * 4.0f;
    lafCoefficients[4] = lfDirectionSquare * lfDirectionSquare;

    return SolveQuarticRoots(lafCoefficients, arDist) != 0;
}

// ===========================================================================
// rw::collision::CylinderVolume::ThinLineSegIntersect @ 0x82BADCE0 (441 insns). The zero-fatness arm of the cylinder's line kernel: the dispatcher
// CylinderVolume::LineSegIntersect @0x82BAF688 tail-calls it when mfFatness + the caller's fatness is exactly 0. The cylinder is the
// frame's z axis, |z| <= mfHalfHeight (+0x44), radius mfRadius (+0x48); read in the frame (composed with
// lpTransform when given), the answer written back out of it.
//   0x82BADD48              result.v = this (hit or not)
//   0x82BADD70..0x82BADDFC  the frame composed with lpTransform ; 0x82BADE28..0x82BADEC0 its inverse,
//                           the two points into it, delta = end - start
//   0x82BADEEC / 0x82BADF24 both points beyond +mfHalfHeight: a miss (vcmpgtfp. "all": a NaN compares false)
//   0x82BADF64 / 0x82BADF9C both points beyond -mfHalfHeight: a miss
//   0x82BADFD8..0x82BAE044  the start radially outside (x^2 + y^2 of (x, y, 0), vmsum3fp128, > r^2 fmuls) and moving
//                           away: (T - start) . delta < 0 with T = the volume's OWN translation row mTransform.wAxis (vsubfp
//                           v12, v8, v1 -- v8 is `lvx128 v8, this + 0x30` @0x82BADD68, never composed, not the local
//                           origin; z lane zeroed) -- CONSOLE QUIRK, reproduced: for a cylinder whose frame has a
//                           translation the test is taken against the wrong point
//   0x82BAE06C..0x82BAE1A0  the start beyond a cap: the cap plane n . p = mfHalfHeight with n = the axis, negated
//                           (vxor 0x80000000, every lane) when delta.z > 0; t = (h - n.start) * Reciprocal(n.delta)
//                           (vrefp + 2 steps), p = delta * t + start (vmaddfp), and a hit when p.x^2 + p.y^2
//                           (vmulfp128 y*y, vmaddfp x*x + .) < r^2 (`fcmpu ; bge 0x82BAE1BC` @0x82BAE1A0: bge is
//                           TAKEN on an unordered compare, so a NaN goes on to the barrel): lineParam t, position p,
//                           normal n
//   0x82BAE1BC..0x82BAE288  the barrel: rwcCylinderLineSegIntersect(1.0, mfRadius, invert 0, ignoreInside 0, start,
//                           delta, base 0, axis z) must answer 1; t = num / den (fdivs), p = delta * t + start
//                           (vmaddfp), and a hit only while h > p.z > -h (vcmpgtfp.): lineParam t, position p,
//                           normal (p.x, p.y, 0, p.w) * Normalize of its x^2 + y^2 (vmsum3fp128, vrsqrtefp + 2 steps)
//   0x82BAE304..0x82BAE3A0  position / normal back out of the frame (the composed one, or the volume's own rows)
// volParam is never written. The caller's fatness is not read: the console reloads f1 with 1.0 (the axis' |a|^2) at
// 0x82BADD28.
// ===========================================================================
RwBool CylinderVolume::ThinLineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                            VolumeLineSegIntersectResult& arResult) const
{
    using namespace rw::math::vpu;

    const Vector3 lOrigin(0.0f, 0.0f, 0.0f);
    const Vector3 lAxis(0.0f, 0.0f, 1.0f);
    arResult.v = this;

    Matrix44Affine lTransform;
    Matrix44Affine lLocal;
    if (lpTransform)
    {
        lLocal = mTransform * *lpTransform;
        lTransform = lLocal;
    }
    else
    {
        lLocal = mTransform;
    }
    const Matrix44Affine lInverse = InverseOfMatrixWithOrthonormal3x3(lLocal);

    const Vector3 lStart = TransformPoint(arPt1, lInverse);
    const Vector3 lEnd = TransformPoint(arPt2, lInverse);
    const Vector3 lSegment = lEnd - lStart;
    const f32 lfHalfHeight = GetHalfHeight();
    const f32 lfRadiusSquare = GetInnerRadius() * GetInnerRadius();

    // Both ends beyond the same cap: no hit.
    if (lStart.Z() > lfHalfHeight && lEnd.Z() > lfHalfHeight)
    {
        return 0;
    }
    if (lStart.Z() < -lfHalfHeight && lEnd.Z() < -lfHalfHeight)
    {
        return 0;
    }

    // Outside the barrel and moving away from it: no hit. The console takes the volume's own position here, not the origin of the
    // local frame (0x82BADFB0).
    Vector3 lStartRadial = lStart;
    lStartRadial.SetZ(0.0f);
    Vector3 lToAxis = mTransform.wAxis - lStart;
    lToAxis.SetZ(0.0f);
    if (MagnitudeSquared(lStartRadial) > lfRadiusSquare && Dot(lToAxis, lSegment) < 0.0f)
    {
        return 0;
    }

    RwBool lbHit = 0;
    if (lStart.Z() > lfHalfHeight || lStart.Z() < -lfHalfHeight)
    {
        Vector3 lNormal = lAxis;
        if (lSegment.Z() > 0.0f)
        {
            lNormal = -lAxis;
        }
        const f32 lfTime = (lfHalfHeight - Dot(lNormal, lStart)) / Dot(lNormal, lSegment);
        const Vector3 lPoint = lStart + lSegment * lfTime;
        const f32 lfDistanceSquare = lPoint.X() * lPoint.X() + lPoint.Y() * lPoint.Y();
        if (lfDistanceSquare < lfRadiusSquare)
        {
            arResult.lineParam = lfTime;
            arResult.position = lPoint;
            arResult.normal = lNormal;
            lbHit = 1;
        }
    }

    if (!lbHit)
    {
        Fraction lDistance;
        if (rwcCylinderLineSegIntersect(&lDistance, 1.0f, GetInnerRadius(), 0, 0, lStart, lSegment, lOrigin, lAxis) != 1)
        {
            return 0;
        }
        const f32 lfTime = lDistance.num / lDistance.den;
        const Vector3 lPoint = lStart + lSegment * lfTime;
        if (!(lPoint.Z() < lfHalfHeight && lPoint.Z() > -lfHalfHeight))
        {
            return 0;
        }
        arResult.lineParam = lfTime;
        arResult.position = lPoint;
        arResult.normal = lPoint;
        arResult.normal.SetZ(0.0f);
        arResult.normal = Normalize(arResult.normal);
    }

    if (lpTransform)
    {
        arResult.position = TransformPoint(arResult.position, lTransform);
        arResult.normal = TransformVector(arResult.normal, lTransform);
    }
    else
    {
        arResult.position = TransformPoint(arResult.position, mTransform);
        arResult.normal = TransformVector(arResult.normal, mTransform);
    }
    return 1;
}

// ===========================================================================
// rw::collision::CylinderVolume::FatLineSegIntersect @ 0x82BAEB10 (733 insns). The fattened arm of the cylinder's line kernel (the dispatcher below sends every
// call whose mfFatness + afFatness is not exactly 0 here): the cylinder |z| <= h, radius r, grown by
// fat = mfFatness + afFatness (fadds @0x82BAEC94), its cap edges rounded by a torus of major radius r, minor fat.
//   0x82BAEB68             result.v = this; the frame composed / inverted / the points into it, as the thin arm
//   0x82BAED38 / ED70       both points above h + fat: a miss;  0x82BAEDB4 / EDEC  both below -h - fat: a miss
//   0x82BAEE00..0x82BAEE84  the start radially outside -- x^2 + y^2 > fat + r^2 (fadds f0 = f31 + f13: NOT
//                           (r + fat)^2, CONSOLE QUIRK) -- and moving away: (T - start) . delta < 0, T the volume's
//                           OWN translation row (vsubfp v0, v8, v1) with ALL THREE lanes dotted (the thin arm zeroes
//                           z; this one does not) -- CONSOLE QUIRK, reproduced
//   0x82BAEE88..0x82BAEFA4  the entry cap plane, whatever the start's height (no slab test here, unlike the thin
//                           arm): n = the axis, negated in every lane when delta.z > 0; t = Reciprocal(n.delta) *
//                           ((h + fat) - n.start); p = delta * t + start; a flat-cap hit when p.x^2 + p.y^2
//                           (vmulfp128 / vmaddfp) < r^2 * 1.001 -- the bound is `fmul f12, f13, f0` against the
//                           DOUBLE dbl_821803A8 == 0x3FF004189374BC6A (1.001) and stays a double; `fcmpu ; bge`
//                           (0x82BAEFA4) is TAKEN on an unordered compare. Hit: lineParam t, position p, normal n
//   0x82BAEFB8..0x82BAEFCC  the torus is wanted (r28) when that radius is also < (r + fat)^2 (fadds / fmuls)
//   0x82BAEFD0..0x82BAF198  the barrel of radius r + fat (rwcCylinderLineSegIntersect, 1.0, invert 0,
//                           ignoreInside 0): t = num / den, p = delta * t + start; h > p.z > -h is a barrel hit
//                           (position p, lineParam t, normal the radial (p.x, p.y, 0, p.w) through Normalize);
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
// ARTIST's instructions are all here; the stack slots of the temporaries differ.
// ===========================================================================
RwBool CylinderVolume::FatLineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                           VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace rw::math::vpu;

    const Vector3 lOrigin(0.0f, 0.0f, 0.0f);
    const Vector3 lAxis(0.0f, 0.0f, 1.0f);
    arResult.v = this;

    Matrix44Affine lTransform;
    Matrix44Affine lLocal;
    if (lpTransform)
    {
        lLocal = mTransform * *lpTransform;
        lTransform = lLocal;
    }
    else
    {
        lLocal = mTransform;
    }
    const Matrix44Affine lInverse = InverseOfMatrixWithOrthonormal3x3(lLocal);

    const Vector3 lStart = TransformPoint(arPt1, lInverse);
    const Vector3 lEnd = TransformPoint(arPt2, lInverse);
    const Vector3 lSegment = lEnd - lStart;
    const f32 lfHalfHeight = GetHalfHeight();
    const f32 lfFatness = mfRadius + afFatness;
    const f32 lfRadiusSquare = GetInnerRadius() * GetInnerRadius();

    // Both ends beyond the same cap: no hit.
    if (lStart.Z() > lfHalfHeight + lfFatness && lEnd.Z() > lfHalfHeight + lfFatness)
    {
        return 0;
    }
    if (lStart.Z() < -lfHalfHeight - lfFatness && lEnd.Z() < -lfHalfHeight - lfFatness)
    {
        return 0;
    }

    // Outside the barrel and moving away from it: no hit. The console adds the fatness to the squared radius (0x82BAEE00) and takes the
    // volume's own position, not the origin of the local frame (0x82BAEE4C).
    Vector3 lStartRadial = lStart;
    lStartRadial.SetZ(0.0f);
    if (MagnitudeSquared(lStartRadial) > lfRadiusSquare + lfFatness)
    {
        if (Dot(mTransform.wAxis - lStart, lSegment) < 0.0f)
        {
            return 0;
        }
    }

    RwBool lbHit = 0;
    RwBool lbTorus = 0;
    Vector3 lNormal = lAxis;
    if (lSegment.Z() > 0.0f)
    {
        lNormal = -lAxis;
    }

    const f32 lfTime = (lfHalfHeight + lfFatness - Dot(lNormal, lStart)) / Dot(lNormal, lSegment);
    const Vector3 lPoint = lStart + lSegment * lfTime;
    const f32 lfDistanceSquare = lPoint.X() * lPoint.X() + lPoint.Y() * lPoint.Y();
    if (lfDistanceSquare < lfRadiusSquare * 1.001)   // 0x821803A8, a double
    {
        arResult.lineParam = lfTime;
        arResult.position = lPoint;
        arResult.normal = lNormal;
        lbHit = 1;
    }
    else
    {
        if (lfDistanceSquare < (GetInnerRadius() + lfFatness) * (GetInnerRadius() + lfFatness))
        {
            lbTorus = 1;
        }

        Fraction lDistance;
        if (rwcCylinderLineSegIntersect(&lDistance, 1.0f, GetInnerRadius() + lfFatness, 0, 0, lStart, lSegment, lOrigin, lAxis) == 1)
        {
            const f32 lfBarrelTime = lDistance.num / lDistance.den;
            const Vector3 lBarrelPoint = lStart + lSegment * lfBarrelTime;
            if (lBarrelPoint.Z() < lfHalfHeight && lBarrelPoint.Z() > -lfHalfHeight)
            {
                arResult.lineParam = lfBarrelTime;
                arResult.position = lBarrelPoint;
                arResult.normal = lBarrelPoint;
                arResult.normal.SetZ(0.0f);
                arResult.normal = Normalize(arResult.normal);
                lbHit = 1;
            }
            else if (lBarrelPoint.Z() < lfHalfHeight + lfFatness && lBarrelPoint.Z() > -(lfHalfHeight + lfFatness))
            {
                lbTorus = 1;
                if (lBarrelPoint.Z() > 0.0f)
                {
                    lNormal = lAxis;
                }
                else
                {
                    lNormal = -lAxis;
                }
            }
        }

        if (lbTorus)
        {
            // The rounded edge of the cap: the line is cut to a box around the torus first, which keeps the quartic well conditioned.
            const Vector3 lStartOnCap = lStart - lNormal * lfHalfHeight;
            const Vector3 lEndOnCap = lStartOnCap + lSegment;
            AABBox lBox;
            lBox.mMax = Vector3(GetInnerRadius() + lfFatness, GetInnerRadius() + lfFatness, lfFatness) * 1.5f;   // 0x82004D04
            lBox.mMin = Vector3(-GetInnerRadius() - lfFatness, -GetInnerRadius() - lfFatness, -lfFatness) * 1.5f;   // 0x82004D04
            AALineClipper lClipper(lStartOnCap, lEndOnCap, lBox);
            f32 lfEnter = 0.0f;
            f32 lfExit = 1.0f;
            if (lClipper.ClipToAABBox(lfEnter, lfExit, lBox))
            {
                f32 lfRoot = 0.0f;
                const f32 lfSpan = lfExit - lfEnter;
                if (rwcTorusLineSegIntersect(lfRoot, lStartOnCap + lSegment * lfEnter, lSegment * lfSpan, GetInnerRadius(), lfFatness) == 1
                    && (lfRoot < arResult.lineParam || !lbHit))
                {
                    arResult.lineParam = lfEnter + lfSpan * lfRoot;
                    arResult.position = lStart + lSegment * arResult.lineParam;
                    Vector3 lRadial = arResult.position - lNormal * lfHalfHeight;
                    lRadial.SetZ(0.0f);
                    arResult.normal = Normalize(arResult.position - lNormal * lfHalfHeight - lRadial / Magnitude(lRadial) * GetInnerRadius());
                    lbHit = 1;
                }
            }
        }
    }

    // Hit or not, the record leaves the local frame (0x82BAF58C).
    if (lpTransform)
    {
        arResult.position = TransformPoint(arResult.position, lTransform);
        arResult.normal = TransformVector(arResult.normal, lTransform);
    }
    else
    {
        arResult.position = TransformPoint(arResult.position, mTransform);
        arResult.normal = TransformVector(arResult.normal, mTransform);
    }
    arResult.position -= arResult.normal * afFatness;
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

// ARTIST folds these genuine per-type methods to 82BAC980, 82B0F1B8 or 82AD5078.
namespace rw { namespace collision {
RwBool CylinderVolume::GetInterval(const Vector3&, Interval&) const { return 1; }
void CylinderVolume::Release() {}
} }
