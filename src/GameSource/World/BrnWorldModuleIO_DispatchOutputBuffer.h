#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO_DispatchOutputBuffer.h
//
// BrnWorldIO::DispatchOutputBuffer -- the World module's per-frame OUTPUT payload the graphics
// dispatch pass publishes: the resolved lighting/fog aggregates (quadric irradiance A/B matrices,
// fog colour+white-level / fog-scattering Vector4s, key-light direction/colour + average-irradiance
// Vector3s, and the white-level scalar). Derives the shared CgsModule::IOBuffer (status-flag-guarded
// read/write locking; bit 4 = read lock, bit 3 = write lock at status byte @+0). Member ORDER +
// member TYPES + offsets are the DecFIGS DWARF for GameSource/World/BrnWorldModuleIO.h
// (struct BrnWorldIO::DispatchOutputBuffer : public IOBuffer, DWARF :480..:487).
//
// [x64 WIDENING RULE: every member here is a 16-byte-aligned rw::math::vpu vector/matrix POD (no
// pointers), so the X360 32-bit offsets below DO carry over -- but the leading IOBuffer base pads
// identically on both targets. Members are accessed BY NAME (return-by-value copies); the X360
// offsets are documented for reference. No offsetof _AssertLayout() is required (all members are
// pointer-free 16-aligned vectors; parity is BY NAMED MEMBER).]
//
// X360 (32-bit) byte offsets pinned by the accessor asm:
//   +0x000  IOBuffer status byte (base)
//   +0x010  mmQuadricIrradianceA         rw::math::vpu::Matrix44 (64B)   DWARF :480
//   +0x050  mmQuadricIrradianceB         rw::math::vpu::Matrix44 (64B)   DWARF :481
//   +0x090  mvFogColourPlusWhiteLevel    rw::math::vpu::Vector4          DWARF :482
//   +0x0A0  mvFogScattering              rw::math::vpu::Vector4          DWARF :483
//   +0x0B0  mvKeyLightDirection          rw::math::vpu::Vector3          DWARF :484
//   +0x0C0  mvKeyLightColour             rw::math::vpu::Vector3          DWARF :485
//   +0x0D0  mvAverageIrradianceColour    rw::math::vpu::Vector3          DWARF :486
//   +0x0E0  mfWhiteLevel                 float32_t                       DWARF :487
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"                                            // f32
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"          // CgsModule::IOBuffer base
#include "rw/math/vpu/types.h"                                  // rw::math::vpu::Vector3 / Vector4 / Matrix44
#include "BrnCommonTypes.h"                                     // bare Vector3 / Vector4 / Matrix44 typedefs (return-by-value)

namespace BrnWorldIO
{
    // DWARF BrnWorldModuleIO.h (struct DispatchOutputBuffer : public IOBuffer).
    class DispatchOutputBuffer : public CgsModule::IOBuffer
    {
    public:
        // ---- lifecycle ----------------------------------------------------------------
        // ⭐ ADDED 2026-08-15 (IO-buffer zero-fill removal audit). This buffer had NO Construct
        // at all on the PC side, which the audit flagged because WorldModule::GenerateDispatch-
        // Lists reads six members straight out of it into the global shader-constant table
        // (BrnWorldModule.cpp ~:3724-3729) and its console producer is not live here yet -- so
        // with the old value-initialising CreateIOBuffer<T> gone, those reads take the previous
        // IO-stack tenant's bytes.
        //
        // THE CONSOLE DOES NOT CLEAR THEM EITHER, and that is a load-bearing finding rather than
        // an omission: CreateIOBuffer<BrnWorldIO::DispatchOutputBuffer> @0x823AEAC8 allocs 240
        // bytes (== sizeof this type, the 0xF0 that DestroyIOBuffer @0x823AEB98 frees) and then
        // calls the buffer's Construct, whose body -- reached through ICF as
        // BrnWorld::WorldEntityIO::OutputBuffer_PrePhysics::Construct @0x822D8BA0 -- is exactly
        // two instructions, `li r11,1 ; stb r11,0(r3)`. That IS CgsModule::IOBuffer::Construct
        // and nothing else: the console leaves the whole 224-byte lighting/fog payload holding
        // whatever the stack slot held before, and relies on SetupShaderConstantsBeforeRendering
        // publishing every member under the write lock before anything read-locks it.
        // So this Construct is the console's, verbatim; the real fix for the stale reads is
        // landing the producer, NOT a memset here (per the base-only-Construct policy in
        // CgsIOBufferStack.h). Modelled explicitly rather than left to inheritance so the next
        // reader of this header does not have to re-derive that from the binary.
        // FAKEMATCH: CreateIOBuffer calls the folded 12-byte initializer at 0x823AEB7C.
        void Destruct();   // DecFIGS BrnWorldModuleIO.cpp:203, out of line (ARTIST DestroyIOBuffer 0x823AEB98 calls it)
        __declspec(noinline) void Construct() { CgsModule::IOBuffer::Construct(); }

