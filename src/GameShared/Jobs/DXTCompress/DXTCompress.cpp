// The DXT compression job: the entry point and the job body.

#include "GameShared/Jobs/DXTCompress/DXTCompress.h"
#include "GameShared/Jobs/DXTCompress/DXTCompressAlgorithmFast.h"   // fdxt

#include "GameShared/Jobs/CgsJobAssertBuffer.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "SDKs/EATech/eathread/BrnEAThreadX360.h"

DXTCompressJob gaDXTCompressJobs[KI_NUM_DXT_COMPRESS_JOBS];

// ARTIST 0x82ACF8C8: the native thread id picks one of the six contexts; the job data is the second param.
void DXTCompressEntry(EA::Jobs::Param, EA::Jobs::Param lParam1, EA::Jobs::Param, EA::Jobs::Param)
{
    const u64 luJobThreadIndex =
        (static_cast<u64>(reinterpret_cast<uintptr_t>(EA::Thread::GetThreadId())) - 0xF8000088ull) >> 2;
    if (luJobThreadIndex >= KI_NUM_DXT_COMPRESS_JOBS)
    {
        CgsDev::StrStream lMessage(CgsCore::gacDebugPrintStringBuffer, sizeof(CgsCore::gacDebugPrintStringBuffer));
        const EA::Thread::ThreadId lReportedThreadId = EA::Thread::GetThreadId();
        lMessage << "SPU Id out of range: "
                 << static_cast<u64>(reinterpret_cast<uintptr_t>(lReportedThreadId)) << "\n";
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\DXTCompress\\DXTCompress.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
        CGS_JOB_ASSERT_LOG("D:\\P4\\B5_MAIN\\Burnout\\MAIN\\Code\\GameShared\\Jobs\\DXTCompress\\DXTCompress.cpp", 55, lMessage.GetBuffer());
        CGS_JOB_ASSERT_BREAK();
    }
    gaDXTCompressJobs[luJobThreadIndex].Execute(static_cast<DXTCompressData*>(lParam1.mpValue));
}

// Compress the whole source image. A 32-bit source flagged as colour-only first has every
// pixel's alpha byte forced to 0xFF (so no block drops into three-colour mode). Then each band
// of four scan lines goes to fdxt, colour block only, at the requested quality.
void DXTCompressJob::Execute(DXTCompressData* lpData)
{
    mpData = lpData;

    char* lpSrc = lpData->mpSrcPixels;
    char* lpDst = lpData->mpDstPixels;

    const s32 liSrcSize = (lpData->miSrcHeight * lpData->miSrcWidth) << 2;
    char* lpAlpha = lpData->mpSrcPixels;
    if (lpData->mePixelFormat == renderengine::PIXELFORMAT_X8R8G8B8 && !lpData->mbInputIsUncompressedYUYV)
    {
        for (s32 liByte = 0; liByte < liSrcSize; liByte += 4)
        {
            *lpAlpha = static_cast<char>(0xFF);
            lpAlpha += 4;
        }
    }

    for (s32 liLine = 0; liLine < mpData->miSrcHeight; liLine += 4)
    {
        fdxt(reinterpret_cast<u8*>(lpDst), reinterpret_cast<const u8*>(lpSrc), mpData->miSrcPitch,
             mpData->miSrcWidth / 4, 0, mpData->miQuality, static_cast<s32>(mpData->mePixelFormat),
             mpData->mbInputIsUncompressedYUYV);

        lpDst += mpData->miDstPitch;
        lpSrc += mpData->miSrcPitch * 4;
    }
}
