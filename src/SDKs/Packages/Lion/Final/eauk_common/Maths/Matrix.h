#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_common/Maths/Matrix.h
//
// cMatrix -- the Lion (eauk_common) 4x4 matrix, in the home the DecFIGS DWARF gives it
// (references/DecFIGS/dwarfdump/SDKs/Packages/Lion/Final/eauk_common/Maths/Matrix.h:51),
// and the retirement of a THREE-WAY ODR FORK that three committed Lion headers were
// carrying between them:
//
//   ParticleBucket.h:81   `struct cMatrix { f32 m[16]; }`
//   ParticleLocator.h:59  `struct cMatrix { cVector maRows[4]; }`
//   ParticleRender.h:45   `typedef rw::math::vpu::Matrix44 cMatrix;`
//
// ⛔⛔ TWO OF THOSE WERE ALREADY A HARD REDEFINITION OF EACH OTHER and only avoided a
// diagnostic because no TU had yet reached both. That is exactly the failure mode the
// project's own note calls out -- "ODR forks link silently" -- and it is what parked
// cParticleRender::EmitterRender / EmitterCubeRender and kept cParticleEmitter.h from
// declaring its own `cMatrix mParentBaseMatrix`, `sParticleNucleus mParentEmitterNucleus`
// and `ParticleBuildData mPrecalculatedParticleBuildData` as anything but reserved spans.
//
// ⭐ THE THREE FORKS WERE LAYOUT-IDENTICAL, so unifying them changes no byte: four
// 16-byte, 16-aligned rows, 64 bytes total. That is corroborated three ways --
//   * the DWARF names the members xa / ya / za / wa, all cVector (Matrix.h:143);
//   * cParticleBucket's per-particle matrix side array is indexed with `slwi r10,r10,6`
//     (stride 64) in cParticleBucket::AllocateParticle @0x82908750;
//   * cParticleLocator::Init @0x82909810 writes the identity as sixteen `stfs` at
//     +0x00..0x3C, and cParticleLocator::GetMat @0x8290E288 addresses its keyframes at
//     16*(index+5) -- i.e. the matrix occupies exactly +0x00..0x40.
//
// ⚠ THE ROW NAMES ARE THE DWARF'S, NOT A GUESS, and they are NOT "row 0..3": the original
// spells them xa/ya/za/wa (x-axis, y-axis, z-axis, w-axis == translation). Accessors below
// keep those names. Only the DWARF methods a reconstructed body actually reaches are
// declared (attestation rule, AGENTS.md); the full DWARF method set is ~50 entries of
// Set*axis*/Get*/Mul/Invert/Transpose/Lerp and is to be grown here as bodies land.
//
// HONEST PLACEHOLDER STATUS: this is as much of eauk_common's matrix as the reconstructed
// Lion bodies touch. Grow it additively HERE -- never re-fork it into a consumer header.
// ============================================================================

#include "types.hpp"
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/Vector.h"   // cVector -- the row type

// matrix_ps3.inl:9 / :10. ARTIST 0x820FEBD0 {~0, ~0, ~0, 0} and 0x820FEBE0 {1, 1, 1, 1}, addressed from one base (0x8290DFB4..0x8290DFC8).
const CGS_ALIGN(16) u32 gSelectXYZ[4] = { 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0u };
const CGS_ALIGN(16) f32 gOneVec[4] = { 1.0f, 1.0f, 1.0f, 1.0f };

// DWARF Matrix.h:51. Aggregate (no user-declared constructor) so the reconstructed bodies
// can brace-initialise it and so it stays trivially copyable, which is what the console's
// four `lvx/stvx` row copies are.
struct cMatrix
{
    cVector xa;   // +0x00  DWARF Matrix.h:143
    cVector ya;   // +0x10
    cVector za;   // +0x20
    cVector wa;   // +0x30  the translation row

