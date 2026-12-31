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

// DWARF Matrix.h:51, which declares the empty default constructor too. The copy stays the compiler's own: the console's
// four `lvx/stvx` row copies.
struct cMatrix
{
    cMatrix() {}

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

    // DWARF Matrix.h / matrix_ps3.inl:61, :96, :132, :360: the four-float axis setters, each a Set of the row's cVector (which
    // is SetX / SetY / SetZ / SetW, vector_ps3.inl:31..:104). BrnParticle::LionParticleRender::SetCameraData expands all four (ARTIST 0x82281068..0x82281110).
    void SetAxisX(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        xa.Set(afX, afY, afZ, afW);
    }

    void SetAxisY(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        ya.Set(afX, afY, afZ, afW);
    }

    void SetAxisZ(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        za.Set(afX, afY, afZ, afW);
    }

    void SetAxisW(const f32 afX, const f32 afY, const f32 afZ, const f32 afW)
    {
        wa.Set(afX, afY, afZ, afW);
    }

    // DWARF Matrix.h:62..:77 (matrix_ps3.inl:156 and on): one component of one axis. Xenon writes the whole row, the other three from
    // their own getters: cQuat::ToMatrix 0x8290A9D8 writes all four words of the rows y, z and w at every call (0x8290AA6C..0x8290AB94).
    void SetXaxisX(const f32 aX) { xa.Set(aX, xa.GetY(), xa.GetZ(), xa.GetW()); }
    void SetXaxisY(const f32 aY) { xa.Set(xa.GetX(), aY, xa.GetZ(), xa.GetW()); }
    void SetXaxisZ(const f32 aZ) { xa.Set(xa.GetX(), xa.GetY(), aZ, xa.GetW()); }
    void SetXaxisW(const f32 aW) { xa.Set(xa.GetX(), xa.GetY(), xa.GetZ(), aW); }
    void SetYaxisX(const f32 aX) { ya.Set(aX, ya.GetY(), ya.GetZ(), ya.GetW()); }
    void SetYaxisY(const f32 aY) { ya.Set(ya.GetX(), aY, ya.GetZ(), ya.GetW()); }
    void SetYaxisZ(const f32 aZ) { ya.Set(ya.GetX(), ya.GetY(), aZ, ya.GetW()); }
    void SetYaxisW(const f32 aW) { ya.Set(ya.GetX(), ya.GetY(), ya.GetZ(), aW); }
    void SetZaxisX(const f32 aX) { za.Set(aX, za.GetY(), za.GetZ(), za.GetW()); }
    void SetZaxisY(const f32 aY) { za.Set(za.GetX(), aY, za.GetZ(), za.GetW()); }
    void SetZaxisZ(const f32 aZ) { za.Set(za.GetX(), za.GetY(), aZ, za.GetW()); }
    void SetZaxisW(const f32 aW) { za.Set(za.GetX(), za.GetY(), za.GetZ(), aW); }
    void SetWaxisX(const f32 aX) { wa.Set(aX, wa.GetY(), wa.GetZ(), wa.GetW()); }
    void SetWaxisY(const f32 aY) { wa.Set(wa.GetX(), aY, wa.GetZ(), wa.GetW()); }
    void SetWaxisZ(const f32 aZ) { wa.Set(wa.GetX(), wa.GetY(), aZ, wa.GetW()); }
    void SetWaxisW(const f32 aW) { wa.Set(wa.GetX(), wa.GetY(), wa.GetZ(), aW); }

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

    // DWARF Matrix.h:110 (matrix_ps3.inl:387). Both builds copy the three lanes as floats and set w to 1: the PS3's GetpMatrix lists SetX,
    // SetY, SetZ and SetW (vector_ps3.inl:31..:104) and ARTIST has the same loads and stores in pairs (0x8290F26C..0x8290F284, 0x82911B74..0x82911B8C).
    void SetTrans(const cVector& aTrans)
    {
        wa.SetX(aTrans.GetX());
        wa.SetY(aTrans.GetY());
        wa.SetZ(aTrans.GetZ());
        wa.SetW(1.0f);
    }

