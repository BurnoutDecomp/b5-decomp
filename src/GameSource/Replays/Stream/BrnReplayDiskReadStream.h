#pragma once

// BrnReplays::DiskReadStream -- the playback-side replay disk READ streamer that sits
// behind a BrnReplays::ReadStream. It owns a ring of fixed-size ("stream block")
// buffers and keeps them filled by issuing async disk Reads through the
// CgsFileSystem::DeviceManager, wrapping the read window between a loop start/end so a
// replay can be scrubbed and looped. Each ring slot is a ReadStreamBlock carrying the
// 64-bit file position it holds, the buffer offset it reads into, a readable-byte
// window, a status flag word and a back-pointer to the owning stream (so the free-
// function completion callback can recover it).
//
// HOME: GameSource/Replays/Stream/BrnReplayDiskReadStream.{h,cpp} -- the canonical path
// printed by every assert in this TU ("..\\..\\..\\GameSource\\Replays/Stream/
// BrnReplayDiskReadStream.cpp").
//
// The read ring, service, read/close callbacks, and Construct initializer are
// recovered in this canonical TU. Open remains a separate lifecycle dependency.
//
// LAYOUT POLICY: member ORDER follows the X360 ARTIST asm offsets (and the DecFIGS
// BrnReplayDiskReadStream.h DWARF where the two agree); widths are natural PC/x64 (a
// host pointer/handle is wider than the 32-bit X360 field), so the documented X360
// offsets are NOT byte-exact -- they record the source of the ordering only. Every
// member is reached BY NAME, never by raw offset (same convention as the sibling
// GPUDiskWriteStream). Members between the ones this slice touches (set only by
// Construct/Open in their own TUs) are omitted; no offset is asserted across them.

#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"                          // CGS_ASSERT
#include "GameShared/GameClasses/System/FileSystem/CgsDeviceManager.h"      // DeviceManager, Handle

#include <xtl.h> // original native critical-section declarations

namespace BrnReplays
{
    class DiskReadStream
    {
    public:
        // ---- sizing (DWARF BrnReplayDiskReadStream.h:81-82) ----
        static const s32 KI_MAX_STREAM_BLOCKS = 32;    // ring slot count
        static const s32 KI_BLOCK_SIZE        = 65536; // default stream block size (bytes)

        // ---- ReadStreamBlock status flags (DWARF BrnReplayDiskReadStream.h:40-42) ----
        static const u32 KU_RSBFLAG_EMPTY   = 0; // slot free
        static const u32 KU_RSBFLAG_READING = 1; // async read in flight
        static const u32 KU_RSBFLAG_FULL    = 2; // slot holds readable data
        static const u32 KU_RSBFLAG_EOF     = 4; // ARTIST OnRead marks a short/zero read

        // Stream lifecycle status (DWARF BrnReplayDiskReadStream.h:73).
        enum EStreamStatus
        {
            E_STATUS_CLOSED  = 0,
            E_STATUS_OPENING = 1,
            E_STATUS_OPEN    = 2,
            E_STATUS_ERROR   = 3,
        };

        // ---- one ring slot ----
        // X360 stride is 32 bytes (8 words); the ARTIST asm reaches the 64-bit file
        // position via an 8-byte ld/std/cmpld at slot+0x00, the buffer offset at +0x08,
        // the readable-byte window at +0x0C/+0x10, the flag word at +0x14 and the owner
        // back-pointer at +0x18 (ReadCallback loads context+0x18). Reached BY NAME.
        // DWARF BrnReplayDiskReadStream.h:55..57 declares miFilePos, miStreamPos and muFlags volatile (the
        // slots are shared with the device callbacks); the two window cursors are the X360 counterparts of
        // the sibling CgsFileSystem::StreamDeviceDiskRead::ReadStreamBlock's `int32_t volatile miWritten` /
        // `miRead` (CgsStreamDeviceDiskRead.h:39 / :42, every member of that block volatile). ARTIST keeps
        // OnRead's miDataEnd store (+0x0C) ahead of the muFlags store (+0x14), 0x8265A558 / 0x8265A55C.
        struct ReadStreamBlock
        {
            volatile u64    miFilePos;    // +0x00 64-bit file position this slot holds (sibling h:33 uint64_t; ARTIST compares it with cmpld, 0x8265CF88)
            volatile s32    miStreamPos;  // +0x08 buffer offset it reads into (index*blockSize)
            volatile s32    miDataEnd;    // +0x0C readable-window end   (avail = end - start)
            volatile s32    miDataStart;  // +0x10 readable-window start (consumed cursor)
            volatile u32    muFlags;      // +0x14 KU_RSBFLAG_*
            DiskReadStream* mpOwner;      // +0x18 owning stream (set in Construct)
        };