    // DWARF Matrix.h:81-84. Read accessors the reconstructed bodies use; the X360 build
    // reads the fields directly (no out-of-line call), so these are inline by construction.
    const cVector& GetAxisX() const { return xa; }
    const cVector& GetAxisY() const { return ya; }
    const cVector& GetAxisZ() const { return za; }
    const cVector& GetAxisW() const { return wa; }

    // DWARF Matrix.h / matrix_ps3.inl:61, :96, :132, :360: the four-float axis setters, each a SetX / SetY / SetZ / SetW of the
    // row's cVector. BrnParticle::LionParticleRender::SetCameraData expands all four (ARTIST 0x82281068..0x82281110).
    void SetAxisX(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        xa.SetX(afX);
        xa.SetY(afY);
        xa.SetZ(afZ);
        xa.SetW(afW);
    }

    void SetAxisY(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        ya.SetX(afX);
        ya.SetY(afY);
        ya.SetZ(afZ);
        ya.SetW(afW);
    }

    void SetAxisZ(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        za.SetX(afX);
        za.SetY(afY);
        za.SetZ(afZ);
        za.SetW(afW);
    }

    void SetAxisW(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        wa.SetX(afX);
        wa.SetY(afY);
        wa.SetZ(afZ);
        wa.SetW(afW);
    }

    // ---- the four methods cParticleEmitter::InitialiseParticle @0x829116A8 reaches -------
    // Every one of these is INLINED at its X360 call site (none has an out-of-line body in
    // the image), so the arithmetic below is read out of that call site and de-inlined back
    // to the owning type -- which is where the DWARF says the source put it. The DWARF names
    // for InitialiseParticle list exactly BuildIdentity / SetTrans / Transpose3x3 /
    // ApplyAxes, in this order, so these are the original's own four methods, not helpers
    // invented to tidy the asm up.

    // DWARF Matrix.h:125. Asm 0x82911B24..0x82911B70: sixteen `stfs` of flt_82001C98 (1.0,
    // read out of the image) on the diagonal and flt_82001CC0 (0.0) everywhere else.
    void BuildIdentity()
    {
        xa.Set(1.0f, 0.0f, 0.0f, 0.0f);
        ya.Set(0.0f, 1.0f, 0.0f, 0.0f);
        za.Set(0.0f, 0.0f, 1.0f, 0.0f);
        wa.Set(0.0f, 0.0f, 0.0f, 1.0f);
    }

    // DWARF Matrix.h:32. Asm 0x82911B74..0x82911B8C: three `stfs` into +0x30/+0x34/+0x38
    // followed by 1.0 into +0x3C -- the w lane is FORCED to 1, not left as it was (the store
    // is emitted even though BuildIdentity has just written the same value there).
    void SetTrans(f32 afX, f32 afY, f32 afZ)
    {
        wa.x = afX; wa.y = afY; wa.z = afZ; wa.w = 1.0f;
    }

    // The cVector forms take the xyz lanes through gSelectXYZ; the axis setters clear w and the translation setters
    // take w from gOneVec (matrix_ps3.inl:49/:84/:120/:348/:387; ARTIST 0x829115B4 vand, 0x82915568 vsel).
    void SetAxisX(cVector aX) { __stvx(__vand(__lvx(&aX, 0), __lvx(gSelectXYZ, 0)), &xa, 0); }
    void SetAxisY(cVector aY) { __stvx(__vand(__lvx(&aY, 0), __lvx(gSelectXYZ, 0)), &ya, 0); }
    void SetAxisZ(cVector aZ) { __stvx(__vand(__lvx(&aZ, 0), __lvx(gSelectXYZ, 0)), &za, 0); }
    void SetAxisW(cVector aW) { __stvx(__vsel(__lvx(gOneVec, 0), __lvx(&aW, 0), __lvx(gSelectXYZ, 0)), &wa, 0); }
    void SetTrans(cVector aTrans) { __stvx(__vsel(__lvx(gOneVec, 0), __lvx(&aTrans, 0), __lvx(gSelectXYZ, 0)), &wa, 0); }

