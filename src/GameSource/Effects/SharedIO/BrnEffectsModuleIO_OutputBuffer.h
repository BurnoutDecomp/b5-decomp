#pragma once

// ============================================================================
// b5-decomp/src/GameSource/Effects/SharedIO/BrnEffectsModuleIO_OutputBuffer.h
// ============================================================================
// Canonical (DWARF) home of BrnEffects::EffectsIO::OutputBuffer
// (EffectsModuleIO.h:275) -- the per-frame buffer the effects module publishes to
// request resources / vault attribs / replay data. A CgsModule::IOBuffer payload
// holding three request-interface sub-objects:
//
//   struct OutputBuffer : public IOBuffer {
//       PrepareOutputBuffer::EffectsModuleResourceQueue    mResourceRequestInterface; :303
//       AttribSysRequestInterface<2048>                    mVaultRequestInterface;    :304
//       (ReplayRequestInterface = BrnReplays::ReplayIO::RequestInterface) mReplayRequestInterface; :305
//   };
// (PrepareOutputBuffer::EffectsModuleResourceQueue is RequestInterface<4096> per
//  ParticleModuleIO.h:32 DWARF.)
//
// 2026-09-02 (tyre-mark wave): the three members are the REAL committed request
// interfaces now (they used to be opaque byte payloads). That is what lets the
// loading spine forward them the way it forwards the sound and world modules'
// (`AppendRequestInterface<4096>(*out->GetResourceRequestInterface())` and the
// AttribSys <2048> queue append in LoadEffectsModule @0x823E7820), and what lets
// EffectsModule::Prepare's `SetResourceRequestInterface(out, prepareOut->
// GetResourceRequestInterface())` be a typed copy.
//
// X360 offsets (console widths), the pins of the old opaque model:
//   mResourceRequestInterface @ this+0x4    size 0x1010 (4112)  -- SetResourceRequestInterface memcpy stride
//   mVaultRequestInterface    @ this+0x1014 size 0x810  (2064)  -- gap [0x1014, 0x1824)
//   mReplayRequestInterface   @ this+0x1824 (6180)
// Both request queues are VariableEventQueue<N,16> (1 + N + 12 bytes on the console),
// so the widths above ARE sizeof(RequestInterface<4096>) / sizeof(AttribSysRequest-
// Interface<2048>) on the console; on the host the by-name members carry their host
// sizes and nothing addresses this buffer by offset.
//
// Out-of-line accessors emitted by the X360 ARTIST build (all in
// BrnEffectsModuleIO_OutputBuffer.cpp):
//   GetResourceRequestInterface() const  @0x823BABF0 R  -> this+0x4     :291
//   GetResourceRequestInterface()        @0x8227E130 W  -> this+0x4     :292
//   SetResourceRequestInterface()        @0x8227E078 W  memcpy this+0x4 :290
//   GetVaultRequestInterface() const     @0x823BAC98 R  -> this+0x1014  :296
//   GetVaultRequestInterface()           @0x8227E1D8 W  -> this+0x1014  :295
//   GetReplayRequestInterface() const    @0x823BAD40 R  -> this+0x1824  :298
//   GetReplayRequestInterface()          @0x8227E280 W  -> this+0x1824  :300
//
// Lock-bit guard per the recurring IOBuffer prologue (reproduced verbatim -- the
// non-const writer-side getters test the WRITE bit, the const getters the READ bit):
//   read-lock  (status>>4 & 1) => IsBufferLockedForReading()  ("Not locked for reading\n")
//   write-lock (status>>3 & 1) => IsBufferLockedForWriting()  ("Not locked for writing\n")
// (These Effects lock strings carry the trailing \n per the X360 rodata.)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstring>
#include "types.hpp"                                                    // u8
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"                  // CgsModule::IOBuffer
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueue.h"       // BrnResource::GameDataIO::RequestInterface<N>
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysModuleIO.h" // CgsAttribSys::AttribSysIO::AttribSysRequestInterface<N>
#include "GameSource/Replays/BrnReplayRequestInterface.h"               // BrnReplays::ReplayIO::RequestInterface

