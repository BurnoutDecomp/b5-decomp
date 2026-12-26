// ============================================================================
// b5-decomp/src/GameShared/GameClasses/System/Resource/CgsLiveUpdateModuleIO.h
//
// Canonical (DWARF) home for CgsResource::LiveUpdateIO::OutputBuffer (CgsLiveUpdateModuleIO.h).
// The live-update IO output payload buffer the resource live-update module fills each frame.
// It derives from CgsModule::IOBuffer and carries ONE embedded request queue
// (VariableEventQueue<512,16>, 528 bytes) followed by a 1-byte in-flight status.
//
// X360-emitted accessors (bit-tested lock guard on the base status byte, verbatim messages):
//   GetOutputQueue() const  @ 0x826642D8  read-lock  (bit 4) -> +4     request queue (const)
//   Get()                   @ 0x828E64A0  write-lock (bit 3) -> +4     request queue (non-const)
//   GetSt()  const          @ 0x82664230  read-lock  (bit 4) -> +0x214 status byte    (DWARF :108)
//   SetStatus(const bool*)    @ 0x828E63F0  write-lock (bit 3) -> +0x214 publish status  (DWARF :109)
//   Construct()             @ 0x828EEF98  status=constructed + queue Construct + status byte = 0
//
// LAYOUT (X360 authoritative -- Construct stores the constructed bit at this+0, calls
// VariableEventQueue<512,16>::Construct(this+4), then zeroes the status byte at this+0x214=532):
//   base   CgsModule::IOBuffer                      (1-byte FlagSet status; +1..+3 pad)
//   +4     VariableEventQueue<512,16> mOutputQueue  (528 bytes; sizeof == 0x210, ends at +0x214)
//   +0x214 bool                       mStatus       (live-update in-progress flag)
//
// The +4 member is the SAME buffer viewed two ways: LiveUpdateModule::Update takes the write lock,
// Get()s it as the request queue and AddEvents a LoadBundleRequest; consumers read-lock it via
// GetOutputQueue(). SetStatus()/GetSt() publish/read the +0x214 in-flight byte.
// OutputQueueStorage is retained as an alias of the real queue type so the already-committed
// GetOutputQueue() const body (return &mOutputQueue) keeps compiling unchanged.
#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Module/CgsIOBuffer.h"            // CgsModule::IOBuffer
#include "GameShared/GameClasses/Module/CgsVariableEventQueue.h"  // CgsModule::VariableEventQueue<512,16>

namespace CgsResource
{
namespace LiveUpdateIO
{
    struct OutputBuffer : public CgsModule::IOBuffer
    {
        // The live-update request queue at +4 (VariableEventQueue<512,16>, 528 bytes). Construct()
        // constructs it and LiveUpdateModule::Update AddEvents its LoadBundleRequest onto it.
        typedef CgsModule::VariableEventQueue<512, 16> OutputQueue;
        typedef OutputQueue                            OutputQueueStorage;  // back-compat alias

        // ---- lifecycle -----------------------------------------------------------------
        void Construct();   // status=constructed + queue Construct + status byte = 0

        // ---- accessors owned/bodied by this TU -----------------------------------------
        const OutputQueue* GetOutputQueue() const;        // +4,     read-lock  (bit 4)
        OutputQueue*       Get();                          // +4,     write-lock (bit 3)  request queue
        const bool*        GetSt() const;                  // +0x214, read-lock  (bit 4)  status byte
        void               SetStatus(const bool* lpStatus); // +0x214, write-lock (bit 3)  publish status

        static void _AssertLayout();

    private:
        u8          maStatusPad[3];  // +1..+3 (force +4 placement)
        OutputQueue mOutputQueue;    // +4     (VariableEventQueue<512,16>, 528 bytes)
        bool        mStatus;         // +0x214 (live-update in-progress flag)
    };
}
}

#ifndef CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE
#define CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE "..\\..\\..\\GameShared\\GameClasses\\System/Resource/CgsLiveUpdateModuleIO.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsResource { namespace LiveUpdateIO {
    // X360 0x826642D8: read-lock (bit 4); return this + 4 (the request queue), const.
    inline const OutputBuffer::OutputQueue* OutputBuffer::GetOutputQueue() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE, 111);
        return &mOutputQueue;
    }

    // X360 0x828E64A0: write-lock (bit 3); return this + 4 (the request queue). This is the
    // write-locked handle LiveUpdateModule::Update obtains to AddEvent its LoadBundleRequest.
    inline OutputBuffer::OutputQueue* OutputBuffer::Get()
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE, 113);
        return &mOutputQueue;
    }

    // X360 0x82664230: read-lock (bit 4); return this + 0x214 (the 1-byte status). Read-locked
    // const accessor to the live-update in-progress status byte. DWARF CgsLiveUpdateModuleIO.h:108.
    inline const bool* OutputBuffer::GetSt() const
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForReading(), "Not locked for reading\n", CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE, 108);
        return &mStatus;
    }

    // X360 0x828E63F0: write-lock (bit 3); copy *lpStatus into the +0x214 status byte. Called by
    // LiveUpdateModule::Update at end-of-frame with the address of (miUpdateState != 0) to publish
    // whether a live-update is still in flight. DWARF CgsLiveUpdateModuleIO.h:109.
    inline void OutputBuffer::SetStatus(const bool* lpStatus)
    {
        CGS_ASSERT_STREAM_AT(IsBufferLockedForWriting(), "Not locked for writing\n", CGS_ARTIST_CGSLIVEUPDATEMODULEIO_H_FILE, 109);
        mStatus = *lpStatus;   // lbz r11,0(a2) ; stb r11,0x214(this)
    }
}}