    // matrix_ps3.inl:650 (locals M0R0..M0R3, R0..R3; the PS3 body also keeps M1S0..M1S3). ARTIST 0x829115D0..0x8291169C reads the four rows
    // of aSrc0 first and reads aSrc1's fourth row again after every store (0x82911668, 0x8291167C, 0x82911688, 0x82911694), so the X360 body
    // does not hold aSrc1 in locals. Mul and Lerp are expanded at their call sites there; with plain `inline` this XDK calls them, so they are
    // __forceinline (the keyword itself is not attested).
    __forceinline void Mul(const cMatrix& aSrc0, const cMatrix& aSrc1)
    {
        const __vector4 M0R0 = __lvx(&aSrc0.xa, 0);
        const __vector4 M0R1 = __lvx(&aSrc0.ya, 0);
        const __vector4 M0R2 = __lvx(&aSrc0.za, 0);
        const __vector4 M0R3 = __lvx(&aSrc0.wa, 0);
        __vector4 R0 = __vmulfp(__vspltw(M0R0, 0), __lvx(&aSrc1.xa, 0));
        __vector4 R1 = __vmulfp(__vspltw(M0R1, 0), __lvx(&aSrc1.xa, 0));
        __vector4 R2 = __vmulfp(__vspltw(M0R2, 0), __lvx(&aSrc1.xa, 0));
        __vector4 R3 = __vmulfp(__vspltw(M0R3, 0), __lvx(&aSrc1.xa, 0));
        R0 = __vmaddfp(__vspltw(M0R0, 1), __lvx(&aSrc1.ya, 0), R0);
        R1 = __vmaddfp(__vspltw(M0R1, 1), __lvx(&aSrc1.ya, 0), R1);
        R2 = __vmaddfp(__vspltw(M0R2, 1), __lvx(&aSrc1.ya, 0), R2);
        R3 = __vmaddfp(__vspltw(M0R3, 1), __lvx(&aSrc1.ya, 0), R3);
        R0 = __vmaddfp(__vspltw(M0R0, 2), __lvx(&aSrc1.za, 0), R0);
        R1 = __vmaddfp(__vspltw(M0R1, 2), __lvx(&aSrc1.za, 0), R1);
        R2 = __vmaddfp(__vspltw(M0R2, 2), __lvx(&aSrc1.za, 0), R2);
        R3 = __vmaddfp(__vspltw(M0R3, 2), __lvx(&aSrc1.za, 0), R3);
        __stvx(__vmaddfp(__vspltw(M0R0, 3), __lvx(&aSrc1.wa, 0), R0), &xa, 0);
        __stvx(__vmaddfp(__vspltw(M0R1, 3), __lvx(&aSrc1.wa, 0), R1), &ya, 0);
        __stvx(__vmaddfp(__vspltw(M0R2, 3), __lvx(&aSrc1.wa, 0), R2), &za, 0);
        __stvx(__vmaddfp(__vspltw(M0R3, 3), __lvx(&aSrc1.wa, 0), R3), &wa, 0);
    }

