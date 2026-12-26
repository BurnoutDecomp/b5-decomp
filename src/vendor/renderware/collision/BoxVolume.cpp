#include "vendor/renderware/collision/CollisionVolume.hpp"
#include "vendor/renderware/collision/LineSegIntersect.hpp"

#include "vendor/renderware/collision/AABBox.hpp"   // AABBox (the GetBBox out-parameter)
#include "vendor/renderware/collision/Feature.hpp"  // Feature (the GetMaximumFeature out-parameter)
#include "vendor/renderware/collision/GPInstance.hpp" // GPInstance + g_aGPVolumeMethods
#include "rw/rwcore_structs.h"                      // rw::Resource (complete, for Initialize)
#include "rw/math/vpu/matrix44affine_operation.h"  // Mult (the transformed frame)

#include <cmath>   // fabs
#include <new>     // placement new (Initialize constructs into the caller's block)

// ===========================================================================
// rw::collision::BoxVolume and rw::collision::SphereVolume -- reconstructed from
// BURNOUT_X360_ARTIST.XEX, 2026-08-18 (wave Q5). Declarations + the full layout
// derivation live in CollisionVolume.hpp; this file carries the bodies.
//
//   rw::collision::BoxVolume::BoxVolume        @ 0x82BAA0F0   [homed here]
//   rw::collision::BoxVolume::Initialize       @ 0x82BAA188   [homed here]
//   rw::collision::BoxVolume::GetBBox          @ 0x82BA9FC8   [homed here]  (74 insns)
//   rw::collision::BoxVolume::GetBBoxDiag      @ 0x82BA8890   [homed here]
//   rw::collision::SphereVolume::Initialize    @ 0x82BA84E8   [homed here]
//   rw::collision::SphereVolume::GetBBox       @ 0x82BA8020   [homed here]
//   rw::collision::SphereVolume::GetBBoxDiag   @ 0x82BA8580   [homed here]
//
// The X360 bodies are hand-vectorised VMX/AltiVec. Following this directory's
// precedent (CapsuleVolume.cpp / CylinderVolume.cpp / TriangleVolume.cpp) these are
// SEMANTIC reconstructions lowered to portable scalar float maths, preserving the store
// order, the offsets and every side effect. Two idioms recur and are named once here:
//   * `vspltisw v0,-1 ; vslw v5,v0,v0 ; vandc vX,vX,v5` is the 0x80000000 sign-bit
//     clear, i.e. std::fabs per lane.
//   * `vmaddfp vD,vA,vB,vC` == vA*vC + vB (the operand rule attested across this
//     rw::collision family and restated at every site in CapsuleVolume.cpp).
// The console does the arithmetic on all FOUR lanes and stores 16-byte rows. Whether the
// W lane matters depends on the CONSUMER, and the two cases are treated differently on
// purpose:
//   * GetBBox / GetBBoxDiag fold into an AABBox / a diagonal whose lanes are x/y/z, so the
//     four GetBBox* bodies carry the three geometric lanes, exactly as their four siblings
//     in this directory do. (See the W-lane note at BoxVolume::GetBBox's `Set` calls: the
//     AABBox out-parameter's W lanes are left as the caller had them. Measured, reported.)
//   * CreateGPInstance STORES its transformed rows whole -- `stvx128`, sixteen bytes, into
//     GPInstance::mPos / mFaceNormals / mEdgeDirections -- so the W lane is a real stored
//     value there and the two four-lane helpers below (RotateRow4 / TransformPoint4) are
//     what those two bodies use. Dropping it would be a silent divergence.
//
// ---------------------------------------------------------------------------------------
// Four more bodies, so that the SPHERE and BOX descriptor records in VolumeVTables.cpp
// can bind their slots:
//
//   rw::collision::SphereVolume::GetMaximumFeature @ 0x82BA81B0   (9 insns)
//   rw::collision::BoxVolume::GetMaximumFeature    @ 0x82BA87F0   (9 insns)
//   rw::collision::SphereVolume::CreateGPInstance  @ 0x82BA8100   (~40 insns)
//   rw::collision::BoxVolume::CreateGPInstance     @ 0x82BA92E8   (~85 insns)
//
// The box's line test and rwcPlaneLineSegIntersect are at the foot of this file; the sphere's is in LineSegIntersect.cpp.
//   rw::collision::SphereVolume::LineSegIntersect  @ 0x82BA82C8
//   rw::collision::BoxVolume::LineSegIntersect     @ 0x82BA9478
// ===========================================================================

namespace rw
{
namespace collision
{

namespace
{
    // Rotate a local basis row by the transform's 3x3 (the three vmulfp/vmaddfp chains
    // `m.x*T0 + m.y*T1 + m.z*T2`). Identical shape to CapsuleVolume::GetBBox's axis
    // rotation.
    void RotateRow(const Vec4& arLocalRow, const Vec4* lpTransform,
                   f32& arOutX, f32& arOutY, f32& arOutZ)
    {
        const Vec4& lvRow0 = lpTransform[0];
        const Vec4& lvRow1 = lpTransform[1];
        const Vec4& lvRow2 = lpTransform[2];

        arOutX = arLocalRow.x * lvRow0.x + arLocalRow.y * lvRow1.x + arLocalRow.z * lvRow2.x;
        arOutY = arLocalRow.x * lvRow0.y + arLocalRow.y * lvRow1.y + arLocalRow.z * lvRow2.y;
        arOutZ = arLocalRow.x * lvRow0.z + arLocalRow.y * lvRow1.z + arLocalRow.z * lvRow2.z;
    }

