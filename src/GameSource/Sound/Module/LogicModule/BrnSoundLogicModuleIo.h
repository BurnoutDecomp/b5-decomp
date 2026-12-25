#ifndef BRN_SOUND_MODULE_LOGIC_MODULE_BRN_SOUND_LOGIC_MODULE_IO_H
#define BRN_SOUND_MODULE_LOGIC_MODULE_BRN_SOUND_LOGIC_MODULE_IO_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include <cstddef>   // offsetof (buffer layout asserts)
#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"   // CgsModule::IOBuffer (base; lock state machine)
#include "GameSource/Sound/Module/BrnRootSoundModuleIo.h" // RootOutputBuffer::AttribSysRequestInterface / ::SoundResourceRequestInterface (member types)
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h" // CgsModule::VariableEventQueue<N,16> (LogicOutputBuffer::Construct)
#include <cstring>                                       // memset (trailing-state clear)

// =============================================================================
// BrnSound::Module::Io::LogicOutputBuffer
//   GameSource/Sound/Module/LogicModule/BrnSoundLogicModuleIo.h (assert-cited home) +
//   GameSource/Sound/Module/LogicModule/BrnSoundLogicModuleIo.cpp
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX (semantic parity, not byte match).
// LogicOutputBuffer is the per-frame payload the sound LOGIC module produces for the
// ROOT module to consume. Like every CgsModule::IOBuffer it carries a 1-byte status
// flag at offset 0; the lock-guarded Get* accessors assert the right lock (read-lock
// bit 4 for const readers, write-lock bit 3 for the mutable writer) then return
// &member-at-X360-offset. Same shape as the committed BrnRootSoundModuleIo.h buffers.
//
// This group bodies the TWO wave-7 TU functions (the GetAttribSysRequestInterface
// overloads); the DWARF-listed sibling methods (Construct, GetResourceRequestInterface
// const/non-const) are DECLARED for shape completeness but bodied in their own TU.
//   * GetAttribSysRequestInterface() const (X360 0x82695518) -- read-lock ("Not locked
//     for reading\n"), returns &mAttribSysRequestInterface at this+0x04 (DWARF :69).
//   * GetAttribSysRequestInterface()       (X360 0x82695668) -- write-lock ("Not locked
//     for writing\n"), returns the SAME &mAttribSysRequestInterface (DWARF :77).
//
// LOCK-BIT MAP (from the asm `extrwi` field extracts on the lbz'd status byte @0):
//   GetAttribSysRequestInterface const 0x82695518: extrwi ...,1,27 -> bit 4 read-lock
//   GetAttribSysRequestInterface       0x82695668: extrwi ...,1,28 -> bit 3 write-lock
// These match CgsModule::IOBuffer::eStatusLockedForRead/Write, so the bodies reuse
// IsBufferLockedForReading()/IsBufferLockedForWriting() by NAME.
//
// RECONCILIATION (wave 7): the DWARF (dwarfdump BrnSoundLogicModuleIo.h:50-82) gives
// LogicOutputBuffer a request-interface shape, NOT the results/replay shape the prior
// minimal slice guessed. The prior GetResults/GetReplay + maResultsStorage/maReplayStorage
// model was contradicted by the DWARF and is REPLACED here:
//   struct LogicOutputBuffer : public OutputBuffer {
//     RootOutputBuffer::AttribSysRequestInterface     mAttribSysRequestInterface; // @ +0x04 FIRST (:81)
//     RootOutputBuffer::SoundResourceRequestInterface mResourceRequestInterface;  //         (:82)
//     void Construct();                                        // :60
//     const/non-const GetResourceRequestInterface();           // :65 / :73
//     const/non-const GetAttribSysRequestInterface();          // :69 / :77
//   }
// The DWARF base is "OutputBuffer" (a thin CgsModule::IOBuffer subclass, the OutputBuffer
// side of the InputBuffer/OutputBuffer pair). That intermediary is un-homed in-tree, so
// this keeps the direct CgsModule::IOBuffer base -- byte-identical (status byte @0, first
// member @ +0x04, which funcs 04/05's `addi r3,this,4` attest). FLAG(low): the
// OutputBuffer intermediary is elided; if it ever carries members it must be interposed.
//
// The two members are typed as DWARF has them (RootOutputBuffer::AttribSysRequestInterface =
// the engine's AttribSysRequestInterface<2048>, 0x810; SoundResourceRequestInterface =
// RequestInterface<4096>, 0x1010). mAttribSysRequestInterface's +0x04 start is attested by the two
// accessors (0x82695518 / 0x82695668); mResourceRequestInterface's +0x814 by ResourceBridging
// (0x82702EA4 `addi r3,r11,0x814`) and the AttribSys span. offsetof(mAttribSysRequestInterface) == 0x04
// (only the 1-byte IOBuffer base precedes it).
// =============================================================================