        // --- accessors bodied in BrnWorldModuleIO_DispatchOutputBuffer.cpp --------------
        // Getters read-lock (status bit 4); setters write-lock (status bit 3, "Not locked for
        // writing\n") -- reproduced exactly as the X360 asm tests them. NOTE: the getter rodata
        // carries NO trailing newline ("Not locked for reading"), the setter rodata DOES ("Not
        // locked for writing\n") -- both matched verbatim per the verifier's rodata notes.

        // ---- quadric irradiance matrices (Matrix44 by value) ----
        Matrix44 GetQuadricIrradianceA() const;                                                 // 0x827BC190 (:462 R)
        void     SetQuadricIrradianceA(rw::math::vpu::Matrix44 lmQuadricIrradianceA);            // 0x827BC268 (:463 W)
        Matrix44 GetQuadricIrradianceB() const;                                                 // 0x827BC340 (:464 R)
        void     SetQuadricIrradianceB(rw::math::vpu::Matrix44 lmQuadricIrradianceB);            // 0x827BC418 (:465 W)

        // ---- fog (Vector4 by value) ----
        void     SetFogColourPlusWhiteLevel(rw::math::vpu::Vector4 lvFogColourPlusWhiteLevel);   // 0x827BC5A8 (W)
        Vector4  GetFogScattering() const;                                                      // 0x827BC668 (:468 R)
        // ADDITIVE (WorldModule::GenerateDispatchLists @0x827D1CE8 reads the packed
        // fog colour + white level for the car fog constants). Declaration-only.
        Vector4  GetFogColourPlusWhiteLevel() const;
        void     SetFogScattering(rw::math::vpu::Vector4 lvFogScattering);                       // 0x827BC720 (W)

        // ---- key light + average irradiance (Vector3 by value) ----
        Vector3  GetKeyLightDirection() const;                                                  // 0x823B54B0 (:470 R)
        void     SetKeyLightDirection(rw::math::vpu::Vector3 lvKeyLightDirection);               // 0x827BC7E0 (W)
        Vector3  GetKeyLightColour() const;                                                     // 0x823B5568 (:472 R)
        void     SetKeyLightColour(rw::math::vpu::Vector3 lvKeyLightColour);                     // 0x827BC8A0 (W)
        Vector3  GetAverageIrradianceColour() const;                                            // 0x823B5620 (:474 R)
        void     SetAverageIrradianceColour(rw::math::vpu::Vector3 lvAverageIrradianceColour);   // 0x827BC960 (W)

        // ---- white level (scalar) ----
        f32      GetWhiteLevel() const;                                                         // 0x823B56D8 (R)
        void     SetWhiteLevel(f32 lfWhiteLevel);                                               // 0x827BCA20 (:477 W)

    private:
        // --- Layout (DWARF :480..:487 member order; offsets X360-pinned in the banner) --
        rw::math::vpu::Matrix44 mmQuadricIrradianceA;       // :480  (X360 +0x10, 64B)
        rw::math::vpu::Matrix44 mmQuadricIrradianceB;       // :481  (X360 +0x50, 64B)
        rw::math::vpu::Vector4  mvFogColourPlusWhiteLevel;  // :482  (X360 +0x90)
        rw::math::vpu::Vector4  mvFogScattering;            // :483  (X360 +0xA0)
        rw::math::vpu::Vector3  mvKeyLightDirection;        // :484  (X360 +0xB0)
        rw::math::vpu::Vector3  mvKeyLightColour;           // :485  (X360 +0xC0)
        rw::math::vpu::Vector3  mvAverageIrradianceColour;  // :486  (X360 +0xD0)
        f32                     mfWhiteLevel;               // :487  (X360 +0xE0)
    };
}

#ifndef CGS_ARTIST_BRNWORLDMODULEIO_H_FILE
#define CGS_ARTIST_BRNWORLDMODULEIO_H_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnWorldIO {
// X360 0x827BC190 (:462 R) -- const quadric-irradiance-A accessor (Matrix44 @ +16). Four 16-byte
// vector copies (lvx/stvx x4) == the by-value 64-byte Matrix44 return.
inline Matrix44 DispatchOutputBuffer::GetQuadricIrradianceA() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 462);
    return mmQuadricIrradianceA;
}

// X360 0x827BC268 (:463 W) -- write-lock copy of the 64-byte quadric-irradiance-A Matrix44 into
// mmQuadricIrradianceA (this+0x10). Asm: 4x lvx128/stvx128 pairs copy the by-value source into
// this+0x10; modelled as the Matrix44 struct-assignment (store-for-store).
inline void DispatchOutputBuffer::SetQuadricIrradianceA(rw::math::vpu::Matrix44 lmQuadricIrradianceA)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 463);
    mmQuadricIrradianceA = lmQuadricIrradianceA;
}

