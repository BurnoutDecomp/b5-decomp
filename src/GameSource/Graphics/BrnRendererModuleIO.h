#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"   // CgsModule::IOBuffer base (status-flag read/write lock)
#include "GameSource/Director/Camera/Camera.h"           // BrnDirector::Camera::Camera (embedded by value)

// RendererIO::InputBuffer / OutputBuffer -- the renderer module's per-frame IO payload buffers.
// Like every CgsModule IO buffer they derive CgsModule::IOBuffer (status-flag-guarded read/write
// locking; bit 4 = read lock, bit 3 = write lock) at offset +0. The InputBuffer carries the
// director's camera; the OutputBuffer carries the immediate-mode render buffers, effects frames,
// shader-constant frame and the per-frame render switches the renderer produces for the GPU push.
//
// LAYOUT PROVENANCE. Member ORDER + member TYPES are the DecFIGS DWARF for
// GameSource/Graphics/BrnRendererModuleIO.h (RenderSwitches:68, ExternallyVisiblePerformanceMonitors:108,
// InputBuffer:132, OutputBuffer:162). The InputBuffer camera offset (+0x10) and the OutputBuffer
// pointer/array members zeroed by Construct are recovered from the X360 ARTIST Construct bodies
// (InputBuffer::Construct @0x82400190, OutputBuffer::Construct @0x824001A8): InputBuffer sets the
// status byte then constructs the camera at this+0x10; OutputBuffer sets the status byte then nulls
// every owned pointer member + the two effects-frame pointer arrays.
//
// [x64: pointers are 8 bytes so byte offsets differ from the X360's 32-bit layout -- every member is
// accessed BY NAME (Construct nulls named members / runs the named-array loops), never by raw offset.
// The InputBuffer camera lands at this+0x10 on both targets because CgsModule::IOBuffer is a 1-byte
// base and Camera is alignas(16), forcing the camera to the first 16-byte boundary after the base.]
//
// NOTE: RendererIO::RenderSwitches is the DWARF home (line 68) for this struct; an identical
// forward-slice copy currently also lives in GameSource/Graphics/BrnRendererModule.h. The two are
// never co-included in one TU today; when BrnRendererModule.h is next touched it should include this
// header instead of carrying its own copy. (FLAG: duplicate forward-slice to consolidate, not retype.)

namespace CgsGraphics
{
    class DispatchFrame;
    // Im2dRenderBuffer cannot be forward-declared as a class: on the PC target it is a
    // TYPEDEF of Im2d (CgsImRenderBuffer.h:15 -- the buffer/renderer split folds onto the
    // one Im2d type), so the canonical header is included below instead. Surfaced when the
    // world-module mount first co-included this header after CgsImRenderBuffer.h in one TU.
    class Im3dRenderBuffer;
    // Im3dRenderBufferUntex is NOT forward-declared here, for exactly the reason given
    // above for Im2dRenderBuffer: on the PC target it is a TYPEDEF (CgsIm3d.h -- typedef
    // Im3dUntex Im3dRenderBufferUntex), so declaring it as a class is a redefinition with
    // a different basic type. The canonical header is included below instead. Surfaced
    // when ParticleModule.h began including the Lion blend renderer, which reaches
    // CgsIm3d.h through Im3dBlend's Im3dBase<V> base and put both in one TU.
}
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsImRenderBuffer.h"  // CgsGraphics::Im2dRenderBuffer (typedef of Im2d)
#include "GameShared/GameClasses/Graphics/ImmediateMode/CgsIm3d.h"  // CgsGraphics::Im3dRenderBufferUntex (typedef of Im3dUntex)
// ⭐ struct, not class, 2026-08-17 (found while landing BrnRendererModule::Update). Both are
// declared `struct` at their homes; forward-declaring them as `class` here made this header's
// setter signatures mangle with PEAV while any TU that included the real headers emitted PEAU,
// so the two never linked -- the accessors TU compiled fine and simply never got called. Same
// failure mode as the AllocatorList forward declaration in the director headers.
struct BrnEffectsFrame;
struct BrnShaderConstantsFrame;
// RECONCILED 2026-07-24 (ODR fix): BrnBlobbyShadowBuffer and BrnSubmissionInterface
// are NESTED classes of the real BrnBlobbyShadowManager / BrnCoronaManager CLASSES.
// A nested type cannot be forward-declared without (re)declaring its enclosing class,
// so the previous `namespace BrnBlobbyShadowManager {...}` + partial
// `class BrnCoronaManager { ... };` spellings collided with the real definitions
// (C2869 / C2011) in every TU that saw both -- which blocked
// WorldModule::GenerateFrustumQueries. Per AGENTS.md ("Reconstruct includes; don't
// fake them"), include the real homes instead of re-declaring the enclosing types.
#include "GameSource/Graphics/BrnBlobbyShadowManager.h"   // ::BrnBlobbyShadowBuffer
#include "GameSource/Graphics/BrnCoronaManager.h"         // ::BrnSubmissionInterface
namespace CgsMemory              { class LinearMalloc; }