    // matrix_ps3.inl:1095 (locals :1101..:1113). ARTIST expands it in cParticleLocator::GetMat (0x8290E37C..0x8290E498).
    __forceinline void Lerp(const cMatrix& aSrc0, const cMatrix& aSrc1, const float aWeight)
    {
        cVector _OneMinusWeight;
        cVector _Weight;
        cVector l0X, l0Y, l0Z, l0W;
        cVector l1X, l1Y, l1Z, l1W;
        cVector lX, lY, lZ, lW;

        _OneMinusWeight.SetX(1.0f - aWeight);
        __stvx(__vspltw(__lvx(&_OneMinusWeight, 0), 0), &_OneMinusWeight, 0);
        _Weight.SetX(aWeight);
        __stvx(__vspltw(__lvx(&_Weight, 0), 0), &_Weight, 0);

        l0X.Mul4(aSrc0.xa, _OneMinusWeight);
        l0Y.Mul4(aSrc0.ya, _OneMinusWeight);
        l0Z.Mul4(aSrc0.za, _OneMinusWeight);
        l0W.Mul4(aSrc0.wa, _OneMinusWeight);
        l1X.Mul4(aSrc1.xa, _Weight);
        l1Y.Mul4(aSrc1.ya, _Weight);
        l1Z.Mul4(aSrc1.za, _Weight);
        l1W.Mul4(aSrc1.wa, _Weight);
        lX.Add4(l0X, l1X);
        lY.Add4(l0Y, l1Y);
        lZ.Add4(l0Z, l1Z);
        lW.Add4(l0W, l1W);

        SetAxisX(lX);
        SetAxisY(lY);
        SetAxisZ(lZ);
        SetAxisW(lW);
    }

    // DWARF Matrix.h:107 `cMatrix& operator=(const cMatrix&)`: ARTIST copies a matrix as four lvx128 /
    // stvx128 pairs (0x82912208..0x8291223C, 0x8290DF6C..0x8290DF90), where the aggregate copy this
    // replaces is a loop of ld / std. Row by row through the vector registers.
    cMatrix& operator=(const cMatrix& arOther)
    {
        __stvx(__lvx(&arOther.xa, 0), &xa, 0);
        __stvx(__lvx(&arOther.ya, 0), &ya, 0);
        __stvx(__lvx(&arOther.za, 0), &za, 0);
        __stvx(__lvx(&arOther.wa, 0), &wa, 0);
        return *this;
    }

    // DWARF Matrix.h:176. Transpose of the upper-left 3x3; the w row and the w lanes are
    // carried through untouched. InitialiseParticle composes this with ApplyAxes below, and
    // the composition is what its asm actually emits: `out.x = m0*v.x + m1*v.y + m2*v.z`
    // (0x829119D4 fmadds chain) is ApplyAxes over the TRANSPOSED axes, and the console just
    // never materialises the intermediate.
    cMatrix Transpose3x3() const
    {
        cMatrix lResult = *this;
        lResult.xa.x = xa.x; lResult.xa.y = ya.x; lResult.xa.z = za.x;
        lResult.ya.x = xa.y; lResult.ya.y = ya.y; lResult.ya.z = za.y;
        lResult.za.x = xa.z; lResult.za.y = ya.z; lResult.za.z = za.z;
        return lResult;
    }

    // Matrix.h:123 (matrix_ps3.inl:964, local lRes): rotate by the three axis rows. aDest may be the source; its w is kept
    // (ARTIST 0x829119E0..0x829119F0 stores three lanes).
    void ApplyAxes(cVector aSrc, cVector& aDest) const
    {
        cVector lRes;
        lRes.SetX(xa.x * aSrc.GetX() + ya.x * aSrc.GetY() + za.x * aSrc.GetZ());
        lRes.SetY(xa.y * aSrc.GetX() + ya.y * aSrc.GetY() + za.y * aSrc.GetZ());
        lRes.SetZ(xa.z * aSrc.GetX() + ya.z * aSrc.GetY() + za.z * aSrc.GetZ());
        aDest.SetX(lRes.GetX());
        aDest.SetY(lRes.GetY());
        aDest.SetZ(lRes.GetZ());
    }
};

// 64 bytes, 16-aligned: the stride cParticleBucket::AllocateParticle @0x82908750 indexes
// the per-particle matrix array with (`slwi r10,r10,6`), and the span
// cParticleLocator::GetMat @0x8290E288 leaves before its first keyframe at +0x50.
CGS_STATIC_ASSERT((sizeof(cMatrix) == 64),
              "cMatrix is the 64-byte 4x4 (AllocateParticle @0x82908750 slwi r10,r10,6)");
CGS_STATIC_ASSERT((__alignof(cMatrix) == 16), "cMatrix rows are VMX lane registers");
