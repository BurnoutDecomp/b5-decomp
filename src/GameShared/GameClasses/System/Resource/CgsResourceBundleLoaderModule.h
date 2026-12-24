#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"
#include "GameShared/GameClasses/Containers/CgsPriorityQueue.h"
#include "GameShared/GameClasses/Containers/CgsFifoQueue.h"
// The heap header comes before the small-resource header: ARTIST 0x820F7018 lays the batch result names out before
// kaiResourceToRWResourceMap 0x820F7024 and SMALL_RESOURCE_TYPE_NAMES 0x820F702C.
#include "GameShared/GameClasses/System/Resource/CgsResourceHeap.h"
#include "GameShared/GameClasses/System/Resource/CgsBundleLoaderModuleIO.h"
#include "GameShared/Jobs/DecompressionJob/DecompressionJobInterface.h"
#include "GameShared/Jobs/StreamDistribute/StreamDistribute.h"

namespace CgsModule { struct IOBufferStack; }

namespace CgsResource {
class PoolModule;
struct CompressedData;
struct RunningLoad { Events::LoadBundleRequest mLoadRequest; };

// DecFIGS CgsBundleLoaderModule.h:62; ARTIST ProcessPoolResponses 828EC148.
// This is a loaded-bundle record, not a file-stream slot.
struct LoadedBundleData {
    s32 miPoolId;
    ID mResourceId;
    ResourceHandle mHandle;
    s16 miRefCount;
    bool mbIsLiveUpdate;
};

class BundleLoaderModule : public CgsModule::ModuleSingleBuffered {
    friend class DebugComponent;
public:
    // Shared ARTIST profiling handles; registered by ResourceModule::Construct.
    static s32 _miUpdatePerfMon;
    static s32 _miStreamUpdate;
    static s32 _miStreamEntryCopy;
    static s32 _miStreamDataCopy;
    static s32 _miTraceStreamUpdate_StreamHeader;
    static s32 _miTraceStreamUpdate_StreamEntries;
    static s32 _miTraceStreamUpdate_StreamData;

    enum EStage { E_STAGE_START=0, E_STAGE_RUNNING=1, E_STAGE_DONE=2 };
    enum EStreamStage {
        STREAMSTAGE_IDLE=0, STREAMSTAGE_STREAMHEADER, STREAMSTAGE_STREAMDEBUGDATA,
        STREAMSTAGE_STREAMENTRYLIST, STREAMSTAGE_WAITFORALLOCATE, STREAMSTAGE_STREAMDATA,
        STREAMSTAGE_CLOSESTREAM, STREAMSTAGE_STREAMDONE, STREAMSTAGE_FIXUP,
        STREAMSTAGE_LOADDONE, STREAMSTAGE_COUNT
    };
    struct InitOptions {
        s32 miBundleHeaderBufferSize;
        s32 miDebugDataBufferSize;
        s32 miStreamBufferSize;
        s32 miMaxBundles;
        s32 miMaxResourcesPerBundle;
        bool mbForceUpperCaseFileNames;
        bool mbForcePS3HardDriveUpperCaseGame;
    };

    // DWARF CgsBundleLoaderModule.h:81 lists the constructor and destructor with no declaration line (implicit): the
    // original declared neither. ARTIST's 0x827DD270 is the compiler-generated constructor (mStreamJob default-constructs
    // through Job(const char* = 0)).
    static const u32 KU_SECONDARY_STREAM_BUFFER_SIZE = 0x80000;
    virtual void Construct(const InitOptions* lpOptions, rw::IResourceAllocator* lpAllocator,
                   rw::IResourceAllocator* lpDebugAllocator);
    bool Prepare();
    bool Release();
    void Destruct();
    void Update(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                const BundleLoaderIO::InputBuffer_Update* lpInput, BundleLoaderIO::OutputBuffer* lpOutput);
    void ProcessReceiverQueue(const BundleLoaderIO::InputBuffer_Update* lpInput,
                              BundleLoaderIO::OutputBuffer* lpOutput);
    void ProcessPoolResponses(BundleLoaderIO::OutputBuffer* lpOutput);
    // DWARF CgsBundleLoaderModule.h:358 declares it and no .cpp dump defines it: header-inline. ARTIST has no function
    // of the name and expands it in ResourceModule::Update 0x82907D18..0x82907D3C: LockForRead, one bulk
    // VariableEventQueue<4096,16>::Append<4096,16> (0x823C72A0) of the record's pool receive queue onto this loader's
    // cache (this + 0x2B304 in the module), UnlockForRead.
    void RecordPostUpdateEvents(const BundleLoaderIO::InputBuffer_Record* lpInput)
    {
        lpInput->LockForRead();
        mPoolReceiveQueueCache.Append(*lpInput->GetPoolReceiveQueue());
        lpInput->UnlockForRead();
    }
    void ProcessBundleLoadRequests(const BundleLoaderIO::InputBuffer_Update* lpInput,
                                   BundleLoaderIO::OutputBuffer* lpOutput);
    void PostLoadFinishedEvent(BundleLoaderIO::OutputBuffer* lpOutput,
                              const Events::LoadBundleRequest* lpRequest,
                              Events::LoadBundleResponse::EResult leResult);
    bool CheckForLoads(BundleLoaderIO::OutputBuffer* lpOutput);
    bool CheckForUnloads(BundleLoaderIO::OutputBuffer* lpOutput);

