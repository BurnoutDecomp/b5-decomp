#pragma once

// ============================================================================
// b5-decomp/src/GameSource/World/BrnWorldModuleIO_DispatchInputBuffer.h
//
// BrnWorldIO::DispatchInputBuffer -- the World module's per-frame input payload the graphics
// dispatch pass reads while building the CgsGraphics::DispatchFrame. Derives the shared
// CgsModule::IOBuffer (status-flag-guarded read/write locking; bit 4 = read lock, bit 3 = write
// lock at status byte @+0). Member ORDER + member TYPES are the DecFIGS DWARF for
// GameSource/World/BrnWorldModuleIO.h (struct BrnWorldIO::DispatchInputBuffer : public IOBuffer,
// DWARF :422..:438); the accessor byte offsets are X360-pinned.
//
// Reconstructed with NAMED members accessed BY NAME (the committed sibling pattern in
// RendererIO::OutputBuffer, GameSource/Graphics/BrnRendererModuleIO.h, and
// BrnEffects::EffectsIO::DispatchInputBuffer), NOT via a byte-image blob. Every member TYPE is a
// committed home reused BY NAME (see the includes); the render-payload pointers reuse the same
// committed types RendererIO::OutputBuffer does (BrnBlobbyShadowManager::BrnBlobbyShadowBuffer*,
// BrnCoronaManager::BrnSubmissionInterface*, BrnEffectsFrame*, BrnShaderConstantsFrame*,
// CgsGraphics::DispatchFrame*), NOT invented parallel types.
//
// [x64 WIDENING RULE: mCameraInput embeds BrnDirector::Camera::Camera BY VALUE (X360 0x160 span);
// pointers/queues widen to 8 bytes on the host, so every member AFTER the camera lands at a
// different byte offset than the X360 32-bit layout below. Parity is BY NAMED MEMBER; no offsetof
// _AssertLayout() is possible past the widening camera. The X360 offsets are documented for
// reference only.]
//
// X360 (32-bit) byte offsets pinned by the accessor asm:
//   +0x000  IOBuffer status byte (base)
//   +0x004  mpDispatchFrame            CgsGraphics::DispatchFrame*                 DWARF :423
//   +0x010  mCameraInput               BrnDirector::Camera::Camera (0x160 span)   DWARF :424
//   +0x170  mpShaderConstantsFrame     BrnShaderConstantsFrame*                    DWARF :425
//   +0x174  mapEffectsFrames[4]        BrnEffectsFrame*[4]  (slot*4)               DWARF :429
//   +0x184  mpBlobbyShadowBuffer       BrnBlobbyShadowManager::BrnBlobbyShadowBuffer*  DWARF :431
//   +0x188  mpCoronaSubmissionInterface BrnCoronaManager::BrnSubmissionInterface*  DWARF :432
//   +0x18C  mfGameTime                 f32                                         DWARF :434
//   +0x190  mfSimTime                  f32                                         DWARF :435 (X360 +0x190)
//   +0x194  mpDispatchThreadInputBuffer BrnGame::DispatchThreadInputBuffer*        DWARF :436
//   +0x198  mRenderSwitches            RendererIO::RenderSwitches (6 bools)        DWARF :438
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"                                            // u8, f32
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"          // CgsModule::IOBuffer base
#include "GameSource/Director/Camera/Camera.h"                  // BrnDirector::Camera::Camera (embedded by value)
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"         // BrnBlobbyShadowManager::BrnBlobbyShadowBuffer (nested class)
#include "GameSource/Graphics/BrnCoronaManager.h"               // BrnCoronaManager::BrnSubmissionInterface (nested class)
#include "GameSource/Game/BrnDispatchThreadInputBuffer.h"       // BrnGame::DispatchThreadInputBuffer (pointer member)

// Forward decls -- these members are used by pointer only and are canonical committed types.
namespace CgsGraphics { class DispatchFrame; }
class BrnEffectsFrame;
struct BrnShaderConstantsFrame;   // struct matches BrnShaderConstantsFrame.h:18 (mangling)

