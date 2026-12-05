#include "GameSource/Sound/BrnResourceRegistrar.h"
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"   // RequestInterface<N>::AcquireResource (header-inline; ARTIST inlines it into Prepare)
#include "rw/RwHash32String.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"
#define BRN_RESOURCEREGISTRAR_CPP_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/BrnResourceRegistrar.cpp"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"   // CgsCore::StrnCpy
#include "GameSource/Sound/BrnDebugComponent.h"                // BrnSound::Debug::DebugComponent::mLogCombined (ARTIST off_82F2F9BC)

// BrnSound::Logic::ResourceRegistrar -- the sound-logic streaming-resource broker. Faithfully
// decompiled from BURNOUT_X360_ARTIST.XEX (per-function addresses cited at each body). The
// queue-driven load/unload state machines (QueuedResource::Prepare/Release/PrepareAttribSys/
// ReleaseAttribSys) feed the reconstructed GameDataIO and AttribSys request interfaces. The owner
// SoundLogicModule drives Update each bridge tick and appends both outgoing queues to the root pump.

// rw::RwHash32String is owned by vendor/renderware/src/rw/RwHash32String.cpp.

// DWARF BrnResourceRegistrar.cpp:21 `extern int32_t KI_DEBUG_PRINT_FILE_IO` (external linkage, defined in this file; ARTIST
// 0x82FFB828, zero in the image).
int32_t KI_DEBUG_PRINT_FILE_IO = 0;

namespace BrnSound
{
namespace Logic
{
    // =========================================================================
    // RequestedResource
    // =========================================================================

    // 0x826ADAE8 -- build a RequestedResource from the QueuedResource the load was driven from (DWARF
    // BrnResourceRegistrar.h:182, parameter lQueueItem). ARTIST stores the members in declaration order with
    // mReferenceList's constructor (the helper's capacity word and Clear, 0x826ADB68..0x826ADB8C) between the
    // handle and the file type, so they are member initialisers.
    ResourceRegistrar::RequestedResource::RequestedResource(const QueuedResource& lQueueItem)
        : miResourceNameHash(lQueueItem.GetResourceNameHash()),
          miFileNameHash(lQueueItem.GetFileNameHash()),
          mResourceHandle(lQueueItem.mResourceHandle),
          meFileType(lQueueItem.meType),
          miPoolId(lQueueItem.miPoolId)
    {
        // macFileName (+0x00) <- CgsCore::StrnCpy(src bundle name, KU_MAX_FILENAME): ARTIST 0x826ADBA0..0x826ADC7C inlines its
        // length assert ("String too long: ", CgsStringUtils.h:55) before the strncpy, then stores 0 @+0x3F.
        CgsCore::StrnCpy(macFileName, lQueueItem.macFileName, 64);
        macFileName[63] = 0;

        // If the source carried a requester, record it in the requester list.
        if (lQueueItem.mpResourceRequester != 0)
        {
            mReferenceList.AddTail(lQueueItem.mpResourceRequester);
        }
    }

    // RequestedResource's assignment is the implicit member-wise one (DWARF BrnResourceRegistrar.h:174 declares
    // none; ARTIST 0x826C6760 copies macFileName, the two hashes, the handle, then calls the helper's operator=
    // 0x826AAA28 and copies the file type and pool id).

    // 0x826ADCA8 -- move every requester-list node whose payload == lpRequestedResource from used -> free;
    // return true iff at least one was removed. DWARF (BrnResourceRegistrar.h:468 lbChangedReferenceCount,
    // :470 lpNode): the loop calls LinkedListHelper::Find (out of line, 0x826A5F48) and RemoveNode.
    bool ResourceRegistrar::RequestedResource::ClearReferencesToResource(IResourceRequester* lpRequestedResource)
    {
        bool lbChangedReferenceCount = false;
        CgsContainers::LinkedListNode<IResourceRequester*>* lpNode = mReferenceList.Find(lpRequestedResource);
        while (lpNode != 0)
        {
            lbChangedReferenceCount = true;
            mReferenceList.RemoveNode(lpNode);
            lpNode = mReferenceList.Find(lpRequestedResource);
        }
        return lbChangedReferenceCount;
    }

    // =========================================================================
    // QueuedResource
    // =========================================================================

    // 0x82695710 -- build a queued (unload) item from a RequestedResource node payload (DWARF
    // BrnResourceRegistrar.h:114, parameter lRequestResource). The members are initialised in declaration order
    // (ARTIST 0x82695738..0x8269576C: handle, name hash, prepare state 0, state E_COMPLETE (the ctor really sets 5),
    // type, requester 0, pool id, mbRelinquished 0; mResourceId is not written), then the file name goes through
    // CgsCore::StrnCpy (ARTIST inlines its "String too long: " assert, CgsStringUtils.h:55) and the embedded
    // receiver queue is bound (cap 0xC0, align 16, buffer at +0x18) and cleared.
    ResourceRegistrar::QueuedResource::QueuedResource(const RequestedResource& lRequestResource)
        : mResourceHandle(lRequestResource.mResourceHandle),
          muResourceNameHash(lRequestResource.miResourceNameHash),
          meTypePrepareState(0),
          meState(E_COMPLETE),
          meType(lRequestResource.meFileType),
          mpResourceRequester(0),
          miPoolId(lRequestResource.miPoolId),
          mbRelinquished(false)
    {
        CgsCore::StrnCpy(macFileName, lRequestResource.macFileName, 64);

        mReceiverQueue.Construct();
    }