namespace RendererIO
{
    // DWARF BrnRendererModuleIO.h:68 -- the per-frame render-enable switches.
    struct RenderSwitches
    {
        bool mbRenderShadows;
        bool mbRenderEnvmap;
        bool mbRenderWorld;
        bool mbRenderProps;
        bool mbRenderRaceCars;
        bool mbRenderTraffic;

        // DecFIGS BrnRendererModuleIO.h:87..:94; ARTIST expands it at 0x8240BB88.
        void Construct()
        {
            mbRenderShadows = true;
            mbRenderEnvmap = true;

            mbRenderWorld = true;
            mbRenderProps = true;
            mbRenderRaceCars = true;
            mbRenderTraffic = true;
        }
    };

    // DWARF BrnRendererModuleIO.h:108 -- CPU/GPU timing counters published for the externally
    // visible performance HUD.
    struct ExternallyVisiblePerformanceMonitors
    {
        s32 miCPU_DT_RenderShadowmapNear;
        s32 miCPU_DT_RenderShadowmapFar;
        s32 miCPU_DT_RenderEnvmap;
        s32 miCPU_DT_RenderPreZ;
        s32 miCPU_DT_RenderWorldOpaque;
        s32 miCPU_DT_RenderWorldTransparent;
        s32 miGPU_RenderShadowmaps;
        s32 miGPU_RenderEnvmap;
        s32 miGPU_RenderPreZ;
        s32 miGPU_RenderWorldOpaque;
        s32 miGPU_RenderWorldTransparent;
    };

    // DWARF BrnRendererModuleIO.h:132 -- the renderer's per-frame INPUT buffer: the director camera.
    class InputBuffer : public CgsModule::IOBuffer
    {
    public:
        void Destruct();   // DecFIGS BrnRendererModuleIO.cpp:55, out of line (ARTIST DestroyIOBuffer 0x823AE0D0 calls it)
        void Construct();   // @ 0x82400190

        void SetBrnCamera(const BrnDirector::Camera::Camera& lrCamera);   // @ 0x823C8610 (write-lock)
        // ⭐ ADDED 2026-08-17 with BrnRendererModule::Update (boot audit F-P2-4). The console
        // has this getter -- Update @0x82405EA4/EC8/FA8 calls it three times -- and it was the
        // one piece of the input buffer's surface missing here; only the setter had a
        // declaration, so nothing could read the camera back out.
        const BrnDirector::Camera::Camera& GetBrnCamera() const;          // read-lock; DWARF const reference

    private:
        BrnDirector::Camera::Camera mBrnCamera;   // DWARF :150 (camera lands at this+0x10)
    };

    // DWARF BrnRendererModuleIO.h:162 -- the renderer's per-frame OUTPUT buffer. Construct nulls every
    // owned pointer + both effects-frame arrays; the camera/switches/perfmon aggregates are left at
    // their default-constructed state (the X360 Construct does not touch them).
    class OutputBuffer : public CgsModule::IOBuffer
    {
    public:
        void Destruct();   // DecFIGS BrnRendererModuleIO.cpp:132, out of line (ARTIST DestroyIOBuffer 0x823AE1A8 calls it)
        void Construct();   // @ 0x824001A8

