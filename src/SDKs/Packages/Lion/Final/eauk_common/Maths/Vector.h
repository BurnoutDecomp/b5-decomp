#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_common/Maths/Vector.h
//
// cVector -- the Lion (eauk_common) 4-lane float vector, in the home the DecFIGS DWARF
// gives it and that three sibling Lion headers already named as "the real cVector home"
// while each carrying its own private copy:
//
//   ParticleBucket.h:67   ParticleBehaviour.h:75   ParticleLocator.h:53
//
// All three copies were token-for-token identical, and each carried the warning that a
// fourth copy -- or one that drifted -- would be an ODR fork that links silently. This
// header retires the fork rather than adding to it: cParticleRender (ParticleRender.h)
// needs cVector for mCamPos/mCamDir, and a fourth private copy would have made
// `#include ParticleBucketManager.h` + `#include ParticleRender.h` in one TU a hard
// redefinition -- which is precisely the wall cParticleRender::EmitterRender is parked on.
//
// LAYOUT AUTHORITY: the X360 ARTIST asm. The stride is 16 bytes wherever a cVector array
// is indexed (cParticleBucket::AllocateParticle @0x82908750 forms &mpVectors[count] with
// `slwi r9,r9,4`), and the 16-byte ALIGNMENT is an asm fact too -- it is what puts
// cParticleBehaviour::mAABBMin at +0x4A0 in Lerp @0x8290B1F8, i.e. what makes the record's
// attested 1216-byte size come out right (see the "sizeof is short by N -- check ALIGNMENT
// first" note in ParticleBehaviour.h).
//
// HONEST PLACEHOLDER STATUS IS UNCHANGED: this is still only as much of eauk_common's
// vector as the reconstructed Lion bodies touch (four named lanes at the attested stride
// and alignment). Grow it additively here -- never re-fork it into a consumer header.
// ============================================================================

#include "types.hpp"
#include <vectorintrinsics.h>
#include <math.h>

struct CGS_ALIGN(16) cVector
{
    f32 x;
    f32 y;
    f32 z;
    f32 w;

    // ------------------------------------------------------------------------------------
    // THE eauk ACCESSOR SET AND THE TWO LERP FAMILIES (grown here 2026-09-06, for
    // cParticleBehaviour::Lerp @0x8290B1F8).
    //
    // These are the DWARF's own declarations (references/DecFIGS/dwarfdump/SDKs/Packages/
    // Lion/Final/eauk_common/Maths/Vector.h -- Vector.h:68..78 for the accessors,
    // Vector.h:120/122 for Add/Mul, Vector.h:141 for Lerp, Vector.h:144/145/146/149 for the
    // "4" family), and every body below is read out of the X360 asm rather than assumed.
    //
    // ⭐⭐ THE TWO FAMILIES ARE NOT THE SAME OPERATION, AND THE DIFFERENCE IS AN ASM FACT,
    // NOT A TIDY-UP OPPORTUNITY. Lerp touches x/y/z only; Lerp4 touches all four lanes.
    // cParticleBehaviour::Lerp uses Lerp 29 times and Lerp4 exactly once (mRGBADiff), and the
    // console compiled them to visibly different code:
    //
    //   Lerp   0x8290B204..0x8290B294 (mAccBase, and 28 more of the same shape)
    //          three scalar `fsubs` write x/y/z, then ONE `lvx128 / vmulfp128 / stvx128`
    //          quad multiply, then three scalar `fadds` add x/y/z back.
    //   Lerp4  0x8290C3C0..0x8290C3E4 (mRGBADiff)
    //          `vsubfp` / `vmulfp128` / `vaddfp` -- every stage is a full quad.
    //
    // ⚠ SO THE W LANE OF A 3-LANE Lerp IS NOT LEFT ALONE: the quad multiply in the middle
    // reloads the DESTINATION's current w and stores `w * weight` back. That is a real,
    // observable side effect on a reused scratch object (cParticleEmitter::mpTempBehaviour is
    // lerped into on every frame whose blend position MOVED by more than 1% -- Blend's own
    // epsilon -- so its w lanes decay geometrically), and it is reproduced here
    // deliberately. Writing Mul as a 3-lane operation would silently "fix" the console.
    //
    // DWARF (PS3) prints the parameters as cVector values. The X360 build passes them by reference: a by-value cVector
    // is copied through two GPR pairs by this XDK, and ARTIST copies none (cParticleLocator::Update 0x829098D0, exact
    // with references; cParticleBehaviour::Lerp 0x8290B204). Mul / Add / Lerp / Lerp4 are expanded at every call and
    // ARTIST keeps no copy of them, hence the __forceinline (Lerp's 29 calls, 0x8290B204..0x8290BF50).
    //
    // CONSTRUCTORS. DWARF (vector.h:59 / :64 / :65 / :66) declares cVector(), (FP32, FP32, FP32),
    // (FP32, FP32, FP32, FP32) and (FP32). The default one sets nothing, but it is there: without it a cVector is a
    // plain aggregate whose copies are scheduled another way (cParticleEmitter::Emit, ARTIST 0x82914D38). The four-lane one
    // builds cParticleBehaviour::Lerp's weight; the other two have no caller here yet.
    // ------------------------------------------------------------------------------------
    cVector() {}                                    // vector.h:59
    cVector(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)   // vector.h:65, cParticleBehaviour::Lerp 0x8290B230..0x8290B23C
    {
        SetX(afX);
        SetY(afY);
        SetZ(afZ);
        SetW(afW);
    }
    f32  GetX() const { return x; }                 // Vector.h:68
    void SetX(const f32 afX) { x = afX; }           // Vector.h:69
    f32  GetY() const { return y; }                 // Vector.h:71
    void SetY(const f32 afY) { y = afY; }           // Vector.h:72
    f32  GetZ() const { return z; }                 // Vector.h:74
    void SetZ(const f32 afZ) { z = afZ; }           // Vector.h:75
    f32  GetW() const { return w; }                 // Vector.h:77
    void SetW(const f32 afW) { w = afW; }           // Vector.h:78

