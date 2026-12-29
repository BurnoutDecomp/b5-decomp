#include "GameShared/Jobs/Relocator/RelocatorJob.h"
#include <xtl.h>
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "GameShared/Jobs/CgsJobAssertBuffer.h"

RelocatorJob gaRelocatorJobs[KI_NUM_RELOCATOR_JOBS];

// ARTIST 82AD2BF8. The overlap arm advances only the source: each chunk
// overwrites the same destination, as the original 82AD2C9C..B0 does.
void RelocatorJob::Execute(void* lpvJobData, u32 luJobId)
{
    CgsMemory::RelocatorJobData* lpData = static_cast<CgsMemory::RelocatorJobData*>(lpvJobData);
    mpJobData = lpData;
    if (lpData->mpTestParams != 0)
    {
        ExecuteTestHijacks(lpData->mpTestParams, luJobId);
        return;
    }

    for (s32 liOp = 0; liOp < lpData->mParams.miNumOps; ++liOp)
    {
        const CgsMemory::RelocateOp& lrOp = lpData->mParams.mpOps[liOp];
        // Both ends of both ranges are taken before the test: 82AD2C40..5C loads the size once for them,
        // and each arm loads it again (82AD2C6C, 82AD2CC0).
        const s32 liDestStart = static_cast<s32>(reinterpret_cast<uintptr_t>(lrOp.mpDest));
        const s32 liSourceStart = static_cast<s32>(reinterpret_cast<uintptr_t>(lrOp.mpSource));
        const s32 liDestEnd = liDestStart + lrOp.muSize - 1;
        const s32 liSourceEnd = liSourceStart + lrOp.muSize - 1;
        if (liDestEnd > liSourceStart && liDestStart < liSourceEnd)
        {
            char* lpcSource = static_cast<char*>(lrOp.mpSource);
            s32 liRemaining = static_cast<s32>(lrOp.muSize);
            while (liRemaining > 0)
            {
                s32 liChunk = lpData->mParams.miBounceBufferSize;
                if (liRemaining <= liChunk)
                    liChunk = liRemaining;
                XMemCpy(lpData->mParams.mpBounceBuffer, lpcSource, static_cast<u32>(liChunk));
                XMemCpy(lrOp.mpDest, lpData->mParams.mpBounceBuffer, static_cast<u32>(liChunk));
                liRemaining -= liChunk;
                lpcSource += liChunk;
            }
        }
        else
        {
            XMemCpy(lrOp.mpDest, lrOp.mpSource, lrOp.muSize);
        }
    }
}

// ARTIST 82AD29F8: stream commands through the worker's real aligned buffers.
void RelocatorJob::ExecuteTestHijacks(CgsMemory::RelocationTestParams* lpParams, u32 luJobId)
{
    mTestParams = *lpParams;
    mCommandReader.Construct(mTestParams.mpCommandPoster);
    mResultPoster.Construct(mTestParams.mpResultReader);
    s32 liBatches = 0;
    s32 liCount;
    while (mCommandReader.ReadCommands(mCommands, static_cast<s32>(luJobId), &liCount, 0) == 0)
    {
        for (s32 i = 0; i < liCount; ++i)
        {
            CgsMemory::RelocationTestParams::Command& command = mCommands[i];
            CgsMemory::RelocationTestParams::Result& result = mResults[i];
            result.muGetCommandUS = 0;
            result.muAddResultUS = 0;
            result.muExecuteCommandUS = 0;
            result.miNumber = command.miNumber;
            for (s32 j = 0; j < mTestParams.miCounter; ++j)
            {
                strcpy(result.macInputSting, command.macString);
                result.miJobId = static_cast<s32>(luJobId);
            }
        }
        mResultPoster.AddResults(mResults, liCount);
        if (++liBatches >= 2000)
        {
            CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, 8192);
            lMessage << "Added crazy number of results\n";
            const char* lpcFile = "D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\Relocator\\RelocatorJob.cpp";
            CGS_JOB_ASSERT_LOG(lpcFile, 252, lMessage.GetBuffer());
            CGS_JOB_ASSERT_BREAK();
            CGS_JOB_ASSERT_LOG(lpcFile, 252, lMessage.GetBuffer());
            CGS_JOB_ASSERT_BREAK();
        }
    }
    mCommandReader.Destruct();
    mResultPoster.Destruct();
}