namespace BrnEffects
{
namespace EffectsIO
{
    class OutputBuffer : public CgsModule::IOBuffer
    {
    public:
    public:
        // The DWARF typedefs (EffectsModuleIO.h:303-305 / ParticleModuleIO.h:32).
        typedef BrnResource::GameDataIO::RequestInterface<4096>                 EffectsModuleResourceQueue;
        typedef CgsAttribSys::AttribSysIO::AttribSysRequestInterface<2048>       VaultRequestInterface;   // AttribSysUserVaultRequestInterface
        typedef BrnReplays::ReplayIO::RequestInterface                          ReplayRequestInterface;

        // (:308) The buffer-stack Construct. The X360 CreateIOBuffer<EffectsIO::OutputBuffer>
        // instantiation is an export hole; the body is the type's own: IOBuffer::Construct
        // (status = 1) then each request interface's Construct -- the same shape as the sound
        // RootOutputBuffer's (BrnRootSoundModuleIo.h) and the world UpdateOutputBuffer's.
        void Construct();
        // (:311) -- ICF-folded into IOBuffer::Destruct on the console (no member teardown).
        void Destruct();   // DecFIGS EffectsModuleIO.cpp:153, out of line (ARTIST DestroyIOBuffer 0x823AE848 calls it)

        // X360 0x823BABF0 (R, :291) -- read-lock handle at this+0x4.
        const EffectsModuleResourceQueue* GetResourceRequestInterface() const;
        // X360 0x8227E130 (W, :292) -- write-lock handle at this+0x4.
        EffectsModuleResourceQueue* GetResourceRequestInterface();
        // X360 0x8227E078 (W, :290) -- write-lock copy of the whole request interface into this+0x4.
        void SetResourceRequestInterface(const EffectsModuleResourceQueue* lpInterface);

        // X360 0x823BAC98 (R, :296) -- read-lock handle at this+0x1014.
        const VaultRequestInterface* GetVaultRequestInterface() const;
        // X360 0x8227E1D8 (W, :295) -- write-lock handle at this+0x1014.
        VaultRequestInterface* GetVaultRequestInterface();

        // X360 0x823BAD40 (R, :298) -- read-lock handle at this+0x1824.
        const ReplayRequestInterface* GetReplayRequestInterface() const;
        // X360 0x8227E280 (W, :300) -- write-lock handle at this+0x1824.
        ReplayRequestInterface* GetReplayRequestInterface();

    private:
        EffectsModuleResourceQueue mResourceRequestInterface;  // @ this+0x4    :303
        VaultRequestInterface      mVaultRequestInterface;     // @ this+0x1014 :304
        ReplayRequestInterface     mReplayRequestInterface;    // @ this+0x1824 :305
    };
}
}

#ifndef CGS_ARTIST_EFFECTSMODULEIO_H_FILE
#define CGS_ARTIST_EFFECTSMODULEIO_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\effects\\EffectsModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnEffects { namespace EffectsIO {
// X360 0x823BABF0 (:291): read-lock handle to the resource-request interface.
inline const OutputBuffer::EffectsModuleResourceQueue* OutputBuffer::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 291);
    return &mResourceRequestInterface;
}

// X360 0x823BAC98 (:296): read-lock handle to the vault-request interface.
inline const OutputBuffer::VaultRequestInterface* OutputBuffer::GetVaultRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 295);
    return &mVaultRequestInterface;
}

// X360 0x823BAD40 (:298): read-lock handle to the replay-request interface.
inline const OutputBuffer::ReplayRequestInterface* OutputBuffer::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 298);
    return &mReplayRequestInterface;
}

// X360 0x8227E130 (:292).
inline OutputBuffer::EffectsModuleResourceQueue* OutputBuffer::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 292);
    return &mResourceRequestInterface;
}

// X360 0x8227E1D8 (:295).
inline OutputBuffer::VaultRequestInterface* OutputBuffer::GetVaultRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 296);
    return &mVaultRequestInterface;
}

// X360 0x8227E280 (:300).
inline OutputBuffer::ReplayRequestInterface* OutputBuffer::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 300);
    return &mReplayRequestInterface;
}

// X360 0x8227E078 (:290): write-lock store of the resource-request interface -- the console
// memcpy's the whole 0x1010-byte RequestInterface<4096>; on the host the same object is
// copied whole (its queue buffer is inline, nothing to alias). EffectsModule::Prepare hands
// the particle module's PrepareOutputBuffer queue through here while the FX bundle loads.
inline void OutputBuffer::SetResourceRequestInterface(const EffectsModuleResourceQueue* lpInterface)
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_EFFECTSMODULEIO_H_FILE, 290);
    mResourceRequestInterface = *lpInterface;
}
}}
