#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceRequestQueue.h"
#include "GameShared/GameClasses/Module/CgsModuleSingleBuffered.h"            // base
#include "GameShared/GameClasses/System/Resource/CgsResourceBundleLoaderModule.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"
#include "GameShared/GameClasses/Memory/CgsMemoryModule.h"
#include "GameShared/GameClasses/System/FileSystem/CgsFileSystem.h"
#include "GameShared/GameClasses/Containers/CgsIndexedPool.h"
#include "rw/rwcore_structs.h"                                       // rw::IResourceAllocator
#include "GameShared/GameClasses/System/Resource/CgsResourceDebugComponent.h"  // embedded mDebugComponent + DebugComponentParams

// CgsResource::ResourceModule - the resource-streaming engine: the container module that owns
// and orchestrates the four resource sub-modules (BundleLoaderModule, PoolModule, MemoryModule,
// FileSystem) plus a debug component. It is embedded by value inside BrnResource::GameDataModule,
// whose loading-machine case 8 drives it. It is a CgsModule::ModuleSingleBuffered; its Update
// pumps each sub-module and shuttles requests/responses between them (memory <-> pool <-> bundle
// <-> filesystem), which is the heart of resource streaming.
//
// SOURCES (X360 ARTIST): ctor 0x827E1F68, Construct 0x829055B0, Prepare 0x828F4140, Release
// 0x82906570, Destruct 0x828EC6B0, Update 0x82907948, + the Add*Request / Process* request
// shuttles. The ctor embeds (by value, in order): BundleLoaderModule @a1+160, PoolModule
// @a1+45280, MemoryModule @a1+72032, CgsFileSystem::FileSystem @a1+72204, DebugComponent @a1+84806.
//
namespace rw { namespace core { struct GeneralResourceAllocator; } }

namespace CgsResource
{
    using CgsFileSystem::DiskLayout;
    namespace PoolIO { struct OutputBuffer; struct InputBuffer; }   // shuttle buffers
    namespace ResourceIO { struct InputBuffer; struct OutputBuffer; }                    // the module's request input
    // The write-stream request event types (deprecated adders take these by pointer only).
    namespace Events
    {
        struct OpenReadStreamRequest;
        struct CloseReadStreamRequest;
        struct OpenWriteStreamRequest;
        struct CloseWriteStreamRequest;
    }

    class ResourceModule : public CgsModule::ModuleSingleBuffered
    {
        friend class DebugComponent;
    public:
    // Shared ARTIST profiling handles; registered by ResourceModule::Construct.
    static s32 _miResourceUpdatePerfMon;
    static s32 _miProcessResourceRequestsPerfMon;
    static s32 _miUpdateBundleLoaderPerfMon;
    static s32 _miUpdatePoolPerfMon;
    static s32 _miUpdateMemoryPerfMon;
    static s32 _miUpdateFileSystemPerfMon;
    static s32 _miUpdateOutputPerfMon;
    static s32 _miUpdateTrace;

        static const s32 KI_MAX_PENDING_FILE_SYSTEM_RESPONSES = 16;

        // DecFIGS CgsResourceModule.h:209-213. A pending asynchronous file
        // response, its resource-queue event tag, and the file/stream slot id.
        struct PendingFileResponse
        {
            void* mpResponse;
            ResourceIO::EEventType   meEvent;
            u32   muFileId;
        };

        // The bring-up order is base -> Memory -> FileSystem -> Bundle -> Pool (Release reverses it).
        enum EPrepareStage
        {
            E_PREPARE_START = 0, E_PREPARE_BASE = 1, E_PREPARE_MEMORY = 2, E_PREPARE_FILESYSTEM = 3,
            E_PREPARE_BUNDLE = 4, E_PREPARE_POOL = 5, E_PREPARE_DONE = 6
        };
        enum EReleaseStage
        {
            E_RELEASE_START = 0, E_RELEASE_POOL = 1, E_RELEASE_BUNDLE = 2, E_RELEASE_FILESYSTEM = 3,
            E_RELEASE_MEMORY = 4, E_RELEASE_BASE = 5, E_RELEASE_DONE = 6
        };

