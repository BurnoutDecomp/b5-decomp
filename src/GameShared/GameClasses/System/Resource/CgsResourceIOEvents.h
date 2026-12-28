#pragma once

// Resource bundle-loader IO event payloads. Reconstructed from the DecFIGS DWARF.
// Events derive from CgsModule::Event (DWARF CgsBaseEventQueue.h:46).
#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"        // CgsResource::ID (64-bit hash)
#include "GameShared/GameClasses/System/Resource/CgsResourceHandle.h"    // fix-up response owns a native handle
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"     // SmallResourceDescriptor (Entry::ResourceDescriptor form)
#include "GameShared/GameClasses/System/Resource/CgsResourceBundle2.h"   // BundleV2 (struct) + nested ResourceEntry
#include "GameShared/GameClasses/System/FileSystem/CgsReadStream.h"      // CgsFileSystem::ReadStream (ReadStreamEvent carries it by value)
#include "GameShared/GameClasses/System/FileSystem/CgsFileHandle.h"      // CgsFileSystem::FileHandle (FileHandleEvent carries it by value)
#include "GameShared/GameClasses/Module/CgsBaseEventQueue.h"   // CgsModule::Event, the record base (DWARF h:46)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"         // CgsCore::StrCpy (BundleLoaderEvent::SetFileName)

namespace CgsModule { class BaseEventReceiverQueue; }   // referenced by pointer only
namespace CgsResource { struct ResourceHandle; }        // AcquireResourceListRequest::mpHandles (by pointer)

namespace CgsResource
{
// [merge fix] BundleV2 is a struct (CgsResourceBundle2.h) with nested ResourceEntry; the prior wave-side
// `namespace BundleV2 { struct ResourceEntry; }` forward-decl clashed (C2869) whenever a TU also pulled in
// struct BundleV2 (e.g. via CgsResourcePool.h -> CgsResourceBundle2.h). Include the real header instead.

struct Entry;   // AcquireResourceResponse carries the found pool Entry* (by pointer only)

namespace Events
{
    // Every record here derives from CgsModule::Event, the one event base the DWARF declares
    // (CgsBaseEventQueue.h:46); the dump's `: public Event` names it.

    struct BundleLoaderEvent : public CgsModule::Event
    {
        CgsModule::BaseEventReceiverQueue* mpUser;
        s32  miEventId;
        bool mbLiveUpdateReplace;
        char macFileName[128];
        s32  miPoolId;

        // DWARF CgsResourceIOEvents.h:65 -- fill every field (ARTIST inlines it at each build site,
        // e.g. BundleLoaderModule::PostLoadFinishedEvent 0x828EC3C8: user and id stored before the
        // out-of-line SetFileName call, the pool id and the flag after it).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, const char* lpcFileName,
                       s32 liPoolId, bool lbLiveUpdateReplace)
        {
            SetUser(lpUser);
            SetEventId(liEventId);
            SetFileName(lpcFileName);
            SetPoolId(liPoolId);
            SetLiveUpdateReplace(lbLiveUpdateReplace);
        }
        CgsModule::BaseEventReceiverQueue* GetUser() const { return mpUser; }   // h:68
        s32  GetEventId() const { return miEventId; }                            // h:71

        // DWARF CgsResourceIOEvents.h:74; inlined by its callers (BundleLoaderModule's streamed
        // asserts read the name at +9 in place, e.g. addi r4,r31,0x4E1 @0x82904358).
        const char* GetFileName() const { return macFileName; }
        s32  GetPoolId() const { return miPoolId; }                              // h:77
        void SetUser(CgsModule::BaseEventReceiverQueue* lpUser) { mpUser = lpUser; }   // h:84
        void SetEventId(s32 liEventId) { miEventId = liEventId; }                // h:87
        void SetPoolId(s32 liPoolId) { miPoolId = liPoolId; }                    // h:95
        void SetLiveUpdateReplace(bool lbLiveUpdateReplace) { mbLiveUpdateReplace = lbLiveUpdateReplace; }   // h:98

        // Copies a NUL-terminated path into macFileName, asserting the source fits
        // (length < 128, the macFileName buffer size); a null source clears the
        // buffer. ARTIST 0x822770F8 inlines the bounded copy from CgsStringUtils.h:65.
        // Header-inline (PS3 CgsResourceIOEvents.h:1452/:1458 inside ProcessLoadTrafficLanesRequest).
        void SetFileName(const char* pcFileName)
        {
            if (pcFileName != 0)
            {
                CgsCore::StrCpy(macFileName, sizeof(macFileName), pcFileName);
            }
            else
            {
                macFileName[0] = '\0';
            }
        }
    };