    // 0x82697BA0 -- build a fresh load request from the public LoadAsset arguments (DWARF BrnResourceRegistrar.h:108,
    // cpp:592 in the unity path: the BrnSoundUnity CU dump lists StrnCpy, ID::Construct, the receiver queue's Construct,
    // SetHash and a StrStream). The handle is not initialised (ARTIST stores nothing at +0x118), the member stores
    // follow the declaration order, and the bundle name goes through CgsCore::StrnCpy like the other constructor's.
    ResourceRegistrar::QueuedResource::QueuedResource(
        const char* lpcResourceName, const char* lpcFileName,
        IResourceRequester* lpResourceRequester, s32 liBundleId, EType leType)
        : meTypePrepareState(0),
          meType(leType),
          mpResourceRequester(lpResourceRequester),
          miPoolId(liBundleId),
          mbRelinquished(false)
    {
        CGS_ASSERT_AT(lpcResourceName || lpcFileName, "lpcResourceName || lpcFileName", BRN_RESOURCEREGISTRAR_CPP_FILE, 592);

        if (lpcFileName)
        {
            CgsCore::StrnCpy(macFileName, lpcFileName, 64);
            macFileName[63] = 0;
            meState = E_IDLE;
        }
        else
        {
            macFileName[0] = 0;
            meState = E_REQUESTING_RESOURCE;
        }

        if (lpcResourceName)
        {
            mResourceId.Construct(lpcResourceName);
            muResourceNameHash = rw::RwHash32String(lpcResourceName, rw::KU_FNV_OFFSET_BASIS);
        }
        else
        {
            mResourceId.SetHash(0);
            muResourceNameHash = 0;
        }

        mReceiverQueue.Construct();
    }

    // 0x827007E8 -- load bundle -> acquire named resource -> optional AttribSys vault.
    bool ResourceRegistrar::QueuedResource::Prepare(ResourceRegistrar& lrOwner)
    {
        // DWARF BrnResourceRegistrar.cpp:765: :767 lRequestInterface (the registrar's request interface, taken
        // once up front: ARTIST computes its address before the dispatch), :792.. lpEvent / lpLoad / liEventSize,
        // :835.. lpAcquire, :862 lbDone.
        BrnResource::GameDataIO::RequestInterface<4096>& lRequestInterface = lrOwner.GetResourceRequestInterface();
        const CgsModule::Event* lpEvent = 0;
        s32 liEventSize = 0;

        switch (meState)
        {
        case 0:
            meState = E_IDLE;
            // ARTIST 0x82700860..0x8270089C: the KI_DEBUG_PRINT_FILE_IO print of the bundle name.
            if (KI_DEBUG_PRINT_FILE_IO)
            {
                BrnSound::Debug::DebugComponent::mLogCombined
                    << "Resource Registrar: Load Bundle: " << macFileName << "\n";
            }
            lRequestInterface.LoadBundle(
                &mReceiverQueue, 1, 6, macFileName, false);
            // fall through: a response cannot normally exist in the same frame.
        case 1:
        {
            meState = E_WAIT_BUNDLE_LOAD;
            if (mReceiverQueue.GetLength() <= 0)
                return false;
            const s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(liType == 2,
                "mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize ) == CgsResource::ResourceIO::EVENT_LOADBUNDLE", BRN_RESOURCEREGISTRAR_CPP_FILE, 797);
            const CgsResource::Events::LoadBundleResponse* lpLoad =
                reinterpret_cast<const CgsResource::Events::LoadBundleResponse*>(lpEvent);
            CGS_ASSERT_AT(lpLoad != 0, "lpEvent", BRN_RESOURCEREGISTRAR_CPP_FILE, 799);
            CGS_ASSERT_AT(lpLoad->miEventId == 1,
                "lpLoad->GetEventId() == E_USER_BUNDLE_LOAD_REQUEST_ID", BRN_RESOURCEREGISTRAR_CPP_FILE, 801);
            // fall through to the resource-acquire leg.
        }
        case 2:
            meState = E_REQUESTING_RESOURCE;
            if (muResourceNameHash != 0)
            {
                mReceiverQueue.Clear();
                lRequestInterface.AcquireResource(&mReceiverQueue, 2, miPoolId, mResourceId);
            }
            else
            {
                // The console stamps ready here but reports it on the following tick.
                meState = E_COMPLETE;
                return false;
            }
            // fall through: wait for the resource module's response.
        case 3:
        {
            meState = E_WAIT_RESOURCE;
            if (mReceiverQueue.GetLength() <= 0)
                return false;
            const s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(liType == 4,
                "mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize ) == CgsResource::ResourceIO::EVENT_ACQUIRERESOURCE", BRN_RESOURCEREGISTRAR_CPP_FILE, 840);
            const CgsResource::Events::AcquireResourceResponse* lpAcquire =
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_AT(lpAcquire != 0, "lpAcquire", BRN_RESOURCEREGISTRAR_CPP_FILE, 843);
            CGS_ASSERT_AT(lpAcquire->miEventId == 2,
                "lpAcquire->GetEventId() == E_USER_RESOURCE_REQUEST_ID", BRN_RESOURCEREGISTRAR_CPP_FILE, 845);

            // DWARF CgsResourceIOEvents.h:816 GetHandle(); ARTIST compares mResourceId against the response's id
            // and the response handle's id in place (no local copy of the handle).
            CGS_ASSERT_AT(mResourceId == lpAcquire->GetResourceId() &&
                       mResourceId == lpAcquire->GetHandle().GetResourceId(),
                "ResourceRegistrar : The resource system gave us the wrong resource.", BRN_RESOURCEREGISTRAR_CPP_FILE, 849);
            mResourceHandle = lpAcquire->GetHandle();
            mReceiverQueue.Clear();
            // fall through to the resource-class leg.
        }
        case 4:
        {
            meState = E_TYPE_SPECIFIC_PREPARE;
            bool lbDone = false;
            switch (meType)
            {
            case E_DATA:
                lbDone = true;
                break;
            case E_ATTRIBSYS:
                lbDone = PrepareAttribSys(lrOwner);
                break;
            }
            if (lbDone)
            {
                meState = E_COMPLETE;
                return true;
            }
            return false;
        }
        case 5:
            meState = E_COMPLETE;
            return true;
        case 9:
            meState = E_REQUEST_ALREADY_MADE;
            return false;
        default:
            CGS_FAIL_AT("ResourceRegistrar::QueuedResource::Prepare() - Bad State", BRN_RESOURCEREGISTRAR_CPP_FILE, 898);
            return false;
        }
    }