// RendererIO::RenderSwitches -- the per-frame render-enable switches (6 bools) embedded by value at
// the tail of this buffer (DWARF :438). CONSOLIDATED (world-module mount): the DWARF home
// GameSource/Graphics/BrnRendererModuleIO.h (:68) is co-includable since its 2026-07-24 ODR
// reconcile (it now includes the REAL BrnBlobbyShadowManager.h / BrnCoronaManager.h homes instead
// of the clashing forward-slices), so the 6-bool POD copy this header carried was dropped per its
// own consolidation FLAG -- the mount co-includes this buffer and the renderer headers in one TU
// (BrnGameModule), which made the duplicate an ODR error.
#include "GameSource/Graphics/BrnRendererModuleIO.h"    // RendererIO::RenderSwitches (DWARF home)

namespace BrnWorldIO
{
    // DWARF BrnWorldModuleIO.h:422 -- struct DispatchInputBuffer : public IOBuffer.
    class DispatchInputBuffer : public CgsModule::IOBuffer
    {
    public:
        // ⭐ ADDED 2026-08-15 (IO-buffer zero-fill removal audit). X360 0x827C4988 -- this
        // Construct was NEVER written, so `CreateIOBuffer<DispatchInputBuffer>` ran only the
        // inherited CgsModule::IOBuffer::Construct and every pointer/switch below arrived as
        // whatever the previous IO-stack tenant left there (it only ever "worked" because the
        // old PC CreateIOBuffer<T> value-initialised the whole buffer). Body in the .cpp.
        void Destruct();   // DecFIGS BrnWorldModuleIO.cpp:173, out of line (ARTIST DestroyIOBuffer 0x823AE9F0 calls it)
        void Construct();   // X360 0x827C4988

        // --- accessors bodied in BrnWorldModuleIO_DispatchInputBuffer.cpp ---------------
        // Getters read-lock (status bit 4, "Not locked for reading\n"); setters write-lock
        // (status bit 3, "Not locked for writing\n") -- reproduced exactly as the X360 asm tests
        // them. (The X360 rodata carries the trailing \n on both lock strings.)

        // ---- dispatch frame ----
        CgsGraphics::DispatchFrame* GetDispatchFrame() const;                                   // 0x827A4EB0 (:383 R)
        void                        SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame); // 0x823B6B30 (W)

        // ---- director camera (embedded by value) ----
        const BrnDirector::Camera::Camera* GetCameraInput() const;                              // 0x827A4248 (:385 R)

        // ---- ADDITIVE (WorldModule::GenerateFrustumQueries @0x827DADF8 +
        //      GenerateDispatchLists @0x827D1CE8 gate each render pass on these) ----
        // X360 byte indices: [0] shadow map, [1] environment map, [2] world,
        // [3] props, [4] race cars, [5] traffic.
        struct RenderSwitches
        {
            bool mbRenderShadowMap;
            bool mbRenderEnvironmentMap;
            bool mbRenderWorld;
            bool mbRenderProps;
            bool mbRenderRaceCars;
            bool mbRenderTraffic;
        };
        const RenderSwitches* GetRenderSwitches() const;
        void                               SetCameraInput(const BrnDirector::Camera::Camera* lpCamera); // 0x823C8F28 (W)

        // ---- shader-constants frame ----
        BrnShaderConstantsFrame* GetShaderConstantsFrame() const;                               // 0x827BBEF0 (R)
        void                     SetShaderConstantsFrame(BrnShaderConstantsFrame* lpFrame);      // 0x823B50B0 (W)