        // CgsResource::ResourceModule::InitOptions (DWARF CgsResourceModule.h:148) - the full bring-up
        // options ConstructResourceModule (X360 0x8266D570) builds on the stack (1216B on X360) and
        // ResourceModule::Construct consumes: the three sub-module option blocks (handed to each
        // sub-module's Construct) + the disk layout + debug params + the file search path / cache drive.
        struct InitOptions
        {
            CgsMemory::MemoryModule::InitOptions  mMemoryInitOptions;       // :150
            BundleLoaderModule::InitOptions       mLoaderInitOptions;       // :151
            PoolModule::InitOptions               mPoolInitOptions;         // :152
            DiskLayout*                           mpDiskLayout;             // :153
            DebugComponentParams                  mDebugParams;             // :155
            char                                  macFileSearchPath[1024];  // :157
            const char*                           mpcDiskCacheDrive;        // :158

            InitOptions();   // :148 zero-init (X360 ctor + memset 0)
        };

        // ARTIST827E1F68 constructs embedded owners; virtual Construct sets runtime state. DWARF CgsResourceModule.h:87
        // lists the constructor and destructor with no declaration line: both are implicit.

        virtual void Construct(InitOptions* lpInitOptions, rw::IResourceAllocator* lpAllocator,
                       rw::IResourceAllocator* lpDebugAllocator);  // ARTIST829055B0
        bool Prepare();    // 0x828F4140
        bool Release();    // 0x82906570
        void Destruct();   // deferred
        enum EUpdateResult { E_RESULT_OK = 0, E_RESULT_REQUIRE_STALL = 1 };
        EUpdateResult Update(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                             const ResourceIO::InputBuffer* lpInput, ResourceIO::OutputBuffer* lpOutput);

        // ---- request/response shuttle steps (the pool-create slice of ResourceModule::Update) ---------
        // @ 0x829019F0 - forward the pool module's resource-memory requests (its PoolIO::OutputBuffer
        // resource-request queue) into the MemoryModule input queue. Caller holds memInput write-locked +
        // poolOutput read-locked (as ResourceModule::Update does).
        void ProcessPoolResourceRequests(CgsMemory::MemoryIO::InputBuffer* lpMemInput,
                                         PoolIO::OutputBuffer* lpPoolOutput);
        // @ 0x828EC6F0 - forward each MemoryModule response to its originating receiver queue
        // (response->GetUser()) tagged for that response type. Caller holds memOutput read-locked.
        void ProcessMemoryResponses(CgsMemory::MemoryIO::OutputBuffer* lpMemOutput);

        // @ 0x82907268 - route the module's inbound resource requests to the sub-module inputs. Pool-create
        // slice: CreatePool (id 0) -> pool input. Caller holds resIn read-locked + poolIn write-locked.
        void ProcessResourceRequests(const ResourceIO::InputBuffer* lpResIn,
            CgsMemory::MemoryIO::InputBuffer* lpMemIn,
            BundleLoaderIO::InputBuffer_Update* lpLoaderIn, PoolIO::InputBuffer* lpPoolIn);
        void ProcessBundleLoaderStreamRequests(const BundleLoaderIO::OutputBuffer* lpLoaderOut);
        void ProcessResourceResponses(const BundleLoaderIO::OutputBuffer* lpLoaderOut,
                                      PoolIO::OutputBuffer* lpPoolOut);

        // Drain the pool module's output queue (acquire/etc. responses) and route each to its requester
        // (response->mpUser). The pool-response slice of the X360 ProcessResourceResponses shuttle. Caller
        // holds the pool output buffer read-locked.

        // Accessor so the GameDataModule's CreatePools/CreateBanks can drive the embedded PoolModule
        // (the X360 reaches it through the resource-module vtable; here a by-name accessor).
        PoolModule&             GetPoolModule()   { return mPoolModule; }
        // DWARF CgsResourceModule.h:303 / cpp:1154; ARTIST 0x828F4558.
        void DebugReportPools(PoolModule::FPoolReportCallback lpfCallback, void* lpUserData);
        CgsMemory::MemoryModule& GetMemoryModule() { return mMemoryModule; }