    // The cVector forms take the xyz lanes through gSelectXYZ; the setters of the first three axes clear w and
    // SetAxisW takes it from gOneVec (matrix_ps3.inl:49/:84/:120/:348/:387; ARTIST 0x829115B4 vand, 0x82915568 vsel).
    void SetAxisX(const cVector& aX) { __stvx(__vand(__lvx(&aX, 0), __lvx(gSelectXYZ, 0)), &xa, 0); }
    void SetAxisY(const cVector& aY) { __stvx(__vand(__lvx(&aY, 0), __lvx(gSelectXYZ, 0)), &ya, 0); }
    void SetAxisZ(const cVector& aZ) { __stvx(__vand(__lvx(&aZ, 0), __lvx(gSelectXYZ, 0)), &za, 0); }
    void SetAxisW(const cVector& aW) { __stvx(__vsel(__lvx(gOneVec, 0), __lvx(&aW, 0), __lvx(gSelectXYZ, 0)), &wa, 0); }

    // matrix_ps3.inl:650 (locals M0R0..M0R3, R0..R3; the PS3 body also keeps M1S0..M1S3). ARTIST 0x829115D0..0x8291169C reads the four rows
    // of aSrc0 first and reads aSrc1's fourth row again after every store (0x82911668, 0x8291167C, 0x82911688, 0x82911694), so the X360 body
    // does not hold aSrc1 in locals. Mul and Lerp are expanded at their call sites there; with plain `inline` this XDK calls them, so they are
    // __forceinline (the keyword itself is not attested). aSrc1's rows are read in place, not through __lvx: only then does the compiler take
    // the rows SetAxisY and SetAxisZ have just stored from their registers (0x829115D0, 0x829115F8).
    __forceinline void Mul(const cMatrix& aSrc0, const cMatrix& aSrc1)
    {
        const __vector4 M0R0 = *reinterpret_cast<const __vector4*>(&aSrc0.xa);
        const __vector4 M0R1 = *reinterpret_cast<const __vector4*>(&aSrc0.ya);
        const __vector4 M0R2 = *reinterpret_cast<const __vector4*>(&aSrc0.za);
        const __vector4 M0R3 = *reinterpret_cast<const __vector4*>(&aSrc0.wa);
        __vector4 R0 = __vmulfp(__vspltw(M0R0, 0), *reinterpret_cast<const __vector4*>(&aSrc1.xa));
        __vector4 R1 = __vmulfp(__vspltw(M0R1, 0), *reinterpret_cast<const __vector4*>(&aSrc1.xa));
        __vector4 R2 = __vmulfp(__vspltw(M0R2, 0), *reinterpret_cast<const __vector4*>(&aSrc1.xa));
        __vector4 R3 = __vmulfp(__vspltw(M0R3, 0), *reinterpret_cast<const __vector4*>(&aSrc1.xa));
        R0 = __vmaddfp(__vspltw(M0R0, 1), *reinterpret_cast<const __vector4*>(&aSrc1.ya), R0);
        R1 = __vmaddfp(__vspltw(M0R1, 1), *reinterpret_cast<const __vector4*>(&aSrc1.ya), R1);
        R2 = __vmaddfp(__vspltw(M0R2, 1), *reinterpret_cast<const __vector4*>(&aSrc1.ya), R2);
        R3 = __vmaddfp(__vspltw(M0R3, 1), *reinterpret_cast<const __vector4*>(&aSrc1.ya), R3);
        R0 = __vmaddfp(__vspltw(M0R0, 2), *reinterpret_cast<const __vector4*>(&aSrc1.za), R0);
        R1 = __vmaddfp(__vspltw(M0R1, 2), *reinterpret_cast<const __vector4*>(&aSrc1.za), R1);
        R2 = __vmaddfp(__vspltw(M0R2, 2), *reinterpret_cast<const __vector4*>(&aSrc1.za), R2);
        R3 = __vmaddfp(__vspltw(M0R3, 2), *reinterpret_cast<const __vector4*>(&aSrc1.za), R3);
        __stvx(__vmaddfp(__vspltw(M0R0, 3), *reinterpret_cast<const __vector4*>(&aSrc1.wa), R0), &xa, 0);
        __stvx(__vmaddfp(__vspltw(M0R1, 3), *reinterpret_cast<const __vector4*>(&aSrc1.wa), R1), &ya, 0);
        __stvx(__vmaddfp(__vspltw(M0R2, 3), *reinterpret_cast<const __vector4*>(&aSrc1.wa), R2), &za, 0);
        __stvx(__vmaddfp(__vspltw(M0R3, 3), *reinterpret_cast<const __vector4*>(&aSrc1.wa), R3), &wa, 0);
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

    // DWARF Matrix.h:107 (matrix_ps3.inl:715, whose rows are cVector's operator=, vector_ps3.inl:519): four lvx128 / stvx128 pairs in ARTIST
    // (0x82912208..0x8291223C, 0x8290DF6C..0x8290DF90).
    cMatrix& operator=(const cMatrix& arOther)
    {
        xa = arOther.xa;
        ya = arOther.ya;
        za = arOther.za;
        wa = arOther.wa;
        return *this;
    }

    // DWARF Matrix.h:176 (matrix_ps3.inl:842, local lMat): the upper-left 3x3 transposed, each row keeping its own w (PS3 vector_ps3.inl:92
    // reads xa.w for the first row). ARTIST expands its only call, in InitialiseParticle (0x82911990..0x829119CC), and keeps no copy; with
    // plain `inline` this XDK calls it, hence the __forceinline. The rows are written lane by lane: through the axis setters the order of
    // InitialiseParticle's stores is lost, while SetCameraData (0x82281068, 0x822824F8) needs those setters to be one Set each.
    __forceinline cMatrix Transpose3x3() const
    {
        cMatrix lMat;
        lMat.xa.SetX(xa.GetX());
        lMat.xa.SetY(ya.GetX());
        lMat.xa.SetZ(za.GetX());
        lMat.xa.SetW(xa.GetW());

        lMat.ya.SetX(xa.GetY());
        lMat.ya.SetY(ya.GetY());
        lMat.ya.SetZ(za.GetY());
        lMat.ya.SetW(ya.GetW());

        lMat.za.SetX(xa.GetZ());
        lMat.za.SetY(ya.GetZ());
        lMat.za.SetZ(za.GetZ());
        lMat.za.SetW(za.GetW());

        lMat.wa.SetX(wa.GetX());
        lMat.wa.SetY(wa.GetY());
        lMat.wa.SetZ(wa.GetZ());
        lMat.wa.SetW(wa.GetW());
        return lMat;
    }

    // DWARF Matrix.h:206 (matrix_ps3.inl:964, local lRes): rotate by the three axis rows. aDest may be the source
    // (ARTIST 0x829119E0..0x829119F0).
    void ApplyAxes(const cVector& aSrc, cVector& aDest) const
    {
        cVector lRes;
        lRes.SetX(xa.x * aSrc.x + ya.x * aSrc.y + za.x * aSrc.z);
        lRes.SetY(xa.y * aSrc.x + ya.y * aSrc.y + za.y * aSrc.z);
        lRes.SetZ(xa.z * aSrc.x + ya.z * aSrc.y + za.z * aSrc.z);
        aDest = lRes;
    }
};

// 64 bytes, 16-aligned: the stride cParticleBucket::AllocateParticle @0x82908750 indexes
// the per-particle matrix array with (`slwi r10,r10,6`), and the span
// cParticleLocator::GetMat @0x8290E288 leaves before its first keyframe at +0x50.
CGS_STATIC_ASSERT((sizeof(cMatrix) == 64),
              "cMatrix is the 64-byte 4x4 (AllocateParticle @0x82908750 slwi r10,r10,6)");
CGS_STATIC_ASSERT((__alignof(cMatrix) == 16), "cMatrix rows are VMX lane registers");