namespace BrnSound
{
namespace Module
{
namespace Io
{
    // BrnSound::Module::Io::LogicOutputBuffer -- the per-frame logic OUTPUT payload the
    // sound logic module fills for the root module. DWARF shape (request interfaces).
    // DWARF BrnSoundLogicModuleIo.h:50 lists the two request interfaces before any access label,
    // i.e. public members of the struct (:81 / :82), typed RootOutputBuffer::AttribSysRequestInterface (the
    // engine's AttribSysRequestInterface<2048>, 0x810) and ::SoundResourceRequestInterface
    // (RequestInterface<4096>, 0x1010). SoundLogicModule::ResourceBridging reads both directly
    // (ARTIST 0x82702EA4 / 0x82702EB8: `addi r3,r11,0x814` / `addi r3,r11,4` on mpBrnLogicOutputBuffer), with
    // no lock assert and no accessor call.
    struct LogicOutputBuffer : public CgsModule::IOBuffer
    {
        RootOutputBuffer::AttribSysRequestInterface     mAttribSysRequestInterface;  // @ +0x04 FIRST (DWARF :81)
        RootOutputBuffer::SoundResourceRequestInterface mResourceRequestInterface;   // @ +0x814      (DWARF :82)

        void Construct()
        {
            CgsModule::IOBuffer::Construct();

            mResourceRequestInterface.Construct();
            mAttribSysRequestInterface.Construct();

            for (u32 luIndex = 0; luIndex < sizeof(mReplayRequestInterface.mapSerialisers) /
                sizeof(mReplayRequestInterface.mapSerialisers[0]); ++luIndex)
                mReplayRequestInterface.mapSerialisers[luIndex] = 0;
        }

        // BrnSoundLogicModuleIo.h:65 / :73 (DWARF; own TU, declared-only here) --
        // &mResourceRequestInterface. Not bodied by this wave.
        const RootOutputBuffer::SoundResourceRequestInterface* GetResourceRequestInterface() const;
        RootOutputBuffer::SoundResourceRequestInterface*       GetResourceRequestInterface();

        // X360 0x82695518 (read-lock, DWARF :69) / 0x82695668 (write-lock, DWARF :77) --
        // &mAttribSysRequestInterface at this+0x04 (this wave).
        const RootOutputBuffer::AttribSysRequestInterface* GetAttribSysRequestInterface() const;
        RootOutputBuffer::AttribSysRequestInterface*       GetAttribSysRequestInterface();

        // The replay request interface at +0x1824 (phase C1: the trailing state is
        // ATTESTED as the 44-byte BrnReplays::ReplayIO::RequestInterface -- see the
        // member note below). The IDA-truncated "LogicOutputBuffer::GetReplay" the
        // BridgeLogicToRoot @0x826EBF18 caller reads; same lock discipline as the
        // sibling accessors.
        const RootOutputBuffer::ReplayRequestInterface* GetReplayRequestInterface() const;
        RootOutputBuffer::ReplayRequestInterface*       GetReplayRequestInterface();

    private:
        // ARTIST 826C9A70..88 clears the same eleven replay pointers that
        // BridgeLogicToRoot appends into RootOutputBuffer. Native pointers need
        // their full width and alignment when the IO stack reuses this buffer.
        RootOutputBuffer::ReplayRequestInterface mReplayRequestInterface; // X360 +0x1824