    // 0x827005D0 -- unregister the vault, clear its handle, then unload its bundle.
    bool ResourceRegistrar::QueuedResource::Release(ResourceRegistrar& lrOwner)
    {
        // DWARF BrnResourceRegistrar.cpp:632: :648 lbDone, :713 lpEvent / :714 liEventSize / :722 lpUnLoad. The
        // type-specific step is a switch on meType whose E_DATA and default arms leave lbDone true (ARTIST
        // 0x8270066C `li r3,1` joins them; E_ATTRIBSYS jumps past it with ReleaseAttribSys' result).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventSize = 0;

        switch (meState)
        {
        case E_IDLE:
            break;
        case E_COMPLETE:
        case E_TYPE_SPECIFIC_RELEASE:
        {
            meState = E_TYPE_SPECIFIC_RELEASE;
            bool lbDone = false;
            switch (meType)
            {
            case E_DATA:
                lbDone = true;
                break;
            case E_ATTRIBSYS:
                lbDone = ReleaseAttribSys(lrOwner);
                break;
            default:
                CGS_FAIL_AT("Bad State", BRN_RESOURCEREGISTRAR_CPP_FILE, 664);
                lbDone = true;
                break;
            }
            if (!lbDone)
                return false;
        }
            // fall through.
        case E_UNREQUESTING_RESOURCE:
            meState = E_UNREQUESTING_RESOURCE;
            mResourceHandle.Clear();
            if (macFileName[0])
            {
                lrOwner.mResourceRequestInterface.UnloadBundle(
                    &mReceiverQueue, 4, miPoolId, macFileName);
            }
            // fall through.
        case E_UNREQUESTING_BUNDLE:
            meState = E_UNREQUESTING_BUNDLE;
            if (macFileName[0])
            {
                // ARTIST 0x827006CC..0x82700704: KI_DEBUG_PRINT_FILE_IO (extern, BrnResourceRegistrar.cpp:21) gates a
                // three-part print to the sound debug log (off_82F2F9BC == DebugComponent::mLogCombined).
                if (KI_DEBUG_PRINT_FILE_IO)
                {
                    BrnSound::Debug::DebugComponent::mLogCombined
                        << "Resource Registrar: Unloading Bundle: " << macFileName << "\n";
                }
                if (mReceiverQueue.GetLength() <= 0)
                    return false;
                const s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                CGS_ASSERT_AT(liType == 3,
                    "mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize ) == CgsResource::ResourceIO::EVENT_UNLOADBUNDLE", BRN_RESOURCEREGISTRAR_CPP_FILE, 717);
                const CgsResource::Events::UnloadBundleResponse* lpUnload =
                    reinterpret_cast<const CgsResource::Events::UnloadBundleResponse*>(lpEvent);
                CGS_ASSERT_AT(lpUnload != 0, "lpEvent", BRN_RESOURCEREGISTRAR_CPP_FILE, 720);
                CGS_ASSERT_AT(lpUnload->miEventId == 4,
                    "lpUnLoad->GetEventId() == E_USER_BUNDLE_UNLOAD_REQUEST_ID", BRN_RESOURCEREGISTRAR_CPP_FILE, 725);
            }
            break;
        default:
            CGS_FAIL_AT("Bad State in release machine", BRN_RESOURCEREGISTRAR_CPP_FILE, 745);
            return false;
        }
        meState = E_IDLE;
        return true;
    }

