#include "GameShared/Jobs/DecompressionJob/DecompressionJobInterface.h"
#include "SDKs/EATech/eajobs/job_scheduler.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"           // CgsDev::Assert Begin/Fire/End triad
#include "SDKs/EATech/eajobs/job_types.h"                     // EA::Jobs::JOB_ENVIRONMENT_LOCAL

#include <cstring>   // std::memset (models the X360 memset intrinsic)

// GameShared/Jobs/DecompressionJob/DecompressionJobInterface.cpp
//
// The streaming front end batches CompressedData entries for the EA::Jobs
// decompressor. ARTIST and DecFIGS show streamed diagnostics for the
// construction, begin-stream, and flush preconditions.

namespace
{
    // The X360 embeds this exact path string in every assert in this TU.
    const char* const KPC_ASSERT_FILE =
        "..\\..\\..\\GameShared\\Jobs\\DecompressionJob/DecompressionJobInterface.cpp";
}

namespace CgsResource
{

// DecompressionJobInterface.cpp:40 / X360 0x828DB0C0
void DecompressionJobInterface::Construct(EA::Jobs::JobScheduler* lpScheduler,
                                          CompressedData*         lpEntries,
                                          u32                     luMaxEntries)
{
    CGS_ASSERT_STREAM_AT(lpScheduler, "No scheduler given\n", KPC_ASSERT_FILE, 42);
    CGS_ASSERT_STREAM_AT(lpEntries, "No entry list given\n", KPC_ASSERT_FILE, 43);

    mpScheduler   = lpScheduler;
    meStage       = E_DJS_IDLE;       // X360 stores 0 at +0x4DC
    muMaxEntries  = luMaxEntries;     // a4 -> +0x4D4
    mpEntries     = lpEntries;        // a3 -> +0x4D0

    // Build the heap over the interface's own 128-KiB buffer (X360 HeapMalloc::Construct
    // gets &mHeap, macMallocBuffer, 0x20000).
    mHeap.Construct(macMallocBuffer, KU_COMPRESSION_BUFFER_SIZE);
}

// DecompressionJobInterface.cpp:81 / X360 0x828DB1E8
void DecompressionJobInterface::BeginStream()
{
    CGS_ASSERT_STREAM_AT(meStage != E_DJS_FLUSHING, "Invalid stage to begin stream\n", KPC_ASSERT_FILE, 84);

    muNumEntries = 0;
    meStage      = E_DJS_ADDING_ENTRIES;

    // Clear the descriptor and saved state using their native sizes; both
    // occupy 128-byte console slots in ARTIST.
    std::memset(&mJobData, 0, sizeof(mJobData));
    std::memset(&mJobStatus, 0, sizeof(mJobStatus));

    // The saved snapshot starts a fresh inflate (miLastInflateResult == 1 == Z_STREAM_END drives
    // the first BeginDecompressingFirstEntry in Decompressor::Execute); the byte counters reset.
    mJobStatus.miLastInflateResult = Z_STREAM_END;
    mJobStatus.muAmountRead       = 0;
    mJobStatus.muAmountWritten    = 0;
}

// DecompressionJobInterface.cpp:113 / X360 0x828DB2C0
bool DecompressionJobInterface::RunFlushJobs()
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_ADDING_ENTRIES,
                         "Invalid stage to begin flush\n", KPC_ASSERT_FILE, 115);

    if (muNumEntries != 0)
    {
        mJobData.mpStatus     = &mJobStatus;
        mJobData.mpEntries    = mpEntries;
        mJobData.mpHeapMalloc = &mHeap;

        // A final entry without a source buffer is still being filled.
        if (mpEntries[muNumEntries - 1].mpSourceBuffer != 0)
        {
            mJobData.muNumEntries = muNumEntries;
        }
        else
        {
            mJobData.muNumEntries = muNumEntries - 1;
        }

        if (mJobData.muNumEntries > 0)
        {
            meStage = E_DJS_FLUSHING;
            mJob.Clear();
            // The cast adapts the entry function to EntryPoint::SetCode(JobEnvironment, const void*, int) (SDK eajobs entry_point.h:70):
            // ARTIST 0x828DB2C0 calls that three-argument form with the local environment, the entry's address and size 0.
            mJob.SetCode(EA::Jobs::JOB_ENVIRONMENT_LOCAL,
                         reinterpret_cast<const void*>(&DecompressionJobEntry), 0);
            mJob.SetData(&mJobData, sizeof(mJobData));
            mJob.SetName("Decompression");
            mpScheduler->AddJobs(&mJob, 1);
            return true;
        }
    }
    return false;
}