    // Transform a local translation row as a POINT (the same chain plus the transform's
    // own translation row -- in the asm the accumulation STARTS from T3:
    // `vmaddfp v0, row3.x, T3, T0` at 0x82BAA028 seeds `row3.x*T0 + T3`).
    void TransformPoint(const Vec4& arLocalRow, const Vec4* lpTransform,
                        f32& arOutX, f32& arOutY, f32& arOutZ)
    {
        const Vec4& lvRow3 = lpTransform[3];

        RotateRow(arLocalRow, lpTransform, arOutX, arOutY, arOutZ);

        arOutX += lvRow3.x;
        arOutY += lvRow3.y;
        arOutZ += lvRow3.z;
    }

    // --- the FOUR-LANE forms, for CreateGPInstance -----------------------------------
    // The two helpers above deliberately carry only x/y/z: their consumers (GetBBox /
    // GetBBoxDiag) fold into an AABBox, whose lanes are x/y/z. CreateGPInstance is
    // different -- it STORES the transformed rows whole (`stvx128`, sixteen bytes) into
    // GPInstance::mPos / mFaceNormals / mEdgeDirections, so the W lane the console's
    // vmaddfp chain computes is a real stored value and dropping it would be a silent
    // divergence. These two are the same accumulation, all four lanes, and are spelled
    // exactly like the sibling CapsuleVolume.cpp:78/:101 pair.
    Vec4 RotateRow4(const Vec4& arLocalRow, const Vec4* lpTransform)
    {
        Vec4 lvOut;
        lvOut.x = arLocalRow.x * lpTransform[0].x;
        lvOut.y = arLocalRow.x * lpTransform[0].y;
        lvOut.z = arLocalRow.x * lpTransform[0].z;
        lvOut.w = arLocalRow.x * lpTransform[0].w;

        lvOut.x = arLocalRow.y * lpTransform[1].x + lvOut.x;
        lvOut.y = arLocalRow.y * lpTransform[1].y + lvOut.y;
        lvOut.z = arLocalRow.y * lpTransform[1].z + lvOut.z;
        lvOut.w = arLocalRow.y * lpTransform[1].w + lvOut.w;

        lvOut.x = arLocalRow.z * lpTransform[2].x + lvOut.x;
        lvOut.y = arLocalRow.z * lpTransform[2].y + lvOut.y;
        lvOut.z = arLocalRow.z * lpTransform[2].z + lvOut.z;
        lvOut.w = arLocalRow.z * lpTransform[2].w + lvOut.w;
        return lvOut;
    }