    // Vector.h:85
    void Set(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        SetX(afX);
        SetY(afY);
        SetZ(afZ);
        SetW(afW);
    }

    // Vector.h:113 -- the assignment. DWARF declares it `cVector & operator=(cVector)`; ARTIST's copies of a lone cVector are
    // the whole-quad `lvx128 / stvx128` pair (cParticleEmitter::Emit 0x82914D9C..0x82914DA4, lMat.wa -> lPos, and the
    // matrix rows 0x82914E28..0x82914E84), which this XDK emits for a const-reference parameter only: a by-value
    // parameter copies the argument through two GPR stores first and the optimiser then folds the call back into the
    // `ld / std` pair of an implicit copy (toy msgs/net-r68-toy.py cases e / f). The memberwise copy of an aggregate
    // holding cVectors becomes the same quad copies, so sParticleNucleus (DWARF sParticle.h:22: Vector3Plus and Vector4
    // members only) keeps ARTIST's `memcpy` copy at SubEmitterInit 0x82911350.
    cVector& operator=(const cVector& arA)
    {
        __stvx(__lvx(&arA, 0), this, 0);
        return *this;
    }


    // Vector.h:101 `cVector operator*(FP32) const` (vector_ps3.inl:756, parameter aScaler, the one local DWARF lists is lScaler) and
    // :92 `cVector & operator+=(cVector)` (vector_ps3.inl:403, parameter aVec): the three-lane scale and add (w is the constructor's
    // 0.0f / untouched). ARTIST expands both in cParticleRender::EmitterCubeRender 0x82913CE8..0x82913D48: three `fmuls` by the
    // radius, then `fadds` onto the destination's x / y / z, with no w traffic.
    cVector operator*(const f32 aScaler) const
    {
        cVector lScaler;
        lScaler.Set(GetX() * aScaler, GetY() * aScaler, GetZ() * aScaler, 0.0f);
        return lScaler;
    }

    cVector& operator+=(const cVector& aVec)
    {
        SetX(x + aVec.GetX());
        SetY(y + aVec.GetY());
        SetZ(z + aVec.GetZ());
        return *this;
    }
    // Vector.h:111 (vector_ps3.inl:501, parameter aScaler): the three-lane divide. ARTIST has one reciprocal and three products
    // (cParticleLocator::Update 0x829099C4 and 0x82909A0C..0x82909A24).
    cVector& operator/=(const f32 aScaler)
    {
        SetX(GetX() / aScaler);
        SetY(GetY() / aScaler);
        SetZ(GetZ() / aScaler);
        return *this;
    }

    // Vector.h:104 `cVector operator-(cVector) const` (vector_ps3.inl:419, the one local DWARF lists is lResult): the whole-quad
    // `vsubfp`. cParticleRender::Render 0x829148C8..0x829148DC subtracts the camera row from the locator row this way and
    // stores the quad to the stack (`stvx128 v13, r0, r11` at 0x829148DC) before reading its lanes as scalars.
    cVector operator-(const cVector& aVec) const
    {
        cVector lResult;
        __stvx(__vsubfp(__lvx(this, 0), __lvx(&aVec, 0)), &lResult, 0);
        return lResult;
    }

    // Vector.h:128 `FP32 Dot(cVector) const` (vector_ps3.inl:315) and :133 `FP32 SquaredLength() const` (:327): the three-lane
    // dot product. ARTIST's chain is `fmuls` of the z lanes, `fmadds` of y, `fmadds` of x (0x829148E4..0x829148F4 for
    // SquaredLength, 0x82914974..0x82914984 for the camera-direction dot of Render's near test), i.e. x * x + (y * y + z * z).
    f32 Dot(const cVector& aVec) const
    {
        return x * aVec.x + (y * aVec.y + z * aVec.z);
    }

    f32 SquaredLength() const
    {
        return Dot(*this);
    }

