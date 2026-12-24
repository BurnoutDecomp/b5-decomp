#include "GameShared/GameClasses/System/Resource/CgsResourceBundleLoaderModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"  // PoolModule::GetPool (resolve poolId)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                  // [stream] trace
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/System/Timer/CgsTimeUtils.h"   // CgsSystem::GetSystemTimerBaseTime

// Bundle loader lifetime and native adapters. ResourceModule drives the staged
// protocol in CgsBundleLoaderModule.cpp with allocator-backed stream buffers.
#define CGS_ARTIST_BUNDLE_LOADER_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsBundleLoaderModule.cpp"

namespace CgsResource
{
    // @ 0x828E2678 - resumable prepare stage machine: free every stream slot, clear the
    // receiver + load/unload queues, then bring up the base module.
    bool BundleLoaderModule::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_STAGE_START:
            mePrepareStage = E_STAGE_START;
            maStreams[0] = 0;
            maStreams[1] = 0;
            meStreamStage = STREAMSTAGE_IDLE;
            miNumLoadedBundles = 0;
            for (s32 li = 0; li < miMaxLoadedBundles; ++li)
            {
                mpLoadedBundles[li].miPoolId = -1;
                mpLoadedBundles[li].miRefCount = 0;
            }
            mReceiverQueue.Clear();
            mLoadRequestQueue.Clear();
            mUnloadRequestQueue.Clear();
            // fall through
        case E_STAGE_RUNNING:
            mePrepareStage = E_STAGE_RUNNING;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;
            // fall through
        case E_STAGE_DONE:
            meReleaseStage = E_STAGE_START;
            mePrepareStage = E_STAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 195);
            return false;
        }
    }

    // @ 0x828E27A0 - resumable release stage machine: clear the receiver queue, then tear
    // down the base module.
    bool BundleLoaderModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_STAGE_START:
            meReleaseStage = E_STAGE_START;
            mReceiverQueue.Clear();
            // fall through
        case E_STAGE_RUNNING:
            meReleaseStage = E_STAGE_RUNNING;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_STAGE_DONE:
            mePrepareStage = E_STAGE_START;
            meReleaseStage = E_STAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 243);
            return false;
        }
    }

    // @ 0x828E2850 - clear the receiver queue and tear down the base module.
    void BundleLoaderModule::Destruct()
    {
        mReceiverQueue.Clear();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // @ 0x828EBAF8 (DWARF CgsBundleLoaderModule.cpp:72).
    void BundleLoaderModule::Construct(const InitOptions* lpOptions,
                                      rw::IResourceAllocator* lpAllocator,
                                      rw::IResourceAllocator* lpDebugAllocator)
    {
        CgsModule::ModuleSingleBuffered::Construct();
        mReceiverQueue.Construct();
        mLoadRequestQueue.Construct();
        mUnloadRequestQueue.Construct();

        mePrepareStage = E_STAGE_START;
        meReleaseStage = E_STAGE_DONE;
        miBundleHeaderBufferSize = lpOptions->miBundleHeaderBufferSize;
        miDebugBufferSize = lpOptions->miDebugDataBufferSize;
        miStreamBufferSize = lpOptions->miStreamBufferSize;
        miMaxBundles = lpOptions->miMaxBundles;
        miMaxResourcesPerBundle = lpOptions->miMaxResourcesPerBundle;
        miMaxLoadedBundles = lpOptions->miMaxBundles;
        mbForceUpperCaseFileNames = lpOptions->mbForceUpperCaseFileNames;
        miCurrentStream = 0;

        u32 luRequiredJobBufferSize = sizeof(CompressedData) * miMaxResourcesPerBundle;
        mpJobEntryBuffer = lpAllocator->AllocateMemoryResource(luRequiredJobBufferSize, 128, 0);
        mapcStreamBuffers[0] = static_cast<char*>(lpAllocator->AllocateMemoryResource(miStreamBufferSize, 128, 0));
        mapcStreamBuffers[1] = static_cast<char*>(lpAllocator->AllocateMemoryResource(miStreamBufferSize, 128, 0));
        mpcSecondaryStreamBuffer = static_cast<char*>(lpAllocator->AllocateMemoryResource(KU_SECONDARY_STREAM_BUFFER_SIZE, 128, 0));
        mpcHeaderBuffer = static_cast<char*>(lpAllocator->AllocateMemoryResource(miBundleHeaderBufferSize, 16, 0));
        mpNeeds = static_cast<bool*>(lpAllocator->AllocateMemoryResource(sizeof(bool) * miMaxResourcesPerBundle, 16, 0));
        mpResources = static_cast<SmallResource*>(lpAllocator->AllocateMemoryResource(sizeof(SmallResource) * miMaxResourcesPerBundle, 16, 0));
        mpLoadedBundles = static_cast<LoadedBundleData*>(lpAllocator->AllocateMemoryResource(sizeof(LoadedBundleData) * miMaxLoadedBundles, 16, 0));
        mabStreamBuffersUsed[0] = false;
        mabStreamBuffersUsed[1] = false;

        if (miDebugBufferSize > 0 && lpDebugAllocator)
            mpcDebugDataBuffer = static_cast<char*>(lpDebugAllocator->AllocateMemoryResource(miDebugBufferSize, 16, 0));
        else
            mpcDebugDataBuffer = 0;

        mStreamJobData.mpTargets = static_cast<StreamDistributeTargetEntry*>(mpJobEntryBuffer);
        mDecompressionJobInterface.Construct(CgsSystem::JobManager(), static_cast<CompressedData*>(mpJobEntryBuffer),
                                             miMaxResourcesPerBundle);

        CGS_ASSERT_STREAM_AT(mpcHeaderBuffer && mpNeeds && mpResources && mpLoadedBundles,
                             "Ran out of memory allocating bundle loader\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 120);
        CGS_ASSERT_STREAM_AT(mapcStreamBuffers[0], "Ran out of memory allocating stream buffer 0\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 121);
        CGS_ASSERT_STREAM_AT(mapcStreamBuffers[1], "Ran out of memory allocating stream buffer 1\n", CGS_ARTIST_BUNDLE_LOADER_FILE, 122);

        mPoolReceiveQueueCache.Construct();
        mQueuedLoads.Construct();
        mbIsNewModule = true;
        miMaxPartialFixups = 60;
        muTimerTrace = CgsSystem::GetSystemTimerBaseTime();
    }
    void BundleLoaderModule::Update(CgsModule::IOBufferStack*, CgsModule::IOBufferStack*,
        const BundleLoaderIO::InputBuffer_Update* lpInput, BundleLoaderIO::OutputBuffer* lpOutput)
    {
        // ARTIST82907638: stacks are forwarded in the native module ABI but unused here.
        if (_miUpdatePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miUpdatePerfMon);

        lpOutput->LockForWrite();
        lpInput->LockForRead();
        ProcessReceiverQueue(lpInput, lpOutput);
        ProcessBundleLoadRequests(lpInput, lpOutput);
        ProcessPoolResponses(lpOutput);
        lpInput->UnlockForRead();
        UpdateStream(lpOutput);
        lpOutput->UnlockForWrite();

        if (_miUpdatePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miUpdatePerfMon);
    }

    void BundleLoaderModule::AssertNativeLayout()
    {
        CGS_STATIC_ASSERT(sizeof(DecompressionJobData) == 128, "native decompression descriptor slot");
        CGS_STATIC_ASSERT(sizeof(StreamDistributeData) == 128, "native stream distribution descriptor slot");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mePrepareStage) == 0x228, "loader prepare stage");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mpcHeaderBuffer) == 0x24C, "loader header buffer");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mDecompressionJobInterface) == 0xA200, "loader decompression interface");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mStreamJob) == 0x2AC90, "loader stream job");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mStreamJobData) == 0x2B000, "loader stream job data");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mpJobEntryBuffer) == 0x2B080, "loader job entries");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, mPoolReceiveQueueCache) == 0x2B084, "loader response cache");
        CGS_STATIC_ASSERT(offsetof(BundleLoaderModule, muTimerTrace) == 0x2C0A8, "loader timer");
        CGS_STATIC_ASSERT(sizeof(BundleLoaderModule) == 0x2C100, "native loader size");
    }

}

#undef CGS_ARTIST_BUNDLE_LOADER_FILE