    // Accumulation order is the asm's: the transform's own row 3 is folded in FIRST
    // (`vmaddfp v0, row3.x, T3, T0` seeds row3.x*T0 + T3), then y*T1, then z*T2.
    Vec4 TransformPoint4(const Vec4& arLocalRow, const Vec4* lpTransform)
    {
        Vec4 lvOut;
        lvOut.x = arLocalRow.x * lpTransform[0].x + lpTransform[3].x;
        lvOut.y = arLocalRow.x * lpTransform[0].y + lpTransform[3].y;
        lvOut.z = arLocalRow.x * lpTransform[0].z + lpTransform[3].z;
        lvOut.w = arLocalRow.x * lpTransform[0].w + lpTransform[3].w;

        lvOut.x = arLocalRow.y * lpTransform[1].x + lvOut.x;
        lvOut.y = arLocalRow.y * lpTransform[1].y + lvOut.y;
        lvOut.z = arLocalRow.y * lpTransform[1].z + lvOut.z;
        lvOut.w = arLocalRow.y * lpTransform[1].w + lvOut.w;

        lvOut.x = arLocalRow.z * lpTransform[2].x + lvOut.x;
        lvOut.y = arLocalRow.z * lpTransform[2].y + lvOut.y;
        lvOut.z = arLocalRow.z * lpTransform[2].z + lvOut.z;
        lvOut.w = arLocalRow.z * lpTransform[2].w + lvOut.w;
        return lvOut;
    }
}

// ---------------------------------------------------------------------------
// BoxVolume::BoxVolume @ 0x82BAA0F0 -- DWARF box.h:57.
//
//   lis/addi dword_8327EEE0 ; lwz r11, +0x10   ; gVolumeVTable[4] (BOX)
//   stvx128 v1, r1, 0x20                       ; spill the by-value Vector3 argument
//   lfs f0, arg_20 / f13, arg_24 / f12, arg_28 ; ...and re-read it as three scalars
//   <the inlined Volume::Volume stores>
//   stfs f0,  0x44(r3)                         ; boxData.hx
//   stfs f13, 0x48(r3)                         ; boxData.hy
//   stfs f12, 0x4C(r3)                         ; boxData.hz
//   blr                                        ; returns `this` in r3 (the ctor ABI)
//
// ARTIST 0x82BAA168..0x82BAA180 stores the half extents before the frame rows.
// ---------------------------------------------------------------------------
BoxVolume::BoxVolume(Vector3 arHalfDimensions)
    : Volume(VOLUMETYPEBOX)
{
    mBoxData.mfHx = arHalfDimensions.X().GetFloat();
    mBoxData.mfHy = arHalfDimensions.Y().GetFloat();
    mBoxData.mfHz = arHalfDimensions.Z().GetFloat();
}

// ---------------------------------------------------------------------------
// BoxVolume::Initialize @ 0x82BAA188 -- DWARF box.h:109. Five instructions:
//
//   0x82BAA188  lwz    r3, 0(r3)              ; resource.m_baseResources[0]
//   0x82BAA18C  cmplwi r3, 0
//   0x82BAA190  beq    loc_82BAA198
//   0x82BAA194  b      BoxVolume::BoxVolume   ; TAIL call -- r3 = the block, v1 = dims
//   0x82BAA198  li     r3, 0
//   0x82BAA19C  blr
//
// r3 is the RESOURCE, not a `this` (word 0 of a BoxVolume is transform.xAxis.x, a
// float): the function is static. The tail call is a constructor invocation on raw
// memory, i.e. a placement new, and the ctor's r3 return is what Initialize returns.
// ---------------------------------------------------------------------------
BoxVolume* BoxVolume::Initialize(const ::rw::Resource& arResource,
                                 Vector3               arHalfDimensions)
{
    void* lpMemory = arResource.GetMemoryResource();
    return lpMemory ? new (lpMemory) BoxVolume(arHalfDimensions) : 0;
}

// ---------------------------------------------------------------------------
// BoxVolume::GetBBox @ 0x82BA9FC8 (74 insns) -- DWARF box.h:157.
//
//   cmplwi cr6, r4, 0 ; beq -> the NULL-transform arm
//   [transform arm]  compose this->transform * (*lpTransform) into four rows:
//        v12 = row0, v11 = row1, v10 = row2, v13 = row3   (0x82BA9FD4..0x82BAA05C)
//        = rwmath's Mult(Matrix44Affine, Matrix44Affine) (splat-first, inlined)
//   [NULL arm]       load this->transform's four rows into the same registers
//                                                          (0x82BAA064..0x82BAA078)
//   lvlx/vspltw +0x48 -> hy, +0x44 -> hx, +0x4C -> hz, +0x50 -> radius
//   vandc row0/row1/row2 with the sign mask                ; |row|: three rwmath Abs(Vector3),
//                                                          ; each with its own vslw mask
//   v11 = |row1| * hy
//   v12 = |row0| * hx + v11
//   v0  = |row2| * hz + v12
//   v0  = v0 + radius
//   stvx128 (row3 - v0), 0x00(r6)  ; arResult.mMin
//   stvx128 (row3 + v0), 0x10(r6)  ; arResult.mMax
//   li r3, 1 ; blr
//
// abTight (r5) is NEVER READ -- there is no tight/loose split for a box.
// The returned RwBool is a constant 1; ActiveRaceCar::AddToScene @0x822EB95C, the only
// direct caller in the game, discards it.
// ---------------------------------------------------------------------------
RwBool BoxVolume::GetBBox(const Matrix44Affine* lpTransform, RwBool /*abTight*/, AABBox& arResult) const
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
    const math::vpu::VecFloat hx(mBoxData.mfHx);
    const math::vpu::VecFloat hy(mBoxData.mfHy);
    const math::vpu::VecFloat hz(mBoxData.mfHz);
    const math::vpu::VecFloat radius(mfRadius);
    __vector4 extent = __vmulfp(math::vpu::Abs(lTransform.yAxis).mV, hy.mV);
    extent = __vmaddfp(math::vpu::Abs(lTransform.xAxis).mV, hx.mV, extent);
    extent = __vmaddfp(math::vpu::Abs(lTransform.zAxis).mV, hz.mV, extent);
    extent = __vaddfp(extent, radius.mV);
    arResult.mMin.mV = __vsubfp(lTransform.wAxis.mV, extent);
    arResult.mMax.mV = __vaddfp(lTransform.wAxis.mV, extent);
    return 1;
}

// ---------------------------------------------------------------------------
// BoxVolume::GetBBoxDiag @ 0x82BA8890 -- DWARF box.h:160. Struct-return ABI:
// r3 = the hidden 16-byte return slot, r4 = this.
//
//   vspltisw v12, 2 ; vcfsx v12, v12, 0     ; the literal 2.0f
//   lvx128 +0x00 / +0x10 / +0x20            ; the LOCAL transform rows (no argument)
//   lvlx/vspltw +0x48 -> hy, +0x44 -> hx, +0x4C -> hz, +0x50 -> radius
//   vandc rows with the sign mask ; |row|
//   v11 = |row1| * hy
//   v13 = |row0| * hx + v11
//   v0  = |row2| * hz + v13
//   v0  = (v0 + radius) * 2.0f
//   stvx128 v0, r3
// ---------------------------------------------------------------------------
Vector3 BoxVolume::GetBBoxDiag() const
{
    using math::vpu::Abs;
    using math::vpu::VecFloat;
    const VecFloat halfY(mBoxData.mfHy);
    const __vector4 row1 = Abs(mTransform.yAxis).mV;
    __vector4 extent = __vmulfp(row1, halfY.mV);
    const VecFloat halfX(mBoxData.mfHx);
    const __vector4 row0 = Abs(mTransform.xAxis).mV;
    extent = __vmaddfp(row0, halfX.mV, extent);
    const VecFloat halfZ(mBoxData.mfHz);
    const __vector4 row2 = Abs(mTransform.zAxis).mV;
    extent = __vmaddfp(row2, halfZ.mV, extent);
    const VecFloat radius(mfRadius);
    const __vector4 two = __vcfsx(__vspltisw(2), 0);
    return Vector3(__vmulfp(__vaddfp(extent, radius.mV), two));
}

// ---------------------------------------------------------------------------
// SphereVolume::Initialize @ 0x82BA84E8 -- DWARF sphere.h:12.
//
//   lwz r11, 0(r3) ; beq -> return 0        ; resource.m_baseResources[0]
//   <the nine inlined Volume::Volume stores, with gVolumeVTable[1] (SPHERE)>
//   stfs f1, 0x50(r11)                      ; radius -- OVERWRITES the 0.0f pre-clear
//   mr  r3, r11 ; blr
//
// The X360 folded the sphere's constructor into Initialize (there is no separate
// SphereVolume::SphereVolume symbol), which is why the base seed and the radius store
// both live here. The type union at +0x44..+0x4F is DELIBERATELY not written: a sphere's
// SphereSpecificData is the SDK's `void* nothing` (DWARF volumedata.h:80) and its size
// lives in Volume::radius. The two 0x50 stores are both reproduced -- the pre-clear is a
// real side effect of the inlined base constructor.
// ---------------------------------------------------------------------------
inline SphereVolume::SphereVolume(f32 afRadius)
    : Volume(VOLUMETYPESPHERE)
{
    mfRadius = afRadius;
}

SphereVolume* SphereVolume::Initialize(const ::rw::Resource& arResource, f32 afRadius)
{
    void* lpMemory = arResource.GetMemoryResource();
    return lpMemory ? new (lpMemory) SphereVolume(afRadius) : 0;
}

// ---------------------------------------------------------------------------
// SphereVolume::GetBBox @ 0x82BA8020 -- the centre +/- the radius.
//
//   lvx128 v0, r3, 0x30                     ; this->transform.wAxis == the centre
//   cmplwi cr6, r4, 0 ; beq -> skip the transform
//   vmaddfp chains                          ; rwmath Mult(mTransform, *lpTransform).wAxis:
//                                           ; splat-first, the three other rows dead (as
//                                           ; CapsuleVolume::GetBBox)
//   lvlx/vspltw +0x50 -> radius
//   stvx128 (centre - radius), 0x00(r6) ; stvx128 (centre + radius), 0x10(r6)
//   li r3, 1 ; blr
//
// Only ONE row of the volume's own transform is read (+0x30) -- a sphere has no
// orientation. abTight (r5) is never read here either.
// ---------------------------------------------------------------------------
RwBool SphereVolume::GetBBox(const Matrix44Affine* lpTransform, RwBool /*abTight*/, AABBox& arResult) const
{
    Vector3 centre;
    if (lpTransform)
    {
        const Matrix44Affine lTransform = math::vpu::Mult(mTransform, *lpTransform);
        centre = lTransform.wAxis;
    }
    else
    {
        centre = mTransform.wAxis;
    }
    const __vector4 radius = __vspltw(__lvlx(&mfRadius, 0), 0);
    arResult.mMin.mV = __vsubfp(centre.mV, radius);
    arResult.mMax.mV = __vaddfp(centre.mV, radius);
    return 1;
}

// ---------------------------------------------------------------------------
// SphereVolume::GetBBoxDiag @ 0x82BA8580.
Vector3 SphereVolume::GetBBoxDiag() const
{
    const math::vpu::VecFloat radius(mfRadius);
    const math::vpu::VectorIntrinsic two = __vcfsx(__vspltisw(2), 0);
    const math::vpu::VecFloat diameter(__vmulfp(two, radius.mV));
    return Vector3(diameter, diameter, diameter);
}

// ===========================================================================
// The four wave-Q5-vtbind bodies. Raw asm: scratchpad/waveQ5/vtbind/asm/0x82BA*.txt
// (from .ida-exports/BURNOUT_X360_ARTIST.XEX -- every per-address JSON existed; no
// headless IDA run was needed for these four).
// ===========================================================================

// ---------------------------------------------------------------------------
// SphereVolume::GetMaximumFeature @ 0x82BA81B0 -- DWARF sphere.h:27. NINE instructions:
//
//   0x82BA81B0  li        r10, 0
//   0x82BA81B4  mr        r11, r3          ; this
//   0x82BA81B8  li        r9,  0x30        ; transform.wAxis (the LOCAL centre row)
//   0x82BA81BC  li        r8,  0x220       ; Feature::pt
//   0x82BA81C0  li        r3,  1           ; return 1
//   0x82BA81C4  stw       r10, 0x230(r6)   ; Feature::numedges = 0   (r6 = &feature)
//   0x82BA81C8  lvx128    v0,  r11, r9
//   0x82BA81CC  stvx128   v0,  r6,  r8     ; Feature::pt = transform.wAxis, ALL 4 LANES
//   0x82BA81D0  blr
//
// A sphere's maximum feature is a POINT (numedges == 0) at its own centre. Neither
// abCcw (r4) nor arDir (r5) is read -- MEASURED: r4 and r5 never appear in the body.
// The centre is the volume's OWN transform row 3, NOT transformed by anything: this
// slot has no transform parameter at all.
//
// ⚠️ The out-parameter arrives in r6 here and in r5 in the byte-identical
// BoxVolume::GetMaximumFeature below. That is the by-reference/by-value `Vector3`
// divergence the DWARF records (sphere.h:27 vs box.h:42) -- see the CollisionVolume.hpp
// VTable banner. On x64 both spellings pass a pointer, so the two host bodies really are
// identical; the console's were not.
// ---------------------------------------------------------------------------
RwBool SphereVolume::GetMaximumFeature(RwBool /*abCcw*/, const Vector3& /*arDir*/,
                                       Feature& arFeature) const
{
    arFeature.numedges = 0;
    arFeature.pt       = mTransform.wAxis;
    return 1;
}

// ---------------------------------------------------------------------------
// BoxVolume::GetMaximumFeature @ 0x82BA87F0 -- DWARF box.h:42. Nine instructions,
// instruction for instruction the sphere body above with r5 in place of r6:
//
//   0x82BA87F0  li      r10, 0
//   0x82BA87F4  mr      r11, r3
//   0x82BA87F8  li      r9,  0x30
//   0x82BA87FC  li      r8,  0x220
//   0x82BA8800  li      r3,  1
//   0x82BA8804  stw     r10, 0x230(r5)   ; Feature::numedges = 0   (r5 = &feature)
//   0x82BA8808  lvx128  v0,  r11, r9
//   0x82BA880C  stvx128 v0,  r5,  r8     ; Feature::pt = transform.wAxis
//   0x82BA8810  blr
//
// ⚠️ NOT a "box feature". The box's maximum-feature slot returns the CENTRE POINT, the
// same as the sphere's -- it does not build the three face normals (that is
// GPBox::GetMaximumFeature @0x82BA8918, a different function, reached through
// GPInstance::mMethods, and already bodied in GPBox.cpp). Reconstructing a face feature
// here would be invention.
// ---------------------------------------------------------------------------
RwBool BoxVolume::GetMaximumFeature(RwBool /*abCcw*/, Vector3 /*aDir*/,
                                    Feature& arFeature) const
{
    arFeature.numedges = 0;
    arFeature.pt       = mTransform.wAxis;
    return 1;
}

// ---------------------------------------------------------------------------
// SphereVolume::CreateGPInstance @ 0x82BA8100 -- DWARF sphere.h:21.
//
//   lvx128 v0, r3+0x30                      ; the LOCAL centre row
//   cmplwi cr6, r5, 0 ; beq -> skip         ; lpTransform NULL arm
//     vspltw v9/v8/v0 = centre.x/.y/.z
//     v13 = T[0] ; v12 = T[3] ; v11 = T[1] ; v10 = T[2]
//     vmaddfp v13, v9,  v12, v13            ; centre.x*T0 + T3
//     vmaddfp v13, v8,  v13, v11            ; centre.y*T1 + prev
//     vmaddfp v0,  v0,  v13, v10            ; centre.z*T2 + prev   (a POINT transform)
//   lwz  r7, 0x5C(this)                     ; Volume::m_flags
//   stvx128 v0, r0, r4                      ; mPos            (+0x00)
//   stw  r9,  0x84(r4)                      ; mVolumeTag = this
//   stb  0,   0x8C(r4)  / stb 0, 0x8D(r4)   ; mNumFaceNormals = mNumEdgeDirections = 0
//   stw  1,   0x90(r4)                      ; mVolumeType = 1 (GPInstance::SPHERE)
//   stw  0,   0x88(r4)                      ; mUserTag = 0
//   lfs  f0,  0x50(this) ; stfs f0, 0x80(r4); mFatness = radius
//   stw  r7,  0x94(r4)                      ; mFlags
//   4 x lwz/stw from off_82F91900 into r4+0xA4  ; mMethods = the SPHERE VolumeMethods row
//   li r3, 1 ; blr
//
// The sphere writes NO face normals and NO edge directions -- its core primitive is a
// point and the radius rides in mFatness (GPInstance.hpp:198 says the same). The
// mDimensions row is left EXACTLY as the caller's buffer had it; that is not an
// omission, the console never touches +0x70 here.
//
// CHECKLIST A (console literals): `off_82F91900` is `unk_82F918F0 + 1*0x10`, i.e. row 1
// of g_aGPVolumeMethods, and the console copies it as four 4-byte words. The 0x10 row
// stride and the 0xA4 base are CONSOLE-ONLY and stay in this comment: GPInstance::mMethods
// is pointer-widened on x64 (GPInstance.hpp:164), so the host spelling is a whole-struct
// assignment through a typed array index. Same treatment as CapsuleVolume.cpp:161.
// ---------------------------------------------------------------------------
RwBool SphereVolume::CreateGPInstance(GPInstance& arInstance, const Matrix44Affine* lpTransform) const
{
    Vector3 centre;
    if (lpTransform)
    {
        const Matrix44Affine lTransform = math::vpu::Mult(mTransform, *lpTransform);
        centre = lTransform.wAxis;
    }
    else
    {
        centre = mTransform.wAxis;
    }
    const u32 luFlags = muFlags;
    const GPInstance::VolumeMethods& lrMethods = *GPInstance::GetVolumeMethods(GPInstance::SPHERE);
    arInstance.mPos = centre;
    arInstance.mVolumeTag = static_cast<u32>(reinterpret_cast<uintptr_t>(this));
    arInstance.mNumFaceNormals = 0;
    arInstance.mNumEdgeDirections = 0;
    arInstance.mVolumeType = GPInstance::SPHERE;
    arInstance.mUserTag = 0;
    arInstance.mFatness = mfRadius;
    arInstance.mFlags = luFlags;
    arInstance.mMethods = lrMethods;
    return 1;
}

// ---------------------------------------------------------------------------
// BoxVolume::CreateGPInstance @ 0x82BA92E8 -- DWARF box.h:36.
//
// Transform arm (0x82BA9308..0x82BA938C): the three basis rows are ROTATED by the
// argument's 3x3 and row 3 is transformed as a POINT, the same fold BoxVolume::GetBBox
// uses -- read off the vmaddfp chain (vmaddfp vD,vA,vB,vC == vA*vC + vB, the operand rule
// this directory states at every site):
//     v0  = row0.z*T2 + (row0.y*T1 + row0.x*T0)          -> rotated row 0
//     v13 = row1.z*T2 + (row1.y*T1 + row1.x*T0)          -> rotated row 1
//     v12 = row2.z*T2 + (row2.y*T1 + row2.x*T0)          -> rotated row 2   (via `vmr v12,v11`)
//     v10 = row3.z*T2 + (row3.y*T1 + (row3.x*T0 + T3))   -> transformed row 3 (a POINT)
// NULL arm (0x82BA9390): the four local rows verbatim, into the SAME four registers.
//
// Then, in store order:
//     stvx128 v10, r0, r4        mPos               (+0x00) = the centre
//     stw     r11, 0x84(r4)      mVolumeTag = this
//     stw     4,   0x90(r4)      mVolumeType = 4  (GPInstance::BOX)
//     stw     0,   0x88(r4)      mUserTag = 0
//     stb     3,   0x8C(r4)      mNumFaceNormals    = 3
//     stb     3,   0x8D(r4)      mNumEdgeDirections = 3
//     stvx128 v0,  r4, 0x10      mFaceNormals[0]    = row0
//     stvx128 v0,  r4, 0x40      mEdgeDirections[0] = row0      <-- the SAME row twice
//     stvx128 v13, r4, 0x20      mFaceNormals[1]    = row1
//     stvx128 v13, r4, 0x50      mEdgeDirections[1] = row1
//     stvx128 v12, r4, 0x30      mFaceNormals[2]    = row2
//     stvx128 v12, r4, 0x60      mEdgeDirections[2] = row2
//     stvx128 v11, r4, 0x70      mDimensions        = (hx, hy, hz, hx)
//     lfs f0, 0x50(r11) ; stfs f0, 0x80(r4)   mFatness = radius
//     stw r5, 0x94(r4)                        mFlags   = m_flags (+0x5C, loaded early)
//     4 x lwz/stw from off_82F91930 into r4+0xA4   mMethods = the BOX VolumeMethods row
//     li r3, 1
//
// mDimensions' W LANE IS hx, MEASURED, not padding: v9/v11/v8 are lane-0 broadcasts of
// +0x44/+0x48/+0x4C and the gather is `vperm v11, v9, v11, unk_82CDA350` followed by
// `vrlimi128 v11, v8, 2, 0`. unk_82CDA350 is DUMPED (TriangleVolume_wN_01.cpp:176-182):
// 00 01 02 03 | 14 15 16 17 | 00 01 02 03 | 00 01 02 03, i.e. vperm(vA,vB,ctl) =
// (vA.x, vB.y, vA.x, vA.x); the vrlimi then overwrites lane z. With broadcast sources
// that yields (hx, hy, hz, hx) -- the same control and the same conclusion the triangle's
// CreateGPInstance already records for its edge lengths.
//
// CHECKLIST A: `off_82F91930` is `unk_82F918F0 + 4*0x10`, row 4 (BOX) of
// g_aGPVolumeMethods; the 0x10 stride and the 0xA4 base are console-only (see the sphere
// body above).
// ---------------------------------------------------------------------------
RwBool BoxVolume::CreateGPInstance(GPInstance& arInstance, const Matrix44Affine* lpTransform) const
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
    static_cast<GPBox&>(arInstance).Initialize(lTransform.GetW(), lTransform.GetX(), lTransform.GetY(), lTransform.GetZ(),
                                               Vector3(VecFloat(mBoxData.mfHx), VecFloat(mBoxData.mfHy), VecFloat(mBoxData.mfHz)),
                                               mfRadius, reinterpret_cast<u32>(this), 0, muFlags);
    return 1;
}