    // 0x826FBD68 -- register this acquired handle as a resident AttribSys vault. A switch on
    // meTypePrepareState (ARTIST cmplwi / blt / beq, 0x826FBD80..0x826FBD90): each case stores its own step
    // first (0x826FBDA0 / 0x826FBDCC / 0x826FBE80) and falls into the next; any other value returns false.
    bool ResourceRegistrar::QueuedResource::PrepareAttribSys(ResourceRegistrar& lrOwner)
    {
        // DWARF BrnResourceRegistrar.cpp:916, local :925 lAttribSysInterface (the registrar's accessor result).
        CgsAttribSys::AttribSysIO::AttribSysRequestInterface<2048>& lAttribSysInterface = lrOwner.GetAttribsysRequestInterface();
        switch (meTypePrepareState)
        {
        case 0:
            meTypePrepareState = 0;
            mReceiverQueue.Clear();
            lAttribSysInterface.RegisterVault(
                &mReceiverQueue, mResourceHandle, 3,
                CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT);
            // fall through.
        case 1:
        {
            meTypePrepareState = 1;
            if (mReceiverQueue.GetLength() <= 0)
                break;
            const CgsModule::Event* lpEvent = 0;
            s32 liEventSize = 0;
            const s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(liType == 3,
                "mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize ) == CgsAttribSys::AttribSysIO::E_OUT_EVENT_VAULT_REGISTERED", BRN_RESOURCEREGISTRAR_CPP_FILE, 958);
            const CgsAttribSys::AttribSysIO::VaultRegisteredResponse* lpRegistered =
                reinterpret_cast<const CgsAttribSys::AttribSysIO::VaultRegisteredResponse*>(lpEvent);
            CGS_ASSERT_AT(lpRegistered != 0, "lpVaultRegistered", BRN_RESOURCEREGISTRAR_CPP_FILE, 965);
            CGS_ASSERT_AT(lpRegistered->GetEventId() == 3,
                "lpVaultRegistered->GetEventId() == E_USER_ATTRIBSYS_REQUEST_ID", BRN_RESOURCEREGISTRAR_CPP_FILE, 966);
            mReceiverQueue.Clear();
            // fall through.
        }
        case 2:
            meTypePrepareState = 2;
            return true;
        }
        return false;
    }

    // 0x826FBE98 -- unregister the resident vault before its bundle is released.
    bool ResourceRegistrar::QueuedResource::ReleaseAttribSys(ResourceRegistrar& lrOwner)
    {
        // DWARF BrnResourceRegistrar.cpp:996 (local :1005 lAttribSysInterface, :1034 lpEvent, :1035 liEventSize,
        // :1042 lpVaultUnRegistered); ARTIST's dispatch is a switch over meTypePrepareState (cmplwi 1 / blt / beq /
        // cmplwi 3 / blt), the `Bad State.` assert at :1064 its default.
        CgsAttribSys::AttribSysIO::AttribSysRequestInterface<2048>& lAttribSysInterface = lrOwner.GetAttribsysRequestInterface();
        switch (meTypePrepareState)
        {
        case 0:
            meTypePrepareState = 0;
            mReceiverQueue.Clear();
            lAttribSysInterface.UnregisterVault(
                &mReceiverQueue, mResourceHandle, 3);
            // fall through.
        case 1:
        {
            meTypePrepareState = 1;
            if (mReceiverQueue.GetLength() <= 0)
                break;
            const CgsModule::Event* lpEvent = 0;
            s32 liEventSize = 0;
            const s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_AT(liType == 5,
                "mReceiverQueue.GetFirstEvent( &lpEvent, &liEventSize ) == CgsAttribSys::AttribSysIO::E_OUT_EVENT_VAULT_UNREGISTERED", BRN_RESOURCEREGISTRAR_CPP_FILE, 1038);
            const CgsAttribSys::AttribSysIO::VaultUnregisteredResponse* lpUnregistered =
                reinterpret_cast<const CgsAttribSys::AttribSysIO::VaultUnregisteredResponse*>(lpEvent);
            CGS_ASSERT_AT(lpUnregistered != 0, "lpVaultUnRegistered", BRN_RESOURCEREGISTRAR_CPP_FILE, 1045);
            CGS_ASSERT_AT(lpUnregistered->GetEventId() == 3,
                "lpVaultUnRegistered->GetEventId() == E_USER_ATTRIBSYS_REQUEST_ID", BRN_RESOURCEREGISTRAR_CPP_FILE, 1046);
            mReceiverQueue.Clear();
            // fall through.
        }
        case 2:
            meTypePrepareState = 2;
            return true;
        default:
            CGS_FAIL_AT("Bad State.", BRN_RESOURCEREGISTRAR_CPP_FILE, 1064);
            break;
        }
        return false;
    }

    // =========================================================================
    // ResourceRegistrar
    // =========================================================================

    // 0x826B0470
    void ResourceRegistrar::Construct()
    {
        // The two request interfaces: the queue's Construct, then the interface's Clear (DWARF h:42 Construct calls
        // RequestInterface<4096>::Construct, VariableEventQueue<4096,16>::Construct, RequestInterface<4096>::Clear).
        mResourceRequestInterface.mRequestQueue.Construct();
        mResourceRequestInterface.Clear();
        mAttribSysRequestInterface.mRequestQueue.Construct();
        mAttribSysRequestInterface.mRequestQueue.Clear();

        // The three pools: LinkedListHelper::Clear (DWARF CgsLinkedList.h:269) -- free list seeded with the node
        // pool from the count word the helper's constructor stored, used list empty (ARTIST 0x826B04CC / 0x826B04F4
        // / 0x826B0524 read it back with `lwz r5,0(...)`).
        mLoadedResourceList.Clear();
        mLoadingQueuedResourceList.Clear();
        mUnLoadingQueuedResourceList.Clear();

        // The removal-candidate map: empty-but-usable (count word -> 0). X360 stores 0 to a1[3164].
        mapRemovalCandidates.Clear();
    }