        // Per-frame data-interface accessors, reconstructed from BURNOUT_X360_ARTIST.XEX.
        // Bodies in BrnRendererModuleIO_OutputBuffer_Accessors.cpp. Getters read-lock (status bit 4),
        // setters write-lock (status bit 3); the embedded-aggregate handle getters return a mutable
        // address (non-const); GetExternallyVisiblePerformanceMonitors is a bare thunk (no lock guard).
        CgsGraphics::DispatchFrame*                     GetDispatchFrame() const;                  // @ 0x823B35A8
        CgsGraphics::Im2dRenderBuffer*                  GetIm2dRenderBuffer() const;               // @ 0x823B36F8
        CgsGraphics::Im3dRenderBuffer*                  GetIm3dRenderBuffer() const;               // @ 0x823B37A0
        CgsGraphics::Im3dRenderBufferUntex*             GetIm3dRenderBufferUntex() const;          // @ 0x823B3848
        CgsGraphics::Im3dRenderBuffer*                  GetIm3dDebugRenderBuffer() const;          // @ 0x823B3A40
        CgsGraphics::Im2dRenderBuffer*                  GetIm2dDebugRenderBuffer() const;          // @ 0x823B3AE8
        CgsGraphics::Im3dRenderBuffer*                  GetIm3dRenderBufferRacePosition() const;   // @ 0x823B38F0
        CgsGraphics::Im3dRenderBuffer*                  GetIm3dRenderBufferMenusAndHud() const;    // @ 0x823B3998
        BrnEffectsFrame*                                GetBaseEffectsFrame() const;               // @ 0x823B3B90
        BrnEffectsFrame*                                GetWorldEffectsFrame(u8 luSlot) const;    // @ 0x823B3C38
        BrnEffectsFrame*                                GetFXEventsEffectsFrame(u8 luSlot) const; // @ 0x823B3D10
        BrnShaderConstantsFrame*                        GetShaderConstantsFrame() const;           // @ 0x823B3DE8
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer*  GetBlobbyShadowBuffer() const;             // @ 0x823B3E90
        BrnCoronaManager::BrnSubmissionInterface*       GetCoronaSubmissionInterface() const;      // @ 0x823B3F38
        CgsMemory::LinearMalloc*                        GetReusableLoadingScreenAllocator() const; // @ 0x823B4088
        const BrnDirector::Camera::Camera&              GetBrnCamera() const;                      // @ 0x823B3650 (read-lock)
        RenderSwitches*                                 GetRenderSwitches();                       // @ 0x823B3FE0 (read-lock)
        ExternallyVisiblePerformanceMonitors*           GetExternallyVisiblePerformanceMonitors(); // @ 0x823F6B38 (no lock guard)