        // ---- per-Fx-layer effects frames (slot<4) ----
        BrnEffectsFrame* GetEffectsFrame(u8 luSlot) const;                                      // 0x827BCCD8 (:393 R)
        void             SetEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame);                  // 0x823B6BD8 (W)

        // ---- blobby-shadow submission buffer ----
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* GetBlobbyShadowBuffer() const;           // 0x827A42F0 (:398 R)
        void SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBuffer);    // 0x823B5158 (W)

        // ---- corona submission interface ----
        BrnCoronaManager::BrnSubmissionInterface* GetCoronaSubmissionInterface() const;         // 0x827A4398 (:401 R)
        void SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface* lpInterface); // 0x823B5200 (W)

        // ---- game/sim time scalars ----
        f32  GetGameTime() const;                                                               // 0x827BBF98 (R)
        void SetGameTime(f32 lfGameTime);                                                       // 0x823B52A8 (W)
        f32  GetSimTime() const;                                                                 // 0x827BC040 (R)
        void SetSimTime(f32 lfSimTime);                                                          // 0x823B5358 (W)

        // ---- dispatch-thread input buffer handle ----
        BrnGame::DispatchThreadInputBuffer* GetDispatchThreadInputBuffer() const;                // 0x827BC0E8 (:411 R)
        void SetDispatchThreadInputBuffer(BrnGame::DispatchThreadInputBuffer* lpBuffer);         // 0x823B5408 (W)

        // ---- per-frame render switches (embedded by value) ----
        void SetRenderSwitches(const RendererIO::RenderSwitches& lrSwitches);                    // 0x823B6CB8 (:438 W)

        // NOTE: no offsetof _AssertLayout() -- mCameraInput embeds a Camera by value (0x160 span on
        // X360) so every member after it widens on the x64 gate; the X360 byte offsets cannot be
        // static_assert-pinned. Parity is BY NAMED MEMBER per the x64-gate rule.

    private:
        // --- Layout (DWARF member order; offsets X360-pinned in the banner) ------------
        CgsGraphics::DispatchFrame*                    mpDispatchFrame;             // :423  (X360 +0x04)
        BrnDirector::Camera::Camera                    mCameraInput;                // :424  (X360 +0x10, 0x160 span -- WIDENS)
        BrnShaderConstantsFrame*                       mpShaderConstantsFrame;      // :425  (X360 +0x170)
        BrnEffectsFrame*                               mapEffectsFrames[4];         // :429  (X360 +0x174)
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* mpBlobbyShadowBuffer;        // :431  (X360 +0x184)
        BrnCoronaManager::BrnSubmissionInterface*      mpCoronaSubmissionInterface; // :432  (X360 +0x188)
        f32                                            mfGameTime;                  // :434  (X360 +0x18C)
        f32                                            mfSimTime;                   // :435  (X360 +0x190)
        BrnGame::DispatchThreadInputBuffer*            mpDispatchThreadInputBuffer; // :436  (X360 +0x194)
        RendererIO::RenderSwitches                     mRenderSwitches;             // :438  (X360 +0x198, 6 bools)
    };
}

#ifndef CGS_ARTIST_BRNWORLDMODULEIO_H_FILE
#define CGS_ARTIST_BRNWORLDMODULEIO_H_FILE "..\\..\\..\\GameSource\\World/BrnWorldModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnWorldIO {
// X360 0x827A4EB0 (:383 R) -- read-lock handle to the graphics dispatch frame (this+0x04).
inline CgsGraphics::DispatchFrame* DispatchInputBuffer::GetDispatchFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 857);
    return mpDispatchFrame;
}

// X360 0x823B6B30 -- write-lock store of the graphics dispatch frame (this+0x04).
inline void DispatchInputBuffer::SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 850);
    mpDispatchFrame = lpDispatchFrame;
}

// X360 0x827A4248 (:385 R) -- read-lock handle to the embedded director camera (this+0x10).
inline const BrnDirector::Camera::Camera* DispatchInputBuffer::GetCameraInput() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 385);
    return &mCameraInput;
}

// X360 0x823C8F28 -- write-lock copy into the embedded director camera
// (this+0x10, BrnDirector::Camera::Camera::operator=).
inline void DispatchInputBuffer::SetCameraInput(const BrnDirector::Camera::Camera* lpCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 386);
    mCameraInput = *lpCamera;
}

// X360 0x827BBEF0 -- read-lock handle to the shader-constants frame (this+0x170).
inline BrnShaderConstantsFrame* DispatchInputBuffer::GetShaderConstantsFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 388);
    return mpShaderConstantsFrame;
}

// X360 0x823B50B0 -- write-lock store of the shader-constants frame (this+0x170).
inline void DispatchInputBuffer::SetShaderConstantsFrame(BrnShaderConstantsFrame* lpFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 389);
    mpShaderConstantsFrame = lpFrame;
}

// X360 0x827BCCD8 (:393 R) -- read-lock handle to a per-Fx-layer effects frame
// (this + 0x174 + slot*4). The slot range-assert (<4) precedes the buffer read-lock check,
// matching the asm order; "Invalid slot for Fx Layer" carries NO trailing newline.
inline BrnEffectsFrame* DispatchInputBuffer::GetEffectsFrame(u8 luSlot) const
{
    // h:864 / h:865 (FireAssert at 0x827BCD10 / 0x827BCD94).
    CGS_ASSERT_AT(luSlot < 4, "Invalid slot for Fx Layer", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 864);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 865);
    return mapEffectsFrames[luSlot];
}

