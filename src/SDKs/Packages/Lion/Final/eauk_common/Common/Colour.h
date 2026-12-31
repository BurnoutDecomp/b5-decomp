#pragma once

// ============================================================================
// SDKs/Packages/Lion/Final/eauk_common/Common/Colour.h
//
// cColour8 -- Lion's packed 8-bit-per-channel colour, in the home DecFIGS gives it
// (references/DecFIGS/dwarfdump/SDKs/Packages/Lion/Final/eauk_common/Common/Colour.h:25).
// The type is ONE private word, `U32 m_RGBA` (Colour.h:115), with the channel accessors
// around it. The earlier placeholder in ParticleBehaviour.h modelled it as four named bytes,
// which made ARTIST's single `lwz` / `stw` copy (cParticleBehaviour::BuildColourSteps
// 0x829094F0: `lwz r11,0x220(r3) ; stw r11,0x240(r3)`) four `lbz` / `stb` pairs.
//
// LANE ORDER (ARTIST 0x8290B0D4..0x8290B108, cParticleBehaviour::Build's pack of lMinRGBA into
// mRGBABase): the word is r | g << 8 | b << 16 | a << 24, i.e. R is the LOW byte. The unpack in
// the same function and ParticleEmitter's NormaliseColour read lane x from `clrlwi r,24`.
//
// WHICH MEMBERS EXIST HERE: only the ones an ARTIST function uses and whose body DWARF's
// colour_c.inl (eauk_common/Common/C/colour_c.inl, the platform-C definitions the header
// includes) lists: the constructors, the copy, GetR..GetA / GetRGBA, SetRGBA, operator+,
// operator*(U8) and Lerp(U8). They are header-inline in the original: the universe holds no
// out-of-line cColour8 function, and ARTIST expands every one of them (cParticleBehaviour::Lerp
// 0x8290B1F8 holds four Lerp copies and three more). DWARF declares more (BuildIdentity,
// SetRGBA(const cVector &), SetR..SetA, the other arithmetic operators, operator==, the
// FP32 Lerp and operator*); no recovered function calls them, so they stay undeclared rather
// than defined from a guess.
//
// operator= is declared at Colour.h:85 as `cColour8 operator=(cColour8)` and is defined here
// as the plain word copy ARTIST performs (BuildColourSteps stores one word per assignment).
// ============================================================================

#include "types.hpp"
#include "SDKs/Packages/Lion/Final/eauk_common/Maths/InlineMathsUtils.h"

struct cColour8
{
private:
    // Colour.h:115
    u32 m_RGBA;

public:
    // Colour.h:27 / :28
    cColour8() {}
    ~cColour8() {}

    // colour_c.inl:12 (Colour.h:35) -- packs the four channels, R in the low byte.
    cColour8(const u8 r, const u8 g, const u8 b, const u8 a)
    {
        SetRGBA(r, g, b, a);
    }

    // colour_c.inl:14 (Colour.h:38)
    cColour8(const cColour8& rhs) : m_RGBA(rhs.m_RGBA) {}

    // colour_c.inl:19..:24 (Colour.h:40..:44)
    u32 GetRGBA() const { return m_RGBA; }
    u8  GetR() const { return static_cast<u8>(m_RGBA); }
    u8  GetG() const { return static_cast<u8>(m_RGBA >> 8); }
    u8  GetB() const { return static_cast<u8>(m_RGBA >> 16); }
    u8  GetA() const { return static_cast<u8>(m_RGBA >> 24); }

    // Colour.h:46
    void SetRGBA(const u32 auRGBA) { m_RGBA = auRGBA; }

    // colour_c.inl:26 (Colour.h:59)
    void SetRGBA(const u8 r, const u8 g, const u8 b, const u8 a)
    {
        // The shifts nest from alpha down, as ARTIST's rlwimi chain builds the word (Build 0x8290B0E0..0x8290B108).
        m_RGBA = (((((static_cast<u32>(a) << 8) | b) << 8) | g) << 8) | r;
    }

    // colour_c.inl:67 (Colour.h:65) -- per channel sum, clamped to 255 by the integer imin
    // (ARTIST `cmpwi cr6,rX,0xFF ; blt ; li rX,0xFF`, 0x8290C320..0x8290C364; three unrolled twins at
    // 0x8290C52C / 0x8290C6C8 / 0x8290C864). The clamp can never fire for Lerp's complementary weights
    // (`subfic r11,r30,0xFF` at 0x8290C1C4 builds the second weight, so the sum is
    // floor(255k/256) + floor(255(255-k)/256), at most 254); it is in the listing, so it stays.
    // The locals r, g, b, a are DWARF's (colour_c.inl:70..:73, U32): all four channels first, then the four clamps.
    // ARTIST expands every call and keeps no copy (last one 0x8290C828, in cParticleBehaviour::Lerp).
    __forceinline cColour8 operator+(const cColour8& rhs) const
    {
        u32 r = GetR() + rhs.GetR();
        u32 g = GetG() + rhs.GetG();
        u32 b = GetB() + rhs.GetB();
        u32 a = GetA() + rhs.GetA();
        r = imin(r, 255);
        g = imin(g, 255);
        b = imin(b, 255);
        a = imin(a, 255);
        return cColour8(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b), static_cast<u8>(a));
    }

    // colour_c.inl:166 (Colour.h:73) -- per channel (channel * scaler) >> 8, clamped to 255
    // (ARTIST mullw / srwi 8 / cmpwi 0xFF / blt / li 0xFF, 0x8290C204..0x8290C298; expanded at every call, no copy kept).
    __forceinline cColour8 operator*(const u8 scaler) const
    {
        u32 r = (static_cast<u32>(GetR()) * scaler) >> 8;
        u32 g = (static_cast<u32>(GetG()) * scaler) >> 8;
        u32 b = (static_cast<u32>(GetB()) * scaler) >> 8;
        u32 a = (static_cast<u32>(GetA()) * scaler) >> 8;
        r = imin(r, 255);
        g = imin(g, 255);
        b = imin(b, 255);
        a = imin(a, 255);
        return cColour8(static_cast<u8>(r), static_cast<u8>(g), static_cast<u8>(b), static_cast<u8>(a));
    }

    // Colour.h:85 -- the word copy.
    cColour8 operator=(const cColour8 rhs)
    {
        m_RGBA = rhs.m_RGBA;
        return *this;
    }

    // Colour.h:93, body colour.h:91 / :92 (DWARF's locals lWeight and lWeight0, both U8): the FP32 overload, the only one DWARF
    // gives a body and the one cParticleBehaviour::Lerp calls. ARTIST scales the weight by 255.0f (0x82010C20), takes the
    // complement before the first product (0x8290C1C4 `subfic r11,r30,0xFF`) and copies both colours by value.
    __forceinline void Lerp(const cColour8 a, const cColour8 b, const f32 aWeight)
    {
        u8 lWeight  = static_cast<u8>(aWeight * 255.0f);
        u8 lWeight0 = 255 - lWeight;
        *this = a * lWeight0 + b * lWeight;
    }

    // Colour.h:96: declared, no build shows a call.
    void Lerp(const cColour8 a, const cColour8 b, const u8 aWeight);
};