// ===========================================================================
// rw::collision::rwcPlaneLineSegIntersect @ 0x82BA8818 (29 insns) --
//     `int32_t rwcPlaneLineSegIntersect(Fraction *dist, float32_t orig_i, float32_t seg_i, float32_t sign,
//                                       float32_t disp)`
// BoxVolume::LineSegIntersect's slab / face test. The PS3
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
    const f32 lfNumerator = afOrig * afSign - afDisp;
    if (lfNumerator <= 0.0f)
    {
        lpDist->num = 0.0f;
        lpDist->den = 1.0f;
        return 1;
    }
    const f32 lfDenominator = -(afSeg * afSign);
    lpDist->num = lfNumerator;
    lpDist->den = lfDenominator;
    if (lfDenominator < KF_PLANE_LINE_EPSILON || lfDenominator < lfNumerator * KF_PLANE_LINE_EPSILON)
    {
        return -1;
    }
    return lfNumerator < lfDenominator ? 1 : 0;
}

// ===========================================================================
// BoxVolume::LineSegIntersect @ 0x82BA9478 (723 insns) -- DWARF box.h:176, same signature as the sphere's.
// r3 = this (r29), r4 = &pt1, r5 = &pt2, r6 = tm (r26), r7 = &result (r27), f1 = fatness (f20).
// The line is walked through the box's Voronoi regions in the box's frame (the PS3 DecFIGS twin
// 0xDD4FA4 has the same structure). R = radius + fatness (fadds 0x82BA94D4) is the rounding of every edge,
// corner and face.
//   0x82BA9508  the frame: this->transform composed with tm, or as it is
//   0x82BA95FC  pt1 / pt2 into the frame ; delta = end - start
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
//   0x82BA9EB4  position / normal back out of the frame, volParam = (region, 0),
//               position -= normal * fatness; return 1.
// lineParam SUMS the step fractions, each taken over the remaining segment -- the console's accumulation
// (the fat triangle walk accumulates the same way).
// Still different from ARTIST: f0 and f13 change places in the first loop, and the operands of three additions to the line parameter.
// ===========================================================================
// 0x8218017C (.rdata, 0x00800000 = FLT_MIN): the edge test divides by one below it (read at 0x82BA99CC). Our name: no build has one.
static const f32 KF_MINIMUM_DENOMINATOR = FLT_MIN;