        // The owning ReplayModule's constructor inlines this: initialise the stream's critical
        // section (RtlInitializeCriticalSection on the mutex at object offset 0).
        DiskReadStream() { RtlInitializeCriticalSection(reinterpret_cast<PRTL_CRITICAL_SECTION>(mMutex)); }

        // ---- lifecycle (reconstructed in their own TUs) ----
        void         Construct();
        void         Open(const char* lpcFileName, void* lpBuffer, s32 liBufferSize);
        void         Close();

        // Header-inline (no out-of-line copy exists). The stream reports its lifecycle status
        // only once no device operation is outstanding; while one is, it is still opening. Every
        // console caller (ReplayModule::WaitForOpenReplayFiles / CloseReplayFiles) folds this into
        // `miPendingOperationCount <= 0 && meStatus == E_STATUS_OPEN`.
        EStreamStatus GetStatus() const
        {
            return (miPendingOperationCount > 0) ? E_STATUS_OPENING : meStatus;
        }

        // @0x8265CE08. Try to satisfy a read of liDataSize bytes starting at file
        // position liFilePosition (both multiples of the block size) out of the buffered
        // ring, copying into lpData when supplied. Returns true if the data was ready and
        // delivered, false (after kicking Service) if it still has to be streamed in.
        bool ReadBlock(s32 liFilePosition, void* lpData, s32 liDataSize);

        // @0x82659EB8. Set the looping read window [liStartFilePos, liEndFilePos) and
        // request a rebuild of the ring on the next service. Called by
        // BrnReplays::ReadStream::StartNewStream.
        void SetRange(s32 liStartFilePos, s32 liEndFilePos);

        // ---- async device-op completion callbacks (free statics; the context recovers
        //      the stream). @0x8265A670 read-complete forwards to OnRead via the block's
        //      owner; @0x82650F98 close-complete forwards to OnClose on the stream. ----
        static void ReadCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext);
        static void CloseCallback(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext);

    private:
        // @0x8264D8C0. Clear every ring slot and reset the ring cursors/counters (only
        // legal while unlocked with no requests/ops outstanding).
        void ResetStreamBlocks();

        // @0x8264DCD0. Drop already-consumed (fully-read, data-empty) FULL slots from the
        // front of the ring, advancing the output cursor.
        void ChopEOFBlocks();

        // @0x82650CB8. Total readable bytes currently buffered across the contiguous run of
        // FULL slots from the output cursor (locks the subsystem mutex).
        u32  GetAmountOfDataInBuffer();   // uint32_t in the sibling StreamDeviceDiskRead's DWARF (CgsStreamDeviceDiskRead.h:180); ARTIST zero-extends the result (0x8265271C)

        // @0x82659D40. Per-service pump: refresh the file priority, then -- once no ops
        // are outstanding -- close, rebuild the range, and/or submit the next read.
        void Service();

        // @0x8264DA80. Issue the next async disk Read into the current input slot,
        // advancing the ring and the wrapped next-input position. Returns false when the
        // ring is already full.
        bool SubmitReadRequest();

        // ---- reconstructed elsewhere; declared for the callers in this TU ----
        bool SubmitCloseRequest();
        s32  GetCurrentFilePriority();
        void OnRead(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext);
        void OnClose(s32 liResult, CgsFileSystem::Handle lHandle, u64 luSize, void* lpContext);
        bool StartAsyncReadInternal(void** lppData, s32* lpiSize);
        void StopAsyncReadInternal(s32 liBlockSize);