    // DWARF BrnResourceRegistrar.h:289 / cpp:449 (no locals; the BrnSoundUnity unit inlines it into RemoveRequests, whose
    // assert names it): a requester has something queued when SearchQueued finds an item of its own, any resource type.
    bool ResourceRegistrar::DoesRequesterHaveAnyQueued(IResourceRequester* lpRequester)
    {
        return SearchQueued(lpRequester, false, 0);
    }

    // 0x826B0A60 -- is there a loading-queued item for lpRequester (optionally matching liResourceType)?
    // X360 prototype: SearchQueued(this, a2 /*requester*/, a3 /*match-type bool*/, a4 /*resource type*/).
    // The X360 reads the NODE pointer; the QueuedResource data lives at node+8, so Head[76] (node byte
    // 304) == data +0x128 == miResourceNameHash and Head[80] (node byte 320) == data +0x138 == mpResourceRequester.
    // Match: (!lbMatchType || liResourceType == miResourceNameHash) && lpRequester == mpResourceRequester.
    bool ResourceRegistrar::SearchQueued(IResourceRequester* lpRequester, bool lbMatchType, u32 luResourceType)
    {
        // DWARF BrnResourceRegistrar.h:249: the type is uint32_t (ARTIST cmplw at 0x826B0AD0). The assert
        // is the node iterator's GetData() (node + 8, `addic.` at 0x826B0AA4) on the unity path cpp:478;
        // the not-found result is a register zeroed before the walk (li r25,0 / mr r3,r25) while a match
        // returns 1 directly, the threaded exit of a found-flag loop (local name not in the dump).
        bool lbFound = false;
        QueuedNode* lpIterator = mLoadingQueuedResourceList.GetHead();
        while (lpIterator)
        {
            CGS_ASSERT_AT(&lpIterator->mData, "lpIterator->GetData()", BRN_RESOURCEREGISTRAR_CPP_FILE, 478);

            if ((!lbMatchType || luResourceType == lpIterator->mData.muResourceNameHash) &&
                lpRequester == lpIterator->mData.mpResourceRequester)
            {
                lbFound = true;
                break;
            }
            lpIterator = static_cast<QueuedNode*>(lpIterator->GetNextNode());
        }
        return lbFound;
    }

    // 0x826B0B08 -- resolve (file name, resource name) -> ResourceHandle*, or 0.
    // DWARF BrnResourceRegistrar.cpp:536 (locals :538 liResourceNameHash, :540 liFileNameHash, :546 lpIterator,
    // :550 lpData, :556 lDebugId). The loaded list's data lives at node+8; ARTIST compares the file-name hash
    // (data +0x44) before the resource-name hash (+0x40).
    CgsResource::ResourceHandle* ResourceRegistrar::GetResource(const char* lpcFileName,
                                                                const char* lpcResourceName)
    {
        const u32 liResourceNameHash = rw::RwHash32String(lpcResourceName, rw::KU_FNV_OFFSET_BASIS);
        u32 liFileNameHash = 0;
        if (lpcFileName)
        {
            liFileNameHash = rw::RwHash32String(lpcFileName, rw::KU_FNV_OFFSET_BASIS);
        }

        RequestedNode* lpIterator = mLoadedResourceList.GetHead();
        while (lpIterator)
        {
            RequestedResource* lpData = &lpIterator->mData;
            if (lpData->miFileNameHash == liFileNameHash && lpData->miResourceNameHash == liResourceNameHash)
            {
                // Debug cross-check: the CRC name hash must equal the stored resource id.
                CgsResource::ID lDebugId;
                lDebugId.Construct(lpcResourceName);
                CGS_ASSERT_AT(lDebugId == lpData->mResourceHandle.GetResourceId(),
                              "lDebugId == lpData->mResourceHandle.GetResourceId()", BRN_RESOURCEREGISTRAR_CPP_FILE, 559);
                return &lpData->mResourceHandle;
            }
            lpIterator = static_cast<RequestedNode*>(lpIterator->GetNextNode());
        }
        return 0;
    }

    // 0x826E2220 -- pull a requester's outstanding requests out of the broker.
    void ResourceRegistrar::RemoveRequests(IResourceRequester* lpRequester)
    {
        CGS_ASSERT_AT(!DoesRequesterHaveAnyQueued(lpRequester), "!DoesRequesterHaveAnyQueued( lpResourceRequester )",
                      BRN_RESOURCEREGISTRAR_CPP_FILE, 367);

        // DWARF :369 lpIterator, :373 lpData; the AddNodeToRemoveResourceCandidateList call is inlined here by ARTIST.
        for (RequestedNode* lpIterator = mLoadedResourceList.GetHead();
             lpIterator;
             lpIterator = static_cast<RequestedNode*>(lpIterator->GetNextNode()))
        {
            RequestedResource* lpData = &lpIterator->mData;
            if (lpData->ClearReferencesToResource(lpRequester))
            {
                AddNodeToRemoveResourceCandidateList(lpIterator);
            }
        }
    }