        void SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame);                        // @ 0x823FAE60
        void SetIm2dRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpBuffer);                         // @ 0x823FAF08
        void SetIm3dRenderBuffer(CgsGraphics::Im3dRenderBuffer* lpBuffer);                         // @ 0x823FAFB0
        void SetIm3dRenderBufferUntex(CgsGraphics::Im3dRenderBufferUntex* lpBuffer);               // @ 0x823FB058
        void SetIm3dDebugRenderBuffer(CgsGraphics::Im3dRenderBuffer* lpBuffer);                    // @ 0x823FB250
        void SetIm2dDebugRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpBuffer);                    // @ 0x823FB2F8
        void SetIm3dRenderBufferRacePosition(CgsGraphics::Im3dRenderBuffer* lpBuffer);             // @ 0x823FB100
        void SetIm3dRenderBufferMenusAndHud(CgsGraphics::Im3dRenderBuffer* lpBuffer);              // @ 0x823FB1A8
        void SetBaseEffectsFrame(BrnEffectsFrame* lpFrame);                                        // @ 0x823FB3A0
        void SetWorldEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame);                           // @ 0x823FB448
        void SetFXEventsEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame);                        // @ 0x823FB528
        void SetShaderConstantsFrame(BrnShaderConstantsFrame* lpFrame);                            // @ 0x823FB608
        void SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBuffer);       // @ 0x823FB6B0
        void SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface* lpInterface);  // @ 0x823FB758
        void SetBrnCamera(const BrnDirector::Camera::Camera& lrCamera);                            // @ 0x82405980
        void SetRenderSwitches(const RenderSwitches& lrSwitches);                                  // @ 0x823FB800
        void SetReusableLoadingScreenAllocator(CgsMemory::LinearMalloc* lpAllocator);              // @ 0x823FB8C8

    private:
        CgsGraphics::DispatchFrame*           mpDispatchFrame;                 // DWARF :330
        CgsGraphics::Im2dRenderBuffer*        mpIm2dRenderBuffer;              // DWARF :332
        CgsGraphics::Im3dRenderBuffer*        mpIm3dRenderBuffer;              // DWARF :336
        CgsGraphics::Im3dRenderBufferUntex*   mpIm3dRenderBufferUntex;         // DWARF :337
        CgsGraphics::Im3dRenderBuffer*        mpIm3dDebugRenderBuffer;         // DWARF :339
        CgsGraphics::Im2dRenderBuffer*        mpIm2dDebugRenderBuffer;         // DWARF :340
        CgsGraphics::Im3dRenderBuffer*        mpIm3dRenderBufferRacePosition;  // DWARF :342
        CgsGraphics::Im3dRenderBuffer*        mpIm3dRenderBufferMenusAndHud;   // DWARF :343
        BrnEffectsFrame*                      mpBaseEffectsFrame;              // DWARF :345
        BrnEffectsFrame*                      mapWorldEffectsFrames[4];        // DWARF :346
        BrnEffectsFrame*                      mapFXEventsEffectsFrames[2];     // DWARF :347
        BrnShaderConstantsFrame*              mpShaderConstantsFrame;          // DWARF :349
        BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* mpBlobbyShadowBuffer;   // DWARF :351
        BrnCoronaManager::BrnSubmissionInterface*      mpCoronaSubmissionInteface; // DWARF :352
        BrnDirector::Camera::Camera           mBrnCamera;                      // DWARF :354
        RenderSwitches                        mRenderSwitches;                 // DWARF :355
        ExternallyVisiblePerformanceMonitors  mExternallyVisiblePerfmons;      // DWARF :356
        CgsMemory::LinearMalloc*              mpReusableLoadingScreenAllocator;// DWARF :358
        void*                                 mpSnapshotBuffer;                // DWARF :362
    };
}

#ifndef CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE
#define CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\graphics\\BrnRendererModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace RendererIO {
// X360 0x823B35A8: read-lock handle to the dispatch frame.
inline CgsGraphics::DispatchFrame* OutputBuffer::GetDispatchFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 397);
    return mpDispatchFrame;
}

// X360 0x823B36F8: read-lock handle to the immediate-mode 2D render buffer.
inline CgsGraphics::Im2dRenderBuffer* OutputBuffer::GetIm2dRenderBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 478);
    return mpIm2dRenderBuffer;
}

// X360 0x823B37A0: read-lock handle to the immediate-mode 3D render buffer.
inline CgsGraphics::Im3dRenderBuffer* OutputBuffer::GetIm3dRenderBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 494);
    return mpIm3dRenderBuffer;
}

// X360 0x823B3848: read-lock handle to the untextured immediate-mode 3D render buffer.
inline CgsGraphics::Im3dRenderBufferUntex* OutputBuffer::GetIm3dRenderBufferUntex() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 501);
    return mpIm3dRenderBufferUntex;
}

// X360 0x823B3A40: read-lock handle to the debug immediate-mode 3D render buffer.
inline CgsGraphics::Im3dRenderBuffer* OutputBuffer::GetIm3dDebugRenderBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 522);
    return mpIm3dDebugRenderBuffer;
}

// X360 0x823B3AE8: read-lock handle to the debug immediate-mode 2D render buffer.
inline CgsGraphics::Im2dRenderBuffer* OutputBuffer::GetIm2dDebugRenderBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 529);
    return mpIm2dDebugRenderBuffer;
}

// X360 0x823B38F0: read-lock handle to the race-position immediate-mode 3D render buffer.
inline CgsGraphics::Im3dRenderBuffer* OutputBuffer::GetIm3dRenderBufferRacePosition() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 508);
    return mpIm3dRenderBufferRacePosition;
}

// X360 0x823B3998: read-lock handle to the menus-and-HUD immediate-mode 3D render buffer.
inline CgsGraphics::Im3dRenderBuffer* OutputBuffer::GetIm3dRenderBufferMenusAndHud() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 515);
    return mpIm3dRenderBufferMenusAndHud;
}

