#pragma once

// ============================================================================
// b5-decomp/src/GameSource/Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.h
//
// BrnEffects::EffectsIO::DispatchInputBuffer -- the per-frame input payload the effects
// dispatch pass reads while building the graphics DispatchFrame. Derives the shared
// CgsModule::IOBuffer (status-flag-guarded read/write locking; bit 4 = read lock,
// bit 3 = write lock at status byte @+0). Member ORDER + member TYPES are the DecFIGS
// DWARF for GameSource/Effects/EffectsModuleIO.h
// (struct BrnEffects::EffectsIO::DispatchInputBuffer : public IOBuffer, DWARF :196..:263);
// the accessor byte offsets are X360-pinned.
//
// Reconstructed with NAMED members accessed BY NAME (the committed sibling pattern in
// RendererIO::OutputBuffer, GameSource/Graphics/BrnRendererModuleIO.h/.cpp), NOT via a
// byte-image blob. [x64: pointers widen to 8 bytes so the interior byte offsets differ
// from the X360 32-bit layout below -- parity is BY NAMED MEMBER, per the x64-gate rule.]
//
// X360 (32-bit) byte offsets pinned by the accessor asm:
//   +0x000  IOBuffer status byte (base)
//   +0x004  mpBaseEffectsFrame          BrnEffectsFrame*        lwz/stw 4(r28)     DWARF :254
//   +0x008  mapFXEventsEffectsFrames[2] BrnEffectsFrame*[2]     stwx (slot+2)*4    DWARF :255
//   +0x010  mpDispatchFrame             CgsGraphics::DispatchFrame*                DWARF :257
//   +0x020  mKeyLightDirection          Vector3 (16B/16-aligned)                   DWARF :258
//   +0x030  mKeyLightColour             Vector3                                    DWARF :259
//   +0x040  mAverageIrradianceColour    Vector3                                    DWARF :260
//   +0x050  mCameraInput                BrnDirector::Camera::Camera (0x160)  addi 0x50  DWARF :261
//   +0x1B0  mpEnvironmentMap            const renderengine::Texture*  lwz/stw 0x1B0  DWARF :262
//   +0x1B4  mfWhiteLevel                float32_t                     lfs/stfs 0x1B4 DWARF :263
//
// (mCameraInput spans 0x50..0x1B0 = 0x160 = 352 bytes -- Camera.h ends at +0x15D rounded to
// 0x160 under alignas(16); the following member mpEnvironmentMap landing at 0x1B0 confirms it.
// The 12B between mpDispatchFrame(+0x10) and mKeyLightDirection(+0x20) is Vector3 16-byte
// alignment padding.) DispatchInputBuffer::Construct (EffectsModuleIO.cpp:83) calls
// Vector3::SetZero x3 -- confirming the three light Vector3 members.
//
// GROW this header additively (Construct/Destruct, SetDispatchFrame/GetDispatchFrame, the
// Vector3 light accessors, the non-const GetCameraInput @ DWARF :243, GetFXEventsEffectsFrame)
// when those X360-ledger TUs land; do NOT fork the type.
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"                                          // u8, f32
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"        // CgsModule::IOBuffer base
#include "rw/math/vpu/types.h"                                // rw::math::vpu::Vector3
#include "GameSource/Director/Camera/Camera.h"                // BrnDirector::Camera::Camera (embedded by value)

// Forward decls -- these members are used by pointer only.
class BrnEffectsFrame;
namespace CgsGraphics { class DispatchFrame; }
namespace renderengine { class Texture; }

namespace BrnEffects
{
namespace EffectsIO
{
    // EffectsModuleIO.h:196 -- struct DispatchInputBuffer : public IOBuffer.
    class DispatchInputBuffer : public CgsModule::IOBuffer
    {
    public:
        // --- construction bodied in BrnEffectsModuleIO_DispatchInputBuffer.cpp ----------
        void Destruct();   // DecFIGS EffectsModuleIO.cpp:118, out of line (ARTIST DestroyIOBuffer 0x823AED40 calls it)
        void              Construct();                                                          // @ 0x82288120 (DWARF EffectsModuleIO.h:201)