        // Native asynchronous stream and patch request entry points.
        bool AddOpenFileRequest(const Events::OpenFileRequest* lpRequest);
        bool AddCloseFileRequest(const Events::CloseFileRequest* lpRequest);
        bool AddRegisterMemFileRequest(const Events::RegisterMemFileRequest* lpRequest);
        bool AddUnregisterMemFileRequest(const Events::UnregisterMemFileRequest* lpRequest);
        bool AddAddPatchRequest(const Events::AddPatchRequest* lpRequest);
        bool AddOpenWriteStreamRequest(const Events::OpenWriteStreamRequest* lpRequest);   // @0x828D8310
        bool AddCloseWriteStreamRequest(const Events::CloseWriteStreamRequest* lpRequest); // @0x828D83A0
        bool AddOpenReadStreamRequest(const Events::OpenReadStreamRequest* lpRequest);     // @0x829070B0
        bool AddCloseReadStreamRequest(const Events::CloseReadStreamRequest* lpRequest);   // @0x82905428
        void ProcessPendingFileSystemResponses();                                           // @0x828F42B8
        // DWARF CgsResourceBridgeBundleLoaderToPool.cpp:29 / :43.
        void BridgeBundleLoaderToPool(PoolIO::InputBuffer* lpPoolModuleInputBuffer,
                                      const BundleLoaderIO::OutputBuffer* lpBundleLoaderModuleOutputBuffer);
        void BridgePoolToBundleLoader(BundleLoaderIO::InputBuffer_Record* lpBundleLoaderModuleInputBuffer,
                                      const PoolIO::OutputBuffer* lpPoolModuleOutputBuffer);

    private:
        template<class Response> void FileSystemAlloc(Response** lppResponse);
        template<class Response> void FileSystemFree(Response* lpResponse);
        static void AssertNativeInitOptions();

        // ---- Layout (faithful order; x64 widths; compiler-laid-out; incremental) ------
        EPrepareStage             mePrepareStage;       // +0x228 (a1[138])
        EReleaseStage             meReleaseStage;       // +0x22C (a1[139])
        BundleLoaderModule        mBundleLoaderModule;  // +0x280 (a1+160)
        PoolModule                mPoolModule;          // +0x2C500 (a1+45280)
        CgsMemory::MemoryModule   mMemoryModule;        // +0x46580 (a1+72032)
        CgsFileSystem::FileSystem mFileSystem;          // +0x4684C (a1+72204)
        DebugComponent            mDebugComponent;      // +0x52D18 (a1+84806)
        rw::core::GeneralResourceAllocator* mpFileSystemAllocator; // ARTIST+360492
        CgsContainers::IndexedPool8<PendingFileResponse, KI_MAX_PENDING_FILE_SYSTEM_RESPONSES> mPendingFileResponses;
        bool mbPatchRequestPending;
        Events::AddPatchRequest mAddPatchRequest;
    };
}