    // BrnResourceRegistrar.cpp:398.  A zone can leave the streaming set while
    // its resource-only request is still pending.  Mark the matching queued
    // request relinquished so UpdateRequests retires it without notifying the
    // requester, then clear an already-loaded reference to the same resource.
    void ResourceRegistrar::RemoveRefsToResource(IResourceRequester* lpRequester,
                                                  const char* lpcResourceName)
    {
        // ARTIST 0x826B08C4..0x826B08F0: one assert over both pointers (:400), then the hash.
        CGS_ASSERT_AT(lpRequester && lpcResourceName, "( lpRequester ) && ( lpcResourceName )", BRN_RESOURCEREGISTRAR_CPP_FILE, 400);
        const u32 lu32NameHash =
            rw::RwHash32String(lpcResourceName, rw::KU_FNV_OFFSET_BASIS);

        // DWARF :404 lpQueuedIterator, :417 lpIterator, :421 lpData; the loop-body assert is the node-data
        // accessor's (ARTIST 0x826B092C `addic. r11,r31,8`, line 407).
        for (QueuedNode* lpQueuedIterator = mLoadingQueuedResourceList.GetHead();
             lpQueuedIterator;
             lpQueuedIterator =
                 static_cast<QueuedNode*>(lpQueuedIterator->GetNextNode()))
        {
            CGS_ASSERT_AT(&lpQueuedIterator->mData, "lpQueuedIterator->GetData()", BRN_RESOURCEREGISTRAR_CPP_FILE, 407);
            if (lu32NameHash == lpQueuedIterator->mData.muResourceNameHash &&
                lpRequester == lpQueuedIterator->mData.mpResourceRequester)
            {
                lpQueuedIterator->mData.mbRelinquished = true;
                lpQueuedIterator->mData.mpResourceRequester = 0;
            }
        }

        for (RequestedNode* lpIterator = mLoadedResourceList.GetHead();
             lpIterator;
             lpIterator = static_cast<RequestedNode*>(lpIterator->GetNextNode()))
        {
            RequestedResource* lpData = &lpIterator->mData;
            if (lu32NameHash == lpData->miResourceNameHash &&
                lpData->ClearReferencesToResource(lpRequester))
            {
                AddNodeToRemoveResourceCandidateList(lpIterator);
            }
        }
    }

    // 0x826B0560 -- resolve completed loads. DWARF BrnResourceRegistrar.cpp:104 (locals :109 lpQueuedIter, :118
    // lFileNameHash, :119 lResourceNameHash, :120 lbDoIncrement, :122 lpLoadedIter, :130 lStrStream, :149 luNodeIndex,
    // :165 lbEffectHasOtherRequests, :166 lpComparedQueuedIter, :202 lpRemove): each queued item's bundle and resource
    // hashes are looked up in the loaded list. ARTIST has no `break` after a match: the queued node is recycled, the
    // outer cursor moves to the node after it (lbDoIncrement false) and the loaded-list walk runs on to its end.
    void ResourceRegistrar::UpdateRequests()
    {
        QueuedNode* lpQueuedIter = mLoadingQueuedResourceList.GetHead();
        while (lpQueuedIter)
        {
            const u32 lFileNameHash = lpQueuedIter->GetData()->GetFileNameHash();
            const u32 lResourceNameHash = lpQueuedIter->GetData()->GetResourceNameHash();
            bool lbDoIncrement = true;

            for (RequestedNode* lpLoadedIter = mLoadedResourceList.GetHead();
                 lpLoadedIter;
                 lpLoadedIter = lpLoadedIter->GetNext())
            {
                if (lpLoadedIter->GetData()->miResourceNameHash == lResourceNameHash &&
                    lpLoadedIter->GetData()->miFileNameHash == lFileNameHash)
                {
                    // ARTIST 0x826B0684..0x826B0754: the streamed state assert (li r5,0x89), message operands "State=",
                    // the state, "Bundle=", the bundle name, "Res=", the resource-name hash and a newline.
                    CGS_ASSERT_STREAM_AT(
                        lpQueuedIter->GetData()->meState == QueuedResource::E_REQUEST_ALREADY_MADE ||
                        lpQueuedIter->GetData()->meState == QueuedResource::E_COMPLETE ||
                        lpQueuedIter->GetData()->meState == QueuedResource::E_IDLE ||
                        lpQueuedIter->GetData()->meState == QueuedResource::E_REQUESTING_RESOURCE,
                        "State=" << lpQueuedIter->GetData()->meState
                        << "Bundle=" << lpQueuedIter->GetData()->macFileName
                        << "Res=" << lpQueuedIter->GetData()->muResourceNameHash << "\n",
                        BRN_RESOURCEREGISTRAR_CPP_FILE, 137);

                    if (!lpQueuedIter->GetData()->mbRelinquished)
                    {
                        if (lpQueuedIter->GetData()->mpResourceRequester != 0)
                        {
                            // Transfer the queued requester onto the loaded node's requester list.
                            lpLoadedIter->GetData()->mReferenceList.AddTail(lpQueuedIter->GetData()->mpResourceRequester);

                            // Drop the loaded node from the removal candidates if it was queued for GC.
                            const u32 luNodeIndex = mapRemovalCandidates.FindFirstInstanceOf(lpLoadedIter);
                            if (luNodeIndex != mapRemovalCandidates.KU_INVALID)
                            {
                                mapRemovalCandidates.EraseFast(luNodeIndex);
                            }
                        }

                        // ARTIST 0x826B0770 (`beq 0x826B07A4`) skips only the transfer above: the other-requests scan and
                        // the ResourcesAreReady call (0x826B07A4..0x826B0804) are not under the requester test.
                        bool lbEffectHasOtherRequests = false;
                        for (QueuedNode* lpComparedQueuedIter = mLoadingQueuedResourceList.GetHead();
                             lpComparedQueuedIter;
                             lpComparedQueuedIter = lpComparedQueuedIter->GetNext())
                        {
                            if (lpComparedQueuedIter != lpQueuedIter &&
                                lpComparedQueuedIter->GetData()->mpResourceRequester ==
                                    lpQueuedIter->GetData()->mpResourceRequester)
                            {
                                lbEffectHasOtherRequests = true;
                                break;
                            }
                        }
                        if (!lbEffectHasOtherRequests)
                        {
                            lpQueuedIter->GetData()->mpResourceRequester->ResourcesAreReady();
                        }
                    }
                    else
                    {
                        if (!mapRemovalCandidates.Contains(lpLoadedIter))
                        {
                            AddNodeToRemoveResourceCandidateList(lpLoadedIter);
                        }
                    }

                    QueuedNode* lpRemove = lpQueuedIter;
                    lpQueuedIter = lpQueuedIter->GetNext();
                    mLoadingQueuedResourceList.RemoveNode(lpRemove);
                    lbDoIncrement = false;
                }
            }

            if (lbDoIncrement)
            {
                lpQueuedIter = lpQueuedIter->GetNext();
            }
        }
    }

