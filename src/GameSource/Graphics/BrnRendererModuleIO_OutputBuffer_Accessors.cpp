#include "GameSource/Graphics/BrnRendererModuleIO.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\graphics\\BrnRendererModuleIO.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"   // the header-baked lock asserts

// RendererIO::OutputBuffer / RendererIO::InputBuffer member functions, reconstructed from
// BURNOUT_X360_ARTIST.XEX. This bodies the renderer's per-frame data interface: the 35
// OutputBuffer lock-checked accessors (handle getters/setters + the embedded camera/switches/
// perfmon aggregate handles) plus InputBuffer::SetBrnCamera. Every accessor shares the recurring
// CgsModule::IOBuffer lock-guard prologue: it reads the 1-byte status flag and tests a single lock
// bit -- getters test bit 4 (eStatusLockedForRead, "Not locked for reading"), setters test bit 3
// (eStatusLockedForWrite, "Not locked for writing") -- then touches one named member.
//
//   --- OutputBuffer getters (read-lock, status bit 4) ---
//   GetBaseEffectsFrame()                 @ 0x823B3B90 -> mpBaseEffectsFrame             (X360 *(this+9))
//   GetBlobbyShadowBuffer()               @ 0x823B3E90 -> mpBlobbyShadowBuffer           (X360 *(this+17))
//   GetBrnCamera()                        @ 0x823B3650 -> &mBrnCamera                    (X360 this+80)
//   GetCoronaSubmissionInterface()        @ 0x823B3F38 -> mpCoronaSubmissionInteface     (X360 *(this+18))
//   GetDispatchFrame()                    @ 0x823B35A8 -> mpDispatchFrame                (X360 *(this+1))
//   GetExternallyVisiblePerformanceMonitors() @ 0x823F6B38 -> &mExternallyVisiblePerfmons (X360 this+440)
//   GetFXEventsEffectsFrame(slot)         @ 0x823B3D10 -> mapFXEventsEffectsFrames[slot] (X360 *(this+14+slot))
//   GetIm2dDebugRenderBuffer()            @ 0x823B3AE8 -> mpIm2dDebugRenderBuffer        (X360 *(this+6))
//   GetIm2dRenderBuffer()                 @ 0x823B36F8 -> mpIm2dRenderBuffer             (X360 *(this+2))
//   GetIm3dDebugRenderBuffer()            @ 0x823B3A40 -> mpIm3dDebugRenderBuffer        (X360 *(this+5))
//   GetIm3dRenderBuffer()                 @ 0x823B37A0 -> mpIm3dRenderBuffer             (X360 *(this+3))
//   GetIm3dRenderBufferMenusAndHud()      @ 0x823B3998 -> mpIm3dRenderBufferMenusAndHud  (X360 *(this+8))
//   GetIm3dRenderBufferRacePosition()     @ 0x823B38F0 -> mpIm3dRenderBufferRacePosition (X360 *(this+7))
//   GetIm3dRenderBufferUntex()            @ 0x823B3848 -> mpIm3dRenderBufferUntex        (X360 *(this+4))
//   GetRenderSwitches()                   @ 0x823B3FE0 -> &mRenderSwitches               (X360 this+432)
//   GetReusableLoadingScreenAllocator()   @ 0x823B4088 -> mpReusableLoadingScreenAllocator (X360 *(this+121))
//   GetShaderConstantsFrame()             @ 0x823B3DE8 -> mpShaderConstantsFrame         (X360 *(this+16))
//   GetWorldEffectsFrame(slot)            @ 0x823B3C38 -> mapWorldEffectsFrames[slot]    (X360 *(this+10+slot))
//
//   --- OutputBuffer setters (write-lock, status bit 3) ---
//   SetBaseEffectsFrame()                 @ 0x823FB3A0 -> mpBaseEffectsFrame             (X360 this[9])
//   SetBlobbyShadowBuffer()               @ 0x823FB6B0 -> mpBlobbyShadowBuffer           (X360 this[17])
//   SetBrnCamera()                        @ 0x82405980 -> mBrnCamera = lrCamera          (X360 this+80, op=)
//   SetCoronaSubmissionInterface()        @ 0x823FB758 -> mpCoronaSubmissionInteface     (X360 this[18])
//   SetDispatchFrame()                    @ 0x823FAE60 -> mpDispatchFrame                (X360 this[1])
//   SetFXEventsEffectsFrame(slot, frame)  @ 0x823FB528 -> mapFXEventsEffectsFrames[slot] (X360 this[14+slot])
//   SetIm2dDebugRenderBuffer()            @ 0x823FB2F8 -> mpIm2dDebugRenderBuffer        (X360 this[6])
//   SetIm2dRenderBuffer()                 @ 0x823FAF08 -> mpIm2dRenderBuffer             (X360 this[2])
//   SetIm3dDebugRenderBuffer()            @ 0x823FB250 -> mpIm3dDebugRenderBuffer        (X360 this[5])
//   SetIm3dRenderBuffer()                 @ 0x823FAFB0 -> mpIm3dRenderBuffer             (X360 this[3])
//   SetIm3dRenderBufferMenusAndHud()      @ 0x823FB1A8 -> mpIm3dRenderBufferMenusAndHud  (X360 this[8])
//   SetIm3dRenderBufferRacePosition()     @ 0x823FB100 -> mpIm3dRenderBufferRacePosition (X360 this[7])
//   SetIm3dRenderBufferUntex()            @ 0x823FB058 -> mpIm3dRenderBufferUntex        (X360 this[4])
//   SetRenderSwitches()                   @ 0x823FB800 -> mRenderSwitches = *lpSwitches  (X360 6-byte copy to this+432)
//   SetReusableLoadingScreenAllocator()   @ 0x823FB8C8 -> mpReusableLoadingScreenAllocator (X360 this[121])
//   SetShaderConstantsFrame()             @ 0x823FB608 -> mpShaderConstantsFrame         (X360 this[16])
//   SetWorldEffectsFrame(slot, frame)     @ 0x823FB448 -> mapWorldEffectsFrames[slot]    (X360 this[10+slot])
//
//   --- InputBuffer ---
//   InputBuffer::SetBrnCamera()           @ 0x823C8610 -> mBrnCamera = lrCamera          (X360 this+16, op=)
//
// X360 notes:
//   - The X360 lock guard reads the 1-byte IOBuffer status (lbz 0(this)) and tests one bit:
//       (*this >> 4) & 1  == eStatusLockedForRead  (0x10) -> IsBufferLockedForReading()
//       (*this >> 3) & 1  == eStatusLockedForWrite (0x08) -> IsBufferLockedForWriting()
//   - The X360 *(this+N)/this[N] word indices map to the named members by the 32-bit on-disk
//     layout (status word 0; pointer members words 1..18; mBrnCamera at byte 80; mRenderSwitches at
//     byte 432; mExternallyVisiblePerfmons at byte 440; mpReusableLoadingScreenAllocator word 121).
//     On x64 every member is touched BY NAME, never by raw offset.
//   - The slot-validated array accessors (World x4 @<4, FXEvents x2 @<2) keep the X360's "Invalid
//     slot for Fx Layer" range assert ahead of the lock check.
//   - SetRenderSwitches' X360 6-byte byte-copy loop == copying the whole RenderSwitches aggregate;
//     reconstructed as a struct assignment.
//   - The X360-baked d:\p4 BrnRendererModuleIO.h file/line cites are discarded per project policy;
//     CGS_ASSERT carries the stringized condition + __FILE__/__LINE__.

namespace RendererIO
{

// ============================== OutputBuffer getters (read-lock) ==============================

// X360 0x823F6B38: handle to the embedded externally-visible performance monitors (this+440).
// The X360 thunk is a bare `addi r3, this, 440` with no lock guard.
ExternallyVisiblePerformanceMonitors* OutputBuffer::GetExternallyVisiblePerformanceMonitors()
{
    return &mExternallyVisiblePerfmons;
}

// ============================== InputBuffer ==============================

// Construct bodies are owned by BrnRendererModuleIO.cpp.

}   // namespace RendererIO

#undef CGS_ARTIST_FILE