    // DWARF Vector.h:133, vector_ps3.inl:655 (local `len`), and Vector.h:137. ARTIST expands both twice in
    // LionBlendRenderer::BuildCameraOrientatedLocator (0x8227A4F8..0x8227A53C, 0x8227A554..0x8227A588): the length is
    // compared with 0.0 (0x82001CC0) and only a non-zero one is inverted, then the vector is scaled by the result.
    f32 RecipLength() const
    {
        const f32 len = sqrtf(SquaredLength());
        if (len != 0.0f)
        {
            return 1.0f / len;
        }
        return len;
    }
    // ARTIST 0x8227A4F8 and 0x8227A554: both calls expanded, no copy kept.
    __forceinline cVector& Normalise()
    {
        Mul(*this, RecipLength());
        return *this;
    }

    // DWARF Vector.h:131. ARTIST 0x8227A540..0x8227A554 and 0x8227A5C4..0x8227A5D8.
    cVector& Cross(const cVector& aVec0, const cVector& aVec1)
    {
        SetX(aVec0.y * aVec1.z - aVec0.z * aVec1.y);
        SetY(aVec0.z * aVec1.x - aVec0.x * aVec1.z);
        SetZ(aVec0.x * aVec1.y - aVec0.y * aVec1.x);
        return *this;
    }

    // Vector.h:120 -- the THREE-lane add: `fadds` on x/y/z only (0x8290B268..0x8290B294).
    __forceinline void Add(const cVector& arA, const cVector& arB)
    {
        SetX(arA.GetX() + arB.GetX());
        SetY(arA.GetY() + arB.GetY());
        SetZ(arA.GetZ() + arB.GetZ());
    }

    // Vector.h:121 -- the THREE-lane subtract (cParticleLocator::Update 0x829099D4..0x829099F8: subs of the written key's
    // lane from the other key's), Vector.h:123 the three-lane scale by a scalar (0x82909A0C..0x82909A18, muls on x / y / z
    // with no w traffic) and :126 Zero (the four-lane clear, 0x82909A4C..0x82909A58).
    // The cVector parameters: ARTIST passes them by reference (0x829098D0, 0x8290B204: no copy through GPR pairs); DWARF
    // (PS3) prints values; maintainer's decision 2026-12-25.
    void Sub(const cVector& arA, const cVector& arB)
    {
        SetX(arA.x - arB.x);
        SetY(arA.y - arB.y);
        SetZ(arA.z - arB.z);
    }

    void Mul(const cVector& arA, const f32 afScale)
    {
        SetX(arA.GetX() * afScale);
        SetY(arA.GetY() * afScale);
        SetZ(arA.GetZ() * afScale);
    }

    void Zero()
    {
        Set(0.0f, 0.0f, 0.0f, 0.0f);
    }

    // Vector.h:122 -- the multiply is a WHOLE-QUAD `vmulfp128` even in the 3-lane family
    // (0x8290B258..0x8290B264). That asymmetry is the console's; see the banner above.
    __forceinline void Mul(const cVector& arA, const cVector& arB)
    {
        const __vector4 lA = __lvx(&arA, 0);
        const __vector4 lB = __lvx(&arB, 0);
        __stvx(__vmulfp(lA, lB), this, 0);
    }

    // Vector.h:141 -- *this = arA + (arB - arA) * arT, on x/y/z; w becomes w * arT.w.
    // asm 0x8290B204..0x8290B294 and 28 identical blocks after it.
    __forceinline void Lerp(const cVector& arA, const cVector& arB, const cVector& arT)
    {
        SetX(arB.x - arA.x);
        SetY(arB.y - arA.y);
        SetZ(arB.z - arA.z);
        Mul(*this, arT);
        Add(arA, *this);
    }

    // Vector.h:144/145/146 -- the four-lane family. `vaddfp` / `vsubfp` / `vmulfp128`.
    void Add4(const cVector& arA, const cVector& arB)
    {
        const __vector4 lA = __lvx(&arA, 0);
        const __vector4 lB = __lvx(&arB, 0);
        __stvx(__vaddfp(lA, lB), this, 0);
    }

    void Sub4(const cVector& arA, const cVector& arB)
    {
        const __vector4 lA = __lvx(&arA, 0);
        const __vector4 lB = __lvx(&arB, 0);
        __stvx(__vsubfp(lA, lB), this, 0);
    }

    void Mul4(const cVector& arA, const cVector& arB)
    {
        const __vector4 lA = __lvx(&arA, 0);
        const __vector4 lB = __lvx(&arB, 0);
        __stvx(__vmulfp(lA, lB), this, 0);
    }

    // Vector.h:149 -- all four lanes lerped. asm 0x8290C3C0..0x8290C3E4.
    __forceinline void Lerp4(const cVector& arA, const cVector& arB, const cVector& arT)
    {
        Sub4(arB, arA);
        Mul4(*this, arT);
        Add4(*this, arA);
    }
};