// X360 0x823B3B90: read-lock handle to the base effects frame.
inline BrnEffectsFrame* OutputBuffer::GetBaseEffectsFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 546);
    return mpBaseEffectsFrame;
}

// X360 0x823B3C38: read-lock handle to a world effects frame. X360 range-asserts the slot (<4)
// ahead of the lock check, then returns mapWorldEffectsFrames[luSlot] (word 10+slot).
inline BrnEffectsFrame* OutputBuffer::GetWorldEffectsFrame(u8 luSlot) const
{
    CGS_ASSERT_AT(luSlot < 4, "Invalid slot for Fx Layer", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 563);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 564);
    return mapWorldEffectsFrames[luSlot];
}

// X360 0x823B3D10: read-lock handle to an FX-events effects frame. X360 range-asserts the slot (<2)
// ahead of the lock check, then returns mapFXEventsEffectsFrames[luSlot] (word 14+slot).
inline BrnEffectsFrame* OutputBuffer::GetFXEventsEffectsFrame(u8 luSlot) const
{
    CGS_ASSERT_AT(luSlot < 2, "Invalid slot for Fx Layer", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 580);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 581);
    return mapFXEventsEffectsFrames[luSlot];
}

// X360 0x823B3DE8: read-lock handle to the shader-constants frame.
inline BrnShaderConstantsFrame* OutputBuffer::GetShaderConstantsFrame() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 596);
    return mpShaderConstantsFrame;
}

// X360 0x823B3E90: read-lock handle to the blobby-shadow buffer.
inline BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* OutputBuffer::GetBlobbyShadowBuffer() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 612);
    return mpBlobbyShadowBuffer;
}

// X360 0x823B3F38: read-lock handle to the corona submission interface.
inline BrnCoronaManager::BrnSubmissionInterface* OutputBuffer::GetCoronaSubmissionInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 628);
    return mpCoronaSubmissionInteface;
}

// X360 0x823B3650: read-lock handle to the embedded director camera (mutable address, this+80).
inline const BrnDirector::Camera::Camera& OutputBuffer::GetBrnCamera() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 411);
    return mBrnCamera;
}

// X360 0x823B3FE0: read-lock handle to the embedded render switches (mutable address, this+432).
inline RenderSwitches* OutputBuffer::GetRenderSwitches()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 644);
    return &mRenderSwitches;
}

// X360 0x823B4088: read-lock handle to the reusable loading-screen allocator.
inline CgsMemory::LinearMalloc* OutputBuffer::GetReusableLoadingScreenAllocator() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 669);
    return mpReusableLoadingScreenAllocator;
}

// X360 0x823FAE60: write-lock store of the dispatch frame.
inline void OutputBuffer::SetDispatchFrame(CgsGraphics::DispatchFrame* lpDispatchFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 390);
    mpDispatchFrame = lpDispatchFrame;
}

// X360 0x823FAF08: write-lock store of the immediate-mode 2D render buffer.
inline void OutputBuffer::SetIm2dRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 419);
    mpIm2dRenderBuffer = lpBuffer;
}

// X360 0x823FAFB0: write-lock store of the immediate-mode 3D render buffer.
inline void OutputBuffer::SetIm3dRenderBuffer(CgsGraphics::Im3dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 435);
    mpIm3dRenderBuffer = lpBuffer;
}

// X360 0x823FB058: write-lock store of the untextured immediate-mode 3D render buffer.
inline void OutputBuffer::SetIm3dRenderBufferUntex(CgsGraphics::Im3dRenderBufferUntex* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 442);
    mpIm3dRenderBufferUntex = lpBuffer;
}

// X360 0x823FB250: write-lock store of the debug immediate-mode 3D render buffer.
inline void OutputBuffer::SetIm3dDebugRenderBuffer(CgsGraphics::Im3dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 463);
    mpIm3dDebugRenderBuffer = lpBuffer;
}

// X360 0x823FB2F8: write-lock store of the debug immediate-mode 2D render buffer.
inline void OutputBuffer::SetIm2dDebugRenderBuffer(CgsGraphics::Im2dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 470);
    mpIm2dDebugRenderBuffer = lpBuffer;
}