    // 0x82702108 -- step each queued item. DWARF BrnResourceRegistrar.cpp:233 (locals lpIterator :238,
    // lpQueuedResource :243 / :270, lLoadedResource :255, lpNodeToDelete :278); the asserts are ARTIST's
    // li r5,0xf4 / 0x10f over the node's GetData() (message string 0x820B882C).
    void ResourceRegistrar::UpdateQueued()
    {
        // Loading queue: Prepare() each; when ready, promote to the requested list (AddTail) and leave the
        // queued node in place (the requested-list promotion is the visible effect; the queued node is
        // reclaimed through the requested-match path in UpdateRequests).
        QueuedNode* lpIterator = mLoadingQueuedResourceList.GetHead();
        while (lpIterator != 0)
        {
            QueuedResource* lpQueuedResource = lpIterator->GetData();
            CGS_ASSERT_AT(lpQueuedResource, "lpQueuedResource", BRN_RESOURCEREGISTRAR_CPP_FILE, 244);
            if (lpQueuedResource->Prepare(*this))
            {
                RequestedResource lLoadedResource(*lpQueuedResource);
                mLoadedResourceList.AddTail(lLoadedResource);
            }
            lpIterator = lpIterator->GetNext();
        }

        // Unloading queue: Release() each; move finished nodes back to the free list.
        lpIterator = mUnLoadingQueuedResourceList.GetHead();
        while (lpIterator != 0)
        {
            QueuedResource* lpQueuedResource = lpIterator->GetData();
            CGS_ASSERT_AT(lpQueuedResource, "lpQueuedResource", BRN_RESOURCEREGISTRAR_CPP_FILE, 271);
            if (lpQueuedResource->Release(*this))
            {
                QueuedNode* lpNodeToDelete = lpIterator;
                lpIterator = lpIterator->GetNext();
                mUnLoadingQueuedResourceList.RemoveNode(lpNodeToDelete);
            }
            else
            {
                lpIterator = lpIterator->GetNext();
            }
        }
    }

    // 0x826E2080 -- GC removal candidates into the unloading queued list (batch cap K_MAX_NUM_QUEUED_RESOURCES),
    // then AppendArray the un-GC'd remainder back into the candidate map. DWARF BrnResourceRegistrar.cpp:301
    // (luNodeIndex :303, lpListNode :307, lpToDelete :314, lpDataToDelete :315, lUnloadingItem :319,
    // lapRemainingRemovalCandidates :329, luRemainingRemovalCandidateIndex :330): the candidate count is read
    // through GetLength() on every iteration, and the remainder map exists only on the batch-full path.
    void ResourceRegistrar::ClearUnreferancedFiles()
    {
        for (u32 luNodeIndex = 0; luNodeIndex < mapRemovalCandidates.GetLength(); ++luNodeIndex)
        {
            RequestedNode* lpListNode = mapRemovalCandidates[luNodeIndex];

            // The candidate must have no live requesters left.
            CGS_ASSERT_AT(lpListNode->GetData()->GetNumberOfReferences() == 0,
                          "lpListNode->GetData()->GetNumberOfReferences() == 0", BRN_RESOURCEREGISTRAR_CPP_FILE, 311);

            RequestedNode* lpToDelete = lpListNode;
            RequestedResource* lpDataToDelete = lpToDelete->GetData();

            // Build an unloading QueuedResource from the requested node and AddHead it onto the unload list.
            QueuedResource lUnloadingItem(*lpDataToDelete);
            CGS_ASSERT_AT(mUnLoadingQueuedResourceList.AddHead(lUnloadingItem),
                          "mUnLoadingQueuedResourceList.AddHead( lUnloadingItem )", BRN_RESOURCEREGISTRAR_CPP_FILE, 320);

            // Retire the requested node (used -> free) now that it is unloading.
            mLoadedResourceList.RemoveNode(lpToDelete);

            // Batch cap: stop GC'ing once the unloading list has reached 18 in flight and carry the
            // candidates after this one back into the map.
            if (mUnLoadingQueuedResourceList.CountElements() == 18)
            {
                CgsContainers::Array<RequestedNode*, 124> lapRemainingRemovalCandidates;
                lapRemainingRemovalCandidates.Clear();
                for (u32 luRemainingRemovalCandidateIndex = luNodeIndex + 1;
                     luRemainingRemovalCandidateIndex < mapRemovalCandidates.GetLength();
                     ++luRemainingRemovalCandidateIndex)
                {
                    lapRemainingRemovalCandidates.Append(mapRemovalCandidates[luRemainingRemovalCandidateIndex]);
                }
                mapRemovalCandidates.Clear();
                mapRemovalCandidates.AppendArray(lapRemainingRemovalCandidates);
                return;
            }
        }

        mapRemovalCandidates.Clear();
    }