    class LoadBundleRequest : public BundleLoaderEvent
    {
    public:
        // DWARF CgsResourceIOEvents.h:129 (the PS3 _compile dump names the three flags
        // lbLiveUpdateReplace / lbAllowFailiure / lbUseHDCache).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, const char* lpcFileName,
                       s32 liPoolId, bool lbLiveUpdateReplace, bool lbAllowFailiure, bool lbUseHDCache)
        {
            BundleLoaderEvent::Construct(lpUser, liEventId, lpcFileName, liPoolId, lbLiveUpdateReplace);
            SetAllowFailiure(lbAllowFailiure);
            SetUseHDCache(lbUseHDCache);
        }
        bool GetAllowFailiure() const { return mbAllowFailiure; }                          // h:132
        void SetAllowFailiure(bool lbAllowFailiure) { mbAllowFailiure = lbAllowFailiure; }  // h:135
        void SetUseHDCache(bool lbUseCache) { mbUseHDCache = lbUseCache; }                  // h:138
        bool GetUseHDCache() const { return mbUseHDCache; }                                // h:141

        bool mbAllowFailiure;
        bool mbUseHDCache;
    };

    // ARTIST82661200/828FD5C8: native patch request, receiver/id then path and priority.
    struct AddPatchRequest : public CgsModule::Event
    {
        CgsModule::BaseEventReceiverQueue* mpUser;
        s32 miEventId;
        char macFileName[256];
        s32 miPriority;
        // ARTIST 0x82661200, in the address run of the header functions GameDataModule's unit emits before its own.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId,
                       const char* lpcFileName, s32 liPriority)
        {
            mpUser = lpUser;
            miEventId = liEventId;
            CgsCore::StrCpy(macFileName, sizeof(macFileName), lpcFileName);
            miPriority = liPriority;
        }
    };

    class LoadBundleResponse : public BundleLoaderEvent
    {
    public:
        enum EResult
        {
            E_RESULT_SUCCESS       = 0,
            E_RESULT_OUT_OF_MEMORY = 1
        };
        // DWARF CgsResourceIOEvents.h:173.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, const char* lpcFileName,
                       s32 liPoolId, EResult leResult)
        {
            BundleLoaderEvent::Construct(lpUser, liEventId, lpcFileName, liPoolId, false);
            meResult = leResult;
        }
        EResult meResult;
    };

    class UnloadBundleResponse : public BundleLoaderEvent
    {
    };

    // CgsResourceIOEvents.h -- the request to unload a previously-loaded bundle. Structurally a
    // BundleLoaderEvent (no extra payload fields): the X360 BaseEventQueue<UnloadBundleRequest>::
    // AddEvent @ 0x828E9F50 memcpys whole elements at stride 0x90 == 144 bytes, exactly the
    // BundleLoaderEvent base size (mpUser 4 + miEventId 4 + mbLiveUpdateReplace 1 [+3 pad] +
    // macFileName[128] + miPoolId 4 == 144 on the 32-bit ARTIST target). It is the queued element
    // of CgsModule::BaseEventQueue<UnloadBundleRequest> (drained by
    // CgsResource::ResourceModule::ProcessResourceRequests).
    class UnloadBundleRequest : public BundleLoaderEvent
    {
    };

    // DWARF CgsResourceIOEvents.h:933-946 -- the base of every file/stream IO event: the
    // requester's receiver queue (where the response is posted back) + the per-request event id.
    // (2026-08-25, faithful-audio-engine phase B4: this base + the full OpenStreamRequest member
    // list below replace the earlier by-offset model -- the DWARF names the old miField0/miField4
    // pair mpUser/miEventId, and the sound Module::DoOpenStream @0x826FA020 call site attests
    // every tail field store.)
    struct FileEvent : public CgsModule::Event
    {
        // :933 -- fill the base pair (the X360 inlines these stores at every request build site).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId)
        {
            mpUser    = lpUser;
            miEventId = liEventId;
        }
        CgsModule::BaseEventReceiverQueue* GetUser() const { return mpUser; }       // :936
        s32  GetEventId() const            { return miEventId; }                     // :939
        void SetEventId(s32 liEventId)     { miEventId = liEventId; }                // :942

    protected:
        CgsModule::BaseEventReceiverQueue* mpUser;    // :945  (X360 +0)
        s32                                miEventId; // :946  (X360 +4)
    };

    // ARTIST828F3D30: path +8, access +136, priority +140, cache +144.
    struct OpenFileRequest : public FileEvent
    {
        const char* GetFileName() const { return macFileName; }
        CgsFileSystem::FileAccess GetFileAccess() const { return meFileAccess; }
        s32 GetPriority() const { return miPriority; }
        bool GetUseHDCache() const { return mbUseHDCache; }
    protected:
        char macFileName[128];
        CgsFileSystem::FileAccess meFileAccess;
        s32 miPriority;
        bool mbUseHDCache;
    };

    struct RegisterMemFileRequest : public CgsModule::Event
    {
        const char* GetFileName() const { return macFileName; }
        void* GetData() const { return mpData; }
        u64 GetSize() const { return muSize; }
    private:
        char macFileName[256];
        void* mpData;
        u64 muSize;
    };
    struct UnregisterMemFileRequest : public CgsModule::Event
    {
        const char* GetFileName() const { return macFileName; }
    private:
        char macFileName[256];
    };

    // CgsResourceIOEvents.h -- a file IO event that carries a file-system handle.
    struct FileHandleEvent : public FileEvent
    {
        // DWARF h:1261 `void Construct(BaseEventReceiverQueue*, int32_t, FileHandle)`: the base pair, then the handle
        // (the DWARF compile unit's call list of RequestInterface::CloseFile is FileHandleEvent::Construct then
        // FileEvent::Construct).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, CgsFileSystem::FileHandle lFile)
        {
            FileEvent::Construct(lpUser, liEventId);
            SetFileHandle(lFile);
        }
        // The base's two-argument form stays callable: ResourceModule::AddOpenFileRequest / AddCloseFileRequest build
        // their responses in two steps (Construct, then SetFileHandle).
        using FileEvent::Construct;

        CgsFileSystem::FileHandle GetFileHandle() const { return mFile; }
        // DWARF CgsResourceIOEvents.h:1267 `void SetFileHandle(FileHandle)`: the handle is taken by value
        // (ARTIST CloseReplayFiles 0x8265F228 copies mHeaderFile to a stack temp with one `ld`/`std`
        // before the call, then the member assignment moves its two words).
        void SetFileHandle(CgsFileSystem::FileHandle lFile) { mFile = lFile; }

    protected:
        CgsFileSystem::FileHandle mFile;   //   (console +8)
    };

    // CgsResourceIOEvents.h -- the reply to an open-file request (queue event id 20 on
    // the requester's receiver queue); miEventId is the requester's own id for the open.
    struct CloseFileRequest : public FileHandleEvent {};
    class CloseFileResponse : public FileHandleEvent {};

    class OpenFileResponse : public FileHandleEvent
    {
    };

    // DWARF CgsResourceIOEvents.h:972-1025 -- the request to open a streaming handle on a file
    // (the console 160-byte record the sound Module::DoOpenStream builds and posts, queue event
    // type 16). SetFileName @ 0x82680278 copies a NUL-terminated path into the inline
    // macFileName[128] buffer via the inlined CgsStringUtils.h:65 bounded-copy helper (asserting
    // length < 128: "String <name> is too long. Buffer size = 128"); a null source clears
    // macFileName[0] to '\0'. Console offsets: macFileName +8, mpBuffer +136, muBufferSize +140,
    // muNumBlocks +144, miNormalPriority +148, miHighPriority +152, mbUseHDCache +156.
    struct OpenStreamRequest : public FileEvent
    {
        // DWARF CgsResourceIOEvents.h:972 (header-inline; CgsSystemUnity's CU lists FileEvent::Construct, SetFileName,
        // SetBufferSize, SetNumBlocks, SetNormalPriority, SetHighPriority, SetBuffer, SetUseHDCache as its callees, in
        // declaration order, and ARTIST has no out-of-line copy). The base's two-argument form stays callable.
        using FileEvent::Construct;
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, const char* lpcFileName, void* lpBuffer,
                       u32 luBufferSize, u32 luNumBlocks, s32 liNormalPriority, s32 liHighPriority, bool lbUseHDCache)
        {
            FileEvent::Construct(lpUser, liEventId);
            SetFileName(lpcFileName);
            SetBufferSize(luBufferSize);
            SetNumBlocks(luNumBlocks);
            SetNormalPriority(liNormalPriority);
            SetHighPriority(liHighPriority);
            SetBuffer(lpBuffer);
            SetUseHDCache(lbUseHDCache);
        }

        // X360 0x82680278. Copy a NUL-terminated path into macFileName (bounded by the 128-byte
        // buffer); a null source clears the buffer.
        void SetFileName(const char* lpcFileName)   // :993. In the header (DWARF): CheckForLoads 0x828FBB20..0x828FBB4C knows what it touches
        {
            if (lpcFileName == 0)
            {
                macFileName[0] = '\0';
                return;
            }
            CgsCore::StrCpy(macFileName, sizeof(macFileName), lpcFileName);
        }

        // The DWARF accessor surface (:975-:1008); trivial field access, inline.
        const char* GetFileName() const        { return macFileName; }            // :975
        u32   GetBufferSize() const            { return muBufferSize; }           // :978
        u32   GetNumBlocks() const             { return muNumBlocks; }            // :981
        s32   GetNormalPriority() const        { return miNormalPriority; }       // :984
        s32   GetHighPriority() const          { return miHighPriority; }         // :987
        void* GetBuffer() const                { return mpBuffer; }               // :990
        void  SetBufferSize(u32 luSize)        { muBufferSize = luSize; }         // :996
        void  SetNumBlocks(u32 luBlocks)       { muNumBlocks = luBlocks; }        // :999
        void  SetNormalPriority(s32 liPriority){ miNormalPriority = liPriority; } // :1002
        void  SetHighPriority(s32 liPriority)  { miHighPriority = liPriority; }   // :1005
        void  SetBuffer(void* lpBuffer)        { mpBuffer = lpBuffer; }           // :1008
        void  SetUseHDCache(bool lbUseHDCache) { mbUseHDCache = lbUseHDCache; }   // (the +156 byte the DoOpenStream build zeroes)
        bool  GetUseHDCache() const             { return mbUseHDCache; }

    protected:
        char  macFileName[128];   // :1019  NUL-terminated path to stream
        void* mpBuffer;           // :1020  the caller-carved stream buffer
        u32   muBufferSize;       // :1021
        u32   muNumBlocks;        // :1022
        s32   miNormalPriority;   // :1023
        s32   miHighPriority;     // :1024
        bool  mbUseHDCache;       // :1025
    };

    // DWARF: the read-side open request -- structurally the OpenStreamRequest (no extra fields).
    struct OpenReadStreamRequest : public OpenStreamRequest
    {
    };

    // DWARF CgsResourceIOEvents.h:1070-1080 -- a file event carrying a ReadStream handle by value
    // (the console 12-byte record the sound Module::DoCloseStream posts, queue event type 18).
    struct ReadStreamEvent : public FileEvent
    {
        // :1070 -- base pair + the stream (the X360 inlines the three stores at the
        // DoCloseStream build site).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId,
                       CgsFileSystem::ReadStream lStream)
        {
            FileEvent::Construct(lpUser, liEventId);
            SetStream(lStream);
        }
        CgsFileSystem::ReadStream GetStream() const       { return mStream; }    // :1073
        void SetStream(CgsFileSystem::ReadStream lStream) { mStream = lStream; } // :1076

    protected:
        CgsFileSystem::ReadStream mStream;   // :1080  (X360 +8)
    };

    // DWARF: the read-side close request -- structurally the ReadStreamEvent (no extra fields).
    struct CloseReadStreamRequest : public ReadStreamEvent
    {
    };

    // DWARF CgsResourceIOEvents.h:1149/1175. Both responses carry the
    // requester/event-id/read-stream triple from ReadStreamEvent.
    class OpenReadStreamResponse : public ReadStreamEvent
    {
    };

    class CloseReadStreamResponse : public ReadStreamEvent
    {
    };

    // ===== ADDITIVE GROW (Wave 49): deprecated write-stream request event types =====
    // CgsResourceIOEvents.h -- the (deprecated) open/close write-stream requests. The X360
    // adders for these (ResourceModule::AddOpenWriteStreamRequest @0x828D8310 /
    // ::AddCloseWriteStreamRequest @0x828D83A0) are bare de-inlined asserts that reject the
    // request ("Write streams deprecated") and return false; they never read any field, so
    // these carry no payload beyond the Event base. Declared so the adder signatures resolve.
    struct OpenWriteStreamRequest : public CgsModule::Event {};   // DWARF CgsResourceModule.h:799 param
    struct CloseWriteStreamRequest : public CgsModule::Event {};  // DWARF CgsResourceModule.h:877 param

    // Base of every pool-targeted event (CgsResourceIOEvents.h:221). Carries the user
    // queue to notify, the per-request event id, and the target pool id. On the X360 the
    // ID members of derived requests are 8-byte aligned, so this base occupies 12 bytes.
    struct PoolEvent : public CgsModule::Event
    {
        // DWARF CgsResourceIOEvents.h:228-247.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId)
        {
            SetUser(lpUser);
            SetEventId(liEventId);
            SetPoolId(liPoolId);
        }
        void SetUser(CgsModule::BaseEventReceiverQueue* lpUser) { mpUser = lpUser; }   // h:231
        CgsModule::BaseEventReceiverQueue* GetUser() const { return mpUser; }   // h:234
        s32 GetEventId() const { return miEventId; }                            // h:237
        void SetEventId(s32 liEventId) { miEventId = liEventId; }               // h:240
        s32 GetPoolId() const { return miPoolId; }                              // h:243
        void SetPoolId(s32 liPoolId) { miPoolId = liPoolId; }                   // h:247

        CgsModule::BaseEventReceiverQueue* mpUser;   // +0
        s32                                miEventId; // +4
        s32                                miPoolId;  // +8
    };

    // CgsResourceIOEvents.h -- the pool-lifecycle requests that carry nothing past the
    // PoolEvent header (requester, event id, pool id), and the validate reply that echoes it.
    struct DeletePoolRequest : public PoolEvent {};
    // DWARF CgsResourceIOEvents.h:1612 (no members): the reply to a DeletePoolRequest.
    struct DeletePoolResponse : public PoolEvent {};
    // DWARF CgsResourceIOEvents.h:1523: a pool event whose only member is Construct (h:358).
    struct GetLoadedResourceListRequest : public PoolEvent
    {
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
        }
    };
    struct InvalidatePoolRequest : public PoolEvent {};
    struct ValidatePoolRequest : public PoolEvent {};
    struct ValidatePoolResponse : public PoolEvent {};

    // CgsResourceIOEvents.h -- the invalidate reply: the pool's backing memory and
    // its descriptor (handed back so the caller can reuse the bank), and whether the pool could
    // be invalidated (IN_USE while any resource slot is still live).
    struct InvalidatePoolResponse : public PoolEvent
    {
        enum EResult
        {
            E_RESULT_SUCCESS = 0,
            E_RESULT_IN_USE  = 1,
            E_RESULT_COUNT   = 2,
        };

        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, EResult leResult,
                       const SmallResource& lrResource, const SmallResourceDescriptor& lrDescriptor)
        {
            mpUser      = lpUser;
            miEventId   = liEventId;
            miPoolId    = liPoolId;
            mResource   = lrResource;
            mDescriptor = lrDescriptor;
            meResult    = leResult;
        }
        const SmallResource&           GetResource() const   { return mResource; }
        const SmallResourceDescriptor& GetDescriptor() const { return mDescriptor; }
        EResult                        GetResult() const     { return meResult; }

        SmallResource           mResource;     //   (console +0x0C)
        SmallResourceDescriptor mDescriptor;   //   (console +0x18)
        EResult                 meResult;      //   (console +0x30)
    };

    // CgsResourceIOEvents.h:266 -- the request to create a resource pool. The queued
    // element type of FifoQueue<CreatePoolRequest,128> (X360 element stride 172). Field
    // order/types from the DecFIGS DWARF; sizes/offsets follow the X360 spine (mDescriptor
    // is the in-memory three-pool descriptor, Entry::ResourceDescriptor == 24 bytes).
    struct CreatePoolRequest : public PoolEvent
    {
        char                    mpcName[32];              // +12
        s32                     miDeletionDelayFrames;    // +44
        u32                     muMaxResources;           // +48
        u32                     muMaxImports;             // +52
        SmallResourceDescriptor mDescriptor;              // +56  (Entry::ResourceDescriptor, 24B)
        u32                     mauMaxResources[3];       // +80
        s32                     miNumDependencies;        // +92
        s32                     maiDependencyIds[16];     // +96
        s32                     miBankId;                 // +160
        s32                     miParentBankId;           // +164
        bool                    mbAllowDefragmentation;   // +168
    };

    // ARTIST DoCreatePoolRequest echoes only this PoolEvent into output tag 1.
    // The X360 record is 12 bytes; consumers use sizeof(CreatePoolResponse) on PC.
    struct CreatePoolResponse : public PoolEvent {};

    // ARTIST Pool input tag 8 is an echo-only Unacquire operation. The resource id is
    // returned on output tag 9; the recovered handler does not change a reference count.
    struct UnacquireResourceRequest : public PoolEvent
    {
        ID mResourceId;
    };
    struct UnacquireResourceResponse : public PoolEvent
    {
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, ID lResourceId)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
            mResourceId = lResourceId;
        }

        ID mResourceId;
    };

    // CgsResourceIOEvents.h:495 -- the request to allocate a resource list. The queued
    // element type of FifoQueue<AllocateResourceListRequest,4> (X360 element stride 48).
    // mListId (ID, 8-byte aligned) sits at +16 after the 12-byte PoolEvent base + 4 pad.
    struct AllocateResourceListRequest : public PoolEvent
    {
        ID                                  mListId;             // +16
        const BundleV2::ResourceEntry*      mpEntries;           // +24
        char*                               mpcDebugData;        // +28
        s32                                 miNumEntries;        // +32
        bool*                               mpNeeds;             // +36
        SmallResource*                      mpResources;         // +40  ResourceHandle::Resource*
        bool                                mbLiveUpdateReplace; // +44
        bool                                mbAllowFailiure;     // +45
        bool                                mbCompressedBundle;  // +46
    };

    // CgsResourceIOEvents.h -- the reply an allocate/live-update pass posts to the pool output queue
    // (queue event id 17) when it finishes. The step state's GenerateResponse fills the working-set body
    // (list id + the caller's bundle-entry array/count/output arrays + the resolved pool id); the driver
    // (PoolModule::UpdateAllocating / UpdateLiveUpdate) then stamps the request's event id (miEventId)
    // and the trailing failure flag before posting. X360 store offsets (from GenerateResponse
    // 0x828E4200): miPoolId@+0x08, mListId@+0x10, mpEntries@+0x18, miNumEntries@+0x1C, mpNeeds@+0x20,
    // mpResources@+0x24, mpListEntry@+0x28, mbFailed@+0x2C (48-byte record on the 32-bit target;
    // x64-widened here). Field order mirrors AllocateResourceListRequest.
    struct AllocateResourceListResponse : public PoolEvent
    {
        ID                             mListId;       // +0x10
        const BundleV2::ResourceEntry* mpEntries;     // +0x18
        s32                            miNumEntries;  // +0x1C
        bool*                          mpNeeds;       // +0x20
        SmallResource*                 mpResources;   // +0x24  ResourceHandle::Resource*
        Entry*                         mpListEntry;   // +0x28  the list's own entry-list resource entry
        bool                           mbFailed;      // +0x2C, DWARF :639; allocation result 4 is FAILED_SAFELY
    };

    // ARTIST 82901748: input tag 18, output tag 19. These are in-process
    // records; their pointer fields and queue sizes follow the native ABI.
    struct FixUpAndResolveResourceListRequest : public PoolEvent
    {
        ID   mListId;
        s32  miFirstIndex;
        s32  miCount;
        bool mbFinalFixup;
        bool mbFixUpDependencies;

        void Construct(s32 liEventId, s32 liPoolId, ID lListId, s32 liFirstIndex,
                       s32 liCount, bool lbFinalFixup, bool lbFixUpDependencies)
        {
            PoolEvent::Construct(0, liEventId, liPoolId);
            mListId = lListId;
            miFirstIndex = liFirstIndex;
            miCount = liCount;
            mbFinalFixup = lbFinalFixup;
            mbFixUpDependencies = lbFixUpDependencies;
        }

        ID GetListId() const { return mListId; }
        void SetListId(ID lId) { mListId = lId; }
        s32 GetFirstIndex() const { return miFirstIndex; }
        s32 GetCount() const { return miCount; }
        bool IsFinalFixup() const { return mbFinalFixup; }
        bool IsFixUpDependenciesSet() const { return mbFixUpDependencies; }
    };

    struct FixUpAndResolveResourceListResponse : public PoolEvent
    {
        // DWARF CgsResourceIOEvents.h:705: the base is built with no user queue, as FixUpAndResolveResourceListRequest
        // does above; mbFinished (DWARF :730) is written by no ARTIST body of this pool path (the reply is 0x20
        // bytes: ARTIST's AddEvent size at 0x82901850).
        void Construct(s32 liEventId, s32 liPoolId, const ID* lpIds, s32 liNumEntries, ResourceHandle lListHandle)
        {
            PoolEvent::Construct(0, liEventId, liPoolId);
            SetIds(lpIds);
            SetNumEntries(liNumEntries);
            SetListHandle(lListHandle);
        }

        ResourceHandle mListHandle;
        const ID*      mpIds;
        s32            miNumEntries;
        bool           mbFinished;   // DWARF h:730

        ResourceHandle GetListHandle() const { return mListHandle; }
        void SetListHandle(ResourceHandle lHandle) { mListHandle = lHandle; }
        const ID* GetIds() const { return mpIds; }
        void SetIds(const ID* lpIds) { mpIds = lpIds; }
        s32 GetNumEntries() const { return miNumEntries; }
        void SetNumEntries(s32 liNumEntries) { miNumEntries = liNumEntries; }
    };

    // ARTIST 828FD310: unload is acknowledged when its reference countdown
    // begins (tag 21), before the unreferenced entries are actually freed.
    struct UnloadResourceListRequest : public PoolEvent
    {
        ID mListId;
        ID GetListId() const { return mListId; }
        void SetListId(ID lId) { mListId = lId; }
    };

    struct UnloadResourceListResponse : public PoolEvent
    {
        // DWARF CgsResourceIOEvents.h:776: the base is built with no user queue (PoolEvent::Construct(0, ...)),
        // as FixUpAndResolveResourceListRequest::Construct above does.
        void Construct(s32 liEventId, s32 liPoolId, ID lListId)
        {
            PoolEvent::Construct(0, liEventId, liPoolId);
            SetListId(lListId);
        }

        ID mListId;
        ID GetListId() const { return mListId; }
        void SetListId(ID lId) { mListId = lId; }
    };

    // Acquire a single already-loaded resource by id from a pool (resource request id 4 -> pool input).
    // PoolModule::DoAcquireResourceRequest (X360 0x828FCD48) resolves it via Pool::FindResource and replies
    // with an AcquireResourceResponse carrying the resolved handle. ARTIST828FCD94 reads the
    // full ID at byte 16; DecFIGS314..339 declares no request tail. Both target and host
    // records occupy 24 bytes: pointer widening consumes the old header alignment gap.
    struct AcquireResourceRequest : public PoolEvent
    {
        // DWARF CgsResourceIOEvents.h:322 / :329 (the name-overload's filtered debug print is
        // absent from ARTIST's inlined copies, e.g. GameDataModule::ProcessGetPVSRequest
        // 0x82670940..0x82670980).
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, ID lResourceId)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
            SetResourceId(lResourceId);
        }
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId,
                       const char* lpcResourceId)
        {
            ID lId;
            lId.Construct(lpcResourceId);
            AcquireResourceRequest::Construct(lpUser, liEventId, liPoolId, lId);
        }
        ID GetResourceId() const { return mResourceId; }        // h:332
        void SetResourceId(ID lId) { mResourceId = lId; }       // h:335

        ID mResourceId;       // +16 (8-byte aligned), full 64-bit resource identity
    };

    // Acquire every resource of a named resource LIST (request id/type 5 -> pool input) into a
    // caller-owned handle array. DWARF CgsResourceIOEvents.h:410 {mListResourceId, mpHandles,
    // miMaxHandles}; X360 32-byte record attested by WorldEntityModule::PrepareZoneCollision
    // @ 0x82302C38 ({mpUser@0, miEventId@4, miPoolId@8, mListResourceId@0x10, mpHandles@0x18,
    // miMaxHandles@0x1C}, AddEvent type 5). The reply on the receiver queue is this same
    // record echoed with the handle array filled.
    struct AcquireResourceListRequest : public PoolEvent
    {
        // DWARF CgsResourceIOEvents.h:420 / :429 / :432..:447.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, ID lListResourceId,
                       ResourceHandle* lpHandles, s32 liMaxHandles)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
            SetListResourceId(lListResourceId);
            SetHandles(lpHandles);
            SetMaxHandles(liMaxHandles);
        }
        // (The name overload, DWARF :429, is not modelled: no ARTIST body calls it and its DWARF entry lists no local to build the ID in.)
        ID GetListResourceId() const { return mListResourceId; }              // h:432
        void SetListResourceId(ID lId) { mListResourceId = lId; }             // h:435
        ResourceHandle* GetHandles() const { return mpHandles; }              // h:438
        void SetHandles(ResourceHandle* lpHandles) { mpHandles = lpHandles; }   // h:441
        s32 GetMaxHandles() const { return miMaxHandles; }                    // h:444
        void SetMaxHandles(s32 liMaxHandles) { miMaxHandles = liMaxHandles; }   // h:447

        ID              mListResourceId;   // :451 (X360 +0x10)
        ResourceHandle* mpHandles;         // :452 (X360 +0x18)
        s32             miMaxHandles;      // :453 (X360 +0x1C)
    };

    // Reply to an AcquireResourceListRequest (pool output queue, tag 7 -> receiver id 5). The X360
    // PoolModule::DoAcquireResourceListRequest @0x828FCE40 builds a 32-byte record that is the REQUEST
    // echoed field-for-field ({mpUser@0, miEventId@4, miPoolId@8, mListResourceId@0x10, mpHandles@0x18})
    // with the last word carrying the number of handles it actually filled instead of the cap:
    //     0x828FCEF8..  stw mpUser@+0 / stw miEventId@+4 / stw miPoolId@+8
    //                   std mListResourceId@+0x10 / stw mpHandles@+0x18 / stw count@+0x1C
    //     AddEvent(poolOutputQueue, tag 7, 32)
    // The caller's handle array has already been written in place, so the consumer
    // (WorldEntityModule::PrepareZoneCollision @0x82302C38) reads mpHandles/the count straight off the
    // echo. Kept as its own type rather than reusing the request so the last word is named for what it
    // means on the way back.
    // ⭐ The three member NAMES and their order are DecFIGS-DWARF conformant
    // (CgsResourceIOEvents.h:683/:684/:685) -- they were derived from the asm first and the
    // DWARF then matched them exactly, so this layout is attested twice over.
    struct AcquireResourceListResponse : public PoolEvent
    {
        // DWARF CgsResourceIOEvents.h:661..:679.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, ID lListResourceId,
                       ResourceHandle* lpHandles, s32 liNumHandles)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
            SetListResourceId(lListResourceId);
            SetHandles(lpHandles);
            SetNumHandles(liNumHandles);
        }
        ID GetListResourceId() const { return mListResourceId; }              // h:664
        void SetListResourceId(ID lId) { mListResourceId = lId; }             // h:667
        ResourceHandle* GetHandles() const { return mpHandles; }              // h:670
        void SetHandles(ResourceHandle* lpHandles) { mpHandles = lpHandles; }   // h:673
        s32 GetNumHandles() const { return miNumHandles; }                    // h:676
        void SetNumHandles(s32 liNumHandles) { miNumHandles = liNumHandles; }   // h:679

        ID              mListResourceId;   // :683 (X360 +0x10) echoed
        ResourceHandle* mpHandles;         // :684 (X360 +0x18) echoed -- the caller's array, now filled
        s32             miNumHandles;      // :685 (X360 +0x1C) how many entries were resolved
    };

    // Reply to an AcquireResourceRequest (pool output queue, tag 6): the resolved resource handle -- the
    // ResourceHandle pair (mpResourceMemory -> the entry's main-memory SmallResource slot; mpSourceEntry ->
    // the entry), or both null if the resource is absent. DWARF CgsResourceIOEvents.h:798..824: the
    // handle is the member mHandle (+0x18), which callers pass by address (ARTIST's
    // `CreateFromHandle(&ptr, response + 0x18)`, e.g. WorldDataController::Prepare 0x82516770).
    struct AcquireResourceResponse : public PoolEvent
    {
        // DWARF h:807 / :810 / :813 / :816 / :819.
        void Construct(CgsModule::BaseEventReceiverQueue* lpUser, s32 liEventId, s32 liPoolId, ID lResourceId,
                       const ResourceHandle& lrHandle)
        {
            PoolEvent::Construct(lpUser, liEventId, liPoolId);
            SetResourceId(lResourceId);
            SetHandle(lrHandle);
        }
        ID GetResourceId() const { return mResourceId; }
        void SetResourceId(ID lId) { mResourceId = lId; }
        const ResourceHandle& GetHandle() const { return mHandle; }
        void SetHandle(const ResourceHandle& lrHandle) { mHandle = lrHandle; }

    protected:
        ID             mResourceId;       // +0x10 echoed requested identity (ARTIST 0x82700A34)
        ResourceHandle mHandle;           // +0x18 (null if the resource is absent)
    };
}
}

// X360 element strides (the FifoQueue instantiations memcpy whole elements at these strides on the
// 32-bit ARTIST target; they are NOT asserted here because this gate compiles x64 -- 8-byte
// pointers + u64 alignment widen each struct, and the generic FifoQueue<T,N> uses sizeof(T)):
//   LoadBundleRequest           == 148  (RunningLoad,4>::Pop @ 0x828DF7C8, stride 148)
//   LoadBundleResponse          == 148  (BaseEventQueue<LoadBundleResponse>::AddEvent @ 0x828EA098, stride 0x94)
//   UnloadBundleRequest         == 144  (BaseEventQueue<UnloadBundleRequest>::AddEvent @ 0x828E9F50, stride 0x90)
//   CreatePoolRequest           == 172  (CreatePoolRequest,128>::Push/Pop @ 0x828DFB28/0x828DFBB8)
//   AllocateResourceListRequest ==  48  (AllocateResourceListRequest,4>::Push/Pop @ 0x828DFC48/0x828DFCC0)