    bool MoveToFirstResource();
    bool MoveToNextResource();
    void ProcessBundleHeader();
    void ProcessBundleEntryList(void* lpOutputBuffer);
    void SendPartialFixupRequest(BundleLoaderIO::OutputBuffer* lpOutputBuffer);
    bool StreamHeaderFunc();
    bool StreamDebugDataFunc();
    bool StreamEntryListFunc(void* lpOutputBuffer);
    bool StreamDataFunc(BundleLoaderIO::OutputBuffer* lpOutput);
    bool StreamDoneFunc(BundleLoaderIO::OutputBuffer* lpOutputBuffer);
    bool StreamClose(void* lpOutputBuffer);
    bool StreamCompressedDataAsJobFunc(BundleLoaderIO::OutputBuffer* lpOutput);
    bool StreamIdleFunc(void* lpOutputBuffer);
    void UpdateStream(BundleLoaderIO::OutputBuffer* lpOutput);

private:
    static void AssertNativeLayout();

    // DWARF CgsBundleLoaderModule.h:374 (locals lId :376, luHash :382; CgsSystemUnity's CU lists no out-of-line definition and ARTIST
    // has no function of the name): header-inline. CheckForUnloads inlines it at 0x828FB518..0x828FB534 (HashString, then
    // `li r12,1 / rldicr r12,r12,63,63 / or`: the name's hash with bit 63 set), ProcessBundleEntryList at 0x828FB100..0x828FB114.
    ID GetBundleResourceListId(const char* lpcBundleName) const
    {
        ID lId;
        lId.Construct(lpcBundleName);
        u64 luHash = lId.GetHash();
        lId.SetHash(luHash | 0x8000000000000000ull);
        return lId;
    }

    // Named ARTIST fields with DecFIGS declaration shape; pointers and embedded
    // events use the host ABI. Compression/job members follow their lifecycle.
    EStage mePrepareStage;
    EStage meReleaseStage;
    EStreamStage meStreamStage;
    s32 miBundleHeaderBufferSize;
    s32 miDebugBufferSize;
    s32 miStreamBufferSize;
    s32 miMaxBundles;
    s32 miMaxResourcesPerBundle;
    bool mbForceUpperCaseFileNames;
    char* mpcHeaderBuffer;
    char* mpcDebugDataBuffer;
    bool mabStreamBuffersUsed[2];
    char* mapcStreamBuffers[2];
    char* mpcSecondaryStreamBuffer;
    bool* mpNeeds;
    SmallResource* mpResources;
    s32 miHeaderPos;
    s32 miCurrentResource;
    s32 miCurrentMemoryType;
    s32 miCurrentResourcePosition;
    CgsContainers::FifoQueue<RunningLoad,4> mQueuedLoads;
    Events::LoadBundleRequest mLoadRequest;
    Events::UnloadBundleRequest mUnloadRequest;
    Events::AllocateResourceListRequest mAllocationRequest;
    Events::AllocateResourceListResponse mAllocationResponse;
    BundleV2 mCurrentBundle;
    LoadedBundleData mCurrentLoad;
    CgsFileSystem::ReadStream maStreams[2];
    s32 miCurrentStream;
    CgsModule::EventReceiverQueue<128,16> mReceiverQueue;
    CgsContainers::FixedLengthPriorityQueue<Events::LoadBundleRequest,128u,128> mLoadRequestQueue;
    CgsContainers::FixedLengthPriorityQueue<Events::UnloadBundleRequest,128u,128> mUnloadRequestQueue;
    LoadedBundleData* mpLoadedBundles;
    s32 miNumLoadedBundles;
    s32 miMaxLoadedBundles;
    DecompressionJobInterface mDecompressionJobInterface;
    void* mpDecompressionStreamStart;
    u32 muDecompressionStreamSize;
    bool mbStreamJobStarted;
    bool mbOnLastStreamJob;
    EA::Jobs::Job mStreamJob;
    StreamDistributeData mStreamJobData;
    void* mpJobEntryBuffer;
    BundleLoaderIO::InputBuffer_Record::PoolReceiveQueue mPoolReceiveQueueCache;
    s32 miNextFixUpRequestIndex;
    s32 miMaxPartialFixups;
    u64 muLoadStartTime;
    u64 muTimerTrace;

};
}