// X360 0x827BC340 (:464 R) -- const quadric-irradiance-B accessor (Matrix44 @ +80).
inline Matrix44 DispatchOutputBuffer::GetQuadricIrradianceB() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 464);
    return mmQuadricIrradianceB;
}

// X360 0x827BC418 (:465 W) -- write-lock copy of the 64-byte quadric-irradiance-B Matrix44 into
// mmQuadricIrradianceB (this+0x50). Same 4x lvx128/stvx128 shape; store-for-store.
inline void DispatchOutputBuffer::SetQuadricIrradianceB(rw::math::vpu::Matrix44 lmQuadricIrradianceB)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 465);
    mmQuadricIrradianceB = lmQuadricIrradianceB;
}

// X360 0x827BC5A8 -- write-lock store of the packed fog-colour + white-level Vector4 (this+0x90).
// Incoming Vector4 spilled v1->v127 across the assert, one stvx128 stores it.
inline void DispatchOutputBuffer::SetFogColourPlusWhiteLevel(rw::math::vpu::Vector4 lvFogColourPlusWhiteLevel)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 467);
    mvFogColourPlusWhiteLevel = lvFogColourPlusWhiteLevel;
}

// X360 0x827BC668 (:468 R) -- const fog-scattering accessor (member @ +160).
inline Vector4 DispatchOutputBuffer::GetFogScattering() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 468);
    return mvFogScattering;
}

// Const fog-colour + white-level accessor (member @ +0x90). Inlined on the X360
// at the WorldModule dispatch-feed read (no standalone export); the body mirrors
// the attested sibling GetFogScattering @0x827BC668 read-lock shape.
inline Vector4 DispatchOutputBuffer::GetFogColourPlusWhiteLevel() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 466);
    return mvFogColourPlusWhiteLevel;
}

// X360 0x827BC720 -- write-lock store of the fog-scattering Vector4 (this+0xA0). Incoming Vector4
// spilled v1->v127 across the assert, one stvx128 stores it.
inline void DispatchOutputBuffer::SetFogScattering(rw::math::vpu::Vector4 lvFogScattering)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 469);
    mvFogScattering = lvFogScattering;
}

// X360 0x823B54B0 (:470 R) -- const key-light-direction accessor (member @ +176).
inline Vector3 DispatchOutputBuffer::GetKeyLightDirection() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 470);
    return mvKeyLightDirection;
}

// X360 0x827BC7E0 -- write-lock store of the key-light direction Vector3 (this+0xB0). Incoming
// Vector3 spilled v1->v127 across the assert, one stvx128 stores it.
inline void DispatchOutputBuffer::SetKeyLightDirection(rw::math::vpu::Vector3 lvKeyLightDirection)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 471);
    mvKeyLightDirection = lvKeyLightDirection;
}

// X360 0x823B5568 (:472 R) -- const key-light-colour accessor (member @ +192).
inline Vector3 DispatchOutputBuffer::GetKeyLightColour() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 472);
    return mvKeyLightColour;
}

// X360 0x827BC8A0 -- write-lock store of the key-light colour Vector3 (this+0xC0). Incoming Vector3
// spilled v1->v127 across the assert, one stvx128 stores it.
inline void DispatchOutputBuffer::SetKeyLightColour(rw::math::vpu::Vector3 lvKeyLightColour)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 473);
    mvKeyLightColour = lvKeyLightColour;
}

// X360 0x823B5620 (:474 R) -- const average-irradiance-colour accessor (member @ +208). Single
// 16-byte vector copy (lvx/stvx) == the by-value Vector3 return (sret r3).
inline Vector3 DispatchOutputBuffer::GetAverageIrradianceColour() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 474);
    return mvAverageIrradianceColour;
}

// X360 0x827BC960 -- write-lock store of the average-irradiance colour Vector3 (this+0xD0).
// Incoming Vector3 spilled v1->v127 across the assert, one stvx128 stores it.
inline void DispatchOutputBuffer::SetAverageIrradianceColour(rw::math::vpu::Vector3 lvAverageIrradianceColour)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 475);
    mvAverageIrradianceColour = lvAverageIrradianceColour;
}

// X360 0x823B56D8 -- read-lock read of the dispatch white-level scalar (this+0xE0). The asm tail
// `lfs f1,0xE0(r28)` returns the float in f1. (This getter's rodata DOES carry the trailing \n.)
inline f32 DispatchOutputBuffer::GetWhiteLevel() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 476);
    return mfWhiteLevel;
}

// X360 0x827BCA20 (:477 W) -- write-lock store of the white-level scalar into mfWhiteLevel
// (this+0xE0). The X360 spills the incoming f1 to f31 across the assert call, then stfs it.
inline void DispatchOutputBuffer::SetWhiteLevel(f32 lfWhiteLevel)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 477);
    mfWhiteLevel = lfWhiteLevel;
}
}