        // --- accessors bodied in BrnEffectsModuleIO_DispatchInputBuffer.cpp -------------
        // Getters read-lock (status bit 4, "Not locked for reading\n"); setters write-lock
        // (status bit 3, "Not locked for writing\n") -- reproduced exactly as the X360 asm
        // tests them. (The X360 rodata carries the trailing \n on both lock strings.)
        void              SetBaseEffectsFrame(BrnEffectsFrame* lpFrame);                        // @ 0x823BADE8
        BrnEffectsFrame*  GetBaseEffectsFrame() const;                                          // @ 0x8227E328

        void              SetFXEventsEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame);         // @ 0x823BAE90 (slot<2)

        void              SetCameraInput(const BrnDirector::Camera::Camera* lpCamera);          // @ 0x823C9988
        const BrnDirector::Camera::Camera* GetCameraInput() const;                             // @ 0x8227DE80

        void              SetEnvironmentMap(const renderengine::Texture* lpTexture);            // @ 0x823BAA98
        const renderengine::Texture* GetEnvironmentMap() const;                                // @ 0x8227DF28

        void              SetWhiteLevel(f32 lfWhiteLevel);                                      // @ 0x823BAB40
        f32               GetWhiteLevel() const;                                                // @ 0x8227DFD0

        // The four fields EffectsModule::GenerateDispatchLists @0x82296668 copies into the
        // particle dispatch input. The X360 does NOT call accessors there -- it loads them
        // inline (`*(dst+4) = *(src+0x10)` then three lvx128/stvx128 pairs off src+0x20 /
        // +0x30 / +0x40), i.e. these are the compiler-inlined reads of the same members the
        // Set* twins above write under the write lock. Exposed by name (additive, 2026-09-02)
        // so the producer stays off the raw offsets; no lock test, matching the asm.
        CgsGraphics::DispatchFrame*    GetDispatchFrame() const          { return mpDispatchFrame; }
        const rw::math::vpu::Vector3&  GetKeyLightDirection() const      { return mKeyLightDirection; }
        const rw::math::vpu::Vector3&  GetKeyLightColour() const         { return mKeyLightColour; }
        const rw::math::vpu::Vector3&  GetAverageIrradianceColour() const{ return mAverageIrradianceColour; }

        // ...and the three WRITE twins, added 2026-09-05 for the same reason and with the same
        // evidence. BrnGameModule::BridgeWorldToEffects_Dispatch @0x823C11F8 fills these three
        // members with bare vector stores off the buffer pointer --
        //     0x823C1224  li r10, 0x20 ; 0x823C1234  stvx128 v0, r31, r10   -- mKeyLightDirection
        //     0x823C1240  li r10, 0x30 ; 0x823C1250  stvx128 v0, r31, r10   -- mKeyLightColour
        //     0x823C125C  li r10, 0x40 ; 0x823C1268  stvx128 v0, r31, r10   -- mAverageIrradianceColour
        // -- with NO write-lock test and NO call, while the fourth leg of the same function goes
        // through the out-of-line SetWhiteLevel @0x823BAB40 (which does assert the lock). That
        // asymmetry is the console telling us these three setters are header inlines and
        // SetWhiteLevel is not: none of the three has a row in the X360 ledger, and SetWhiteLevel
        // does. Reproduced as inlines here, lock-free, matching the asm exactly.
        // Also note mpDispatchFrame's twin is the same shape (`stw r11, 0x10(r29)` in
        // BridgeRendererToEffects @0x823C118C), so it is spelled the same way.
        void SetDispatchFrame(CgsGraphics::DispatchFrame* lpFrame)                { mpDispatchFrame = lpFrame; }
        void SetKeyLightDirection(const rw::math::vpu::Vector3& lrValue)          { mKeyLightDirection = lrValue; }
        void SetKeyLightColour(const rw::math::vpu::Vector3& lrValue)             { mKeyLightColour = lrValue; }
        void SetAverageIrradianceColour(const rw::math::vpu::Vector3& lrValue)    { mAverageIrradianceColour = lrValue; }

        // NOTE: no offsetof _AssertLayout() -- the X360 byte offsets (mpBaseEffectsFrame @+0x4,
        // mCameraInput @+0x50, mpEnvironmentMap @+0x1B0, mfWhiteLevel @+0x1B4) are 32-bit-specific
        // (pointers widen on the x64 gate), so they cannot be pinned by static_assert. Parity is
        // BY NAMED MEMBER per the x64-gate rule; the named DWARF member order is authoritative.