// X360 0x823FB100: write-lock store of the race-position immediate-mode 3D render buffer.
inline void OutputBuffer::SetIm3dRenderBufferRacePosition(CgsGraphics::Im3dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 449);
    mpIm3dRenderBufferRacePosition = lpBuffer;
}

// X360 0x823FB1A8: write-lock store of the menus-and-HUD immediate-mode 3D render buffer.
inline void OutputBuffer::SetIm3dRenderBufferMenusAndHud(CgsGraphics::Im3dRenderBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 456);
    mpIm3dRenderBufferMenusAndHud = lpBuffer;
}

// X360 0x823FB3A0: write-lock store of the base effects frame.
inline void OutputBuffer::SetBaseEffectsFrame(BrnEffectsFrame* lpFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 539);
    mpBaseEffectsFrame = lpFrame;
}

// X360 0x823FB448: write-lock store of a world effects frame. X360 range-asserts the slot (<4)
// ahead of the lock check, then writes mapWorldEffectsFrames[luSlot] (word 10+slot).
inline void OutputBuffer::SetWorldEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame)
{
    CGS_ASSERT_AT(luSlot < 4, "Invalid slot for Fx Layer", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 554);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 555);
    mapWorldEffectsFrames[luSlot] = lpFrame;
}

// X360 0x823FB528: write-lock store of an FX-events effects frame. X360 range-asserts the slot (<2)
// ahead of the lock check, then writes mapFXEventsEffectsFrames[luSlot] (word 14+slot).
inline void OutputBuffer::SetFXEventsEffectsFrame(u8 luSlot, BrnEffectsFrame* lpFrame)
{
    CGS_ASSERT_AT(luSlot < 2, "Invalid slot for Fx Layer", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 572);
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 573);
    mapFXEventsEffectsFrames[luSlot] = lpFrame;
}

// X360 0x823FB608: write-lock store of the shader-constants frame.
inline void OutputBuffer::SetShaderConstantsFrame(BrnShaderConstantsFrame* lpFrame)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 589);
    mpShaderConstantsFrame = lpFrame;
}

// X360 0x823FB6B0: write-lock store of the blobby-shadow buffer.
inline void OutputBuffer::SetBlobbyShadowBuffer(BrnBlobbyShadowManager::BrnBlobbyShadowBuffer* lpBuffer)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 605);
    mpBlobbyShadowBuffer = lpBuffer;
}

// X360 0x823FB758: write-lock store of the corona submission interface.
inline void OutputBuffer::SetCoronaSubmissionInterface(BrnCoronaManager::BrnSubmissionInterface* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 621);
    mpCoronaSubmissionInteface = lpInterface;
}

// X360 0x82405980: write-lock copy into the embedded director camera (this+80, Camera::operator=).
inline void OutputBuffer::SetBrnCamera(const BrnDirector::Camera::Camera& lrCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 404);
    mBrnCamera = lrCamera;
}

// X360 0x823FB800: write-lock copy into the embedded render switches. The X360 6-byte byte-copy
// loop to this+432 == assigning the whole RenderSwitches aggregate.
inline void OutputBuffer::SetRenderSwitches(const RenderSwitches& lrSwitches)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 637);
    mRenderSwitches = lrSwitches;
}

// X360 0x823FB8C8: write-lock store of the reusable loading-screen allocator.
inline void OutputBuffer::SetReusableLoadingScreenAllocator(CgsMemory::LinearMalloc* lpAllocator)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 676);
    mpReusableLoadingScreenAllocator = lpAllocator;
}

// X360 0x823C8610: write-lock copy into the embedded director camera (this+16, Camera::operator=).
inline void InputBuffer::SetBrnCamera(const BrnDirector::Camera::Camera& lrCamera)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 375);
    mBrnCamera = lrCamera;
}

// The read side, added 2026-08-17 with BrnRendererModule::Update (boot audit F-P2-4). Mirrors
// the OutputBuffer's GetBrnCamera @0x823B3650: read-lock assert, then the embedded camera.
inline const BrnDirector::Camera::Camera& InputBuffer::GetBrnCamera() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNRENDERERMODULEIO_H_FILE, 382);
    return mBrnCamera;
}
}