        // ---- instance layout (faithful ARTIST field ORDER; x64 widths, NOT byte-exact) ----
        // Subsystem lock. DWARF: `Mutex mMutex` at object offset 0; the X360 inlines its
        // lock/unlock to RtlEnter/LeaveCriticalSection(this) (the critical section is the
        // mutex's first member). Modelled as an opaque blob reached by name -- same
        // pattern as the sibling GPUDiskWriteStream's lock; the real threading type lands
        // with the mutex layer.
        CGS_ALIGN(4) u8 mMutex[0x20];                      // +0x000 (ARTIST: macFileName at +0x20)
        // ARTIST OnRead 0x8265A5FC / OnClose 0x82650EF8 / 0x82650F48 print the name from this+0x20 (it was
        // placed at +0x24). The next field, mpBuffer, is read at +0x124 (SubmitReadRequest 0x8264DA80,
        // StartAsyncReadInternal 0x8264DD80) and miBufferSize at +0x128 (GetCurrentFilePriority 0x826526E0),
        // so four bytes follow the 256-byte name; no ARTIST function touches them (kept opaque).
        char            macFileName[256];                    // X360 +0x020 stream file name
        u8              maUnaccounted120[4];                 // X360 +0x120
        char*           mpBuffer;                            // X360 +0x124 ring backing store
        s32             miBufferSize;                        // X360 +0x128
        s32             miNumBlocks;                         // X360 +0x12C ring slot count in use
        s32             miBlockSize;                         // X360 +0x130 bytes per stream block
        // Two configured device-read priorities picked by GetCurrentFilePriority: the
        // relaxed one is used while the buffer is healthy (>=25% full) or already serviced,
        // the urgent one while the buffer is starved. Set at Open (its own TU); their
        // existence + read sites are grounded in the GetCurrentFilePriority asm
        // (lwz 0x134 / lwz 0x138), the names are inferred from that use.
        s32             miNormalPriority;                    // X360 +0x134 priority when buffered
        s32             miUrgentPriority;                    // X360 +0x138 priority when starved
        s32             mUnidentified13C;                    // ARTIST Construct stores -1; role unknown
        // The compound device file handle {device, device-private handle}. The console packed
        // the pair into the two words here; this is the typed value itself.
        // DWARF h:140..154 declares the stream state below volatile (it is shared with the device
        // callbacks); ARTIST re-reads meStatus at each test (Service 0x82659DE8/0x82659DF4).
        CgsFileSystem::Handle mHandle;                       // +0x140 open device file handle
        ReadStreamBlock maBlocks[KI_MAX_STREAM_BLOCKS];      // X360 +0x148 the ring
        // ARTIST: the 32 x 0x20 ring ends at +0x548 but the next field is at +0x550; no ARTIST
        // DiskReadStream function reads +0x548..+0x54F. Kept opaque.
        u8              maUnaccounted548[8];                 // X360 +0x548
        volatile u64    muLastReadSize;                      // X360 +0x550; OnRead's full completion size (sibling h:251)
        volatile s32    miOutputBlock;                       // X360 +0x558 next slot to consume
        volatile bool   mbLockedForRead;                     // X360 +0x55C locked by a reader (sibling h:255)
        volatile u64    miReadPosition;                      // X360 +0x560 playback read cursor (sibling h:256, uint64_t)
        volatile s32    miInputBlock;                        // X360 +0x568 next slot to fill
        volatile s32    miInputRequestCount;                 // X360 +0x56C async reads outstanding (sibling h:259)
        volatile u64    miNextInputPosition;                 // X360 +0x570 file pos of next read (wraps; sibling h:260, uint64_t; ARTIST compares it with cmpld, 0x8264DCAC)
        volatile bool   mbServiced;                          // X360 +0x578 service settled flag (sibling h:262)
        volatile bool   mbWaitingToClose;                    // X360 +0x579 close requested
        volatile s32    miBlocksUsed;                        // X360 +0x57C buffered slot count
        // +0x548..+0x590 is CgsFileSystem::StreamDeviceDiskRead's stream-state block member for
        // member (DWARF CgsStreamDeviceDiskRead.h:250-270: u64 amount, u64 last size, output
        // block/flag/position, input block/count/position, flag, close, blocks used, priority, seek
        // flag, status, pending), every one declared volatile there. This one is the counterpart
        // of `int32_t volatile miNextPriority` (h:265): Service stores GetCurrentFilePriority() in
        // it and SubmitReadRequest passes it to DeviceManager::Read, as there. The PS3 DWARF of
        // this class predates the block and has no such member, so the name stays inferred.
        volatile s32    miCurrentPriority;                   // X360 +0x580 current file priority
        volatile bool   mbAdjustingRange;                    // X360 +0x584 range change pending
        volatile EStreamStatus meStatus;                            // X360 +0x588 lifecycle status
        volatile s32    miPendingOperationCount;             // X360 +0x58C device ops outstanding
        volatile s32    miLoopStart;                         // X360 +0x590 loop window start
        volatile s32    miLoopEnd;                           // X360 +0x594 loop window end
    };
}