    private:
        // --- Layout (DWARF member order; offsets X360-pinned; see header banner) -------
        BrnEffectsFrame*             mpBaseEffectsFrame;          // DWARF :254  (X360 +0x04)
        BrnEffectsFrame*             mapFXEventsEffectsFrames[2]; // DWARF :255  (X360 +0x08)
        CgsGraphics::DispatchFrame*  mpDispatchFrame;             // DWARF :257  (X360 +0x10)
        rw::math::vpu::Vector3       mKeyLightDirection;          // DWARF :258  (X360 +0x20)
        rw::math::vpu::Vector3       mKeyLightColour;             // DWARF :259  (X360 +0x30)
        rw::math::vpu::Vector3       mAverageIrradianceColour;    // DWARF :260  (X360 +0x40)
        BrnDirector::Camera::Camera  mCameraInput;                // DWARF :261  (X360 +0x50, 0x160)
        const renderengine::Texture* mpEnvironmentMap;            // DWARF :262  (X360 +0x1B0)
        f32                          mfWhiteLevel;                // DWARF :263  (X360 +0x1B4)
    };
}
}

#ifndef CGS_ARTIST_EFFECTSMODULEIO_H_FILE
#define CGS_ARTIST_EFFECTSMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\EffectsModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnEffects { namespace EffectsIO {
// X360 0x8227E328: read-lock handle to the base effects frame.
inline BrnEffectsFrame* DispatchInputBuffer::GetBaseEffectsFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 373);
    return mpBaseEffectsFrame;
}

// X360 0x8227DE80: read-lock handle to the embedded director camera (this+0x50).
inline const BrnDirector::Camera::Camera* DispatchInputBuffer::GetCameraInput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 244);
    return &mCameraInput;
}

// X360 0x8227DF28: read-lock handle to the environment-map texture (this+0x1B0).
inline const renderengine::Texture* DispatchInputBuffer::GetEnvironmentMap() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 247);
    return mpEnvironmentMap;
}

// X360 0x8227DFD0: read-lock read of the white-level scalar (this+0x1B4). The asm
// tail `lfs f1,0x1B4(r28)` returns the float in f1 (Hex-Rays mistyped the fall-through).
inline f32 DispatchInputBuffer::GetWhiteLevel() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 250);
    return mfWhiteLevel;
}

// X360 0x823BADE8: write-lock store of the base effects frame.
inline void DispatchInputBuffer::SetBaseEffectsFrame(BrnEffectsFrame* lpFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 366);
    mpBaseEffectsFrame = lpFrame;
}

// X360 0x823BAE90: write-lock store of an FX-events effects frame. The X360 range-asserts
// the slot (<2) ahead of the lock check, then writes mapFXEventsEffectsFrames[luSlot]
// (X360 store at this + (slot+2)*4 == +0x8 + slot*4). The "Invalid slot for Fx Layer" rodata
// carries NO trailing \n.
inline void DispatchInputBuffer::SetFXEventsEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame)
{
    CGS_ASSERT_AT(luSlot < 2, "Invalid slot for Fx Layer", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 381);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 382);
    mapFXEventsEffectsFrames[luSlot] = lpFrame;
}

// X360 0x823C9988: write-lock copy into the embedded director camera (this+0x50,
// Camera::operator=).
inline void DispatchInputBuffer::SetCameraInput(const BrnDirector::Camera::Camera* lpCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 242);
    mCameraInput = *lpCamera;
}

// X360 0x823BAA98: write-lock store of the environment-map texture (this+0x1B0).
inline void DispatchInputBuffer::SetEnvironmentMap(const renderengine::Texture* lpTexture)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 246);
    mpEnvironmentMap = lpTexture;
}

// X360 0x823BAB40: write-lock store of the white-level scalar (this+0x1B4). The X360
// spills the incoming f1 to f31 across the assert call, then stfs it.
inline void DispatchInputBuffer::SetWhiteLevel(f32 lfWhiteLevel)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 249);
    mfWhiteLevel = lfWhiteLevel;
}
}}