    // 0x82702228
    void ResourceRegistrar::Update()
    {
        mResourceRequestInterface.Clear();
        mAttribSysRequestInterface.mRequestQueue.Clear();

        CGS_ASSERT_AT(mAttribSysRequestInterface.mRequestQueue.GetLength() == 0,
                      "mAttribSysRequestInterface.GetRequestQueue()->GetLength() == 0", BRN_RESOURCEREGISTRAR_CPP_FILE, 513);
        CGS_ASSERT_AT(mResourceRequestInterface.mRequestQueue.GetLength() == 0,
                      "mResourceRequestInterface.GetRequestQueue()->GetLength() == 0", BRN_RESOURCEREGISTRAR_CPP_FILE, 514);

        UpdateRequests();
        UpdateQueued();
        ClearUnreferancedFiles();
    }

    // 0x826E1F88 -- append a load request; one for a bundle / resource already queued is marked
    // E_REQUEST_ALREADY_MADE first so UpdateRequests can merge its requester into the loaded entry.
    // DWARF BrnResourceRegistrar.cpp:64 (locals lFileNameHash :68, lResourceNameHash :69,
    // lbFileHasAlreadyBeenRequested :71, lpQueuedIter :72); the assert is ARTIST's li r5,0x4c.
    void ResourceRegistrar::AddRequest(QueuedResource& lQueuedResource)
    {
        const u32 lFileNameHash = lQueuedResource.GetFileNameHash();
        const u32 lResourceNameHash = lQueuedResource.GetResourceNameHash();
        bool lbFileHasAlreadyBeenRequested = false;

        for (QueuedNode* lpQueuedIter = mLoadingQueuedResourceList.GetHead();
             lpQueuedIter != 0;
             lpQueuedIter = lpQueuedIter->GetNext())
        {
            CGS_ASSERT_AT(lpQueuedIter->GetData(), "lpQueuedIter->GetData()", BRN_RESOURCEREGISTRAR_CPP_FILE, 76);
            if (lFileNameHash == lpQueuedIter->GetData()->GetFileNameHash() &&
                lResourceNameHash == lpQueuedIter->GetData()->GetResourceNameHash())
            {
                lbFileHasAlreadyBeenRequested = true;
                break;
            }
        }

        if (lbFileHasAlreadyBeenRequested)
        {
            lQueuedResource.MarkAsRequestAlreadyMade();
        }
        mLoadingQueuedResourceList.AddTail(lQueuedResource);
    }

    // 0x826E2348 -- public requester entry point. Pool 6 is the sound-data pool.
    void IResourceRequester::LoadAsset(const char* lpcBundleName,
                                       const char* lpcResourceName,
                                       ResourceRegistrar::EType leType)
    {
        CGS_ASSERT_AT(lpcBundleName, "lpFilename", BRN_RESOURCEREGISTRAR_CPP_FILE, 1086 /* ARTIST 0x826E2374 */);

        ResourceRegistrar::QueuedResource lRequest(
            lpcResourceName, lpcBundleName, this, 6, leType);
        GetResourceRegistrar().AddRequest(lRequest);
    }

    void IResourceRequester::LoadAsset(const char* lpcResourceName,
                                       EResourcePool lePool,
                                       ResourceRegistrar::EType leType)
    {
        CGS_ASSERT_AT(lpcResourceName, "lpcResourceName", BRN_RESOURCEREGISTRAR_CPP_FILE, 1155 /* ARTIST 0x826E23FC */);
        ResourceRegistrar::QueuedResource lRequest(
            lpcResourceName, 0, this, static_cast<s32>(lePool), leType);
        GetResourceRegistrar().AddRequest(lRequest);
    }

    CgsResource::ResourceHandle IResourceRequester::GetAsset(
        const char* lpcFilename, const char* lpcResourceName)
    {
        // Asserts on the unity path, cpp:1106 / :1110 (ARTIST 0x826B0C34 / 0x826B0C7C); DWARF local
        // lpResourceHandle (cpp:1108). ARTIST returns *lpResourceHandle after the assert (0x826B0C90): no
        // NULLResourceHandle fallback.
        CGS_ASSERT_AT(lpcResourceName, "lpResourceName", BRN_RESOURCEREGISTRAR_CPP_FILE, 1106);
        CgsResource::ResourceHandle* lpResourceHandle =
            GetResourceRegistrar().GetResource(lpcFilename, lpcResourceName);
        CGS_ASSERT_AT(lpResourceHandle, "lpResourceHandle", BRN_RESOURCEREGISTRAR_CPP_FILE, 1110);
        return *lpResourceHandle;
    }
}
}