// ARTIST828DB428..828DB654 (raw assembly; absent from the exporter).
bool DecompressionJobInterface::WaitForFlushJobs(bool lbWait)
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_FLUSHING,
                         "Invalid stage to begin flush\n", KPC_ASSERT_FILE, 187);
    if (lbWait)
    {
        mJob.WaitOn();
    }
    else if (!mJob.IsDone())
    {
        return false;
    }

    if (mbEntryInProgress)
    {
        // Keep the destination of the entry still being filled.
        CGS_ASSERT_STREAM_AT(mpEntries[muNumEntries - 1].mpSourceBuffer == 0 ||
                             mJobStatus.miLastInflateResult == Z_OK,
                             "Entry is in progress but source stream failed with error or ended (result="
                             << mJobStatus.miLastInflateResult << ")\n", KPC_ASSERT_FILE, 209);
        mpEntries[0] = mpEntries[muNumEntries - 1];
        muNumEntries = 1;
        mpEntries[0].mpSourceBuffer = 0;
        mpEntries[0].muSourceSize = 0;
    }
    else
    {
        CGS_ASSERT_STREAM_AT(mJobStatus.miLastInflateResult == Z_STREAM_END,
                             "Entry is in progress but source stream failed with error or did not complete (result="
                             << mJobStatus.miLastInflateResult << ")\n", KPC_ASSERT_FILE, 225);
        muNumEntries = 0;
    }
    meStage = E_DJS_ADDING_ENTRIES;
    return true;
}

// DecompressionJobInterface.cpp:249 / X360 0x828DB658
void DecompressionJobInterface::EndStream()
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_ADDING_ENTRIES,
                         "Invalid stage to end stream\n", KPC_ASSERT_FILE, 251);
    CGS_ASSERT_STREAM_AT(!mbEntryInProgress,
                         "Can not end stream while creating an entry\n", KPC_ASSERT_FILE, 252);

    meStage = E_DJS_IDLE;
}

// DecompressionJobInterface.cpp:268 / X360 0x828DB760
void DecompressionJobInterface::CreateEntry(void* lpDestBuffer, u32 luDestBufferSize)
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_ADDING_ENTRIES,
                         "Invalid stage to create an entry\n", KPC_ASSERT_FILE, 270);
    CGS_ASSERT_STREAM_AT(!mbEntryInProgress,
                         "Already creating an entry\n", KPC_ASSERT_FILE, 271);
    CGS_ASSERT_STREAM_AT(muNumEntries < muMaxEntries,
                         "Out of space for new entries", KPC_ASSERT_FILE, 272);
    CGS_ASSERT_STREAM_AT(lpDestBuffer,
                         "Can not create entry without dest buffer\n", KPC_ASSERT_FILE, 273);
    CGS_ASSERT_STREAM_AT(luDestBufferSize != 0,
                         "Entry must have more than 0 bytes for destination!\n", KPC_ASSERT_FILE, 274);
    CGS_ASSERT_STREAM_AT((luDestBufferSize & 0xF) == 0,
                         "Entry must be at least 16 byte aligned to decompress on a job or DMAs will fail\n",
                         KPC_ASSERT_FILE, 275);

    mbEntryInProgress = true;
    mpEntries[muNumEntries].mpDestinationBuffer = lpDestBuffer;
    mpEntries[muNumEntries].muDestinationSize = luDestBufferSize;
    mpEntries[muNumEntries].mpSourceBuffer = 0;
    mpEntries[muNumEntries].muSourceSize = 0;
    ++muNumEntries;
}

// DecompressionJobInterface.cpp:302 / X360 0x828DBA58
void DecompressionJobInterface::AppendToEntry(void* lpSourceBuffer, u32 luSourceBufferSize)
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_ADDING_ENTRIES,
                         "Invalid stage to create an entry\n", KPC_ASSERT_FILE, 304);
    CGS_ASSERT_STREAM_AT(mbEntryInProgress,
                         "Not creating an entry\n", KPC_ASSERT_FILE, 305);
    CGS_ASSERT_STREAM_AT(muNumEntries >= 1,
                         "Should have at least 1 entry in list to append to", KPC_ASSERT_FILE, 306);
    CGS_ASSERT_STREAM_AT(lpSourceBuffer,
                         "Can not create entry without source buffer\n", KPC_ASSERT_FILE, 307);
    CGS_ASSERT_STREAM_AT(luSourceBufferSize != 0,
                         "Entry must have more than 0 bytes for source!\n", KPC_ASSERT_FILE, 308);

    const u32 luCurrentEntry = muNumEntries - 1;
    CGS_ASSERT_STREAM_AT(!mpEntries[luCurrentEntry].mpSourceBuffer,
                         "Entry already has source buffer\n", KPC_ASSERT_FILE, 316);
    CGS_ASSERT_STREAM_AT(mpEntries[luCurrentEntry].muSourceSize == 0,
                         "Entry already has source size\n", KPC_ASSERT_FILE, 317);

    mpEntries[luCurrentEntry].mpSourceBuffer = lpSourceBuffer;
    mpEntries[luCurrentEntry].muSourceSize = luSourceBufferSize;
}

// DecompressionJobInterface.cpp:334 / X360 0x828DBD80
void DecompressionJobInterface::FinishEntry()
{
    CGS_ASSERT_STREAM_AT(meStage == E_DJS_ADDING_ENTRIES,
                         "Invalid stage to create an entry\n", KPC_ASSERT_FILE, 336);
    CGS_ASSERT_STREAM_AT(mbEntryInProgress,
                         "Not creating an entry\n", KPC_ASSERT_FILE, 337);
    CGS_ASSERT_STREAM_AT(muNumEntries >= 1,
                         "Should have at least 1 entry in list to append to", KPC_ASSERT_FILE, 338);

    mbEntryInProgress = false;
}

}