// X360 0x823B6BD8 -- write-lock store of an effects frame into a numbered FX layer slot. The X360
// range-asserts the slot (<4, "Invalid slot for Fx Layer", no trailing newline) ahead of the lock
// check, then writes mapEffectsFrames[luSlot] (this + 0x174 + slot*4).
inline void DispatchInputBuffer::SetEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame)
{
    // h:872 / h:873 (FireAssert at 0x823B6C14 / 0x823B6C98).
    CGS_ASSERT_AT(luSlot < 4, "Invalid slot for Fx Layer", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 872);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 873);
    mapEffectsFrames[luSlot] = lpFrame;
}

// X360 0x827A42F0 (:398 R) -- read-lock handle to the blobby-shadow submission buffer (this+0x184).
inline BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* DispatchInputBuffer::GetBlobbyShadowBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 398);
    return mpBlobbyShadowBuffer;
}

// X360 0x823B5158 -- write-lock store of the blobby-shadow buffer (this+0x184).
inline void DispatchInputBuffer::SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 399);
    mpBlobbyShadowBuffer = lpBuffer;
}

// X360 0x827A4398 (:401 R) -- read-lock handle to the corona-submission interface (this+0x188).
inline BrnCoronaManager::BrnSubmissionInterface* DispatchInputBuffer::GetCoronaSubmissionInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 401);
    return mpCoronaSubmissionInterface;
}

// X360 0x823B5200 -- write-lock store of the corona submission interface (this+0x188).
inline void DispatchInputBuffer::SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 402);
    mpCoronaSubmissionInterface = lpInterface;
}

// X360 0x827BBF98 -- read-lock read of the game-time scalar (this+0x18C).
inline f32 DispatchInputBuffer::GetGameTime() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 405);
    return mfGameTime;
}

// X360 0x823B52A8 -- write-lock store of the game-time scalar (this+0x18C).
inline void DispatchInputBuffer::SetGameTime(f32 lfGameTime)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 406);
    mfGameTime = lfGameTime;
}

// X360 0x827BC040 -- read-lock read of the sim-time scalar (this+0x190).
inline f32 DispatchInputBuffer::GetSimTime() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 407);
    return mfSimTime;
}

// X360 0x823B5358 -- write-lock store of the simulation-time scalar (this+0x190).
inline void DispatchInputBuffer::SetSimTime(f32 lfSimTime)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 408);
    mfSimTime = lfSimTime;
}

// X360 0x827BC0E8 (:411 R) -- read-lock handle to the dispatch-thread input buffer (this+0x194).
inline BrnGame::DispatchThreadInputBuffer* DispatchInputBuffer::GetDispatchThreadInputBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 411);
    return mpDispatchThreadInputBuffer;
}

// X360 0x823B5408 -- write-lock store of the dispatch-thread input buffer handle (this+0x194).
inline void DispatchInputBuffer::SetDispatchThreadInputBuffer(BrnGame::DispatchThreadInputBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 412);
    mpDispatchThreadInputBuffer = lpBuffer;
}

// X360 0x823B6CB8 (:438 W) -- write-lock copy of the per-frame render switches (this+0x198). The
// X360 tail is a 6-byte byte-copy loop (ctr=6, lbz/stb) -- a member-wise copy of the 6-bool
// RenderSwitches struct, reproduced here as struct assignment.
inline void DispatchInputBuffer::SetRenderSwitches(const RendererIO::RenderSwitches& lrSwitches)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 882);
    mRenderSwitches = lrSwitches;
}

// Read-lock handle to the embedded per-frame render switches (this+0x198). The world
// render feeds (WorldModule::GenerateFrustumQueries @0x827DADF8 / GenerateDispatchLists
// @0x827D1CE8 / GenerateShadowMapDispatchLists @0x827C96D8) call this out-of-line and
// index the returned byte block ([0] shadow map .. [5] traffic); the body shape matches
// the attested sibling RendererIO::OutputBuffer::GetRenderSwitches @0x823B3FE0
// (read-lock assert + return &switches). The nested RenderSwitches POD is the additive
// consumer-side view of the same 6-bool block (see the header's consolidation FLAG);
// the cast is layout-exact by construction.
inline const DispatchInputBuffer::RenderSwitches* DispatchInputBuffer::GetRenderSwitches() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNWORLDMODULEIO_H_FILE, 889);   // 0x827BCE38: li r5, 0x379
    return reinterpret_cast<const RenderSwitches*>(&mRenderSwitches);
}
}
