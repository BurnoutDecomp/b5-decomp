#include "GameShared/GameClasses/System/Resource/CgsResourceBundleLoaderModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy (ProcessBundleEntryList)
#include "rw/core/stdc/stdc.h"
#include <cstring>
#include <xtl.h>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"   // _miStreamEntryCopy timing

#define CGS_ARTIST_BUNDLE_LOADER_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsBundleLoaderModule.cpp"

// ARTIST streaming stages. Native event sizes and pointers replace the console
// record strides; resource payload bytes retain the converted native bundle ABI.
namespace CgsResource {
void BundleLoaderModule::ProcessReceiverQueue(
    const BundleLoaderIO::InputBuffer_Update* lpInput, BundleLoaderIO::OutputBuffer* lpOutput) // 828E2888
{
    // DWARF CgsBundleLoaderModule.cpp:353..:355 (locals lpEvent, liSize, liEventId) and :363 / :371 (the two
    // response pointers, one per case). ARTIST expands GetFirstEvent and Clear in place (0x828E28A0, 0x828E29A8)
    // and lays the default arm's assert out first (0x828E290C), then the 0x10 and 0x12 arms.
    const CgsModule::Event* lpEvent;
    s32 liSize;
    s32 liEventId;

    liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
    while (lpEvent != 0)
    {
        switch (liEventId)
        {
        default:
            CGS_FAIL_STREAM_AT("Unexpected event received\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 379);
            break;
        case 16:
        {
            const Events::OpenReadStreamResponse* lpResponse = reinterpret_cast<const Events::OpenReadStreamResponse*>(lpEvent);
            maStreams[lpResponse->GetEventId()] = lpResponse->GetStream();
            break;
        }
        case 18:
        {
            const Events::CloseReadStreamResponse* lpResponse = reinterpret_cast<const Events::CloseReadStreamResponse*>(lpEvent);
            mabStreamBuffersUsed[lpResponse->GetEventId()] = false;
            break;
        }
        }
        liEventId = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
    }
    mReceiverQueue.Clear();
}
// These remaining stages are still explicit activation gates. The resource
// module continues using its existing synchronous intake until the full
// allocation/failure/IO/job lifetime is connected and tested.
void BundleLoaderModule::ProcessPoolResponses(BundleLoaderIO::OutputBuffer*)
{
    const CgsModule::Event* lpEvent;
    s32 liSize;
    for (s32 liTag = mPoolReceiveQueueCache.GetFirstEvent(&lpEvent, &liSize);
         lpEvent != 0;
         liTag = mPoolReceiveQueueCache.GetNextEvent(lpEvent, &lpEvent, &liSize))
    {
        switch (liTag)
        {
        case 19:
            if (meStreamStage != STREAMSTAGE_STREAMDATA)
            {
                meStreamStage = STREAMSTAGE_LOADDONE;
                if (!mCurrentLoad.mbIsLiveUpdate)
                {
                    const Events::FixUpAndResolveResourceListResponse* lpResponse =
                        reinterpret_cast<const Events::FixUpAndResolveResourceListResponse*>(lpEvent);
                    mCurrentLoad.mHandle = lpResponse->GetListHandle();
                    s32 liSlot;
                    for (liSlot = 0; liSlot < miMaxLoadedBundles; ++liSlot)
                    {
                        if (mpLoadedBundles[liSlot].miPoolId < 0)
                        {
                            mpLoadedBundles[liSlot] = mCurrentLoad;
                            break;
                        }
                    }
                    if (liSlot >= miMaxLoadedBundles)
                        CGS_FAIL_STREAM_AT("Could not store loaded bundle info - out of bundles. Should have caught this during load\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 553);
                    ++miNumLoadedBundles;
                }
            }
            break;

        case 17:
            std::memcpy(&mAllocationResponse, lpEvent, sizeof(mAllocationResponse));
            if (MoveToFirstResource())
            {
                if (mCurrentBundle.IsCompressed())
                {
                    const u32 luSize = mAllocationResponse.mpEntries[miCurrentResource].GetUncompressedSize(miCurrentMemoryType);
                    void* lpDest = mAllocationResponse.mpResources[miCurrentResource].m_baseResources[miCurrentMemoryType];
                    mDecompressionJobInterface.BeginStream();
                    mDecompressionJobInterface.CreateEntry(lpDest, luSize);
                }
                meStreamStage = STREAMSTAGE_STREAMDATA;
            }
            else
                meStreamStage = STREAMSTAGE_CLOSESTREAM;
            break;
        }
    }
    mPoolReceiveQueueCache.Clear();
}






















































































































void BundleLoaderModule::ProcessBundleHeader() // 828D7A90
{
    mCurrentBundle = *reinterpret_cast<const BundleV2*>(mpcHeaderBuffer);
    if (mpcDebugDataBuffer)
        *mpcDebugDataBuffer = 0;
    // ARTIST 0x828D7AE4 / CgsBundleLoaderModule.cpp:599: the bundle platform is X360 (2).






























    CGS_ASSERT_STREAM_AT(mCurrentBundle.muPlatform == BundleV2::KU_PLATFORM, "Invalid platform", CGS_ARTIST_BUNDLE_LOADER_FILE, 599);







    CGS_ASSERT_STREAM_AT(mCurrentBundle.muVersion == BundleV2::KU_VERSION, "Bundle version is out of date\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 607);


    CGS_ASSERT_STREAM_AT(mCurrentBundle.muResourceEntriesCount <= static_cast<u32>(miMaxResourcesPerBundle), "Bundle contains more resources than maximum defined in init options (" << miMaxResourcesPerBundle << ")\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 610);
    CGS_ASSERT_STREAM_AT(mCurrentBundle.mauResourceDataOffset[0] <= static_cast<u32>(miBundleHeaderBufferSize), "Bundle header is larger than buffer size provided (" << miBundleHeaderBufferSize << ")\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 611);
}
void BundleLoaderModule::ProcessBundleEntryList(void* lpOutputBuffer) // 828FAF58
{






































    CGS_ASSERT_AT(lpOutputBuffer, "lpOutput", CGS_ARTIST_BUNDLE_LOADER_FILE, 653);
    // DWARF CgsBundleLoaderModule.cpp:634 (lacFNameUppr). ARTIST 0x828FAFA4..0x828FB088 inlines the header
    // CgsCore::StrnCpy (streamed assert, CgsStringUtils.h:55, string 0x82021454) then calls
    // rw::core::stdc::StringToUpperCase(buf, buf) at 0x828FB084.
    const BundleV2::ResourceEntry* lpEntries = reinterpret_cast<const BundleV2::ResourceEntry*>(mpcHeaderBuffer);   // DWARF :626, loaded at 0x828FAF98
    char lacFNameUppr[256];
    CgsCore::StrnCpy(lacFNameUppr, mLoadRequest.GetFileName(), sizeof(lacFNameUppr));
    rw::core::stdc::StringToUpperCase(lacFNameUppr, lacFNameUppr);
    mAllocationRequest.Construct(0, mLoadRequest.miEventId, mLoadRequest.miPoolId);   // PoolEvent::Construct: ARTIST 0x828FB098..0x828FB0A0
    mAllocationRequest.miNumEntries = mCurrentBundle.muResourceEntriesCount;
    mAllocationRequest.mpEntries = lpEntries;
    mAllocationRequest.mpNeeds = mpNeeds;
    mAllocationRequest.mpResources = mpResources;
    mAllocationRequest.mbAllowFailiure = mLoadRequest.mbAllowFailiure;
    mAllocationRequest.mbCompressedBundle = mCurrentBundle.IsCompressed();
    mAllocationRequest.mpcDebugData = mpcDebugDataBuffer;
    // ARTIST 0x828FB0E4..0x828FB100: each arm stores its own constant into mbLiveUpdateReplace (stb r29 / stb r28 at 0x62C)
    // and selects the HashString argument; HashString already returns the zero-extended CRC (CgsResourceID.h:33), no clrldi
    // at 0x828FB114. The reinterpret_cast only adapts char* to the tree's ID::HashString(const u8*) (CgsResourceID.h:33; DecFIGS takes const RwChar*), as ID::Construct does (CgsResourceID.h:28).
    if (!mLoadRequest.mbLiveUpdateReplace)
    {
        mAllocationRequest.mbLiveUpdateReplace = false;
        mAllocationRequest.mListId.SetHash(
            ID::HashString(reinterpret_cast<const u8*>(lacFNameUppr)) | 0x8000000000000000ull);   // cast: CgsResourceID.h:33 HashString(const u8*); ARTIST 0x828FB100
    }
    else
    {
        mAllocationRequest.mbLiveUpdateReplace = true;
        mAllocationRequest.mListId.SetHash(
            ID::HashString(reinterpret_cast<const u8*>("__LIVE_UPDATE_LIST__")) | 0x8000000000000000ull);   // cast: CgsResourceID.h:33 HashString(const u8*); ARTIST 0x828FB100
    }
    mCurrentLoad.miRefCount = 1;
    mCurrentLoad.mbIsLiveUpdate = mAllocationRequest.mbLiveUpdateReplace;
    mCurrentLoad.miPoolId = mLoadRequest.miPoolId;
    mCurrentLoad.mResourceId = mAllocationRequest.mListId;
    BundleLoaderIO::OutputBuffer* lpOutput = static_cast<BundleLoaderIO::OutputBuffer*>(lpOutputBuffer);
    lpOutput->GetPoolSendQueue()->AddEvent(
        reinterpret_cast<const CgsModule::Event*>(&mAllocationRequest), 16, sizeof(mAllocationRequest));
    mbStreamJobStarted = false;
    mbOnLastStreamJob = false;
    miNextFixUpRequestIndex = 0;
}









































void BundleLoaderModule::PostLoadFinishedEvent(BundleLoaderIO::OutputBuffer* lpOutput,
    const Events::LoadBundleRequest* lpLoadRequest, Events::LoadBundleResponse::EResult leResult) // 828EC3C8
{
    CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_BUNDLE_LOADER_FILE, 728);

    Events::LoadBundleResponse lResponse;   // DWARF cpp:705 (ARTIST +25)
    lResponse.Construct(lpLoadRequest->GetUser(), lpLoadRequest->GetEventId(), lpLoadRequest->GetFileName(),
                        lpLoadRequest->GetPoolId(), leResult);
    lpOutput->GetLoadBundleResponseQueue()->AddEvent(lResponse);
}
void BundleLoaderModule::UpdateStream(BundleLoaderIO::OutputBuffer* lpOutput) // 82906B30
{

    if (_miStreamUpdate > -1)
        CgsDev::PerfMonCpu::StartMonitor(_miStreamUpdate);
    switch (meStreamStage) {
    case STREAMSTAGE_IDLE: {
        meStreamStage = STREAMSTAGE_IDLE;
        if (!StreamIdleFunc(lpOutput)) break;
        miCurrentStream = 1 - miCurrentStream;
        LARGE_INTEGER lTime;
        QueryPerformanceCounter(&lTime);
        muLoadStartTime = static_cast<u64>(lTime.QuadPart);
        if (CgsDev::Message::gxMessageFilterFlags & 1)
            *CgsDev::Log::gpDebugPrint << "Loading " << mLoadRequest.macFileName
                                     << " on stream " << miCurrentStream << "\n";
    }
        // fall through: ready stages advance within the same update.
    case STREAMSTAGE_STREAMHEADER:
        meStreamStage = STREAMSTAGE_STREAMHEADER;
        if (!StreamHeaderFunc()) break;
        // fall through
    case STREAMSTAGE_STREAMDEBUGDATA:
        meStreamStage = STREAMSTAGE_STREAMDEBUGDATA;
        if (!StreamDebugDataFunc()) break;
        // fall through
    case STREAMSTAGE_STREAMENTRYLIST:
        meStreamStage = STREAMSTAGE_STREAMENTRYLIST;
        if (!StreamEntryListFunc(lpOutput)) break;
        // fall through
    case STREAMSTAGE_WAITFORALLOCATE:
        meStreamStage = STREAMSTAGE_WAITFORALLOCATE;
        break;
    case STREAMSTAGE_STREAMDATA: {
        meStreamStage = STREAMSTAGE_STREAMDATA;
        if (!mCurrentBundle.IsCompressed()) {
            if (!StreamDataFunc(lpOutput)) break;
        } else {




















































































            CGS_ASSERT_STREAM_AT(mCurrentBundle.IsMainMemOptimised() && mCurrentBundle.IsGraphicsMemOptimised(),
                "Compressed data must be main and graphics mem optmised to use with decompression job\n",
                CGS_ARTIST_BUNDLE_LOADER_FILE, 857);
            if (!StreamCompressedDataAsJobFunc(lpOutput)) break;
        }



    }
        // fall through
    case STREAMSTAGE_CLOSESTREAM:
        meStreamStage = STREAMSTAGE_CLOSESTREAM;
        if (mQueuedLoads.GetLength() == 0) CheckForLoads(lpOutput);
        StreamClose(lpOutput);
        // fall through
    case STREAMSTAGE_STREAMDONE:
        meStreamStage = STREAMSTAGE_STREAMDONE;
        if (mQueuedLoads.GetLength() == 0) CheckForLoads(lpOutput);
        if (mAllocationResponse.miPoolId >= 0) {
            if (!StreamDoneFunc(lpOutput)) break;
        } else {
            meStreamStage = STREAMSTAGE_LOADDONE;
            break;
        }
        // fall through
    case STREAMSTAGE_FIXUP:
        meStreamStage = STREAMSTAGE_FIXUP;
        if (mQueuedLoads.GetLength() == 0) CheckForLoads(lpOutput);
        break;
    case STREAMSTAGE_LOADDONE:
        if (mLoadRequest.mbLiveUpdateReplace)
            mLoadRequest.SetPoolId(mAllocationResponse.miPoolId);   // DWARF: BundleLoaderEvent::SetPoolId
        PostLoadFinishedEvent(lpOutput, &mLoadRequest, mAllocationResponse.mbFailed
            ? Events::LoadBundleResponse::E_RESULT_OUT_OF_MEMORY : Events::LoadBundleResponse::E_RESULT_SUCCESS);
        meStreamStage = STREAMSTAGE_IDLE;
        break;
    case STREAMSTAGE_COUNT:

























































        CGS_FAIL_AT("Should never happen.", CGS_ARTIST_BUNDLE_LOADER_FILE, 949);
        break;
    default:
        break;
    }
    if (_miStreamUpdate > -1)
        CgsDev::PerfMonCpu::StopMonitor(_miStreamUpdate);
}
bool BundleLoaderModule::StreamIdleFunc(void* lpOutputBuffer)
{


















    CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_BUNDLE_LOADER_FILE, 977);
    BundleLoaderIO::OutputBuffer* lpOutput = static_cast<BundleLoaderIO::OutputBuffer*>(lpOutputBuffer);
    mLoadRequestQueue.Tick(1);
    mUnloadRequestQueue.Tick(1);
    if (CheckForUnloads(lpOutput))
        return false;
    // ARTIST @0x82900F4C tests the queue length before popping (DWARF local lNextLoad, cpp:968).
    if (mQueuedLoads.GetLength() > 0)
    {
        RunningLoad lNextLoad;
        mQueuedLoads.Pop(&lNextLoad);
        mLoadRequest = lNextLoad.mLoadRequest;
        return true;
    }
    return CheckForLoads(lpOutput);
}
bool BundleLoaderModule::StreamHeaderFunc() // 829042A0
{
    // DWARF (DecFIGS CgsSystemUnity CU) lists no stream local: ARTIST re-reads the stream's device
    // for the Read (lwzx @0x829042E0) after the validity test (@0x829042BC).
    if (!maStreams[miCurrentStream].IsValid())
        return false;
    miHeaderPos += maStreams[miCurrentStream].Read(sizeof(BundleV2) - miHeaderPos, mpcHeaderBuffer + miHeaderPos);
    if (miHeaderPos != sizeof(BundleV2))
        return false;






























    CGS_ASSERT_STREAM_AT(std::memcmp(mpcHeaderBuffer, "bnd2", 4) == 0, mLoadRequest.GetFileName() << " was an invalid bundle\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 1032);
    ProcessBundleHeader();
    return true;
}










// @ 0x829043A0 -- read the bundle's debug data (when it has any and a buffer was given) up to the
// resource entries. The DWARF (DecFIGS CgsSystemUnity CU) puts liRequiredBufferSize (cpp:1030) in
// the outer block and liDebugDataOffset (1036) / liResourceEntriesOffset (1052) in the inner one;
// at ARTIST's +25 they land on 1055 / 1061 / 1077. ARTIST compares them signed (cmpw @0x829043DC,
// 0x829043E8, 0x82904460) and re-reads the entries offset for the second read (@0x8290443C).
bool BundleLoaderModule::StreamDebugDataFunc() // 829043A0
{
    if (mCurrentBundle.ContainsDebugData() && mpcDebugDataBuffer)
    {
        int32_t liRequiredBufferSize = mCurrentBundle.muResourceEntriesOffset - mCurrentBundle.muDebugDataOffset;
        if (miDebugBufferSize >= liRequiredBufferSize)
        {



            int32_t liDebugDataOffset = mCurrentBundle.muDebugDataOffset;
            if (miHeaderPos < liDebugDataOffset)
            {
                miHeaderPos += maStreams[miCurrentStream].Read(liDebugDataOffset - miHeaderPos, 0);
                if (miHeaderPos < liDebugDataOffset)
                    return false;
            }









            int32_t liResourceEntriesOffset = mCurrentBundle.muResourceEntriesOffset;
            miHeaderPos += maStreams[miCurrentStream].Read(liResourceEntriesOffset - miHeaderPos, mpcDebugDataBuffer + (miHeaderPos - liDebugDataOffset));
            if (miHeaderPos < liResourceEntriesOffset)
                return false;
        }
    }
    return true;
}

















// @ 0x82904478 -- read up to the entry list, then the entry list itself into the header buffer.
// The DWARF (DecFIGS CgsSystemUnity CU) names the two int32_t locals liResourceEntriesOffset
// (DecFIGS cpp:1088) and liResourceDataOffset (cpp:1104); ARTIST's lines are DecFIGS + 25 here
// (its streamed assert sits on 1132, li r5,0x46C @0x829045B8), so they land on 1113 and 1129.
// ARTIST compares them signed (cmpw @0x82904494 / 0x829044E4 / 0x82904628), streams the
// bundle name through BundleLoaderEvent::GetFileName (DWARF CgsResourceIOEvents.h:74) and times
// only the entry-list read with _miStreamEntryCopy (registered as "    Entry MemCpy" by
// ResourceModule::Construct @0x82906474), guarded as `> -1` (cmpwi -1 / ble @0x829045D4).
bool BundleLoaderModule::StreamEntryListFunc(void* lpOutputBuffer) // 82904478
{

    int32_t liResourceEntriesOffset = mCurrentBundle.muResourceEntriesOffset;
    if (miHeaderPos < liResourceEntriesOffset)
    {
        miHeaderPos += maStreams[miCurrentStream].Read(liResourceEntriesOffset - miHeaderPos, 0);
        if (miHeaderPos < liResourceEntriesOffset)
            return false;
    }









    int32_t liResourceDataOffset = mCurrentBundle.mauResourceDataOffset[0];


    CGS_ASSERT_STREAM_AT(liResourceDataOffset - liResourceEntriesOffset <= miBundleHeaderBufferSize,
        "Bundle " << mLoadRequest.GetFileName() << " entry list will not fit in header buffer - need "
        << (liResourceDataOffset - liResourceEntriesOffset) << " bytes\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 1132);
    if (_miStreamEntryCopy > -1)
        CgsDev::PerfMonCpu::StartMonitor(_miStreamEntryCopy);
    miHeaderPos += maStreams[miCurrentStream].Read(liResourceDataOffset - miHeaderPos, mpcHeaderBuffer + miHeaderPos - liResourceEntriesOffset);
    if (_miStreamEntryCopy > -1)
        CgsDev::PerfMonCpu::StopMonitor(_miStreamEntryCopy);
    if (miHeaderPos < liResourceDataOffset)
        return false;
    ProcessBundleEntryList(lpOutputBuffer);
    return true;
}
bool BundleLoaderModule::StreamCompressedDataAsJobFunc(void* lpOutputBuffer)
{
    // ARTIST82900FA0..829013F4. Copy at most one 512-KiB batch into the
    // secondary buffer, whose lifetime extends until its inflate job completes.
    BundleLoaderIO::OutputBuffer* lpOutput = static_cast<BundleLoaderIO::OutputBuffer*>(lpOutputBuffer);
    CgsFileSystem::ReadStream& lrStream = maStreams[miCurrentStream];
    if ((lrStream.IsBufferComplete() || (mbStreamJobStarted && mbOnLastStreamJob))
        && mQueuedLoads.GetLength() == 0)
        CheckForLoads(lpOutput);

    if (mbStreamJobStarted)
    {
        if (!mDecompressionJobInterface.WaitForFlushJobs(false))
            return false;
        mbStreamJobStarted = false;
        if (mbOnLastStreamJob)
        {
            mDecompressionJobInterface.EndStream();
            return true;
        }
    }
    SendPartialFixupRequest(lpOutput);
    u32 luCopied = 0;
    while (lrStream.GetAmountOfDataInBuffer() != 0)
    {
        const u64 luBegin = lrStream.Tell();
        u64 luPosition = luBegin;
        lrStream.StartAsyncRead(&mpDecompressionStreamStart, &muDecompressionStreamSize);
        u32 luAvailable = muDecompressionStreamSize;
        while (luAvailable != 0 && luCopied < KU_SECONDARY_STREAM_BUFFER_SIZE)
        {
            const BundleV2::ResourceEntry& lrEntry = mAllocationResponse.mpEntries[miCurrentResource];
            const u64 luDesired = static_cast<u64>(lrEntry.mauDiskOffset[miCurrentMemoryType])
                                + mCurrentBundle.mauResourceDataOffset[miCurrentMemoryType];
            if (luDesired > luPosition)
            {
                const u32 luSkip = static_cast<u32>((luDesired - luPosition < luAvailable)
                    ? luDesired - luPosition : luAvailable);
                luPosition += luSkip;
                luAvailable -= luSkip;
                continue;
            }
            const u32 luRemaining = lrEntry.GetDiskSize(miCurrentMemoryType) - miCurrentResourcePosition;
            u32 luAmount = luRemaining < luAvailable ? luRemaining : luAvailable;
            if (luAmount > KU_SECONDARY_STREAM_BUFFER_SIZE - luCopied)
                luAmount = KU_SECONDARY_STREAM_BUFFER_SIZE - luCopied;
            void* lpCopy = mpcSecondaryStreamBuffer + luCopied;
            std::memcpy(lpCopy, static_cast<const char*>(mpDecompressionStreamStart)
                + static_cast<size_t>(luPosition - luBegin), luAmount);
            mDecompressionJobInterface.AppendToEntry(lpCopy, luAmount);
            luCopied = (luCopied + luAmount + 15) & ~15u;
            if (luAmount == luRemaining)
            {
                mDecompressionJobInterface.FinishEntry();
                if (!MoveToNextResource())
                {
                    mbOnLastStreamJob = true;
                    // ARTIST8290130C skips the final cursor increment: these
                    // copied bytes remain in the ring until the stream closes.
                    break;
                }
                const BundleV2::ResourceEntry& lrNext = mAllocationResponse.mpEntries[miCurrentResource];
                mDecompressionJobInterface.CreateEntry(
                    mAllocationResponse.mpResources[miCurrentResource].m_baseResources[miCurrentMemoryType],
                    lrNext.GetUncompressedSize(miCurrentMemoryType));
            }
            else
                miCurrentResourcePosition += luAmount;
            luPosition += luAmount;
            luAvailable -= luAmount;
        }
        lrStream.StopAsyncRead(static_cast<u32>(luPosition - luBegin));
        mbStreamJobStarted = mDecompressionJobInterface.RunFlushJobs();
        if (mbStreamJobStarted)
            break;









































































































































































































































































































        CGS_ASSERT_STREAM(!mbOnLastStreamJob, "Should never finish the last resource without any data to stream!");
    }
    return false;
}
bool BundleLoaderModule::StreamDoneFunc(BundleLoaderIO::OutputBuffer* lpOutput) // 828FB178
{
    if (!mAllocationResponse.mbFailed)
    {




















        Events::FixUpAndResolveResourceListRequest lRequest;
        lRequest.Construct(0, mAllocationResponse.miPoolId, mAllocationResponse.mListId,
                           miNextFixUpRequestIndex, mAllocationResponse.miNumEntries - miNextFixUpRequestIndex, true,
                           mAllocationRequest.mbLiveUpdateReplace);
        CGS_ASSERT_AT(lpOutput, "lpOutput", CGS_ARTIST_BUNDLE_LOADER_FILE, 1544);
        BundleLoaderIO::OutputBuffer::PoolSendQueue* lpQueue = lpOutput->GetPool();
        lpQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest), 18, sizeof(lRequest));
        return true;
    }
    meStreamStage = STREAMSTAGE_LOADDONE;
    return false;
}
bool BundleLoaderModule::StreamClose(void* lpOutputBuffer) // 828FB260
{












    // DWARF: lCloseStreamRequest (cpp:1544) is built before the output-buffer check; ARTIST stores it
    // @0x828FB27C..0x828FB29C, ahead of the null test of the buffer.
    Events::CloseReadStreamRequest lCloseStreamRequest;
    lCloseStreamRequest.Construct(&mReceiverQueue, miCurrentStream, maStreams[miCurrentStream]);
    CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_BUNDLE_LOADER_FILE, 1574);
    const bool lbAdded = static_cast<BundleLoaderIO::OutputBuffer*>(lpOutputBuffer)->GetStreamRequestQueue()->CloseReadStream(
        lCloseStreamRequest);
    maStreams[miCurrentStream] = 0;
    return lbAdded;
}
bool BundleLoaderModule::CheckForUnloads(BundleLoaderIO::OutputBuffer* lpOutputBuffer) // 828FB308
{
    // DWARF CgsBundleLoaderModule.cpp:1671..1739. The queue is drained with the inlined Pop (0x828FB3A0..0x828FB3F0),
    // the name is StrnCpy'd (0x828FB42C, line 55) and upper-cased (0x828FB4B0), "Unloading <name>" is logged when the
    // global message filter bit is set (0x828FB4B8), and the list id is GetBundleResourceListId (bit 63 set, 0x828FB52C..0x828FB534).
    if (mUnloadRequestQueue.GetLength() > 0) {
        Events::UnloadBundleRequest lUnloadRequest;
        while (mUnloadRequestQueue.Pop(&lUnloadRequest)) {
            char lacFNameUppr[256];
            CgsCore::StrnCpy(lacFNameUppr, lUnloadRequest.GetFileName(), sizeof(lacFNameUppr));
            rw::core::stdc::StringToUpperCase(lacFNameUppr, lacFNameUppr);
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Unloading " << lUnloadRequest.GetFileName() << "\n";   // 0x828FB4EC: the request's own name, not the upper-cased copy
            ID lid;
            lid.Construct(lacFNameUppr);
            lid.SetHash(lid.GetHash() | 0x8000000000000000ull);
            s32 liIndex = 0;
            while (liIndex < miMaxLoadedBundles) {
                if (mpLoadedBundles[liIndex].miPoolId == lUnloadRequest.GetPoolId() && mpLoadedBundles[liIndex].mResourceId == lid)
                    break;
                ++liIndex;
            }
            if (liIndex != miMaxLoadedBundles) {
                if (mpLoadedBundles[liIndex].miRefCount == 1) {
                    Events::UnloadResourceListRequest lRequest;
                    lRequest.Construct(0, liIndex, lUnloadRequest.GetPoolId());
                    lRequest.mListId = lid;
                    // ARTIST 0x828FB5C4..0x828FB5D4: GetPool, then the three-argument AddEvent(event, 0x14, 0x18) called directly
                    // (the typed AddEvent<T> template would be emitted as its own function); the event is the Event-derived request.
                    lpOutputBuffer->GetPool()->AddEvent(
                        reinterpret_cast<const CgsModule::Event*>(&lRequest), 20, sizeof(lRequest));
                    --miNumLoadedBundles;
                    mpLoadedBundles[liIndex].miPoolId = -1;
                }
                --mpLoadedBundles[liIndex].miRefCount;
                Events::UnloadBundleResponse lResponse;
                lResponse.Construct(lUnloadRequest.GetUser(), lUnloadRequest.GetEventId(), lUnloadRequest.GetFileName(),
                                    lUnloadRequest.GetPoolId(), false);
                lpOutputBuffer->GetUnloadBundleResponseQueue()->AddEvent(lResponse);
            } else {
                CGS_FAIL_STREAM_AT("Could not find bundle " << lacFNameUppr << " in pool " << lUnloadRequest.GetPoolId() << " to unload\n",
                                   CGS_ARTIST_BUNDLE_LOADER_FILE, 1755);
            }
        }
        return true;
    }
    return false;
}
void BundleLoaderModule::SendPartialFixupRequest(BundleLoaderIO::OutputBuffer* lpOutputBuffer) // 828FBFC0
{
    if (mAllocationResponse.mbFailed)
        return;
    s32 liCount = miMaxPartialFixups;
    if (liCount <= 0)
        return;

    const s32 liLastIndex =
        miCurrentMemoryType > 0 ? mAllocationResponse.miNumEntries - 1 : miCurrentResource - 1;
    const s32 liAvailable = liLastIndex - miNextFixUpRequestIndex + 1;
    if (liCount >= liAvailable)
        liCount = liAvailable;
    if (liCount <= 0)
        return;
















































































































































































    Events::FixUpAndResolveResourceListRequest lRequest;
    lRequest.Construct(0, mAllocationResponse.miPoolId, mAllocationResponse.mListId,
                       miNextFixUpRequestIndex, liCount, false,
                       mAllocationRequest.mbLiveUpdateReplace);
    CGS_ASSERT_AT(lpOutputBuffer, "lpOutputBuffer", CGS_ARTIST_BUNDLE_LOADER_FILE, 1969);
    BundleLoaderIO::OutputBuffer::PoolSendQueue* lpQueue = lpOutputBuffer->GetPool();
    lpQueue->AddEvent(
        reinterpret_cast<const CgsModule::Event*>(&lRequest), 18, sizeof(lRequest));
    miNextFixUpRequestIndex += liCount;
}

    s32 BundleLoaderModule::_miUpdatePerfMon = -1;
    s32 BundleLoaderModule::_miStreamUpdate = -1;
    s32 BundleLoaderModule::_miStreamEntryCopy = -1;
    s32 BundleLoaderModule::_miStreamDataCopy = -1;
    s32 BundleLoaderModule::_miTraceStreamUpdate_StreamHeader = -1;
    s32 BundleLoaderModule::_miTraceStreamUpdate_StreamEntries = -1;
    s32 BundleLoaderModule::_miTraceStreamUpdate_StreamData = -1;


void BundleLoaderModule::ProcessBundleLoadRequests(
    const BundleLoaderIO::InputBuffer_Update* lpInput, BundleLoaderIO::OutputBuffer*)
{
    // ARTIST828E2A10..828E2BAC; the export is missing, so constants and
    // case-sensitive string tests are read from the instructions and image.
    // DecFIGS CgsBundleLoaderModule.cpp:402..436 locals: lpInputBuffer_Update, liIndex and one
    // lBundleRequest reference per loop. ARTIST re-asks the input buffer for the queue in each
    // loop test and body (0x828E2A2C, 0x828E2A5C, 0x828E2ADC) and passes the priority straight to Push.
    const BundleLoaderIO::InputBuffer_Update* lpInputBuffer_Update = lpInput;
    s32 liIndex;
    for (liIndex = 0; liIndex < lpInputBuffer_Update->GetLoadBundleRequestQueue()->GetLength(); ++liIndex) {
        const Events::LoadBundleRequest& lBundleRequest = lpInputBuffer_Update->GetLoadBundleRequestQueue()->GetEvent(liIndex);
        if (std::strstr(lBundleRequest.macFileName, "TRK_")) {
            if (std::strstr(lBundleRequest.macFileName, "Prop"))
                mLoadRequestQueue.Push(&lBundleRequest, 1000);
            else
                mLoadRequestQueue.Push(&lBundleRequest, 2000);
        } else if (std::strstr(lBundleRequest.macFileName, "GuiApt\\SaveLoadComponent.bundle")) {
            mLoadRequestQueue.Push(&lBundleRequest, 2500);
        } else {
            mLoadRequestQueue.Push(&lBundleRequest, 0);
        }
    }
    for (liIndex = 0; liIndex < lpInputBuffer_Update->GetUnloadBundleRequestQueue()->GetLength(); ++liIndex) {
        const Events::UnloadBundleRequest& lBundleRequest = lpInputBuffer_Update->GetUnloadBundleRequestQueue()->GetEvent(liIndex);
        mUnloadRequestQueue.Push(&lBundleRequest, 0);
    }
}



















bool BundleLoaderModule::CheckForLoads(BundleLoaderIO::OutputBuffer* lpOutputBuffer) // 828FB758
{
    // DWARF CgsBundleLoaderModule.cpp:1751..1925; ARTIST 0x828FB758..0x828FBFB8. The body is the console's own: the next
    // stream's busy flag and the queue length gate the whole pass (0x828FB770..0x828FB788, both to the shared `return false`
    // at 0x828FBAFC), already-loaded bundles get their reference count raised (0x828FB96C..0x828FBAF8), the first bundle that
    // is not resident is opened on the next stream (0x828FBB08..0x828FBFA4).
    if (!mabStreamBuffersUsed[1 - miCurrentStream] && mLoadRequestQueue.GetLength() > 0)
    {
        Events::LoadBundleRequest lNextLoadRequest;
        Events::OpenReadStreamRequest lRequest;
        while (mLoadRequestQueue.GetLength() > 0)
        {
            char lacFNameUppr[256];
            ID lid;
            s32 liIndex;
            mLoadRequestQueue.Peek(&lNextLoadRequest);
            CgsCore::StrnCpy(lacFNameUppr, lNextLoadRequest.GetFileName(), sizeof(lacFNameUppr));
            rw::core::stdc::StringToUpperCase(lacFNameUppr, lacFNameUppr);
            lid.Construct(lacFNameUppr);   // plain HashString result, no bit 63 (ARTIST 0x828FB908: r3 compared with cmpld at 0x828FB934)
            for (liIndex = 0; liIndex < miMaxLoadedBundles; ++liIndex)
            {
                if (mpLoadedBundles[liIndex].miPoolId == lNextLoadRequest.GetPoolId() && mpLoadedBundles[liIndex].mResourceId == lid)
                    break;
            }
            if (liIndex < miMaxLoadedBundles)
            {
                if (CgsDev::Message::gxMessageFilterFlags & 1)   // 0x828FB96C
                    *CgsDev::Log::gpDebugPrint << "Increasing ref count on bundle " << lNextLoadRequest.GetFileName()
                                               << " in slot " << liIndex << "\n";   // strings 0x820FBA28 / 0x820FBA48 / 0x82001CC4
                ++mpLoadedBundles[liIndex].miRefCount;
                PostLoadFinishedEvent(lpOutputBuffer, &lNextLoadRequest, Events::LoadBundleResponse::E_RESULT_SUCCESS);
                mLoadRequestQueue.Pop(&lNextLoadRequest);
            }
            else
            {
                u32 luNumBufferSlots = miStreamBufferSize / 0x100000;   // srawi 20 / addze 0x828FBB14..B18
                if (!mbForceUpperCaseFileNames)
                {
                    lRequest.Construct(&mReceiverQueue, 1 - miCurrentStream);
                    lRequest.SetFileName(lNextLoadRequest.GetFileName());
                    lRequest.SetBufferSize(miStreamBufferSize);
                    lRequest.SetBuffer(mapcStreamBuffers[1 - miCurrentStream]);
                    lRequest.SetUseHDCache(lNextLoadRequest.GetUseHDCache());
                    lRequest.SetNumBlocks(luNumBufferSlots);
                    lRequest.SetHighPriority(25);
                    lRequest.SetNormalPriority(25);
                }
                else
                {
                    CgsCore::StrnCpy(lacFNameUppr, lNextLoadRequest.GetFileName(), sizeof(lacFNameUppr));
                    s32 liIndex = 0;
                    char* lpcDriveEnd = 0;
                    while (lacFNameUppr[liIndex] != 0)
                    {
                        if (lacFNameUppr[liIndex] == ':')
                        {
                            lpcDriveEnd = &lacFNameUppr[liIndex];
                            break;
                        }
                        ++liIndex;
                    }
                    if (lpcDriveEnd == 0)
                        lpcDriveEnd = lacFNameUppr;
                    while (*lpcDriveEnd != 0)
                    {
                        if (*lpcDriveEnd >= 'a' && *lpcDriveEnd <= 'z')
                            *lpcDriveEnd -= 0x20;
                        ++lpcDriveEnd;
                    }
                    lRequest.Construct(&mReceiverQueue, 1 - miCurrentStream);
                    lRequest.SetFileName(lacFNameUppr);
                    lRequest.SetBufferSize(miStreamBufferSize);
                    lRequest.SetBuffer(mapcStreamBuffers[1 - miCurrentStream]);
                    lRequest.SetUseHDCache(lNextLoadRequest.GetUseHDCache());
                    lRequest.SetNumBlocks(luNumBufferSlots);
                    lRequest.SetHighPriority(25);
                    lRequest.SetNormalPriority(25);
                }
                if (meStreamStage == STREAMSTAGE_IDLE)
                {
                    if (CgsDev::Message::gxMessageFilterFlags & 1)   // 0x828FBCF0
                        *CgsDev::Log::gpDebugPrint << "Opening bundle " << lNextLoadRequest.GetFileName() << " on stream " << miCurrentStream << "\n";
                    mLoadRequestQueue.Pop(&lNextLoadRequest);
                    mLoadRequest = lNextLoadRequest;
                }
                else
                {
                    if (rw::core::stdc::StringNoCaseCompare(lNextLoadRequest.GetFileName(), mLoadRequest.GetFileName()) == 0)
                        return false;
                    if (CgsDev::Message::gxMessageFilterFlags & 1)   // 0x828FBE24
                        *CgsDev::Log::gpDebugPrint << "Opening bundle in advance " << lNextLoadRequest.GetFileName() << " on stream " << miCurrentStream << "\n";
                    RunningLoad lRunningLoad;
                    mLoadRequestQueue.Pop(&lNextLoadRequest);
                    lRunningLoad.mLoadRequest = lNextLoadRequest;
                    mQueuedLoads.Push(&lRunningLoad);
                }
                CGS_ASSERT_STREAM_AT(!mabStreamBuffersUsed[1 - miCurrentStream], "Attempting to open stream with buffer that's already in use\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 1922);
                mabStreamBuffersUsed[1 - miCurrentStream] = true;
                // ResourceRequestQueue<256>::OpenReadStream (DWARF CgsResourceRequestQueue.h:262; the tree's header lacks the builder):
                // ARTIST 0x828FBF88..0x828FBF98 queues the request under EVENT_OPENREADSTREAM (16) with size 0xA0; the cast is the
                // builder's own Event view of the request, as CloseReadStream does in CgsResourceRequestQueue.h:127.
                lpOutputBuffer->GetStreamRequestQueue()->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lRequest), ResourceIO::EVENT_OPENREADSTREAM, sizeof(lRequest));
                miHeaderPos = 0;
                maStreams[1 - miCurrentStream] = 0;
                return true;
            }
        }
    }
    return false;
}


bool BundleLoaderModule::MoveToFirstResource() // 828D7DA8
{
    if (mAllocationResponse.mbFailed)
        return false;
    miCurrentResourcePosition = 0;
    miCurrentResource = 0;
    miCurrentMemoryType = 0;
    // DWARF local liResourceMemSize (int32_t, cpp:1647): ARTIST tests it signed (cmpwi @0x828D7DFC)
    // and re-reads miCurrentResource for the needs flag after the call (@0x828D7E08).
    int32_t liResourceMemSize =
        mAllocationResponse.mpEntries[miCurrentResource].GetDiskSize(miCurrentMemoryType);
    if (liResourceMemSize != 0 && mAllocationResponse.mpNeeds[miCurrentResource])
        return true;
    return MoveToNextResource();
}


bool BundleLoaderModule::MoveToNextResource() // 828D7CE0
{
    // DWARF CgsBundleLoaderModule.cpp:1567..:1571 (lpEntries, lpNeeds, liCurrentResource, liCurrentMemoryType, liNumEntries) and
    // :1601 (liResourceMemSize). ARTIST copies all five fields into registers on entry (0x828D7D00..0x828D7D10: 0x270, 0x274,
    // 0x64c, 0x650, 0x648) and writes only the two cursor words and the position back on success (0x828D7D80..0x828D7D8C).
    const BundleV2::ResourceEntry* lpEntries = mAllocationResponse.mpEntries;
    const bool* lpNeeds = mAllocationResponse.mpNeeds;
    s32 liCurrentResource = miCurrentResource;
    s32 liCurrentMemoryType = miCurrentMemoryType;
    s32 liNumEntries = mAllocationResponse.miNumEntries;
    s32 liResourceMemSize;
    for (;;) {
        ++liCurrentResource;
        if (liCurrentResource >= liNumEntries) {
            ++liCurrentMemoryType;
            liCurrentResource = 0;
            if (liCurrentMemoryType >= static_cast<s32>(BundleV2::E_MEMTYPE_NUMTYPES))
                return false;
        }
        liResourceMemSize = lpEntries[liCurrentResource].GetDiskSize(liCurrentMemoryType);
        if (liResourceMemSize != 0 && lpNeeds[liCurrentResource]) {
            miCurrentResource = liCurrentResource;
            miCurrentMemoryType = liCurrentMemoryType;
            miCurrentResourcePosition = 0;
            return true;
        }
    }
}
bool BundleLoaderModule::StreamDataFunc(BundleLoaderIO::OutputBuffer* /*lpOutput*/) // 82904648
{
    // DWARF CgsBundleLoaderModule.cpp:1136..:1160 (luOffset, luRemaining, lpData, liAvailableData, luRead, luToSkip, luSkipped).
    // ARTIST re-fetches the current stream from maStreams for every call (0x82904658, 0x829046B4, 0x829046F4, 0x82904728,
    // 0x829047D0) and compares the available byte count signed (cmpwi at 0x8290466C / 0x82904848).
    u32 luOffset;
    u32 luRemaining;
    void* lpData;
    s32 liAvailableData;
    u32 luRead;
    u32 luToSkip;
    u32 luSkipped;
    while ((liAvailableData = maStreams[miCurrentStream].GetAmountOfDataInBuffer()) > 0) {
        // 0x82904688..0x829046C8: the wanted offset is the entry's disk offset plus the bundle's data offset for the memory type.
        luOffset = mAllocationResponse.mpEntries[miCurrentResource].mauDiskOffset[miCurrentMemoryType]
                 + mCurrentBundle.mauResourceDataOffset[miCurrentMemoryType];
        if (luOffset > static_cast<u32>(maStreams[miCurrentStream].Tell())) {
            luToSkip = luOffset - maStreams[miCurrentStream].Tell();
            if (_miStreamDataCopy > -1)
                CgsDev::PerfMonCpu::StartMonitor(_miStreamDataCopy);   // 82F33FE0, 0x82904720
            luSkipped = maStreams[miCurrentStream].Read(luToSkip, 0);
            if (_miStreamDataCopy > -1)
                CgsDev::PerfMonCpu::StopMonitor(_miStreamDataCopy);    // 0x82904748
        } else {
            luRemaining = mAllocationResponse.mpEntries[miCurrentResource].GetDiskSize(miCurrentMemoryType)
                        - miCurrentResourcePosition;
            lpData = static_cast<u8*>(
                mAllocationResponse.mpResources[miCurrentResource].m_baseResources[miCurrentMemoryType])
                + miCurrentResourcePosition;
            if (_miStreamDataCopy > -1)
                CgsDev::PerfMonCpu::StartMonitor(_miStreamDataCopy);   // 0x829047CC
            luRead = maStreams[miCurrentStream].Read(luRemaining, lpData);
            if (_miStreamDataCopy > -1)
                CgsDev::PerfMonCpu::StopMonitor(_miStreamDataCopy);    // 0x829047FC
            if (luRead == luRemaining) {
                if (!MoveToNextResource())
                    return true;
            } else
                miCurrentResourcePosition += luRead;
        }
    }
    return false;
}

// BundleLoaderModule::RecordPostUpdateEvents is header-inline (CgsResourceBundleLoaderModule.h).
}

#undef CGS_ARTIST_BUNDLE_LOADER_FILE