#ifndef CGS_ARTIST_CGSRESOURCEMODULE_H_FILE
#define CGS_ARTIST_CGSRESOURCEMODULE_H_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModule.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsResource {
    // ARTIST828FD5C8 retains the complete request until its background scan finishes.
    inline bool ResourceModule::AddAddPatchRequest(const Events::AddPatchRequest* lpRequest)
    {
        if (mbPatchRequestPending)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                      CgsDev::Assert::giMessageBufferSize);
            lMessage << "Can only add 1 patch at a time\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModule.h", 1028));
            CgsDev::Assert::EndAssert();
        }
        mFileSystem.GetPatchManager()->AddPatch(lpRequest->macFileName, lpRequest->miPriority);
        mAddPatchRequest = *lpRequest;
        mbPatchRequestPending = true;
        return true;
    }

    // ARTIST828F3D30: open first, allocate the response, then retain it.
    inline bool ResourceModule::AddOpenFileRequest(const Events::OpenFileRequest* lpRequest)
    {
        const s32 liFileId = mFileSystem.Open(lpRequest->GetFileName(), lpRequest->GetFileAccess(),
                                              lpRequest->GetPriority(), lpRequest->GetUseHDCache());
        CgsFileSystem::FileHandle lFile;
        if (liFileId >= 0)
            lFile.Construct(&mFileSystem, static_cast<u32>(liFileId));
        else
            lFile.Construct(0, 0);
        Events::OpenFileResponse* lpResponse;
        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 937);
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        lpResponse->SetFileHandle(lFile);
        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 941);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_OPENFILE;
        lpPending->muFileId = liFileId;
        return true;
    }

    // ARTIST 828F3EE0: build the response, close the handle, and queue completion.
    inline bool ResourceModule::AddCloseFileRequest(const Events::CloseFileRequest* lpRequest)
    {
        Events::CloseFileResponse* lpResponse;
        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 965);
        const CgsFileSystem::FileHandle lFile = lpRequest->GetFileHandle();
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        lpResponse->SetFileHandle(lFile);
        mFileSystem.Close(lpRequest->GetFileHandle().GetFileId());
        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 971);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_CLOSEFILE;
        lpPending->muFileId = lpRequest->GetFileHandle().GetFileId();
        return true;
    }

    // ARTIST @0x829070B0. Start the asynchronous read-stream open, build the
    // response carrying the returned handle, and retain it in the 16-slot
    // pending pool until FileSystem reports the stream OPEN.
    inline bool ResourceModule::AddOpenReadStreamRequest(
        const Events::OpenReadStreamRequest* lpRequest)
    {
        Events::OpenReadStreamResponse* lpResponse;
        const CgsFileSystem::ReadStream lStream = mFileSystem.OpenReadStream(
            lpRequest->GetFileName(), lpRequest->GetBuffer(),
            lpRequest->GetBufferSize(), lpRequest->GetNumBlocks(),
            lpRequest->GetNormalPriority(), lpRequest->GetHighPriority(),
            lpRequest->GetUseHDCache());

        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 784);
        const CgsFileSystem::ReadStream lOpenedStream = lStream;
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lOpenedStream);

        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 788);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_OPENREADSTREAM;
        lpPending->muFileId = 0xFFFFFFFFu;
        return lStream.IsValid();
    }

    // ARTIST @0x82905428. Retain the close response and its stream-table index,
    // then begin the asynchronous close. Completion is published only after the
    // FileSystem slot reaches CLOSED.
    inline bool ResourceModule::AddCloseReadStreamRequest(
        const Events::CloseReadStreamRequest* lpRequest)
    {
        Events::CloseReadStreamResponse* lpResponse;
        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 860);
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lpRequest->GetStream());

        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 864);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_CLOSEREADSTREAM;
        lpPending->muFileId = mFileSystem.GetReadStreamIndex(lpRequest->GetStream());
        mFileSystem.CloseReadStream(lpRequest->GetStream());
        return true;
    }

    // @ 0x828D8310 - write streams are deprecated: unconditionally assert and reject. The
    // request param is unused (ARTIST streams the rejection diagnostic and returns false).
    inline bool ResourceModule::AddOpenWriteStreamRequest(const Events::OpenWriteStreamRequest* /*lpRequest*/)
    {
        CGS_FAIL_STREAM_AT("Write streams deprecated\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 840);
        return false;
    }

    // @ 0x828D83A0 - write streams are deprecated: unconditionally assert and reject. The
    // request param is unused (ARTIST streams the rejection diagnostic and returns false).
    inline bool ResourceModule::AddCloseWriteStreamRequest(const Events::CloseWriteStreamRequest* /*lpRequest*/)
    {
        CGS_FAIL_STREAM_AT("Write streams deprecated\n", CGS_ARTIST_CGSRESOURCEMODULE_H_FILE, 903);
        return false;
    }
}