        static void _AssertLayout()
        {
            CGS_STATIC_ASSERT((offsetof(LogicOutputBuffer, mAttribSysRequestInterface) == 0x04),
                          "LogicOutputBuffer.mAttribSysRequestInterface @ +0x04");
            CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(LogicOutputBuffer, mResourceRequestInterface) == 0x814),
                          "LogicOutputBuffer.mResourceRequestInterface @ +0x814");
            CGS_STATIC_ASSERT((sizeof(void*) != 4 || offsetof(LogicOutputBuffer, mReplayRequestInterface) == 0x1824),
                          "LogicOutputBuffer.mReplayRequestInterface @ +0x1824 (X360 Construct @0x826C9A28)");
            CGS_STATIC_ASSERT((sizeof(void*) != 4 || sizeof(LogicOutputBuffer) == 6224),
                          "LogicOutputBuffer == 6224 (the X360 CreateIOBuffer Alloc literal @0x826DCD30)");
        }
    };

    // DWARF BrnSoundLogicModuleIo.h:28 (phase C1): the logic module's pre-update
    // OUTPUT scratch -- an empty-derived RootPreUpdateOutputBuffer (same 824-byte
    // {IOBuffer, PreUpdateOutput} carve; the console's PreUpdate chain runs the
    // ICF-folded Root accessors on it). RootSoundModule::PreUpdate @0x826EB928
    // creates one per call ("SoundLogicPreUpdateOutput"), the logic module copies
    // its PreUpdateOutput block in, and the root copies it back out into the
    // caller's RootPreUpdateOutputBuffer.
    struct LogicPreUpdateOutputBuffer : public RootPreUpdateOutputBuffer
    {
    };

} // namespace Io
} // namespace Module
} // namespace BrnSound

#ifndef CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE
#define CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE "..\\..\\..\\GameSource\\Sound/Module/LogicModule/BrnSoundLogicModuleIo.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace BrnSound { namespace Module { namespace Io {
// X360 0x82695518 (IDA-truncated "BrnSound::Module::Io::LogicOut"). Read-lock accessor for
// the AttribSys request interface at this+0x04 (DWARF BrnSoundLogicModuleIo.h:81
// mAttribSysRequestInterface, the FIRST member; getter decl :69).
//   lbz r11,0(this) ; extrwi r11,r11,1,27 -> read-lock bit 4 ; assert if clear
//   addi r3, this, 4 -> return &mAttribSysRequestInterface
inline const RootOutputBuffer::AttribSysRequestInterface* LogicOutputBuffer::GetAttribSysRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 120);
    return &mAttribSysRequestInterface;
}

// X360 0x82695668 (IDA-truncated "BrnSound::Module::Io::LogicOutputBuf"). Write-lock
// accessor for the SAME AttribSys request interface at this+0x04 (getter decl :77).
//   lbz r11,0(this) ; extrwi r11,r11,1,28 -> write-lock bit 3 ; assert if clear
//   addi r3, this, 4 -> return &mAttribSysRequestInterface
inline RootOutputBuffer::AttribSysRequestInterface* LogicOutputBuffer::GetAttribSysRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 135);
    return &mAttribSysRequestInterface;
}

// The resource-interface pair (DWARF :65/:73; the IDA-truncated
// "BrnSound::Module::Io::LogicOutputBuffer::" read the BridgeLogicToRoot
// @0x826EBF18 caller dispatches) -- &mResourceRequestInterface at +0x814, the
// sibling lock discipline. Bodied 2026-08-25, faithful-audio-engine phase C1.
inline const RootOutputBuffer::SoundResourceRequestInterface* LogicOutputBuffer::GetResourceRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 113);
    return &mResourceRequestInterface;
}

inline RootOutputBuffer::SoundResourceRequestInterface* LogicOutputBuffer::GetResourceRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(),
        "Not locked for writing\n",
        CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 128);
    return &mResourceRequestInterface;
}

// The replay-interface pair (the IDA-truncated "LogicOutputBuffer::GetReplay"
// BridgeLogicToRoot reads) -- &mReplayRequestInterface at +0x1824 (phase C1:
// the identified 11-slot BrnReplays::ReplayIO::RequestInterface).
inline const RootOutputBuffer::ReplayRequestInterface* LogicOutputBuffer::GetReplayRequestInterface() const
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 79);
    return &mReplayRequestInterface;
}

inline RootOutputBuffer::ReplayRequestInterface* LogicOutputBuffer::GetReplayRequestInterface()
{
    CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_BRNSOUNDLOGICMODULEIO_H_FILE, 80);
    return &mReplayRequestInterface;
}
}}}

#endif // BRN_SOUND_MODULE_LOGIC_MODULE_BRN_SOUND_LOGIC_MODULE_IO_H
