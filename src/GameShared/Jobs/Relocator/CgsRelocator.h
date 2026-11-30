#pragma once

#include "types.hpp"
#include "GameShared/Jobs/Relocator/RelocatorCommon.h"
#include <cstddef>
#include "SDKs/EATech/eajobs/job.h"   // EA::Jobs::Job (mJob, embedded by value)

// CgsMemory::Relocator - the block-copy engine the resource pool's emergency defragmenter
// and the replay GPU disk-write stream both drive. A caller fills a RelocationParams with a
// list of (source, destination, size) ops and calls Execute; the Relocator latches that list
// into its job-data block, submits one job, and the job body performs the copies. Update
// polls (or blocks on) that job and reports whether the engine is idle again.
//
// Native Xbox 360 layout:
//   +0x000 the two running latches
//   +0x010 mJob         (EA::Jobs::Job, embedded by value)
//   +0x380 mJobData     (the 128-byte block Job::SetData attaches)
//   sizeof == 1024 on the console; RelocationParams is a separate 16-byte object the caller
//   owns (the pool module embeds one immediately after its Relocator).

namespace CgsMemory
{
    // One copy op. The producer writes absolute addresses, not offsets.
    struct RelocateOp
    {
        void* mpSource;       // +0x0
        void* mpDest;         // +0x4
        u32   muSize;         // +0x8
        u32   muMemorySpace;  // +0xC  0 = main memory, 3 = graphics memory
    };

    // ARTIST 828688A4..B8 copies the 16-byte parameter block in two aligned doublewords.
    struct CGS_ALIGN(8) RelocationParams
    {
        RelocateOp* mpOps;               // +0x0  the op array (miNumOps entries)
        s32         miNumOps;            // +0x4  filled in by the producer just before Execute
        void*       mpBounceBuffer;      // +0x8  staging buffer for overlapping copies
        s32         miBounceBufferSize;  // +0xC  chunk size of the bounce copy
    };

    // The native copy job owns a complete snapshot of the caller's parameters.
    struct CGS_ALIGN(128) RelocatorJobData
    {
        RelocationParams mParams;
        RelocationTestParams* mpTestParams;
    };

    class Relocator
    {
    public:
        // Shared ARTIST profiling handles registered by ResourceModule::Construct.
        static s32 _miExecutePerfMon;
        static s32 _miUpdatePerfMon;
        static s32 _miGPUCopyPerfMon;

        // The implicit constructor forwards null to the contained Job in both
        // ARTIST callers: ReplayModule 827E041C..042C and PoolModule
        // 827E08AC..08BC. Execute supplies "Relocator" when the job is submitted.
        Relocator() : mJob(0) {}

        // Reset both running latches. Returns this (the console's copy-construct-style return).
        Relocator* Construct();

        // Latch lpParams into the job data block and submit the copy job. Asserts if the
        // engine is still marked running.
        void Execute(RelocationParams* lpParams);

        bool Update(bool lbDoneGPURefresh, bool lbWaitForMainMemCompletion);

    private:
        bool mbRunningJob;         // +0x000
        bool mbRunningGPU;         // +0x001
        EA::Jobs::Job mJob;        // +0x010
        RelocatorJobData mJobData; // +0x380

        static void AssertNativeLayout()
        {
            CGS_STATIC_ASSERT(sizeof(RelocationParams) == 0x10, "ARTIST relocation parameters");
            CGS_STATIC_ASSERT(__alignof(RelocationParams) == 8, "ARTIST relocation parameter alignment");
            CGS_STATIC_ASSERT(offsetof(RelocatorJobData, mParams) == 0, "ARTIST job parameter snapshot");
            CGS_STATIC_ASSERT(offsetof(RelocatorJobData, mpTestParams) == 0x10, "ARTIST relocation test parameters");
            CGS_STATIC_ASSERT(sizeof(RelocatorJobData) == 128, "ARTIST relocation job data");
            CGS_STATIC_ASSERT(__alignof(RelocatorJobData) == 128, "ARTIST relocation job-data alignment");
            CGS_STATIC_ASSERT(offsetof(Relocator, mbRunningJob) == 0, "ARTIST relocator job latch");
            CGS_STATIC_ASSERT(offsetof(Relocator, mbRunningGPU) == 1, "ARTIST relocator GPU latch");
            CGS_STATIC_ASSERT(offsetof(Relocator, mJob) == 0x10, "ARTIST relocation job");
            CGS_STATIC_ASSERT(offsetof(Relocator, mJobData) == 0x380, "ARTIST relocation job-data offset");
            CGS_STATIC_ASSERT(sizeof(Relocator) == 1024, "ARTIST relocator span");
        }
    };
}