RwBool BoxVolume::LineSegIntersect(const rw::math::vpu::Vector3& arPt1, const rw::math::vpu::Vector3& arPt2, const rw::math::vpu::Matrix44Affine* lpTransform,
                                   VolumeLineSegIntersectResult& arResult, f32 afFatness) const
{
    using namespace rw::math::vpu;

    u32 luInside = 0;
    s32 liAxis = 0;
    s32 liMaxAxis = 0;
    f32 lfMaxSign = 1.0f;
    s32 liSteps = 6;
    const f32 lfRadius = mfRadius + afFatness;
    f32 lfMaxSeparation = -FLT_MAX;   // 0x82035570
    f32 lafHalf[3];
    lafHalf[0] = mBoxData.mfHx;
    lafHalf[1] = mBoxData.mfHy;
    lafHalf[2] = mBoxData.mfHz;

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

    Vector3 lPosition = TransformPoint(arPt1, lInverse);
    const Vector3 lEnd = TransformPoint(arPt2, lInverse);
    Vector3 lSegment = lEnd - lPosition;

    // Where the start lies: a sign per axis outside the box, 0 inside. The number of inside axes tells a corner (0), an edge (1), a face (2)
    // and the box itself (3); liAxis is the edge's direction or the face's normal.
    f32 lafRegion[3];
    f32 lafDirection[3];
    for (u32 luI = 0; luI < 3; ++luI)
    {
        const f32 lfHalf = lafHalf[luI];
        const f32 lfPoint = lPosition[luI];
        const f32 lfSegment = lSegment[luI];
        lafDirection[luI] = lfSegment >= 0.0f ? 1.0f : -1.0f;   // 0x820037C8

        f32 lfSeparation = -lfHalf - lfPoint;
        if (lfSeparation > lfMaxSeparation)
        {
            lfMaxSeparation = lfSeparation;
            liMaxAxis = luI;
            lfMaxSign = -1.0f;   // 0x820037C8
        }
        lfSeparation = lfPoint - lfHalf;
        if (lfSeparation > lfMaxSeparation)
        {
            lfMaxSeparation = lfSeparation;
            liMaxAxis = luI;
            lfMaxSign = 1.0f;
        }

        if (lfPoint < -lfHalf)
        {
            lafRegion[luI] = -1.0f;   // 0x820037C8
        }
        else if (lfPoint > lfHalf)
        {
            lafRegion[luI] = 1.0f;
        }
        else
        {
            ++luInside;
            if (luInside == 1)
            {
                liAxis = luI;
            }
            else if (luInside == 2)
            {
                liAxis = 3 - luI - liAxis;
            }
            lafRegion[luI] = 0.0f;
        }
    }

    arResult.lineParam = 0.0f;
    arResult.v = this;

    RwBool lbHit = 0;
    Fraction lDistance;
    Vector3 lCorner;
    Vector3 lNormal;
    do
    {
        if ((luInside & 2) == 0)
        {
            lCorner = Vector3(lafRegion[0] * lafHalf[0], lafRegion[1] * lafHalf[1], lafRegion[2] * lafHalf[2]);
            if (luInside == 0)
            {
                // A corner: its sphere against the planes of the three faces that meet there.
                s32 liHit = rwcSphereLineSegIntersect(&lDistance, &lPosition, &lSegment, &lCorner, lfRadius);
                if (liHit < 0)
                {
                    return 0;
                }
                if (lfRadius <= 0.0f)
                {
                    liHit = 0;
                }
                if (liHit > 0 && lDistance.num == 0.0f)
                {
                    lNormal = Normalize(lPosition - lCorner);
                    lbHit = 1;
                    break;
                }

                liAxis = -1;
                for (u32 luI = 0; luI < 3; ++luI)
                {
                    if (lafDirection[luI] * lafRegion[luI] < 0.0f)
                    {
                        Fraction lPlane;
                        const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, lPosition[luI], lSegment[luI], lafRegion[luI], lafHalf[luI]);
                        if (liPlane > 0 && (liHit <= 0 || lDistance.num * lPlane.den >= lDistance.den * lPlane.num))
                        {
                            lDistance = lPlane;
                            liAxis = luI;
                            liHit = liPlane;
                        }
                    }
                }
                if (liHit <= 0)
                {
                    return 0;
                }
                if (liAxis < 0)
                {
                    const f32 lfTime = lDistance.num / lDistance.den;
                    arResult.lineParam += lfTime;
                    lPosition += lSegment * VecFloat(lfTime);
                    lNormal = (lPosition - lCorner) * Reciprocal(VecFloat(lfRadius));
                    lbHit = 1;
                    break;
                }
                lafRegion[liAxis] = 0.0f;
                luInside = 1;
            }
            else
            {
                s32 liEventAxis = liAxis;
                // An edge: its cylinder against its two ends and the planes of the two faces that meet there.
                const Vector3 lAxis(static_cast<f32>(liAxis == 0), static_cast<f32>(liAxis == 1), static_cast<f32>(liAxis == 2));
                s32 liHit = rwcCylinderLineSegIntersect(&lDistance, 1.0f, lfRadius, 0, 0, lPosition, lSegment, lCorner, lAxis);
                if (liHit < 0)
                {
                    return 0;
                }
                if (lfRadius <= 0.0f)
                {
                    liHit = 0;
                }
                if (liHit > 0 && lDistance.num == 0.0f)
                {
                    lNormal = lPosition - lCorner;
                    lNormal.SetComponent(liAxis, 0.0f);
                    lNormal = Normalize(lNormal);
                    lbHit = 1;
                    break;
                }

                Fraction lEvent;
                const f32 lfSign = static_cast<f32>(lSegment[liAxis]) > 0.0f ? 1.0f : -1.0f;   // 0x820037C8
                lEvent.den = static_cast<f32>(lSegment[liAxis]) * lfSign;
                lEvent.num = lafHalf[liAxis] - static_cast<f32>(lPosition[liAxis]) * lfSign;
                if (lEvent.den < KF_MINIMUM_DENOMINATOR)
                {
                    lEvent.den = 1.0f;
                }
                s32 liEvent = lEvent.num <= lEvent.den ? 1 : 0;
                for (s32 liI = (1 << liAxis) & 3; liI != liAxis; liI = (1 << liI) & 3)
                {
                    if (lafDirection[liI] * lafRegion[liI] < 0.0f)
                    {
                        Fraction lPlane;
                        const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, lPosition[liI], lSegment[liI], lafRegion[liI], lafHalf[liI]);
                        if (liPlane > 0 && (liEvent <= 0 || lPlane.den * lEvent.num >= lPlane.num * lEvent.den))
                        {
                            lEvent = lPlane;
                            liEventAxis = liI;
                            liEvent = liPlane;
                        }
                    }
                }

                if (liHit > 0 && (liEvent <= 0 || lEvent.num * lDistance.den >= lEvent.den * lDistance.num))
                {
                    const f32 lfTime = lDistance.num / lDistance.den;
                    arResult.lineParam += lfTime;
                    lPosition += lSegment * VecFloat(lfTime);
                    lNormal = lPosition - lCorner;
                    lNormal.SetComponent(liAxis, 0.0f);
                    lNormal = lNormal * Reciprocal(VecFloat(lfRadius));
                    lbHit = 1;
                    break;
                }
                if (liEvent <= 0)
                {
                    return 0;
                }
                if (liEventAxis == liAxis)
                {
                    lafRegion[liEventAxis] = lafDirection[liEventAxis];
                    luInside = 0;
                }
                else
                {
                    lafRegion[liEventAxis] = 0.0f;
                    liAxis = 3 - liEventAxis - liAxis;
                    luInside = 2;
                }
                lDistance = lEvent;
            }
        }
        else if (luInside == 2)
        {
            s32 liExit = liAxis;
            // A face: its plane against the planes the line leaves the face through.
            s32 liHit = rwcPlaneLineSegIntersect(&lDistance, lPosition[liAxis], lSegment[liAxis], lafRegion[liAxis], lafHalf[liAxis] + lfRadius);
            if (liHit < 0)
            {
                return 0;
            }
            if (liHit > 0 && lDistance.num == 0.0f)
            {
                lNormal = GetVector3_Zero();
                lNormal.SetComponent(liAxis, lafRegion[liAxis]);
                lbHit = 1;
                break;
            }

            for (s32 liI = (1 << liAxis) & 3; liI != liAxis; liI = (1 << liI) & 3)
            {
                if (lafDirection[liI] != 0.0f)
                {
                    Fraction lPlane;
                    const s32 liPlane = rwcPlaneLineSegIntersect(&lPlane, lPosition[liI], lSegment[liI], -lafDirection[liI], -lafHalf[liI]);
                    if (liPlane > 0 && (liHit <= 0 || lDistance.num * lPlane.den >= lDistance.den * lPlane.num))
                    {
                        lDistance = lPlane;
                        liExit = liI;
                        liHit = liPlane;
                    }
                }
            }
            if (liHit <= 0)
            {
                return 0;
            }
            if (liExit == liAxis)
            {
                const f32 lfTime = lDistance.num / lDistance.den;
                arResult.lineParam += lfTime;
                lPosition += lSegment * VecFloat(lfTime);
                lNormal = GetVector3_Zero();
                lNormal.SetComponent(liAxis, lafRegion[liAxis]);
                lbHit = 1;
                break;
            }
            lafRegion[liExit] = lafDirection[liExit];
            liAxis = 3 - liExit - liAxis;
            luInside = 1;
        }
        else
        {
            // The line starts inside the box: the nearest face.
            lNormal = GetVector3_Zero();
            lNormal.SetComponent(liMaxAxis, lfMaxSign);
            lbHit = 1;
            break;
        }

        // On to the next region.
        const f32 lfTime = lDistance.num / lDistance.den;
        arResult.lineParam += lfTime;
        lPosition += lSegment * VecFloat(lfTime);
        lSegment = lEnd - lPosition;
    } while (--liSteps);

    if (!lbHit)
    {
        return 0;
    }

    if (lpTransform)
    {
        arResult.position = TransformPoint(lPosition, lTransform);
        arResult.normal = TransformVector(lNormal, lTransform);
    }
    else
    {
        arResult.position = TransformPoint(lPosition, mTransform);
        arResult.normal = TransformVector(lNormal, mTransform);
    }
    arResult.position -= arResult.normal * afFatness;
    arResult.volParam = Vector3(lafRegion[0], lafRegion[1], lafRegion[2]);
    return 1;
}

} // namespace collision
} // namespace rw

// ARTIST folds these genuine per-type methods to 82BAC980, 82B0F1B8 or 82AD5078.
namespace rw { namespace collision {
RwBool BoxVolume::GetInterval(Vector3, Interval&) const { return 1; }
void BoxVolume::Release() {}
RwBool SphereVolume::GetInterval(const Vector3&, Interval&) const { return 1; }
void SphereVolume::Release() {}
} }
