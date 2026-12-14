#include "GameSource/Resource/BrnGameDataModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"
#include "GameShared/GameClasses/Memory/CgsMemoryModule.h"   // MemoryModule::InitOptions
#include "GameSource/Resource/BrnResourceAllocator.h"        // Allocators::mpInternalDebugAllocator
#include "rw/rwcore_structs.h"                                // rw::IResourceAllocator / Resource / ResourceDescriptor
#include "rw/rwcore_general_alloc.h"                          // rw::core::GeneralResourceAllocator (CreateAllocators)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"    // [5b trace] (Construct runs at runtime, gpDebugPrint ready)
#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"             // Pool::InitOptions (CreatePools)
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameShared/GameClasses/Memory/CgsMemoryBank.h"                        // MemoryBank::Params (CreateBanks)
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"                    // MemoryIO Input/OutputBuffer (async pump)
#include "GameShared/GameClasses/System/Resource/CgsResourcePoolModule.h"       // SendCreatePoolMemoryRequest / DoCreatePoolRequest
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h"             // PoolIO::OutputBuffer (request transport)
#include "GameShared/GameClasses/System/Resource/CgsResourceModuleIO.h"         // ResourceIO::InputBuffer (CreatePool request input)
#include "GameShared/GameClasses/System/Resource/CgsLiveUpdateModuleIO.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"         // Events::LoadBundleRequest/AcquireResourceRequest (streaming)
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeIds.h"          // E_RESOURCETYPE_FONT (stream validation)
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h"            // EventReceiverQueue (acquire response receiver)
#include "GameSource/Resource/BrnMemoryMapData.h"                               // KAC_MEMORY_MAP_POOLS (the 27 real pools)
#include "GameSource/Resource/BrnGameDataModuleIO.h"                            // GameDataIO In/OutputBuffer (Update pump)
#include "GameShared/GameClasses/Core/CgsID.h"                                  // CgsIDUnCompress / CgsIDConvertToString / CgsIDCompress
#include "SharedClasses/DataLists/VehicleListEntry.h"
#include "GameSource/Sound/Vehicles/Engines/BrnEngineControl.h"                // EngineControl::GenerateEngineBundlePath
#include "SharedClasses/DataLists/ChallengeListResourceType.h"                  // ChallengeListResource (complete: the stage-10 ResourcePtr)
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                         // CgsCore::SPrintf
#include "GameShared/GameClasses/Development/CgsStrStream.h"                    // CgsDev::StrStream (prop bundle name build)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"               // CgsResource::ID::HashString
#include "GameShared/GameClasses/System/Resource/CgsDebugDatabaseInterface.h"       // CgsResource::DebugDatabaseInterface (the vehicle / challenge prepare stages)
#include <cstring>                                                              // memset / memcmp / strncmp
#include <cstdlib>                                                              // atoi (prop-instance zone number)
#include <xbdm.h>  // DmMapDevkitDrive
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"
#include "GameShared/GameClasses/System/CgsHardwareInit.h"
#define CGS_ARTIST_FILE "..\\..\\..\\GameSource\\Resource/BrnGameDataModule.cpp"

namespace CgsResource
{
    // DWARF CgsResourcePtr.cpp:4 prints this as an extern declaration; the body is CgsResourcePtr.cpp's (ARTIST 0x828E3658).
    CgsDev::StrStreamBase& operator<<(CgsDev::StrStreamBase& lLhs, const BaseResourcePtr& lPointer);
}

// BrnResource::GameDataModule - see the header. This pass reconstructs the rw-INDEPENDENT
// lifecycle spine (Prepare's base -> ResourceModule::Prepare core). The rw-allocator-gated
// bring-up (CreateBanks/CreatePools/CreateAllocators), the DLC/AttribSys/HUD/popup prepare
// stages, Construct, Update, Destruct and the ProcessXxxRequest handlers are DEFERRED.
namespace BrnResource
{
    // DWARF BrnGameDataModule.cpp:56-88: the module's file and resource names, internal (no extern in the
    // DWARF) non-const pointers in .data, in declaration order at ARTIST 0x82F2A6EC..0x82F2A748. ARTIST
    // reloads them at each use (e.g. ProcessGetPVSRequest 0x82670940 `lwz r3,-0x58d4(r11)`), and their
    // internal linkage lets the XDK hoist that load above the event slot's store as ARTIST does.
    static const char* KPC_TRAFFIC_DATA_FILENAME = "B5Traffic.bndl";
    static const char* KPC_FREEBURNCHALLENGELIST_DATA_FILENAME = "OnlineChallenges.bndl";
    static const char* KPC_VEHICLELIST_DATA_FILENAME = "Vehicles/VehicleList.bundle";
    static const char* KPC_STANDARD_ICETAKES_DATA_FILENAME = "Cameras.bundle";
    static const char* KPC_WHEELLIST_DATA_FILENAME = "Wheels/WheelList.bundle";
    static const char* KPC_AI_DATA_FILENAME = "AI.dat";
    static const char* KPAC_SURFACELIST_FILENAME = "surfacelist.bin";
    static const char* KPC_WORLD_COLLISION_FILENAME = "worldcol.bin";
    static const char* KPC_PVS_FILENAME = "pvs.bndl";
    static const char* KPC_TRAFFIC_DATA_RESOURCENAME = "BaseTraffic";
    static const char* KPC_VEHICLELIST_DATA_RESOURCENAME = "B5VehicleList";
    static const char* KPC_FREEBURNCHALLENGELIST_DATA_RESOURCENAME = "B5ChallengeList";
    static const char* KPC_STANDARD_ICETAKES_DATA_RESOURCENAME = "StandardICETakes";
    static const char* KPC_WHEELLIST_DATA_RESOURCENAME = "B5WheelList";
    static const char* KPC_AI_DATA_RESOURCENAME = "WorldMapData";
    static const char* KPC_WORLD_COLLISION_RESOURCENAME =
        "gamedb://criterion_burnout5/Burnout-PrePro/Scenes_New/renderworld2#39971";
    static const char* KPC_PVS_RESOURCENAME = "newgrid";
    static const char* KPC_HUDMESSAGES_DATA_FILENAME = "HudMessages.hm";
    static const char* KPC_HUDMESSAGES_DATA_RESOURCENAME = "HudMessages.hm";
    static const char* KPC_POPUPS_DATA_FILENAME = "Popups.pup";
    static const char* KPC_POPUPS_DATA_RESOURCENAME = "Popups.pup";
    static const char* KPC_PROP_PHYSICS_BUNDLE_FILENAME = "Props/PropPhysics.bundle";
    static const char* KPC_PROP_PHYSICS_RESOURCENAME = "PRP_PHYSICS_";
    static const char* KPC_PROP_INSTANCES_BUNDLE_FILENAME = "Props/Instances/TRK_UNIT";

    // ARTIST 82661758 -> 828F4558 forwards to the resource module's pool visitor.
    void GameDataModule::DebugReportPools(CgsResource::PoolModule::FPoolReportCallback lpfCallback,
                                         void* lpUserData)
    {
        mResourceModule.DebugReportPools(lpfCallback, lpUserData);
    }

    void GameDataModule::AssertNativeLayout()
    {
        CGS_STATIC_ASSERT((sizeof(CgsResource::ResourceModule) == 0x58280), "ARTIST resource allocation extent");
        CGS_STATIC_ASSERT((sizeof(GameDataEventSlot) == 0x30), "ARTIST event slot stride");
        CGS_STATIC_ASSERT((offsetof(GameDataEventSlot, mEvent) == 8), "ARTIST captured request");
        CGS_STATIC_ASSERT((offsetof(GameDataEventSlot, miResponseEventId) == 0x28), "ARTIST response event tag");
        CGS_STATIC_ASSERT((offsetof(GameDataEventSlot, miRefCount) == 0x2C), "ARTIST event reference count");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mePrepareStage) == 0x228), "ARTIST prepare stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miChallengeListPrepareStage) == 0x22C), "ARTIST challenge stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miVehicleListPrepareStage) == 0x230), "ARTIST vehicle stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miICEListPrepareStage) == 0x234), "ARTIST ICE stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miWheelListPrepareStage) == 0x238), "ARTIST wheel stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, meReleaseStage) == 0x23C), "ARTIST release stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miResourcePrepareStage) == 0x240), "ARTIST schema stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miHudMessagesPrepareStage) == 0x244), "ARTIST HUD stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mResourceModule) == 0x280), "ARTIST resource module");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mLiveUpdateModule) == 0x58500), "ARTIST live-update module");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mReceiverQueue) == 0x58A58), "ARTIST resource receiver");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mAttribSysReceiverQueue) == 0x60A70), "ARTIST attribute receiver");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maTypes) == 0x60E88), "ARTIST resource type table");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumTypes) == 0x61688), "ARTIST resource type count");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mAttribSysSchemaResourceID) == 0x61690), "ARTIST schema resource id");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mAttribSysModule) == 0x61698), "ARTIST attribute module");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mGameTalk) == 0x61908), "ARTIST GameTalk owner");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mDebugGameTalkInterface) == 0x65940), "ARTIST debug GameTalk interface");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mHudMessageController) == 0x65950), "ARTIST HUD messages");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mPopupController) == 0x65974), "ARTIST popup messages");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miPopupsPrepareStage) == 0x65998), "ARTIST popup stage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mpMemoryMap) == 0x6599C), "ARTIST memory-map pointer");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, macMapBuffer) == 0x659A0), "ARTIST memory-map storage");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mAllocatorList) == 0x681A0), "ARTIST allocator registry");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maGeneratedRawResources) == 0x68438), "ARTIST generated raw resources");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maGeneratedRawResourceDescriptors) == 0x68460), "ARTIST raw descriptors");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maGeneratedLinearAllocators) == 0x684B0), "ARTIST generated linear allocators");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maGeneratedHeapAllocators) == 0x68590), "ARTIST generated heaps");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mapGeneratedRWLinearAllocators) == 0x6B3B0), "ARTIST generated RW linear allocators");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mapGeneratedRWGeneralAllocators) == 0x6B3C4), "ARTIST generated RW heaps");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mAudioStreamAllocator) == 0x6B3D8), "ARTIST audio-stream allocator");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, muLoadedSoundBundlesCount) == 0x6B3F4), "ARTIST sound-bundle count");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumBankCreationRequests) == 0x6B3F8), "ARTIST bank requests");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumBanksCreated) == 0x6B3FC), "ARTIST banks created");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumPoolCreationRequests) == 0x6B400), "ARTIST pool requests");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumPoolsCreated) == 0x6B404), "ARTIST pools created");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumAllocatorCreationRequests) == 0x6B408), "ARTIST allocator requests");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miNumAllocatorsCreated) == 0x6B40C), "ARTIST allocators created");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mGameDataEventSlotPool) == 0x6B410), "ARTIST event pool");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, maGameDataEventSlots) == 0x6B420), "ARTIST event-slot array");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, masGameDataEventSlotFreeIndices) == 0x6C620), "ARTIST event free indices");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mDebugComponent) == 0x6C6E0), "ARTIST GameData debug component");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mDLCDebugComponent) == 0x6C704), "ARTIST DLC debug component");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mVehicleList) == 0x6C7B0), "ARTIST vehicle list");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mICEList) == 0x6FBC0), "ARTIST ICE list");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mWheelList) == 0x6FFC8), "ARTIST wheel list");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mChallengeList) == 0x70FD0), "ARTIST challenge list");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mpDebug2dRenderBuffer) == 0x742B8), "ARTIST immediate render buffer");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mpTextureState) == 0x742BC), "ARTIST texture-state pointer");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mTextureStateParams) == 0x742C0), "ARTIST texture-state parameters");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mTextureStateResource) == 0x7430C), "ARTIST texture-state resource");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miCollisionWorldRefCount) == 0x74320), "ARTIST collision-world references");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mbCollisionWorldInvalidated) == 0x74324), "ARTIST collision-world state");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, muFirstCollisionBlockAddress) == 0x74328), "ARTIST collision first block");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, muNumCollisionBlocks) == 0x7432C), "ARTIST collision block count");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mFileSystemStatus) == 0x74330), "ARTIST filesystem status");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, mDLCManager) == 0x74338), "ARTIST DLC manager");
        CGS_STATIC_ASSERT((offsetof(GameDataModule, miDLCPatchPackage) == 0x74990), "ARTIST DLC patch package index");
        CGS_STATIC_ASSERT((sizeof(GameDataModule) == 0x74A00), "ARTIST GameData allocation extent");
        CGS_STATIC_ASSERT((__alignof(GameDataModule) == 128), "ARTIST contained job alignment");
    }

    bool GameDataModule::Prepare(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
                                 const GameDataIO::InputBuffer* lpInputBuffer, GameDataIO::OutputBuffer* lpOutputBuffer)
    {
        mFileSystemStatus.Construct();
        mbIsNewModule = true;   // [reliable] see ResourceModule::Prepare -- set before base Prepare
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
        case E_PREPARE_BASE:
            mePrepareStage = E_PREPARE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                goto Pending;
            // X360 0x8267402C-0x82674040 registers these embedded pages in this
            // order after the base Prepare succeeds.
            mDebugComponent.Register();
            mDLCDebugComponent.Register();
            // fall through
        case E_PREPARE_RESOURCE:
            mePrepareStage = E_PREPARE_RESOURCE;
            if (!mResourceModule.Prepare())
                goto Pending;
            mReceiverQueue.Clear();
            // fall through
        case E_PREPARE_BANKS:
            mePrepareStage = E_PREPARE_BANKS;
            if (!CreateBanks(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_POOLS:
            mePrepareStage = E_PREPARE_POOLS;
            if (!CreatePools(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_ALLOCATORS:
            mePrepareStage = E_PREPARE_ALLOCATORS;
            if (!CreateAllocators(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_DLC:
            mePrepareStage = E_PREPARE_DLC;
            if (!mDLCManager.Prepare(&mAllocatorList))
                goto Pending;
            miDLCPatchPackage = 0;
            // fall through
        case E_PREPARE_DLC_PATCH:
            mePrepareStage = E_PREPARE_DLC_PATCH;
            if (miDLCPatchPackage < mDLCManager.GetPackageCount())
            {
                CgsModule::IOHelper<CgsResource::ResourceIO::InputBuffer> lResource(lpInputStack, "Resource");
                lResource->LockForWrite();
                // ARTIST 82674158 loads package +0x44 for the patch request's
                // priority, distinct from the package's own +0x40 priority.
                const s32 liPatchPriority = mDLCManager.GetPackage(miDLCPatchPackage)->miVersion;
                const DLCManager::DLCPackage* const lpPackage = mDLCManager.GetPackage(miDLCPatchPackage);
                CgsResource::Events::AddPatchRequest lRequest;
                lRequest.Construct(&mReceiverQueue, miDLCPatchPackage, lpPackage->mPath, liPatchPriority);
                lResource->GetResourceQueue()->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lRequest), 25, sizeof(lRequest));
                mReceiverQueue.Clear();
                lResource->UnlockForWrite();
                UpdateResourceModule(lpInputStack, lpOutputStack, lResource);
            }
            // fall through
        case E_PREPARE_DLC_PATCH_WAIT:
            mePrepareStage = E_PREPARE_DLC_PATCH_WAIT;
            if (miDLCPatchPackage < mDLCManager.GetPackageCount())
            {
                if (mReceiverQueue.GetLength() == 0)
                {
                    CgsModule::IOHelper<CgsResource::ResourceIO::InputBuffer> lResource(lpInputStack, "Resource");
                    UpdateResourceModule(lpInputStack, lpOutputStack, lResource);
                    goto Pending;
                }
                if (++miDLCPatchPackage < mDLCManager.GetPackageCount())
                {
                    mePrepareStage = E_PREPARE_DLC_PATCH;
                    goto Pending;
                }
            }
            // fall through
        case E_PREPARE_ATTRIBSYS:
        {
            mePrepareStage = E_PREPARE_ATTRIBSYS;
            // X360 stage 6 (0x82673F38 LABEL_18): AttribSysModule::Prepare (vtbl+64) with
            // the memory-map allocators -- GetLinearAllocator(22 AttribSysLinAlloc) +
            // GetHeapAllocator(0x13 AttrSysHeap / 0x14 GameTalkAlloc / 0x15 EAStl) -- and
            // liMaxNumVaults = 80; then the "Attrib" input carve + the staged schema
            // registration (PrepareAttribSysSchemaResource loops until its stage machine
            // reports done).
            CgsMemory::HeapMalloc*   lpEastlHeap    = mAllocatorList.GetHeapAllocator(0x15);
            CgsMemory::HeapMalloc*   lpGameTalkHeap = mAllocatorList.GetHeapAllocator(0x14);
            CgsMemory::HeapMalloc*   lpAttribHeap   = mAllocatorList.GetHeapAllocator(0x13);
            CgsMemory::LinearMalloc* lpLinearAlloc  = mAllocatorList.GetLinearAllocator(22);
            if (!mAttribSysModule.Prepare(lpLinearAlloc, lpAttribHeap, lpGameTalkHeap,
                                          lpEastlHeap, 80))
                goto Pending;
            CgsAttribSys::AttribSysIO::InputBuffer* lpAttribInput = 0;
            lpInputStack->CreateIOBuffer(&lpAttribInput, "Attrib");
            const bool lbSchemaReady = PrepareAttribSysSchemaResource(lpInputStack, lpOutputStack, lpAttribInput);
            lpInputStack->DestroyIOBuffer(&lpAttribInput);
            if (!lbSchemaReady)
                goto Pending;

            // fall through
        }
        case E_PREPARE_GAMETALK:
            mePrepareStage = E_PREPARE_GAMETALK;
            if (!mGameTalk.Prepare(10.0f, 0.01666666753590107f))
                goto Pending;
            CGS_ASSERT_AT(mDebugGameTalkInterface.Prepare(), "mDebugGameTalkInterface.Prepare()", CGS_ARTIST_FILE, 519);
            // fall through
        case E_PREPARE_LIVE_UPDATE:
            mePrepareStage = E_PREPARE_LIVE_UPDATE;
            if (!mLiveUpdateModule.Prepare())
                goto Pending;
            // fall through
        case E_PREPARE_VEHICLE_LIST:
            // X360 stage 9 (LABEL_26): PrepareVehicleList.
            mePrepareStage = E_PREPARE_VEHICLE_LIST;
            if (!PrepareVehicleList(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_CHALLENGE_LIST:
            // [challenge-list wave 2026-08-27] X360 stage 10 (LABEL_27):
            // PrepareFreeburnChallengeList @0x8266C088. ⭐ THIS IS WHAT MAKES THE `CL__` GET
            // ANSWERABLE. Its reply (id 53) is the ONE thing
            // BrnGui::WorldDataController::Prepare's stage 9 waits on, so until this stage ran
            // that machine parked at PREPARING_ACQUIRING_STREET_DATA for the whole session and
            // every readiness-gated accessor -- GetEventInfoFromEventId included -- fired
            // "E_WORLDDATACONTROLLERSTATE_READY <= meState" in live play near an event junction.
            mePrepareStage = E_PREPARE_CHALLENGE_LIST;
            if (!PrepareFreeburnChallengeList(lpInputStack, lpOutputStack))
                goto Pending;
            miICEListPrepareStage = 0;
            // fall through
        case E_PREPARE_ICE_LIST:
            // X360 stage 11 (LABEL_28): PrepareICEList.
            mePrepareStage = E_PREPARE_ICE_LIST;
            if (!PrepareICEList(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_WHEEL_LIST:
            // X360 stage 12 (LABEL_30): PrepareWheelList.
            mePrepareStage = E_PREPARE_WHEEL_LIST;
            if (!PrepareWheelList(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_HUD_MESSAGES:
            // [gateui r3] X360 stage 13: PrepareHudMessages @0x8266C8E0 -- "HudMessages.hm"
            // into pool 11, then acquire + HudMessageController::AddMessages. This is what
            // gives GuiCache::mpHudMessageController something to point at.
            mePrepareStage = E_PREPARE_HUD_MESSAGES;
            if (!PrepareHudMessages(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_POPUPS:
            // Stage 14: PreparePopups -- "Popups.pup" into pool 11, then acquire +
            // PopupController::AddPopupResource. This is what gives GuiCache's popup
            // controller (and so the overlays director) a table to resolve overlays against.
            mePrepareStage = E_PREPARE_POPUPS;
            if (!PreparePopups(lpInputStack, lpOutputStack))
                goto Pending;
            // fall through
        case E_PREPARE_DONE:
            meReleaseStage = E_RELEASE_START;
            mePrepareStage = E_PREPARE_BASE;
            lpOutputBuffer->LockForWrite();
            lpOutputBuffer->SetAllocatorList(&mAllocatorList);
            lpOutputBuffer->UnlockForWrite();
            return true;
        default:
            CGS_FAIL_AT("Invalid stage", CGS_ARTIST_FILE, 637);
            goto Pending;
        }
    Pending:
        lpOutputBuffer->LockForWrite();
        lpOutputBuffer->SetFileSystemStatusInterface(&mFileSystemStatus);
        lpOutputBuffer->UnlockForWrite();
        return false;
    }

    // ARTIST8266DA28: per-pass Resource input carve, original map requests and response wait.
    bool GameDataModule::CreateBanks(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack)
    {
        CgsResource::ResourceIO::InputBuffer* lpResourceInput = 0;
        lpInputStack->CreateIOBuffer(&lpResourceInput, "Resource");
        if (miNumBankCreationRequests == 0)
        {
            // DWARF locals cpp:2181..2193.
            CgsResource::ResourceIO::ResourceRequestQueue<16384> lRequests;
            const CgsMemory::MemoryMapBank* lpMap;
            const CgsMemory::MemoryBank::Params* lpParams;
            CgsMemory::MemoryIO::CreateBankRequest lCreateBankRequest;
            lRequests.Construct();
            const s32 liBankCount = mpMemoryMap->GetNumBanks();
            for (s32 liIndex = 0; liIndex < liBankCount; ++liIndex)
            {
                lpMap = mpMemoryMap->GetBank(liIndex);
                lCreateBankRequest.Construct(&mReceiverQueue, miNumBankCreationRequests++);
                lpParams = lpMap->GetParams();
                lCreateBankRequest.SetParams(lpParams);
                lRequests.CreateBank(lCreateBankRequest);
            }
            lpResourceInput->LockForWrite();
            lpResourceInput->AppendResourceQueue(&lRequests);
            lpResourceInput->UnlockForWrite();
        }
        else if (mReceiverQueue.GetLength() == miNumBankCreationRequests)
        {
            miNumBankCreationRequests = 0;
            mReceiverQueue.Clear();
            return true;
        }
        // Existing ResourceModule transport owns the real memory request/response
        // pump. One pass per Prepare call; there is no direct creation fallback.
        UpdateResourceModule(lpInputStack, lpOutputStack, lpResourceInput);
        lpInputStack->DestroyIOBuffer(&lpResourceInput);
        return false;
    }

    // ARTIST8266DB88. Every created object is owned by PoolModule::maPools; the
    // memory map already contains each bank, parent, dependency and heap record.
    bool GameDataModule::CreatePools(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack)
    {
        CgsResource::ResourceIO::InputBuffer* lpResourceInput = 0;
        lpInputStack->CreateIOBuffer(&lpResourceInput, "Resource");
        if (miNumPoolCreationRequests == 0)
        {
            CgsResource::ResourceIO::ResourceRequestQueue<16384> lRequests;
            lRequests.Construct();
            const s32 liNumPools = mpMemoryMap->GetNumPools();
            for (s32 liPool = 0; liPool < liNumPools; ++liPool)
            {
                CgsResource::Events::CreatePoolRequest lRequest =
                    *mpMemoryMap->GetPool(liPool)->GetRequest();
                if (lRequest.miPoolId == 3 || lRequest.miPoolId == 4 || lRequest.miPoolId == 15)
                    lRequest.mbAllowDefragmentation = true;
                lRequest.mpUser = &mReceiverQueue;
                lRequest.miEventId = miNumPoolCreationRequests++;
                lRequests.CreatePool(lRequest);   // DWARF call list (CgsResourceRequestQueue.h:148)
            }
            lpResourceInput->LockForWrite();
            lpResourceInput->AppendResourceQueue(&lRequests);
            lpResourceInput->UnlockForWrite();
        }
        else if (mReceiverQueue.GetLength() == miNumPoolCreationRequests)
        {
            miNumPoolCreationRequests = 0;
            mReceiverQueue.Clear();
            return true;
        }
        UpdateResourceModule(lpInputStack, lpOutputStack, lpResourceInput);
        lpInputStack->DestroyIOBuffer(&lpResourceInput);
        return false;
    }

    // ARTIST8266DD00: publish canonical map requests, then wait for every original response.
    bool GameDataModule::CreateAllocators(CgsModule::IOBufferStack* lpInputStack,
                                          CgsModule::IOBufferStack* lpOutputStack)
    {
        CgsResource::ResourceIO::InputBuffer* lpResourceInput = 0;
        lpInputStack->CreateIOBuffer(&lpResourceInput, "Resource");
        mAllocatorList.mpAudioStreamAllocator = &mAudioStreamAllocator;
        if (miNumAllocatorCreationRequests == 0)
        {
            CgsResource::ResourceIO::ResourceRequestQueue<16384> lRequests;
            lRequests.Construct();
            for (s32 li = 0; li < mpMemoryMap->GetNumRawResources(); ++li)
            {
                CgsMemory::MemoryIO::CreateResourceRequest lRequest = *mpMemoryMap->GetRawResource(li)->GetRequest();
                lRequest.SetReceiverQueue(&mReceiverQueue);
                lRequest.SetEventId(li);
                lRequests.CreateResource(lRequest);
                ++miNumAllocatorCreationRequests;
                mAllocatorList.maiAllocatorMap[lRequest.GetBankId()] = li;
                mAllocatorList.maeAllocatorType[lRequest.GetBankId()] = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RAW;
                mAllocatorList.mapRawResources[li] = &maGeneratedRawResources[li];
                mAllocatorList.mapRawResourceDescriptors[li] = &maGeneratedRawResourceDescriptors[li];
            }
            for (s32 li = 0; li < mpMemoryMap->GetNumLinearAllocators(); ++li)
            {
                CgsMemory::MemoryIO::CreateAllocatorRequest lRequest = *mpMemoryMap->GetLinearAllocator(li)->GetRequest();
                lRequest.SetReceiverQueue(&mReceiverQueue);
                lRequest.SetEventId(li);
                lRequest.SetHeapAllocator(0);
                lRequest.SetLinearAllocator(&maGeneratedLinearAllocators[li]);
                lRequests.CreateAllocator(lRequest);
                ++miNumAllocatorCreationRequests;
                mAllocatorList.maiAllocatorMap[lRequest.GetBankId()] = li;
                mAllocatorList.maeAllocatorType[lRequest.GetBankId()] = CgsMemory::MemoryMap::E_ALLOCATORTYPE_LINEAR;
                mAllocatorList.mapLinearAllocators[li] = &maGeneratedLinearAllocators[li];
            }
            for (s32 li = 0; li < mpMemoryMap->GetNumHeapAllocators(); ++li)
            {
                CgsMemory::MemoryIO::CreateAllocatorRequest lRequest = *mpMemoryMap->GetHeapAllocator(li)->GetRequest();
                lRequest.SetReceiverQueue(&mReceiverQueue);
                lRequest.SetEventId(li);
                lRequest.SetHeapAllocator(&maGeneratedHeapAllocators[li]);
                lRequest.SetLinearAllocator(0);
                lRequests.CreateAllocator(lRequest);
                ++miNumAllocatorCreationRequests;
                mAllocatorList.maiAllocatorMap[lRequest.GetBankId()] = li;
                mAllocatorList.maeAllocatorType[lRequest.GetBankId()] = CgsMemory::MemoryMap::E_ALLOCATORTYPE_HEAP;
                mAllocatorList.mapHeapAllocators[li] = &maGeneratedHeapAllocators[li];
            }
            for (s32 li = 0; li < mpMemoryMap->GetNumRWLinearAllocators(); ++li)
            {
                CgsMemory::MemoryIO::CreateLinearAllocatorRequest lRequest = *mpMemoryMap->GetRWLinearAllocator(li)->GetRequest();
                lRequest.SetReceiverQueue(&mReceiverQueue);
                lRequest.SetEventId(li);
                lRequests.CreateRwLinearAllocator(lRequest);
                ++miNumAllocatorCreationRequests;
                mAllocatorList.maiAllocatorMap[lRequest.GetBankId()] = li;
                mAllocatorList.maeAllocatorType[lRequest.GetBankId()] = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RWLINEAR;
            }
            for (s32 li = 0; li < mpMemoryMap->GetNumRWGeneralAllocators(); ++li)
            {
                CgsMemory::MemoryIO::CreateGeneralAllocatorRequest lRequest = *mpMemoryMap->GetRWGeneralAllocator(li)->GetRequest();
                lRequest.SetReceiverQueue(&mReceiverQueue);
                lRequest.SetEventId(li);
                lRequests.CreateRwGeneralAllocator(lRequest);
                ++miNumAllocatorCreationRequests;
                mAllocatorList.maiAllocatorMap[lRequest.GetBankId()] = li;
                mAllocatorList.maeAllocatorType[lRequest.GetBankId()] = CgsMemory::MemoryMap::E_ALLOCATORTYPE_RWHEAP;
            }
            lpResourceInput->LockForWrite();
            lpResourceInput->AppendResourceQueue(&lRequests);
            lpResourceInput->UnlockForWrite();
        }
        else if (mReceiverQueue.GetLength() == miNumAllocatorCreationRequests)
        {
            const CgsModule::Event* lpEvent = 0;
            s32 liSize = 0;
            s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
            while (liSize > 0)
            {
                switch (liType)
                {
                case 10:
                {
                    const CgsMemory::MemoryIO::CreateResourceResponse* lpResponse =
                        static_cast<const CgsMemory::MemoryIO::CreateResourceResponse*>(lpEvent);
                    maGeneratedRawResources[lpResponse->GetEventId()] = lpResponse->GetResource();
                    maGeneratedRawResourceDescriptors[lpResponse->GetEventId()] = lpResponse->GetDescriptor();
                    break;
                }
                case 11:
                {
                    const CgsMemory::MemoryIO::CreateLinearAllocatorResponse* lpResponse =
                        static_cast<const CgsMemory::MemoryIO::CreateLinearAllocatorResponse*>(lpEvent);
                    lpResponse->GetAllocator(&mapGeneratedRWLinearAllocators[lpResponse->GetEventId()]);
                    mAllocatorList.mapRWLinearAllocators[lpResponse->GetEventId()] =
                        mapGeneratedRWLinearAllocators[lpResponse->GetEventId()];
                    break;
                }
                case 12:
                {
                    const CgsMemory::MemoryIO::CreateGeneralAllocatorResponse* lpResponse =
                        static_cast<const CgsMemory::MemoryIO::CreateGeneralAllocatorResponse*>(lpEvent);
                    lpResponse->GetAllocator(&mapGeneratedRWGeneralAllocators[lpResponse->GetEventId()]);
                    mAllocatorList.mapRWGeneralAllocators[lpResponse->GetEventId()] =
                        mapGeneratedRWGeneralAllocators[lpResponse->GetEventId()];
                    break;
                }
                case 14:
                    break;
                default:
                    CGS_FAIL_AT("Invalid event type\n", CGS_ARTIST_FILE, 2560);
                    break;
                }
                liType = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
            }
            miNumAllocatorCreationRequests = 0;
            mReceiverQueue.Clear();
            return true;
        }
        UpdateResourceModule(lpInputStack, lpOutputStack, lpResourceInput);
        lpInputStack->DestroyIOBuffer(&lpResourceInput);
        return false;
    }

    // @ 0x82673258 -- the staged schema registration (Prepare stage 6 helper). X360:
    //   stage 0: push RegisterSchema(mReceiverQueue, vlt = the exe-baked schema .vlt blob
    //            @0x82CD3D88 [size @0x82CD3D84 = 5664], bin = the .bin blob @0x82CD53AC
    //            [size @0x82CD53A8 = 20352]) into the attrib input, Clear the receiver,
    //            stage = 1; then the shared tail (UpdateResourceModule + a DIRECT
    //            AttribSysModule::ProcessInputs on the attrib input) and return false.
    //   stage 1: wait for the SchemaRegisteredResponse on mReceiverQueue; on arrival
    //            Clear + stage = 2 (still returns false through the tail).
    //   stage 2: return true (complete). stage >= 3 asserts "Invalid resource prepare stage.\n".
    //
    extern s32 giNativeSchemaVltSize;
    extern u8 gaNativeSchemaVlt[5664];
    extern s32 giNativeSchemaBinSize;
    extern u8 gaNativeSchemaBin[20352];

    // ARTIST82673258: stage requests and both IO-stack lifetimes are per invocation.
    bool GameDataModule::PrepareAttribSysSchemaResource(CgsModule::IOBufferStack* lpInputStack,
        CgsModule::IOBufferStack* lpOutputStack, CgsAttribSys::AttribSysIO::InputBuffer* lpAttribModuleInputBuffer)
    {
        CGS_ASSERT_AT(lpAttribModuleInputBuffer != 0, "lpAttribModuleInputBuffer != NULL", CGS_ARTIST_FILE, 1481);
        CgsResource::ResourceIO::InputBuffer* lpResourceInput = 0;
        lpInputStack->CreateIOBuffer(&lpResourceInput, "Resource");
        lpResourceInput->LockForWrite();
        switch (miResourcePrepareStage)
        {
        case 0:
            lpAttribModuleInputBuffer->LockForWrite();
            lpAttribModuleInputBuffer->GetVaultRequestInterface()->RegisterSchema(
                &mReceiverQueue, gaNativeSchemaVlt, giNativeSchemaVltSize,
                gaNativeSchemaBin, giNativeSchemaBinSize);
            lpAttribModuleInputBuffer->UnlockForWrite();
            mReceiverQueue.Clear();
            miResourcePrepareStage = 1;
            break;
        case 1:
            if (mReceiverQueue.GetLength() > 0)
            {
                mReceiverQueue.Clear();
                miResourcePrepareStage = 2;
            }
            break;
        case 2:
            lpResourceInput->UnlockForWrite();
            lpInputStack->DestroyIOBuffer(&lpResourceInput);
            return true;
        default:
            CGS_FAIL_AT("Invalid resource prepare stage.\n", CGS_ARTIST_FILE, 1534);
            break;
        }
        lpResourceInput->UnlockForWrite();
        UpdateResourceModule(lpInputStack, lpOutputStack, lpResourceInput);
        lpInputStack->DestroyIOBuffer(&lpResourceInput);
        mAttribSysModule.ProcessInputs(lpAttribModuleInputBuffer);
        return false;
    }

    namespace
    {
        const char* const KAC_GAMEDATA_PREPARE_SOURCE =
            "..\\..\\..\\GameSource\\Resource/BrnGameDataModule.cpp";
    }

    // ARTIST 8266C410, GameData prepare stage 9.
    bool GameDataModule::PrepareVehicleList(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:6702 (BrnGameDataModule.cpp:762..:768 the locals, :781 / :812 the two
        // requests, :802 / :834 / :841 the streamed asserts, :845 lVehicleListPtr, :847 lInterface; ARTIST names the
        // source lines 875 / 907 / 914 and 946 for the stage assert).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miVehicleListPrepareStage)
        {
        case 0:
        case 1:
        {
            miVehicleListPrepareStage = 1;
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_VEHICLELIST_DATA_FILENAME, 5, false, true, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 2:
            miVehicleListPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 875);
        // fall through
        case 3:
        {
            miVehicleListPrepareStage = 3;
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 5, KPC_VEHICLELIST_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 4:
        {
            miVehicleListPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 907);
            CGS_ASSERT_STREAM_AT(lpAquireResourceResponse->miEventId == 0, "Invalid event id received\n", CGS_ARTIST_FILE, 914);
            CgsResource::ResourcePtr<VehicleListResource> lVehicleListPtr;
            CgsResource::DebugDatabaseInterface lInterface;
            lVehicleListPtr = lpAquireResourceResponse->GetHandle();
            // The debug database is compiled out of the shipped build (CgsDebugDatabaseInterface.h): each lookup
            // result is dropped and the log says so. ARTIST 0x8266C6C4..0x8266C804.
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "VehicleListPtr: " << lVehicleListPtr << "\n";
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                lInterface.FindResourceAtAddress(&*lVehicleListPtr);
                *CgsDev::Log::gpDebugPrint << "VehicleListPtr: " << "[ResourceDatabaseDisabled]" << "\n";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                lInterface.FindResourceByName(KPC_VEHICLELIST_DATA_RESOURCENAME);
                *CgsDev::Log::gpDebugPrint << "VehicleListPtr: " << "[ResourceDatabaseDisabled]" << "\n";
            }
            if (CgsDev::Message::gxMessageFilterFlags & 1)
            {
                lInterface.FindResourceById("B5VehicleList");
                *CgsDev::Log::gpDebugPrint << "VehicleListPtr: " << "[ResourceDatabaseDisabled]" << "\n";
            }
            mVehicleList.AddListResource(lVehicleListPtr);
        }
        // fall through
        case 5:
            miVehicleListPrepareStage = 5;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            mReceiverQueue.Clear();
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 946);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    // ARTIST 8266C088, GameData prepare stage 10.
    bool GameDataModule::PrepareFreeburnChallengeList(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:6586 (BrnGameDataModule.cpp:592..:598 the locals, :611 / :674 the two
        // requests, :643 / :696 / :703 the streamed asserts, :707 lChallengeListPtr, :709 lInterface; ARTIST names
        // the source lines 716 / 769 / 776 and 803 for the stage assert). Case 1 stores no stage:
        // ARTIST 0x8266C088 first stores 2 at case 2.
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miChallengeListPrepareStage)
        {
        case 0:
        case 1:
        {
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_FREEBURNCHALLENGELIST_DATA_FILENAME, 26, false, true, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 2:
            miChallengeListPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 716);
        // fall through
        case 3:
        {
            miChallengeListPrepareStage = 3;
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 26, KPC_FREEBURNCHALLENGELIST_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 4:
        {
            miChallengeListPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 769);
            CGS_ASSERT_STREAM_AT(lpAquireResourceResponse->miEventId == 0, "Invalid event id received\n", CGS_ARTIST_FILE, 776);
            CgsResource::ResourcePtr<ChallengeListResource> lChallengeListPtr;
            CgsResource::DebugDatabaseInterface lInterface;
            lChallengeListPtr = lpAquireResourceResponse->GetHandle();
            mChallengeList.AddListResource(lChallengeListPtr);
        }
        // fall through
        case 5:
            miChallengeListPrepareStage = 5;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            mReceiverQueue.Clear();
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 803);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    // ARTIST 8266CEB0, GameData prepare stage 11.
    bool GameDataModule::PrepareICEList(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:6969 (BrnGameDataModule.cpp:1147..:1153 the locals, :1166 / :1193 the two
        // requests, :1186 / :1214 / :1220 the streamed asserts, :1222 lICEPtr; ARTIST names the source lines
        // 1257 / 1286 / 1291 and 1311 for the stage assert).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miICEListPrepareStage)
        {
        case 0:
        case 1:
        {
            miICEListPrepareStage = 1;
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_STANDARD_ICETAKES_DATA_FILENAME, 5, false, false, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 2:
            miICEListPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 1257);
        // fall through
        case 3:
        {
            miICEListPrepareStage = 3;
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 5, KPC_STANDARD_ICETAKES_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 4:
        {
            miICEListPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 1286);
            CGS_ASSERT_STREAM_AT(lpAquireResourceResponse->miEventId == 0, "Invalid event id received\n", CGS_ARTIST_FILE, 1291);
            ICEList::ICETakeDictionaryResourcePtr lICEPtr(lpAquireResourceResponse->GetHandle());
            mICEList.AddListResource(lICEPtr);
        }
        // fall through
        case 5:
            miICEListPrepareStage = 5;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            mReceiverQueue.Clear();
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 1311);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    // ARTIST 8266D1F8, GameData prepare stage 12.
    bool GameDataModule::PrepareWheelList(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:7069 (BrnGameDataModule.cpp:1270..:1276 the locals, :1289 / :1320 the two
        // requests, :1310 / :1342 / :1349 the streamed asserts, :1353 lWheelListPtr; ARTIST names the source lines
        // 1383 / 1415 / 1422 and 1446 for the stage assert).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miWheelListPrepareStage)
        {
        case 0:
        case 1:
        {
            miWheelListPrepareStage = 1;
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_WHEELLIST_DATA_FILENAME, 5, false, false, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 2:
            miWheelListPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 1383);
        // fall through
        case 3:
        {
            miWheelListPrepareStage = 3;
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 5, KPC_WHEELLIST_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
            mReceiverQueue.Clear();
        }
        // fall through
        case 4:
        {
            miWheelListPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAcquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 1415);
            CGS_ASSERT_STREAM_AT(lpAcquireResourceResponse->miEventId == 0, "Invalid event id received\n", CGS_ARTIST_FILE, 1422);
            CgsResource::ResourcePtr<WheelListResource> lWheelListPtr;
            lWheelListPtr = lpAcquireResourceResponse->GetHandle();
            mWheelList.AddListResource(lWheelListPtr);
        }
        // fall through
        case 5:
            miWheelListPrepareStage = 2;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            mReceiverQueue.Clear();
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 1446);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    // ARTIST 8266C8E0, GameData prepare stage 13.
    bool GameDataModule::PrepareHudMessages(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:6806 (BrnGameDataModule.cpp:905..:910 the locals, :923 / :952 the two
        // requests, :944 / :974 the streamed asserts and :1065 the stage assert; ARTIST names the source lines
        // 1015 / 1045 / 1065).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miHudMessagesPrepareStage)
        {
        case 0:
        case 1:
        {
            miHudMessagesPrepareStage = 1;
            mReceiverQueue.Clear();
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_HUDMESSAGES_DATA_FILENAME, 11, false, false, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
        }
        // fall through
        case 2:
            miHudMessagesPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 1015);
        // fall through
        case 3:
        {
            miHudMessagesPrepareStage = 3;
            mReceiverQueue.Clear();
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 11, KPC_HUDMESSAGES_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
        }
        // fall through
        case 4:
        {
            miHudMessagesPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 1045);
            mHudMessageController.AddMessages(lpAquireResourceResponse);
        }
        // fall through
        case 5:
            miHudMessagesPrepareStage = 5;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 1065);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    // ARTIST 8266CBA0, GameData prepare stage 14.
    bool GameDataModule::PreparePopups(CgsModule::IOBufferStack* lpInputBufferStack, CgsModule::IOBufferStack* lpOutputBufferStack)
    {
        // DWARF _compile/BrnResourceUnity.cpp:6882 (BrnGameDataModule.cpp:1025..:1030 the locals, :1043 / :1072 the two
        // requests, :1064 / :1093 / :1096 the streamed asserts; ARTIST names the source lines 1135 / 1164 / 1167 and
        // :1187 for the stage assert).
        const CgsModule::Event* lpEvent = 0;
        s32 liEventId;
        s32 liEventSize;
        CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer(&lpResourceInputBuffer, "Resource");
        lpResourceInputBuffer->LockForWrite();

        switch (miPopupsPrepareStage)
        {
        case 0:
        case 1:
        {
            miPopupsPrepareStage = 1;
            mReceiverQueue.Clear();
            CgsResource::Events::LoadBundleRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, KPC_POPUPS_DATA_FILENAME, 11, false, false, false);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 2, sizeof(lRequest));
        }
        // fall through
        case 2:
            miPopupsPrepareStage = 2;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            CGS_ASSERT_STREAM_AT(liEventId == 2, "Invalid event id received\n", CGS_ARTIST_FILE, 1135);
        // fall through
        case 3:
        {
            miPopupsPrepareStage = 3;
            mReceiverQueue.Clear();
            CgsResource::Events::AcquireResourceRequest lRequest;
            lRequest.Construct(&mReceiverQueue, 0, 11, KPC_POPUPS_DATA_RESOURCENAME);
            lpResourceInputBuffer->GetResourceQueue()->AddEvent(
                &lRequest, 4, sizeof(lRequest));
        }
        // fall through
        case 4:
        {
            miPopupsPrepareStage = 4;
            if (mReceiverQueue.GetLength() < 1)
                break;
            liEventId = mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            const CgsResource::Events::AcquireResourceResponse* lpAquireResourceResponse =
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            CGS_ASSERT_STREAM_AT(liEventId == 4, "Invalid event id received\n", CGS_ARTIST_FILE, 1164);
            CGS_ASSERT_STREAM_AT(lpAquireResourceResponse->miEventId == 0, "Invalid event id received\n", CGS_ARTIST_FILE, 1167);
            mPopupController.AddPopupResource(lpAquireResourceResponse);
            mReceiverQueue.Clear();
        }
        // fall through
        case 5:
            miPopupsPrepareStage = 5;
            lpResourceInputBuffer->UnlockForWrite();
            lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
            return true;

        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_FILE, 1187);
            break;
        }

        lpResourceInputBuffer->UnlockForWrite();
        UpdateResourceModule(lpInputBufferStack, lpOutputBufferStack, lpResourceInputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpResourceInputBuffer);
        return false;
    }

    void GameDataModule::Construct()
    {
        CgsModule::ModuleSingleBuffered::Construct();
        meReleaseStage = E_RELEASE_DONE;
        mePrepareStage = E_PREPARE_START;
        miPopupsPrepareStage = 0;
        miChallengeListPrepareStage = 0;
        miVehicleListPrepareStage = 0;
        miHudMessagesPrepareStage = 0;
        miNumBanksCreated = 0;
        miNumBankCreationRequests = 0;
        miNumPoolsCreated = 0;
        miResourcePrepareStage = 0;
        miWheelListPrepareStage = 0;
        miNumPoolCreationRequests = 0;
        miNumAllocatorCreationRequests = 0;
        miNumAllocatorsCreated = 0;
        muLoadedSoundBundlesCount = 0;

        mGameDataEventSlotPool.Construct(maGameDataEventSlots, masGameDataEventSlotFreeIndices,
                                        static_cast<s16>(KI_NUM_GAMEDATA_EVENT_SLOTS));
        mReceiverQueue.Construct();
        mAttribSysReceiverQueue.Construct();
        mAudioStreamAllocator.Construct();
        ConstructResourceModule();
        mAttribSysModule.Construct();
        mGameTalk.Construct(false);
        mDebugGameTalkInterface.Construct(&mGameTalk);
        mLiveUpdateModule.Construct(&mGameTalk);
        mVehicleList.Construct();
        mWheelList.Construct();
        mHudMessageController.Construct();
        mChallengeList.Construct();
        mAllocatorList.Construct();

        mTextureStateParams.muAddressU = 2;
        mTextureStateParams.muMagFilter = 1;
        mTextureStateParams.muMinFilter = 1;
        mTextureStateParams.muAddressV = 2;
        mTextureStateResource = GetResourceAllocator()->Allocate(renderengine::TextureState::GetResourceDescriptor(mTextureStateParams), 0);
        mbIsNewModule = true;
        miCollisionWorldRefCount = 0;
        mbCollisionWorldInvalidated = false;
        muFirstCollisionBlockAddress = 0;
        muNumCollisionBlocks = 0;
        mDebugComponent.Construct(this, GetDebugAllocator());
        DmMapDevkitDrive();
        mDLCManager.Construct();
        mDLCDebugComponent.Construct();
    }
    // ARTIST 82664380. The GameTalk stage calls CgsGameTalk::GameTalk::Release on mGameTalk
    // (+0x61908), which ARTIST folds onto the `return true` leaf at 82C296C8 (0x82664418).
    bool GameDataModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASE_START:
        case E_RELEASE_DLC:
            meReleaseStage = E_RELEASE_DLC;
            if (!mDLCManager.Release()) return false;
        case E_RELEASE_GAMETALK:
            meReleaseStage = E_RELEASE_GAMETALK;
            if (!mGameTalk.Release()) return false;
        case E_RELEASE_ATTRIBSYS:
            meReleaseStage = E_RELEASE_ATTRIBSYS;
            if (!mAttribSysModule.Release()) return false;
        case E_RELEASE_DESTROY_ALLOCATORS:
            meReleaseStage = E_RELEASE_DESTROY_ALLOCATORS;
        case E_RELEASE_DESTROY_POOLS:
            meReleaseStage = E_RELEASE_DESTROY_POOLS;
        case E_RELEASE_DESTROY_BANKS:
            meReleaseStage = E_RELEASE_DESTROY_BANKS;
        case E_RELEASE_RESOURCE:
            meReleaseStage = E_RELEASE_RESOURCE;
            if (!mResourceModule.Release()) return false;
            mReceiverQueue.Clear();
        case E_RELEASE_BASE:
            meReleaseStage = E_RELEASE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Release()) return false;
        case E_RELEASE_DONE:
            meReleaseStage = E_RELEASE_BASE;
            mePrepareStage = E_PREPARE_START;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid Stage\n", CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 1682));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }

    // ARTIST8266D570. Every allocation preserves its original resource lane;
    // no debug-heap substitution or host-sized memory allowance participates.
    // Statement order follows the PS3 line table (BrnGameDataModule.cpp:1965..2142): the loader options
    // (:1983..:1989), the debug params (:2005..:2007), the memory options (:2011..:2013) and the pool options
    // (:2016..:2018) are filled in that order, then the root allocation and the pool defrag buffer.
    void GameDataModule::ConstructResourceModule()
    {
        // ARTIST 0x82F2A788 is a raw data block that DWARF's `MemoryMap* lpMap` (BrnResourceAllocator.cpp:86) views as the map
        CgsMemory::MemoryMap* lpMap = reinterpret_cast<CgsMemory::MemoryMap*>(gauMemoryMapImage);  // DWARF local lpMap; ARTIST 0x8266D584
        rw::Resource lResource;   // DWARF BrnGameDataModule.cpp:1966
        mpMemoryMap = lpMap;
        CgsResource::ResourceModule::InitOptions lInitOptions;
        memset(&lInitOptions, 0, sizeof(lInitOptions));
        const CgsMemory::MemoryBank::Params* lpParams = lpMap->GetRootBank()->GetParams();
        RegisterResourceTypes(GetResourceAllocator());

        lInitOptions.mLoaderInitOptions.miBundleHeaderBufferSize = 0x80000;
        lInitOptions.mLoaderInitOptions.miMaxBundles = 512;
        lInitOptions.mLoaderInitOptions.miMaxResourcesPerBundle = 10240;
        lInitOptions.mLoaderInitOptions.mbForceUpperCaseFileNames = true;
        lInitOptions.mLoaderInitOptions.miDebugDataBufferSize = 0x200000;
        lInitOptions.mLoaderInitOptions.miStreamBufferSize = 0x400000;
        lInitOptions.mPoolInitOptions.muDebugBufferSize = 0x800000;

        lInitOptions.mDebugParams.mpTextureRenderCallback = TextureRenderCallback;
        lInitOptions.mDebugParams.mpTextureRenderUserData = this;
        lInitOptions.mDebugParams.mpDebugAllocator = GetDebugAllocator();

        lInitOptions.mMemoryInitOptions.muMaxBanks = 128;
        lInitOptions.mMemoryInitOptions.muMaxBlocks = 30000;
        lInitOptions.mMemoryInitOptions.muHighestId = 1024;

        lInitOptions.mPoolInitOptions.miMaxResourceToDefrag = 768;
        lInitOptions.mPoolInitOptions.mpGameSpecificTypes = maTypes;
        lInitOptions.mPoolInitOptions.miNumGameSpecificTypes = miNumTypes;

        rw::ResourceDescriptor lResourceDescriptor;
        // DWARF call list: BaseResourceDescriptor::SetSize / SetAlignment (baseresource.h:124 / :145 in the PS3 line table).
        lResourceDescriptor.GetBaseResourceDescriptor(0).SetAlignment(0x10000);
        lResourceDescriptor.GetBaseResourceDescriptor(0).SetSize(lpParams->mauBankSize[0]);
        lResourceDescriptor.GetBaseResourceDescriptor(2).SetAlignment(0x10000);
        lResourceDescriptor.GetBaseResourceDescriptor(2).SetSize(lpParams->mauBankSize[2]);
        const rw::Resource lMemResource = GetResourceAllocator()->Allocate(lResourceDescriptor, 0);
        lInitOptions.mMemoryInitOptions.maResourceSets[0].mpDataStart = lMemResource.m_baseResources[0];
        lInitOptions.mMemoryInitOptions.maResourceSets[0].muDataSize = lpParams->mauBankSize[0];
        lInitOptions.mMemoryInitOptions.maResourceSets[0].muNumBlocks = static_cast<u16>(lpParams->mauBankBlocks[0]);
        lInitOptions.mMemoryInitOptions.maResourceSets[2].mpDataStart = lMemResource.m_baseResources[2];
        lInitOptions.mMemoryInitOptions.maResourceSets[2].muDataSize = lpParams->mauBankSize[2];
        lInitOptions.mMemoryInitOptions.maResourceSets[2].muNumBlocks = static_cast<u16>(lpParams->mauBankBlocks[2]);

        lInitOptions.mPoolInitOptions.mDefragBufferDescriptor.GetBaseResourceDescriptor(0).SetAlignment(128);
        lInitOptions.mPoolInitOptions.mDefragBufferDescriptor.GetBaseResourceDescriptor(0).SetSize(0x100000);
        lInitOptions.mPoolInitOptions.mDefragBufferDescriptor.GetBaseResourceDescriptor(2).SetAlignment(128);
        lInitOptions.mPoolInitOptions.mDefragBufferDescriptor.GetBaseResourceDescriptor(2).SetSize(0x200000);
        lResource = GetResourceAllocator()->Allocate(lInitOptions.mPoolInitOptions.mDefragBufferDescriptor, 0);
        lInitOptions.mPoolInitOptions.mDefragBufferResource = lResource;

        CgsCore::StrCpy(lInitOptions.macFileSearchPath, sizeof(lInitOptions.macFileSearchPath),
                        CgsSystem::HardwareInit::GetFOPENDirectory());
        mResourceModule.Construct(&lInitOptions, GetResourceAllocator(), GetDebugAllocator());

        // X360-only audio buffer (no PS3 counterpart, so no DWARF local): ARTIST 0x8266D948..0x8266D9A0 builds
        // a (size, alignment) ResourceDescriptor, calls DoAllocate and keeps lane 0 in r28, which is
        // IResourceAllocator::AllocateMemoryResource's inlined body (rwcore_structs.h). DWARF is the PS3 build
        // and has no audio buffer, so no DWARF local names it; ARTIST holds lane 0 in r28 across the assert
        // (0x8266D9A0) and passes it to LinearMalloc::Create (0x8266DA10), so one local carries it (D20: no DWARF entry).
        void* lpAudioBuffer = GetResourceAllocator()->AllocateMemoryResource(0xC0000, 16, 0);
        CGS_ASSERT_STREAM_AT(lpAudioBuffer != 0, "Failed to allocate audio buffer\n", CGS_ARTIST_FILE, 2210);
        mAudioStreamAllocator.Create(lpAudioBuffer, 0xC0000);
    }

    // Native Release82664380 also releases the embedded GameTalk subsystem;
    // its implementation remains unresolved until that original member is recovered.

    // ARTIST82664508: original teardown order and receiver rewind.
    void GameDataModule::Destruct()
    {
        mAttribSysModule.Destruct();
        mVehicleList.Destruct();
        mWheelList.Destruct();
        mResourceModule.Destruct();
        mReceiverQueue.Clear();
        mChallengeList.Destruct();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // ====================================================================================
    // The world-request service path (THIS BATCH): the Update request pump + the GameData
    // dispatch chain + the four world handlers. Ground truth = the X360 ARTIST build
    // (addresses on each function); the request-side event/queue types are the committed
    // SharedIO slice (BrnGameDataRequestQueue.h / BrnGameDataEvents.h / the
    // RequestInterface<N> builders on the producer side).
    // ====================================================================================

    namespace
    {
        // X360 .rdata world-data file-name globals (values read from the ARTIST .i64 data
        // segment; the exports are function-only so the pointer targets are attested by the
        // database, not the JSON).

        // The prop-physics bundle file name (DWARF: KPC_PROP_PHYSICS_BUNDLE_FILENAME,
        // BrnGameDataModule.cpp:82 -- declared immediately before KPC_PROP_PHYSICS_RESOURCENAME
        // on :83, i.e. the file/resource pair this TU's prop-physics LOAD+GET legs use).
        //
        // ⚠️ PROVENANCE, read before trusting: unlike every other literal in this block the
        // VALUE here is NOT read out of the ARTIST data segment. ProcessLoadPropPhysicsRequest
        // has no function of its own in the X360 image -- it is inlined into
        // ProcessLoadGameDataEvent @0x82671EA0, which is one of the function-gapped addresses
        // this export set does not carry (its xrefs_from list every OTHER Load handler and no
        // prop-physics one), and the .i64 is packed so its string pool is not readable here
        // either. The value below is therefore DERIVED, from three converging facts:
        //   1. the shipped disc file is PROPS/PROPPHYSICS.BUNDLE, and it holds exactly one
        //      resource -- 0xD75C5932 / type 0x1000F / name "PRP_PHYSICS_" -- which is the
        //      resource ProcessGetPropPhysicsRequest then acquires on hop 2;
        //   2. the sibling constants in this same TU spell mixed-case, forward-slash paths
        //      with the real extension ("Props/Instances/TRK_UNIT...PropInstances.bundle",
        //      "Wheels/%s_%s.bndl");
        //   3. name resolution is case-insensitive here -- the already-committed
        //      "surfacelist.bin"/"pvs.bndl"/"worldcol.bin" all resolve to upper-case files.
        // Only the glyph case/separator is uncertain and neither is behaviourally
        // load-bearing. Replace with the literal from the data segment if 0x82671EA0 is ever
        // exported.

        // off_82F2A72C -- the PVS zone-list RESOURCE name ProcessGetPVSRequest hashes.
        // Attested TWICE: read from the ARTIST .i64 data segment (headless IDA dump), and
        // CRC32-lowercase("newgrid") == 0x5A4A4CDB == the id of the one ZoneList resource
        // in the shipped PVS.BNDL (its debug ResourceStringTable also names it "newgrid").

        // The lane-data file names + resource names, all four read straight out of the four
        // handlers' own asm (the `lwz rN, off_82F2Axxx` right before SetFileName/HashString):
        //   off_82F2A6EC "B5Traffic.bndl"  ProcessLoadTrafficLanesRequest @0x8266F398
        //   off_82F2A700 "AI.dat"          ProcessLoadAILanesRequest      @0x8266F4B0
        //   off_82F2A710 "BaseTraffic"     ProcessGetTrafficLanesRequest  @0x826703B0
        //   off_82F2A724 "WorldMapData"    ProcessGetAILanesRequest       @0x826704C0
        // Both RESOURCE names are attested a second time by the shipped data, exactly the way
        // KPC_PVS_RESOURCENAME is: CRC32-lowercase("BaseTraffic") == 0xC43359DA == the id of
        // the one TrafficData (type 65538) resource in B5TRAFFIC.BNDL, and
        // CRC32-lowercase("WorldMapData") == 0xA8CD78D4 == the id of the one AISections
        // (type 65537) resource in AI.DAT.

        // off_82F2A708 -- the world-collision bundle file name (ProcessInternalValidate
        // Response's swap-in reload + the LoadWorldCollision handler family). Read from
        // the ARTIST .i64 data segment (headless IDA dump; the exports are function-only).

        // off_82F2A744 -- the PROP-PHYSICS resource name ProcessGetPropPhysicsRequest
        // @0x8266FAD8 hashes. Unlike every other prop GET, this one does NOT hash the
        // request's own id string: the asm loads the literal pointer
        // (`lis r11, off_82F2A744@ha; lwz r3, off_82F2A744@l(r11)  # "PRP_PHYSICS_"`) and
        // hands THAT to CgsResource::ID::HashString, so the id string it just converted into
        // the stack buffer is discarded. Attested TWICE, exactly like KPC_PVS_RESOURCENAME:
        // the IDA data-segment comment on that literal, and the shipped data --
        // PROPS/PROPPHYSICS.BUNDLE holds exactly one resource entry, id 0xD75C5932, type
        // 0x1000F (PropPhysics), and its debug ResourceStringTable names it "PRP_PHYSICS_";
        // CRC32-lowercase("PRP_PHYSICS_") == 0xD75C5932.
        // (DecFIGS DWARF spells the original identifier KPC_PROP_PHYSICS_RESOURCENAME
        // -- BrnGameDataModule.cpp:83; the `_RESOURCE_NAME` form here matches the spelling
        // the rest of this recon block already uses.)

        // ProcessLoadPropInstancesRequest baked constants (the assert texts @0x8266F178
        // name both: "strncmp(lacResourceName, \"PRP_INST_\", KU_STRING_INDEX_OF_ZONE_NUMBER)
        // == 0" and "luZoneId < KU_MAX_ZONES"; the compare immediates are 9 and 0x1F4).
        const u32 KU_STRING_INDEX_OF_ZONE_NUMBER = 9;
        const u32 KU_MAX_ZONES                   = 500;

        // off_82F2A6BC -- the per-asset-set bundle-name suffix table
        // ProcessLoadWorldUnitRequest indexes with the request's meType to build
        // "<TRK_UNITn>_<suffix>.bndl". Values read from the ARTIST .i64 data segment
        // (0x82001700 "GR", 0x820016FC "PH", 0x820016F8 "SO", 0x820016F4 "DA",
        // 0x820016F0 "AT") -- i.e. exactly the BrnResource::EAssetSet order.
        const char* const KAPC_ASSET_SET_SUFFIXES[] = { "GR", "PH", "SO", "DA", "AT" };
        const char* const KPC_TRACK_UNIT_FILE_FORMAT = "%s_%s.bndl";   // off_82F2A6B4-adjacent format literal

        // The vehicle handlers' four format literals (X360 aVehiclesSSBin / aEngines08xBund /
        // aSS_13 / aSS). The engine-bundle one is shared by BOTH sound legs; note its SPrintf
        // cap is 64, not 128.
        const char* const KPC_VEHICLE_FILE_FORMAT          = "Vehicles\\%s_%s.bin";
        const char* const KPC_ENGINE_BUNDLE_FILE_FORMAT    = "Engines\\%08x.bundle";
        const char* const KPC_VEHICLE_RESOURCE_FORMAT      = "%s_%s";
        const char* const KPC_VEHICLE_RESOURCE_NOSEP_FORMAT = "%s%s";

        // The wheel LOAD handler's own file literal (X360 aWheelsSSBndl @0x8266EE7C). Note
        // it is NOT the vehicle spelling: forward slash, and a ".bndl" extension, matching
        // WHEELS/WHE_<code>_GR.BNDL on disc. The wheel GET handler reuses
        // KPC_VEHICLE_RESOURCE_FORMAT ("%s_%s", the shared aSS_13 literal).
        const char* const KPC_WHEEL_FILE_FORMAT            = "Wheels/%s_%s.bndl";
    }

    CgsResource::ResourceModule::EUpdateResult GameDataModule::UpdateResourceModule(
        CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
        const CgsResource::ResourceIO::InputBuffer* lpInput)
    {
        CgsModule::IOHelper<CgsResource::ResourceIO::OutputBuffer> lOutput(lpOutputStack, "ResourceOutput");
        const CgsResource::ResourceModule::EUpdateResult leResult =
            mResourceModule.Update(lpInputStack, lpOutputStack, lpInput, lOutput);
        const CgsResource::ResourceIO::OutputBuffer* lpOutput = lOutput;
        lpOutput->LockForRead();
        mFileSystemStatus = *lpOutput->GetFileSystemStatusInterface();
        lpOutput->UnlockForRead();
        return leResult;
    }

    // Keep reply dispatch separate from the queue loop for the native emulator build.
    __declspec(noinline) void GameDataModule::DispatchInternalResourceResponse(s32 liType,
        const CgsModule::Event* lpEvent, CgsResource::ResourceIO::InputBuffer* lpResourceInput,
        CgsAttribSys::AttribSysIO::InputBuffer* lpAttribInput)
    {
        switch (liType)
        {
        case 2:
            ProcessInternalLoadBundleResponse(lpResourceInput,
                reinterpret_cast<const CgsResource::Events::LoadBundleResponse*>(lpEvent));
            break;
        case 3:
            ProcessInternalUnloadResponse(lpResourceInput,
                reinterpret_cast<const CgsResource::Events::UnloadBundleResponse*>(lpEvent));
            break;
        case 4:
            ProcessInternalAcquireResponse(lpResourceInput,
                reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent),
                lpAttribInput);
            break;
        case 7:
            ProcessInternalInvalidateResponse(lpResourceInput, lpEvent);
            break;
        case 8:
            ProcessInternalValidateResponse(lpResourceInput, lpEvent);
            break;
        default:
            CGS_FAIL("Invalid request received\n");   // X360 line 1904
            break;
        }
    }

    // @ 0x82674670 -- the per-frame pump. Reconstructed slice: the GameData request drain
    // (raw CgsResource requests forward verbatim into the embedded ResourceModule's input;
    // GameData-level requests route through ProcessGameDataEvent), the drained-input clear,
    // the output allocator-list publish and the ResourceModule pump. DEFERRED stages are
    // marked inline (each with its X360 anchor) -- their subsystems are not committed yet.
    GameDataModule::EUpdateResult GameDataModule::Update(CgsModule::IOBufferStack* lpInputStack, CgsModule::IOBufferStack* lpOutputStack,
        const GameDataIO::InputBuffer* lpInputBuffer, GameDataIO::OutputBuffer* lpOutputBuffer)
    {
        GameDataIO::InputBuffer*  lpInput  = const_cast<GameDataIO::InputBuffer*>(lpInputBuffer);
        GameDataIO::OutputBuffer* lpOutput = static_cast<GameDataIO::OutputBuffer*>(lpOutputBuffer);

        // [deferred] dev slot-usage dump toggles (byte_82FFAD00/01 -> AllocatorList::
        // DebugDumpStats + the "Slot <n> is used" walk over the event-slot free list).

        CgsResource::ResourceIO::InputBuffer* lpResourceInput = 0;
        CgsAttribSys::AttribSysIO::InputBuffer* lpAttribInput = 0;
        lpInputStack->CreateIOBuffer(&lpResourceInput, "Resource");
        lpInputStack->CreateIOBuffer(&lpAttribInput, "Attrib");
        mGameTalk.Update();

        lpOutput->LockForWrite();
        lpInput->LockForRead();
        lpOutput->Clear();
        lpOutput->SetAllocatorList(&mAllocatorList);

        // ARTIST 82674830..826748C4 publishes status and queues live-update
        // requests before forwarding the ordinary GameData requests.
        CgsResource::LiveUpdateIO::OutputBuffer* lpLiveUpdateOutput = 0;
        lpOutputStack->CreateIOBuffer(&lpLiveUpdateOutput, "LiveUpdate");
        mLiveUpdateModule.Update(lpLiveUpdateOutput);
        lpLiveUpdateOutput->LockForRead();
        lpOutput->SetLiveUpdateStatus(lpLiveUpdateOutput->GetSt());
        lpOutput->UnlockForWrite();

        lpResourceInput->LockForWrite();
        const CgsResource::LiveUpdateIO::OutputBuffer::OutputQueue* lpLiveUpdateRequests =
            lpLiveUpdateOutput->GetOutputQueue();
        lpResourceInput->GetResourceQueue()->Append<512, 16>(*lpLiveUpdateRequests);
        lpLiveUpdateOutput->UnlockForRead();
        lpOutputStack->DestroyIOBuffer(&lpLiveUpdateOutput);

        // ---- the request pump: drain the GameData request interface ---------------------
        // Queue type ids < 26 are raw CgsResource requests (CreatePool 0 / LoadBundle 2 /
        // UnloadBundle 3 / AcquireResource 4 / AcquireResourceList 5 / ...) forwarded
        // verbatim into the ResourceModule input; ids >= 26 are GameData-level events
        // routed through ProcessGameDataEvent (26 == LoadGameDataEvent, the first
        // GameData-level id -- the X360 boundary compare).
        {
            // Drain through the CONST accessor (read-locked; the mutable overload asserts
            // the write lock -- X360 0x82663F90 vs 0x823B1788).
            const GameDataIO::InputBuffer* lpInputRead = lpInput;
            const GameDataIO::RequestInterface<GameDataIO::InputBuffer::knRequestInterfaceQueueSize>*
                lpRequestInterface = lpInputRead->GetRequestInterface();

            const CgsModule::Event* lpEvent = 0;
            s32 liSize = 0;
            s32 liType = lpRequestInterface->mRequestQueue.GetFirstEvent(&lpEvent, &liSize);
            while (lpEvent != 0)
            {
                if (liType >= 26)
                    ProcessGameDataEvent(lpResourceInput, lpEvent, liType);
                else
                    lpResourceInput->GetResourceQueue()->AddEvent(lpEvent, liType, liSize);

                liType = lpRequestInterface->mRequestQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
            }
            // X360 (0x82674670, still under the input read lock): bulk-append the GameData
            // input's AttribSys request queue into the module input ("Attrib") --
            // AttribSysIO::InputBuffer::AppendRequestInterface<32768> @0x82671948.
            lpAttribInput->LockForWrite();
            lpAttribInput->AppendRequestInterface<
                GameDataIO::InputBuffer::kiAttribSysRequestInterfaceQueueSize>(
                    lpInputRead->GetAttribSysRequestInterface());
            lpAttribInput->UnlockForWrite();

            lpInput->UnlockForRead();

            // X360: re-lock the input for write and clear the drained request state (the
            // 32768-byte request queue, the AttribSys request queue @a4+8197 and the debug
            // Im2d pointer @a4[16393]). The Im2d pointer is reset with those queues.
            lpInput->LockForWrite();
            lpInput->GetRequestInterface()->mRequestQueue.Clear();
            lpInput->GetAttribSysRequestInterface()->mRequestQueue.Clear();
            lpInput->SetIm2dDebugRenderBuffer(0);
            lpInput->UnlockForWrite();
        }

        // ---- internal response drain (X360 0x82674670, the type 2/3/4/7/8 switch) -------
        // Route each CgsResource completion parked on mReceiverQueue back out to the
        // original requester through its staged event slot. Responses the ResourceModule
        // posts DURING this frame's pump (below) land after this drain and are serviced
        // next frame -- same as the X360 (its pump runs on the resource thread).
        {
            const CgsModule::Event* lpEvent = 0;
            s32 liSize = 0;
            s32 liType = mReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
            while (lpEvent != 0)
            {
                DispatchInternalResourceResponse(liType, lpEvent, lpResourceInput, lpAttribInput);
                liType = mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
            }
            // X360 ring-rewinds the queue in place for the next frame; the committed
            // EventReceiverQueue::Clear performs the same drained-state reset.
            mReceiverQueue.Clear();
        }

        lpResourceInput->UnlockForWrite();

        // ---- the AttribSys module pump (X360 0x82674670: `(*(module vtbl+68))(module,
        // attribIn)` right after the resource-input unlock) + the attrib reply receiver
        // drain (a1+395888: 3 -> vault registered, 5 -> vault unregistered, else "Invalid
        // request received\n" line 1946). Handlers that need the resource input re-lock it
        // themselves (the X360 passes it unlocked here too). ------------------------------
        {
            mAttribSysModule.Update(lpAttribInput);
        }
        {
            const CgsModule::Event* lpEvent = 0;
            s32 liSize = 0;
            s32 liType = mAttribSysReceiverQueue.GetFirstEvent(&lpEvent, &liSize);
            while (lpEvent != 0)
            {
                if (liType == 3)
                    ProcessAttribSysRegisterVaultResponse(lpResourceInput, lpEvent);
                else if (liType == 5)
                    ProcessUnregisterVehicleAttribsResponse(lpResourceInput, lpEvent);
                else
                    CGS_FAIL("Invalid request received\n");   // X360 line 1946
                liType = mAttribSysReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liSize);
            }
            mAttribSysReceiverQueue.Clear();   // X360 ring-rewind, same as mReceiverQueue
        }

        const EUpdateResult leResult = UpdateResourceModule(lpInputStack, lpOutputStack, lpResourceInput)
            == CgsResource::ResourceModule::E_RESULT_REQUIRE_STALL ? E_RESULT_REQUIRE_STALL : E_RESULT_OK;
        lpOutput->LockForWrite();
        lpOutput->SetFileSystemStatusInterface(&mFileSystemStatus);
        lpOutput->UnlockForWrite();
        lpInputStack->DestroyIOBuffer(&lpAttribInput);
        lpInputStack->DestroyIOBuffer(&lpResourceInput);
        return leResult;
    }

    // @ 0x826744F0 -- route one queued GameData-level event by its queue type id.
    void GameDataModule::ProcessGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                              const CgsModule::Event* lpEvent, s32 liEventType)
    {
        switch (liEventType)
        {
        case 26:   // LoadGameDataEvent
            ProcessLoadGameDataEvent(lpResourceInput,
                                     static_cast<const GameDataIO::GameDataAssetEvent*>(lpEvent), -1);
            break;
        case 39:   // UnloadGameDataEvent
            ProcessUnloadGameDataEvent(lpResourceInput,
                                       static_cast<const GameDataIO::GameDataAssetEvent*>(lpEvent), -1);
            break;
        case 49:   // GetGameDataEvent
            ProcessGetGameDataEvent(lpResourceInput,
                                    static_cast<const GameDataIO::GameDataAssetEvent*>(lpEvent), -1);
            break;
        case 67:   // SwapOutCollisionWorldRequest
            ProcessSwapOutCollisionWorldRequest(lpResourceInput,
                static_cast<const GameDataIO::SwapOutCollisionWorldRequest*>(lpEvent));
            break;
        case 68:   // SwapInCollisionWorldRequest
            ProcessSwapInCollisionWorldRequest(lpResourceInput,
                static_cast<const GameDataIO::SwapInCollisionWorldRequest*>(lpEvent));
            break;
        default:
            CGS_FAIL_AT("Invalid event id\n", CGS_ARTIST_FILE, 2791);   // X360 line 2791
            break;
        }
    }

    // @ 0x826664A0 -- fetch (liSlotIndex >= 0) or allocate (liSlotIndex < 0, the dispatch
    // path) an event slot, then capture the request event into it. DWARF's call list names the
    // header accessors the capture goes through (GetEventId, GetPoolId, GetGameDataId,
    // GetGameDataType, then GameDataAssetEvent::Construct): the original read the request through
    // them and built the slot's event with Construct (queue, id, pool, asset id, type, fail
    // flag false). ARTIST therefore loads all five request fields before its first store, which a
    // field-by-field copy in store order does not reproduce.
    GameDataEventSlot* GameDataModule::GetGameDataEventSlot(
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liSlotIndex)
    {
        GameDataEventSlot* lpSlot;   // DWARF BrnGameDataModule.cpp:2750 lpEventSlot
        if (liSlotIndex < 0)
        {
            lpSlot = mGameDataEventSlotPool.Pop();
            CGS_ASSERT_STREAM_AT(lpSlot != 0,
                       "No space for new requests - extend size of game data event pool\n", CGS_ARTIST_FILE, 2819);
            lpSlot->miResponseEventId = 69;   // fresh-slot sentinel (X360 `*(slot+40) = 69`)
        }
        else
        {
            lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));
        }

        lpSlot->mEvent.Construct(lpEvent->GetReceiverQueue(), lpEvent->GetEventId(), lpEvent->GetPoolId(),
                                 lpEvent->GetGameDataId(), lpEvent->GetGameDataType(), false);
        return lpSlot;
    }

    // @ 0x82671EA0 -- dispatch a LoadGameDataEvent by the uncompressed prefix of its CgsID.
    // (The export set is function-gapped here; the body was decompiled straight from the
    // ARTIST .i64.) The X360 switches on the packed 4-char dwords of the uncompressed id;
    // the memcmp prefix compares below test the same bytes in the same order,
    // host-endian-safely. Response event ids (stored at slot->miResponseEventId by each
    // handler) are the X360 case immediates: Vehicle 27, TrafficVehicle 28, AILanes 29,
    // TrafficLanes 30, WorldUnit 31, WorldCollision 32, PVS 33, PropPhysics 34,
    // PropInstances 35, Wheel 36, SurfaceList 37.
    void GameDataModule::ProcessLoadGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                  const GameDataIO::GameDataAssetEvent* lpEvent,
                                                  s32 liSlotIndex)
    {
        char lacName[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(lpEvent->mId, lacName);

        GameDataEventSlot* lpSlot = GetGameDataEventSlot(lpEvent, liSlotIndex);
        const s32 liIndex = mGameDataEventSlotPool.GetObjectIndex(lpSlot);
        lpSlot->meStage = GameDataEventSlot::E_LOADING;

        if (CompareHashes32(lacName, "VEH_"))
        {
            ProcessLoadVehicleRequest(lpResourceInput, lpEvent, 27, liIndex);
        }
        else if (CompareHashes32(lacName, "WHE_"))
        {
            ProcessLoadWheelRequest(lpResourceInput, lpEvent, 36, liIndex);
        }
        else if (CompareHashes32(lacName, "TVEH"))
        {
            ProcessLoadTrafficVehicleRequest(lpResourceInput, lpEvent, 28, liIndex);
        }
        else if (CompareHashes32(lacName, "ICE_"))
        {
            // X360: the ICE_ load id dispatches to NO handler (empty case -> fall out).
        }
        else if (CompareHashes32(lacName, "PRP_"))
        {
            if (CompareHashes32(lacName + 4, "PHYS"))
                ProcessLoadPropPhysicsRequest(lpResourceInput, lpEvent, 34, liIndex);
            else if (CompareHashes32(lacName + 4, "INST"))
                ProcessLoadPropInstancesRequest(lpResourceInput, lpEvent, 35, liIndex);
            else
                CGS_FAIL_STREAM_AT("Invalid game data id: " << lacName, CGS_ARTIST_FILE, 2899);
        }
        else if (CompareHashes32(lacName, "GD__"))
        {
            if (CompareHashes64(lacName + 4, "TRAFLANE"))
                ProcessLoadTrafficLanesRequest(lpResourceInput, lpEvent, 30, liIndex);
            else if (CompareHashes32(lacName + 4, "AI__"))
                ProcessLoadAILanesRequest(lpResourceInput, lpEvent, 29, liIndex);
            else
                CGS_FAIL_STREAM_AT("Invalid game data id: " << lacName, CGS_ARTIST_FILE, 2914);
        }
        else if (CompareHashes32(lacName, "TRK_"))
        {
            if (CompareHashes32(lacName + 4, "UNIT"))
                ProcessLoadWorldUnitRequest(lpResourceInput, lpEvent, 31, liIndex);
            else if (CompareHashes32(lacName + 4, "COLL"))
                ProcessLoadWorldCollisionRequest(lpResourceInput, lpEvent, 32, liIndex);
            else if (CompareHashes32(lacName + 4, "ZONE"))
                ProcessLoadPVSRequest(lpResourceInput, lpEvent, 33, liIndex);
            else
                CGS_FAIL_STREAM_AT("Invalid track data id: " << lacName, CGS_ARTIST_FILE, 2933);
        }
        else if (CompareHashes32(lacName, "SURF"))
        {
            ProcessLoadSurfaceListRequest(lpResourceInput, lpEvent, 37, liIndex);
        }
        else
        {
            CGS_FAIL_STREAM_AT("Invalid data id: " << lacName, CGS_ARTIST_FILE, 2945);
        }
    }

    // @ 0x82672268 -- dispatch a GetGameDataEvent by the uncompressed prefix of its CgsID.
    // Response event ids are the X360 case immediates: Vehicle 50, TrafficVehicle 51,
    // VehicleList 52, FreeburnChallengeList 53, AILanes 54, TrafficLanes 55, WorldUnit 56,
    // WorldCollision 57, PVS 58, WheelList 59, Wheel 60, PropPhysics 61, PropInstances 62,
    // PropGraphicsList 63, ICEList 64, ICEMovie 65.
    void GameDataModule::ProcessGetGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                 const GameDataIO::GameDataAssetEvent* lpEvent,
                                                 s32 liSlotIndex)
    {
        char lacName[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(lpEvent->mId, lacName);

        GameDataEventSlot* lpSlot = GetGameDataEventSlot(lpEvent, liSlotIndex);
        const s32 liIndex = mGameDataEventSlotPool.GetObjectIndex(lpSlot);
        lpSlot->meStage = GameDataEventSlot::E_AQUIRING;

        if (CompareHashes32(lacName, "VEH_"))
        {
            ProcessGetVehicleRequest(lpResourceInput, lpEvent, 50, liIndex);
        }
        else if (CompareHashes32(lacName, "ICE_"))
        {
            ProcessGetICEMovieRequest(lpResourceInput, lpEvent, 65, liIndex);
        }
        else if (CompareHashes32(lacName, "WHE_"))
        {
            ProcessGetWheelRequest(lpResourceInput, lpEvent, 60, liIndex);
        }
        else if (CompareHashes32(lacName, "TVEH"))
        {
            ProcessGetTrafficVehicleRequest(lpResourceInput, lpEvent, 51, liIndex);
        }
        else if (CompareHashes32(lacName, "VL__"))
        {
            ProcessGetVehicleListRequest(lpResourceInput, lpEvent, 52, liIndex);
        }
        else if (CompareHashes32(lacName, "CL__"))
        {
            // [challenge-list wave 2026-08-27] UN-DEFERRED. The handler is only honest now that
            // Prepare stage 10 (PrepareFreeburnChallengeList) fills mChallengeList first --
            // that was the prior wave's "land stage 10 and the handler together, or not at all"
            // rule, and both land in this change.
            ProcessGetFreeburnChallengeListRequest(lpResourceInput, lpEvent, 53, liIndex);
        }
        else if (CompareHashes32(lacName, "IL__"))
        {
            ProcessGetICEListRequest(lpResourceInput, lpEvent, 64, liIndex);
        }
        else if (CompareHashes32(lacName, "PRP_"))
        {
            if (CompareHashes32(lacName + 4, "PHYS"))
                ProcessGetPropPhysicsRequest(lpResourceInput, lpEvent, 61, liIndex);
            else if (CompareHashes32(lacName + 4, "GL__"))
                ProcessGetPropGraphicsListRequest(lpResourceInput, lpEvent, 63, liIndex);
            else if (CompareHashes32(lacName + 4, "INST"))
                ProcessGetPropInstancesRequest(lpResourceInput, lpEvent, 62, liIndex);
            else
                CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3114);
        }
        else if (CompareHashes32(lacName, "WL__"))
        {
            ProcessGetWheelListRequest(lpResourceInput, lpEvent, 59, liIndex);
        }
        else if (CompareHashes32(lacName, "GD__"))
        {
            if (CompareHashes64(lacName + 4, "TRAFLANE"))
                ProcessGetTrafficLanesRequest(lpResourceInput, lpEvent, 55, liIndex);
            else if (CompareHashes32(lacName + 4, "AI__"))
                ProcessGetAILanesRequest(lpResourceInput, lpEvent, 54, liIndex);
            else
                CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3133);
        }
        else if (CompareHashes32(lacName, "TRK_"))
        {
            if (CompareHashes32(lacName + 4, "UNIT"))
                ProcessGetWorldUnitRequest(lpResourceInput, lpEvent, 56, liIndex);
            else if (CompareHashes32(lacName + 4, "COLL"))
                ProcessGetWorldCollisionRequest(lpResourceInput, lpEvent, 57, liIndex);
            else if (CompareHashes32(lacName + 4, "PVS_"))
                ProcessGetPVSRequest(lpResourceInput, lpEvent, 58, liIndex);
            else
                CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3152);
        }
        else
        {
            CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3157);   // X360 line 3157
        }
    }

    // @ 0x826733F8 -- dispatch an UnloadGameDataEvent by the uncompressed prefix of its
    // CgsID, exactly like the load/get dispatchers. The X360 switches on the packed 4-char
    // dwords of the uncompressed id (v14/v15/v16 == chunks 0/1/2); the memcmp prefix
    // compares below test the same bytes in the same order, host-endian-safely:
    //   VEH_ -> UnloadVehicle 40 @0x82672DE0        WHE_      -> UnloadWheel 47 @0x82670AA0
    //   TVEH -> UnloadTrafficVehicle 41 @0x82670BE0 GD__/LANE -> UnloadTrafficLanes 43
    //   GD__/AI__ -> UnloadAILanes 42 @0x82670E40   TRK_/UNIT -> UnloadWorldUnit 44 @0x82671160
    //   TRK_/COLL -> UnloadWorldCollision 45 @0x826712A0
    //   TRK_/PVS_ -> UnloadPVS 46 @0x82671420       PRP_/INST -> UnloadPropInstances 48 @0x82670F50
    // (NOTE the TRK_ sub-key is "PVS_" here and in the GET dispatcher, but "ZONE" in the
    // LOAD dispatcher -- reproduced verbatim.) The slot is staged E_UNLOADING before the
    // routing, matching `*GameDataEventSlot = 2`.
    void GameDataModule::ProcessUnloadGameDataEvent(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                    const GameDataIO::GameDataAssetEvent* lpEvent,
                                                    s32 liSlotIndex)
    {
        char lacName[KI_CGSID_STRING_LEN];
        CgsIDUnCompress(lpEvent->mId, lacName);

        GameDataEventSlot* lpSlot = GetGameDataEventSlot(lpEvent, liSlotIndex);
        const s32 liIndex = mGameDataEventSlotPool.GetObjectIndex(lpSlot);
        lpSlot->meStage = GameDataEventSlot::E_UNLOADING;

        if (CompareHashes32(lacName, "VEH_"))
        {
            ProcessUnloadVehicleRequest(lpResourceInput, lpEvent, 40, liIndex);
        }
        else if (CompareHashes32(lacName, "WHE_"))
        {
            ProcessUnloadWheelRequest(lpResourceInput, lpEvent, 47, liIndex);
        }
        else if (CompareHashes32(lacName, "TVEH"))
        {
            ProcessUnloadTrafficVehicleRequest(lpResourceInput, lpEvent, 41, liIndex);
        }
        else if (CompareHashes32(lacName, "GD__"))
        {
            if (CompareHashes64(lacName + 4, "TRAFLANE"))
                ProcessUnloadTrafficLanesRequest(lpResourceInput, lpEvent, 43, liIndex);
            else if (CompareHashes32(lacName + 4, "AI__"))
                ProcessUnloadAILanesRequest(lpResourceInput, lpEvent, 42, liIndex);
            else
                CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3003);
        }
        else if (CompareHashes32(lacName, "PRP_"))
        {
            if (CompareHashes32(lacName + 4, "INST"))
                ProcessUnloadPropInstancesRequest(lpResourceInput, lpEvent, 48, liIndex);
            else
                CGS_FAIL_STREAM_AT("Invalid game data id: " << lacName, CGS_ARTIST_FILE, 3014);
        }
        else if (CompareHashes32(lacName, "TRK_"))
        {
            if (CompareHashes32(lacName + 4, "UNIT"))
                ProcessUnloadWorldUnitRequest(lpResourceInput, lpEvent, 44, liIndex);
            else if (CompareHashes32(lacName + 4, "COLL"))
                ProcessUnloadWorldCollisionRequest(lpResourceInput, lpEvent, 45, liIndex);
            else if (CompareHashes32(lacName + 4, "PVS_"))
                ProcessUnloadPVSRequest(lpResourceInput, lpEvent, 46, liIndex);
            else
                CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3033);
        }
        else
        {
            CGS_FAIL_AT("Invalid id\n", CGS_ARTIST_FILE, 3038);   // X360 line 3038
        }
    }

    // @ 0x826717A8 / @ 0x82671530 -- swap the collision world in/out. DEFERRED with the
    // collision-world swap machinery (WorldEntityModule Validate/InvalidateCollision).
// ARTIST82671530. Resource input is r4 and the original typed request is r5;
// neither argument may be dropped by the GameData request dispatcher.
void GameDataModule::ProcessSwapOutCollisionWorldRequest(
    CgsResource::ResourceIO::InputBuffer* lpResourceInput,
    const GameDataIO::SwapOutCollisionWorldRequest* lpRequest)
{
    CGS_ASSERT_STREAM_AT(!mbCollisionWorldInvalidated, "Collision world already invalid\n", CGS_ARTIST_FILE, 5418);
    GameDataEventSlot* lpSlot = mGameDataEventSlotPool.Pop();
    CGS_ASSERT_STREAM_AT(lpSlot != 0,
        "No space for new requests - extend size of game data event pool\n", CGS_ARTIST_FILE, 5424);
    // DWARF's call list: GetEventId, GameDataAssetEvent::Construct (whose inlined body is the Set* run).
    lpSlot->mEvent.Construct(lpRequest->GetReceiverQueue(), lpRequest->GetEventId(), 2, 0, static_cast<EAssetSet>(1), false);
    lpSlot->miResponseEventId = 67;
    mbCollisionWorldInvalidated = true;

    if (miCollisionWorldRefCount > 0)
    {
        CGS_ASSERT_STREAM_AT(miCollisionWorldRefCount == 1,
            "Currently only support swapping out collision world when it's ref count is 1\n", CGS_ARTIST_FILE, 5443);
        CgsResource::Events::UnloadBundleRequest lUnloadBundleRequest;   // DWARF BrnGameDataModule.cpp:5382, after the assert's StrStream (:5381)
        lpSlot->meStage = GameDataEventSlot::E_UNLOADING;
        lUnloadBundleRequest.Construct(&mReceiverQueue, mGameDataEventSlotPool.GetObjectIndex(lpSlot),
                                       KPC_WORLD_COLLISION_FILENAME, 2, false);
        // The three-argument AddEvent with sizeof, as ARTIST's caller makes it (see ProcessSwapInCollisionWorldRequest).
        lpResourceInput->GetResourceQueue()->AddEvent(&lUnloadBundleRequest, 3, static_cast<s32>(sizeof(lUnloadBundleRequest)));
    }
    else
    {
        lpSlot->meStage = GameDataEventSlot::E_DONE;
        CgsResource::Events::InvalidatePoolRequest lInvalidPoolRequest;
        lInvalidPoolRequest.Construct(&mReceiverQueue, mGameDataEventSlotPool.GetObjectIndex(lpSlot), 2);
        lpResourceInput->GetResourceQueue()->AddEvent(&lInvalidPoolRequest, 7, static_cast<s32>(sizeof(lInvalidPoolRequest)));
    }
}

// ARTIST826717A8. Keep the original assertion's contradictory text. The
// invalidated flag remains true until the actual validate response consumes it.
void GameDataModule::ProcessSwapInCollisionWorldRequest(
    CgsResource::ResourceIO::InputBuffer* lpResourceInput,
    const GameDataIO::SwapInCollisionWorldRequest* lpRequest)
{
    CGS_ASSERT_STREAM_AT(mbCollisionWorldInvalidated, "Collision world already invalid\n", CGS_ARTIST_FILE, 5472);
    GameDataEventSlot* lpSlot = mGameDataEventSlotPool.Pop();
    CGS_ASSERT_STREAM_AT(lpSlot != 0,
        "No space for new requests - extend size of game data event pool\n", CGS_ARTIST_FILE, 5478);
    // DWARF's call list: GetEventId, GameDataAssetEvent::Construct (whose inlined body is the Set* run).
    lpSlot->mEvent.Construct(lpRequest->GetReceiverQueue(), lpRequest->GetEventId(), 2, 0, static_cast<EAssetSet>(1), false);
    lpSlot->miResponseEventId = 68;
    lpSlot->meStage = GameDataEventSlot::E_DONE;

    CgsResource::Events::ValidatePoolRequest lValidPoolRequest;
    // DWARF BrnGameDataModule.cpp:5446 (local lValidPoolRequest; PoolEvent::Construct / SetPoolId). ARTIST
    // 0x82671930..0x8267193C passes the request to the three-argument AddEvent (0x822F2290) with
    // `li r5, 8 ; li r6, 0xc` and no typed-template assert in the caller.
    lValidPoolRequest.Construct(&mReceiverQueue, mGameDataEventSlotPool.GetObjectIndex(lpSlot), 2);
    lpResourceInput->GetResourceQueue()->AddEvent(&lValidPoolRequest, 8, static_cast<s32>(sizeof(lValidPoolRequest)));
}

    // @ 0x8266F5C8 -- service a LOAD world-unit request: post the LoadBundle for the unit's
    // per-asset-set bundle ("<TRK_UNITn>_<GR|PH|SO|DA|AT>.bndl"). The reply lands on
    // mReceiverQueue and ProcessInternalLoadBundleResponse's case 31 then dispatches the
    // paired GET (ProcessGetWorldUnitRequest, id 56) which acquires the unit's instance
    // list. This is the FIRST hop of the world graphics streamer's load chain.
    // @ 0x8266EB98 -- service a LOAD vehicle request (dispatch id 27).
    //
    // Five asset sets share one handler. The bundle-set index is the request's meType with
    // ONE remap: E_ASSETSET_PHYSICS (1) -> E_ASSETSET_ATTRIBS (4), so physics and attribs
    // both stream "VEH_<code>_AT.bin" (that file carries the AttribSysVault AND the
    // StreamedDeformationSpec). The X360 does this remap only for vehicles -- the wheel and
    // traffic-vehicle Load handlers index the same suffix table with meType unremapped.
    //
    // SOUND (2) does not build a "Vehicles\..." name at all: it resolves the request's id
    // through the VehicleList and streams the entry's EXHAUST engine bundle
    // ("Engines\%08x.bundle" of HashString(decode(mExhaustName))), resetting
    // muLoadedSoundBundlesCount to 0 first. Its twin in ProcessGetVehicleRequest streams the
    // ENGINE one (+0xC0) -- that is not an inconsistency: they are two different named
    // fields of the entry's mAudioData block and a car legitimately has both assets.
    //
    // The file name is built from the FULL id string here (it keeps the "VEH_" prefix,
    // matching "VEHICLES\VEH_PUSMC01_GR.BIN" on disk); ProcessGetVehicleRequest builds
    // RESOURCE names from id+4. That asymmetry is real.
    //
    // No reply is posted: the completion rides ProcessInternalLoadBundleResponse's case 27,
    // which is why the response id is staged into the slot first.
    void GameDataModule::ProcessLoadVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                   const GameDataIO::GameDataAssetEvent* lpEvent,
                                                   s32 liEventId, s32 liSlotIndex)
    {
        // X360 store order: the response id is staged FIRST (`stw r6, 0x28(slot)`).
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacVehicleID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS
                       || lpEvent->meType == E_ASSETSET_PHYSICS
                       || lpEvent->meType == E_ASSETSET_SOUND
                       || lpEvent->meType == E_ASSETSET_ATTRIBS,
                   "Invalid asset type for vehicles\n", CGS_ARTIST_FILE, 3938);   // X360 line 3938

        // Function scope, not the DWARF's nested block (:3887): ARTIST keeps this buffer at +0x60 below the
        // first assert's StrStream (+0x70, 0x8266EC10), so the two are not overlaid.
        char lacEngineName[KI_CGSID_STRING_LEN];
        char lacResourceName[128];   // DWARF BrnGameDataModule.cpp:3863

        // X360 0x8266EC44: `if (meType == 1) bundleAssetSet = 4;` (DWARF :3879 leBundleAssetSet)
        // -- and the SOUND branch below tests the ORIGINAL meType, not the remapped one.
        EAssetSet leBundleAssetSet = lpEvent->meType;
        if (leBundleAssetSet == E_ASSETSET_PHYSICS)
            leBundleAssetSet = E_ASSETSET_ATTRIBS;

        if (lpEvent->meType == E_ASSETSET_SOUND)
        {
            CGS_ASSERT_AT(strstr(lacVehicleID, "VEH_") != 0, "strstr(lacVehicleID, \"VEH_\")", CGS_ARTIST_FILE, 3951);   // X360 line 3951

            CgsID lVehicleID = CgsIDCompress(lacVehicleID + 4);   // DWARF :3890 (8 bytes in the frame)
            const VehicleListEntry* lpVehicleListEntry = mVehicleList.GetVehicleData(lVehicleID);   // DWARF :3892
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 3956);   // X360 line 3956

            muLoadedSoundBundlesCount = 0;

            CgsIDConvertToString(lpVehicleListEntry->mExhaustName, lacEngineName);
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath(lacEngineName, lacResourceName);
        }
        else
        {
            const char* lpcSuffix = KAPC_ASSET_SET_SUFFIXES[leBundleAssetSet];
            CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_FILE_FORMAT,
                             lacVehicleID, lpcSuffix);
        }

        CgsResource::Events::LoadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->miPoolId, false,
                           lpEvent->mbFailFlag, false);

        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lRequest)));
    }

    // @ 0x82670990. The attrib vault must be acquired before it can be unregistered.
    void GameDataModule::PostAcquireVehicleAttribsRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 /*liEventId*/, s32 liSlotIndex)
    {
        char lacVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacVehicleID);
        char lacResourceName[128];
        strncpy(lacResourceName, lacVehicleID + 4, 9);
        CGS_ASSERT_AT(strlen(lacResourceName) + 10 < 0x7F,
                   "(strlen(lpcSource)+strlen(lpcDest))<luBytes - 1", "..\\..\\..\\GameShared\\GameClasses\\Core/CgsStringUtils.h", 75);
        strcat(lacResourceName, "_AttribSys");

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x82672DE0. Unregister attribs first; physics shares the AT bundle.
    // Sound owns two bundles, in exhaust/engine order, matching the load chain: ARTIST posts the
    // exhaust bundle's UnloadBundleRequest inside the SOUND leg (0x82672FE8) and the engine bundle's
    // through the tail the other legs share (0x82673090). DWARF BrnGameDataModule.cpp:4924..4999.
    void GameDataModule::ProcessUnloadVehicleRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        char lacEngineName[KI_CGSID_STRING_LEN];   // function scope: ARTIST keeps it at +0x50, below lacString
        char lacString[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacString);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS
                       || lpEvent->meType == E_ASSETSET_PHYSICS
                       || lpEvent->meType == E_ASSETSET_SOUND
                       || lpEvent->meType == E_ASSETSET_ATTRIBS,
                   "Invalid asset type for vehicles\n", CGS_ARTIST_FILE, 5000);
        if (lpEvent->meType == E_ASSETSET_ATTRIBS)
        {
            PostAcquireVehicleAttribsRequest(lpResourceInput, lpEvent, liEventId, liSlotIndex);
            return;
        }

        char lacResourceName[128];
        EAssetSet leBundleAssetSet = (lpEvent->meType == E_ASSETSET_PHYSICS) ? E_ASSETSET_ATTRIBS : lpEvent->meType;   // DWARF :4949
        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // one object for every leg (DWARF :4979 / :4999)

        if (lpEvent->meType == E_ASSETSET_SOUND)
        {
            CGS_ASSERT_AT(strstr(lacString, "VEH_") != 0, "strstr(lacString, \"VEH_\")", CGS_ARTIST_FILE, 5026);
            CgsID lVehicleID = CgsIDCompress(lacString + 4);
            const VehicleListEntry* lpVehicleListEntry = mVehicleList.GetVehicleData(lVehicleID);
            CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 5031);
            CGS_ASSERT_AT(muLoadedSoundBundlesCount == 2, "muLoadedSoundBundlesCount == 2", CGS_ARTIST_FILE, 5034);

            CgsIDConvertToString(lpVehicleListEntry->mExhaustName, lacEngineName);
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath(lacEngineName, lacResourceName);
            lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false);
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));

            CgsIDConvertToString(lpVehicleListEntry->mEngineName, lacEngineName);
            BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath(lacEngineName, lacResourceName);
            lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false);
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
        }
        else
        {
            CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_FILE_FORMAT,
                             lacString, KAPC_ASSET_SET_SUFFIXES[leBundleAssetSet]);
            lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false);
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
        }
    }

    // @ 0x8266EF00 -- service a LOAD traffic-vehicle request (dispatch id 28). The wheel
    // handler's shape, GRAPHICS only: the suffix table is indexed unremapped, so a valid
    // request always picks KAPC_ASSET_SET_SUFFIXES[0] == "GR". `strncpy(lacID, "VEH_", 4)`
    // @0x8266EF68 overwrites the id's "TVEH" prefix in place with the literal at 0x8201594C,
    // so the file name comes out "Vehicles\VEH_<code>_GR.bin". No SOUND leg, no
    // PHYSICS->ATTRIBS remap. No reply is posted: the completion rides
    // ProcessInternalLoadBundleResponse's case 28, which chains into the GET half below.
    void GameDataModule::ProcessLoadTrafficVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                          const GameDataIO::GameDataAssetEvent* lpEvent,
                                                          s32 liEventId, s32 liSlotIndex)
    {
        // X360 store order: the response id is staged FIRST (`stw ...,0x28(slot)`).
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacTrafficVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacTrafficVehicleID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for traffic vehicles\n", CGS_ARTIST_FILE, 4052);   // X360 line 4052

        // The in-place prefix swap: "TVEH<code>" -> "VEH_<code>" (0x8201594C == "VEH_").
        strncpy(lacTrafficVehicleID, "VEH_", 4);

        const u32 luBundleAssetSet = static_cast<u32>(lpEvent->meType);
        const char* lpcSuffix = KAPC_ASSET_SET_SUFFIXES[luBundleAssetSet];

        char lacResourceName[128];
        CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_FILE_FORMAT,
                         lacTrafficVehicleID, lpcSuffix);

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // @ 0x82670280 -- service a GET traffic-vehicle request (dispatch id 51). Hop 2: the
    // VEH_<code>_GR.bin bundle is resident, so acquire its GraphicsStub by name, "%s_%s" of
    // (id without its 4-char "TVEH" prefix, "TrafficStub"), e.g. "TUSSL01_TrafficStub".
    // The reply rides ProcessInternalAcquireResponse case 51, which posts the id-51 response
    // with the resolved handle back to the traffic car streamer's receiver queue.
    void GameDataModule::ProcessGetTrafficVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                         const GameDataIO::GameDataAssetEvent* lpEvent,
                                                         s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacTrafficVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacTrafficVehicleID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for traffic vehicle\n", CGS_ARTIST_FILE, 4804);   // X360 line 4804

        char lacResourceName[128];
        CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_RESOURCE_FORMAT,
                         lacTrafficVehicleID + 4, "TrafficStub");

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266EDB8 -- service a LOAD wheel request (dispatch id 36). The bodyshell's twin:
    // hop 1 of the wheel-graphics fetch the race-car streamer drives ("STRM: Need to load
    // WheelGfx" -> RequestInterface::LoadGameData("WHE_<code>")).
    //
    // Simpler than the vehicle handler in three ways the asm is explicit about:
    //   * ONE asset set. `if (event->meType) assert` -- wheels only ever ship GRAPHICS, so
    //     there is no PHYSICS->ATTRIBS remap and no SOUND leg. (The assert TEXT really does
    //     say "vehicles"; the console's copy-paste, reproduced verbatim.)
    //   * The suffix table is indexed with meType UNREMAPPED (`slwi r10, r9, 2` straight off
    //     the request), so a valid request always picks KAPC_ASSET_SET_SUFFIXES[0] == "GR".
    //   * The file name keeps the FULL id string including the "WHE_" prefix -- the disc
    //     really holds WHEELS/WHE_51916650_GR.BNDL. (ProcessGetWheelRequest below drops the
    //     prefix for the RESOURCE name; that asymmetry is the same one the vehicle pair has.)
    //
    // No reply is posted here: the completion rides ProcessInternalLoadBundleResponse's
    // case 36, which chains into ProcessGetWheelRequest -- hence the response id is staged
    // into the slot first, exactly as the vehicle LOAD does.
    void GameDataModule::ProcessLoadWheelRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                 const GameDataIO::GameDataAssetEvent* lpEvent,
                                                 s32 liEventId, s32 liSlotIndex)
    {
        // X360 store order: the response id is staged FIRST (`stw r31, 0x28(r3)` before the
        // CgsIDConvertToString call).
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacWheelID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacWheelID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for vehicles\n", CGS_ARTIST_FILE, 4010);   // X360 line 4010

        const u32 luAssetSet = static_cast<u32>(lpEvent->meType);
        const char* lpcSuffix = KAPC_ASSET_SET_SUFFIXES[luAssetSet];

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, 128, KPC_WHEEL_FILE_FORMAT, lacWheelID, lpcSuffix);

        CgsResource::Events::LoadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacFileName, lpEvent->miPoolId, false,
                           lpEvent->mbFailFlag, false);

        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lRequest)));
    }

    // ARTIST 0x82670AA0: finish the old wheel bundle before the component streamer
    // can load its replacement. The type-3 reply returns through the saved slot as 47.
    // @ 0x82670BE0 -- service an UNLOAD traffic-vehicle request (dispatch id 41). Store order:
    // the response id is staged FIRST (`stw a4, 0x28(slot)`), the id is converted to text, the
    // graphics-only type assert fires (X360 line 5186), the 4-char prefix is swapped in place to
    // "VEH_" (0x8201594C), the bundle name is `Vehicles\%s_%s.bin` of (id, KAPC_ASSET_SET_SUFFIXES
    // [type]), and one UnloadBundleRequest (type 3, 144 bytes; user = &mReceiverQueue, event id =
    // the slot, live-update-replace 0, pool = the event's) goes to the resource queue. The reply
    // rides ProcessInternalUnloadResponse, which posts id 41 back to the streamer's queue.
    void GameDataModule::ProcessUnloadTrafficVehicleRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacTrafficVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacTrafficVehicleID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for traffic vehicles\n", CGS_ARTIST_FILE, 5186);   // X360 line 5186

        strncpy(lacTrafficVehicleID, "VEH_", 4);                   // "TVEH<code>" -> "VEH_<code>"

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, 128, KPC_VEHICLE_FILE_FORMAT, lacTrafficVehicleID,
                         KAPC_ASSET_SET_SUFFIXES[static_cast<u32>(lpEvent->meType)]);

        CgsResource::Events::UnloadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacFileName, lpEvent->miPoolId, false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest), 3 /*UnloadBundle*/, sizeof(lRequest));
    }

    void GameDataModule::ProcessUnloadWheelRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        char lacWheelID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacWheelID);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for wheels\n", CGS_ARTIST_FILE, 5142);

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, 128, KPC_WHEEL_FILE_FORMAT, lacWheelID,
                         KAPC_ASSET_SET_SUFFIXES[lpEvent->meType]);
        CgsResource::Events::UnloadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacFileName, lpEvent->miPoolId, false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest), 3, sizeof(lRequest));
    }

    // @ 0x8266FDA0 -- service a GET vehicle request (dispatch id 50).
    //
    // Four asset sets, four RESOURCE names, all built from the id string WITHOUT its
    // "VEH_" prefix:
    //   GRAPHICS(0) -> "<code>_Graphics"            (confirmed at runtime: the car's
    //                                                graphics bundle really does publish
    //                                                exactly this hash)
    //   ATTRIBS(4)  -> strncpy(<code>, 9) + "_AttribSys"
    //   SOUND(2)    -> the ref-counted engine-bundle leg below (returns early)
    //   otherwise   -> "<code>DeformationModel"     (NO separator -- the X360 format is
    //                                                "%s%s", not "%s_%s")
    // then one AcquireResourceRequest (type 4) for HashString(name) out of the request's pool.
    //
    // The SOUND leg is a two-pass ref count on muLoadedSoundBundlesCount:
    //   0 -> 1 : stream "Engines\%08x.bundle" of the entry's mEngineName (+0xC0) and re-stage
    //            the slot's response id to 27, so ProcessInternalLoadBundleResponse's vehicle
    //            case calls straight back in here with the SAVED request. No reply yet.
    //   1 -> 2 : post the id-50 reply (meType forced to SOUND) to the ORIGINAL requester's
    //            queue and free the slot. No bundle work.
    //   >= 2   : assert and bail (the counter still increments).
    void GameDataModule::ProcessGetVehicleRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                  const GameDataIO::GameDataAssetEvent* lpEvent,
                                                  s32 liEventId, s32 liSlotIndex)
    {
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));
        lpSlot->miResponseEventId = liEventId;

        char lacVehicleID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacVehicleID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS
                       || lpEvent->meType == E_ASSETSET_PHYSICS
                       || lpEvent->meType == E_ASSETSET_SOUND
                       || lpEvent->meType == E_ASSETSET_ATTRIBS,
                   "Invalid asset type for vehicles\n", CGS_ARTIST_FILE, 4649);   // X360 line 4649

        char lacResourceName[128];

        if (lpEvent->meType == E_ASSETSET_GRAPHICS)
        {
            CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_RESOURCE_FORMAT,
                             lacVehicleID + 4, "Graphics");
        }
        else if (lpEvent->meType == E_ASSETSET_ATTRIBS)
        {
            // X360: strncpy(dst, id+4, 9) then an inline StrCat of "_AttribSys" (with the
            // CgsStringUtils.h:75 length tripwire the inline expansion carries).
            strncpy(lacResourceName, lacVehicleID + 4, 9);
            CgsCore::StrCat(lacResourceName, 128, "_AttribSys");
        }
        else if (lpEvent->meType == E_ASSETSET_SOUND)
        {
            ++muLoadedSoundBundlesCount;

            if (muLoadedSoundBundlesCount == 1)
            {
                CGS_ASSERT_AT(strstr(lacVehicleID, "VEH_") != 0,
                           "strstr(lacVehicleID, \"VEH_\")", CGS_ARTIST_FILE, 4684);   // X360 line 4684

                const VehicleListEntry* lpVehicleListEntry =
                    mVehicleList.GetVehicleData(CgsIDCompress(lacVehicleID + 4));
                CGS_ASSERT_AT(lpVehicleListEntry != 0, "lpVehicleListEntry", CGS_ARTIST_FILE, 4689);   // X360 line 4689
                char lacEngineName[KI_CGSID_STRING_LEN];   // DWARF :4620
                CgsIDConvertToString(lpVehicleListEntry->mEngineName, lacEngineName);
                BrnSound::Vehicles::Engines::EngineControl::GenerateEngineBundlePath(lacEngineName, lacResourceName);

                CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
                lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false,
                                             lpEvent->GetFailureFlag(), false);
                lpResourceInput->GetResourceQueue()->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
                    2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));

                // X360 `li r11,0x1B; stw r11,0x28(slot)` -- re-route the completion through
                // the LOAD-vehicle case so this handler is re-entered on the second pass.
                lpSlot->miResponseEventId = 27;
                return;
            }

            if (muLoadedSoundBundlesCount == 2)
            {
                GameDataIO::GameDataAssetEvent lResponse;   // DWARF BrnGameDataModule.cpp:4645
                lResponse.Construct(0, lpSlot->mEvent.miEventId, lpSlot->mEvent.miPoolId, lpSlot->mEvent.mId,
                                    E_ASSETSET_SOUND, lpSlot->mEvent.mbFailFlag);
                lpSlot->mEvent.mpReceiverQueue->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lResponse), 50, sizeof(lResponse));
                mGameDataEventSlotPool.PushIndex(
                    static_cast<s16>(mGameDataEventSlotPool.GetObjectIndex(lpSlot)));
                return;
            }

            CGS_FAIL_AT("Tried to load too many sound bundles", CGS_ARTIST_FILE, 4721);   // X360 line 4721 (li r5,0x1271)
            return;
        }
        else
        {
            CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_RESOURCE_NOSEP_FORMAT,
                             lacVehicleID + 4, "DeformationModel");
        }

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x82670140 -- service a GET wheel request (dispatch id 60). Hop 2 of the wheel
    // fetch: the bundle is now in the pool, so acquire the wheel's GraphicsSpec by name.
    //
    // ONE resource name, and it is built from the id string WITHOUT its "WHE_" prefix --
    // the asm passes `var_D4`, i.e. the name buffer + 4, into the "%s_%s" format
    // (`lacWheelID + 4` + "Graphics" -> "51916650_Graphics"). Same prefix asymmetry the
    // vehicle pair has: the FILE keeps the prefix, the RESOURCE drops it.
    //
    // The reply rides ProcessInternalAcquireResponse with the response id staged at the
    // slot (60), which is what finally binds RaceCarStreamer::maWheelGraphicsResources.
    void GameDataModule::ProcessGetWheelRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                const GameDataIO::GameDataAssetEvent* lpEvent,
                                                s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacWheelID[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacWheelID);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for wheel\n", CGS_ARTIST_FILE, 4764);   // X360 line 4764

        char lacResourceName[128];   // DWARF BrnGameDataModule.cpp:4704

        if (lpEvent->meType == E_ASSETSET_GRAPHICS)
        {
            CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_RESOURCE_FORMAT,
                             lacWheelID + 4, "Graphics");
        }

        // The X360 24-byte type-4 record: {mpUser = &mReceiverQueue, miEventId = the slot
        // index, miPoolId = the request's pool, mResourceId = ID::HashString(name)}.
        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    void GameDataModule::ProcessLoadWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                     const GameDataIO::GameDataAssetEvent* lpEvent,
                                                     s32 liEventId, s32 liSlotIndex)
    {
        // X360 store order: the response id is staged FIRST (before the name work).
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacResourceName[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);

        // X360: `if (event->meType) assert` -- the streamer always asks for asset set 0.
        // The suffix lookup runs on meType regardless (the assert is a non-gating tripwire).
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for track units\n", CGS_ARTIST_FILE, 4256);   // X360 line 4256

        const u32 luAssetSet = static_cast<u32>(lpEvent->meType);
        const char* lpcSuffix = KAPC_ASSET_SET_SUFFIXES[luAssetSet];

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, 128, KPC_TRACK_UNIT_FILE_FORMAT, lacResourceName, lpcSuffix);

        CgsResource::Events::LoadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacFileName, lpEvent->miPoolId, false,
                           lpEvent->mbFailFlag, true);

        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lRequest)));
    }

    // ARTIST 82670D30 and 82670E40: keep the slot until UnloadBundleResponse.
    void GameDataModule::ProcessUnloadTrafficLanesRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA, "Invalid asset type for traffic lanes\n",
            CGS_ARTIST_FILE, 5222);
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // DWARF local name
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_TRAFFIC_DATA_FILENAME, lpEvent->GetPoolId(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
    }

    void GameDataModule::ProcessUnloadAILanesRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA, "Invalid asset type for AI lanes\n",
            CGS_ARTIST_FILE, 5250);
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // DWARF local name
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_AI_DATA_FILENAME, lpEvent->GetPoolId(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
    }

    // ARTIST 82670F50: the prefix/zone assertions do not gate the unload.
    void GameDataModule::ProcessUnloadPropInstancesRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        // DWARF BrnGameDataModule.cpp:5218..5220, as the load leg above.
        char lacResourceName[KI_CGSID_STRING_LEN];
        char lacFilename[100];
        CgsDev::StrStream lFilenameStream(lacFilename, 100);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_PHYSICS, "Invalid asset type for prop instances\n",
            CGS_ARTIST_FILE, 5284);
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        CgsIDConvertToString(lpEvent->mId, lacResourceName);
        if (strncmp(lacResourceName, "PRP_INST_", KU_STRING_INDEX_OF_ZONE_NUMBER) != 0)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("strncmp(lacResourceName, \"PRP_INST_\", KU_STRING_INDEX_OF_ZONE_NUMBER) == 0", CGS_ASSERT_LOCATION(KAC_GAMEDATA_PREPARE_SOURCE, 5295));
            CgsDev::Assert::EndAssert();
        }
        const u32 luZoneId = static_cast<u32>(atoi(&lacResourceName[KU_STRING_INDEX_OF_ZONE_NUMBER]));
        if (luZoneId >= KU_MAX_ZONES)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("luZoneId < KU_MAX_ZONES", CGS_ASSERT_LOCATION(KAC_GAMEDATA_PREPARE_SOURCE, 5297));
            CgsDev::Assert::EndAssert();
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("luZoneId < KU_MAX_ZONES", CGS_ASSERT_LOCATION(KAC_GAMEDATA_PREPARE_SOURCE, 5300));
            CgsDev::Assert::EndAssert();
        }
        lFilenameStream << KPC_PROP_INSTANCES_BUNDLE_FILENAME << luZoneId << "_PropInstances.bundle";
        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // DWARF local name
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacFilename, lpEvent->GetPoolId(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
    }

    // @ 0x82671160 -- service an UNLOAD world-unit request: post the UnloadBundle for the
    // unit's per-asset-set bundle ("<TRK_UNITn>_<GR|PH|SO|DA|AT>.bndl"). The reply lands on
    // mReceiverQueue as a type-3 UnloadBundleResponse and ProcessInternalUnloadResponse then
    // posts the id-44 completion back to the world graphics streamer's receiver queue, which
    // frees its current-list slot. This is the streamer's UNLOAD leg, the mirror of
    // ProcessLoadWorldUnitRequest @0x8266F5C8 (same body shape as ProcessUnloadWheelRequest
    // @0x82670AA0 / ProcessUnloadPVSRequest @0x82671420: response id staged first, the name
    // formatted, then ONE type-3 UnloadBundleRequest into the resource queue).
    void GameDataModule::ProcessUnloadWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                                       s32 liEventId, s32 liSlotIndex)
    {
        // X360 store order: the response id is staged FIRST (before the name work).
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacResourceName[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);

        // X360: `if (event->meType) assert` -- the streamer always asks for asset set 0.
        // The suffix lookup runs on meType regardless (the assert is a non-gating tripwire).
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for track units\n", CGS_ARTIST_FILE, 5337);   // X360 line 5337

        const u32 luAssetSet = static_cast<u32>(lpEvent->meType);
        const char* lpcSuffix = KAPC_ASSET_SET_SUFFIXES[luAssetSet];

        char lacFileName[128];
        CgsCore::SPrintf(lacFileName, 128, KPC_TRACK_UNIT_FILE_FORMAT, lacResourceName, lpcSuffix);

        // The X360 144-byte type-3 record: {mpUser = &mReceiverQueue, miEventId = the slot
        // index, filename, mbLiveUpdateReplace = false, miPoolId = the request's pool}.
        // UnloadBundleRequest adds no payload of its own over BundleLoaderEvent.
        CgsResource::Events::UnloadBundleRequest lRequest;
        lRequest.Construct(&mReceiverQueue, liSlotIndex, lacFileName, lpEvent->miPoolId, false);

        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest),
            3 /*UnloadBundle*/, static_cast<s32>(sizeof(lRequest)));
    }

    // ARTIST 0x826712A0. The completion at response 45 releases the collision-world reference.
    void GameDataModule::ProcessUnloadWorldCollisionRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(!mbCollisionWorldInvalidated, "Attempted collision world operation when it is invalidated\n",
            CGS_ARTIST_FILE, 5363);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_PHYSICS, "Invalid asset type for world collision\n",
            CGS_ARTIST_FILE, 5364);

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // DWARF local name
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_WORLD_COLLISION_FILENAME, lpEvent->GetPoolId(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
    }

    // ARTIST 0x82671420. Keep the slot through the resource module's response 46.
    void GameDataModule::ProcessUnloadPVSRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA, "Invalid asset type for pvs\n",
            CGS_ARTIST_FILE, 5392);

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::UnloadBundleRequest lLoadBundleRequest;   // DWARF local name
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_PVS_FILENAME, lpEvent->GetPoolId(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest), 3, sizeof(lLoadBundleRequest));
    }

    // @ 0x826705D0 -- service a GET world-unit request: acquire the unit's "<name>_list"
    // instance-list resource from the pool named by the request. The reply lands on
    // mReceiverQueue and (X360) ProcessInternalAcquireResponse posts it back to the
    // requester with the response id staged at slot->miResponseEventId (56).
    void GameDataModule::ProcessGetWorldUnitRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                    const GameDataIO::GameDataAssetEvent* lpEvent,
                                                    s32 liEventId, s32 liSlotIndex)
    {
        char lacString[KI_CGSID_STRING_LEN];   // DWARF BrnGameDataModule.cpp:4826 char[13]
        CgsIDConvertToString(lpEvent->mId, lacString);

        // X360: `if (event->meType) assert` -- track units are asset set 0 (GRAPHICS).
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_GRAPHICS,
                   "Invalid asset type for track units\n", CGS_ARTIST_FILE, 4897);   // X360 line 4897

        // "<TRK_UNITn>_list" -- the unit's instance-list resource name (X360 SPrintf cap 128).
        char lacResourceName[128];             // DWARF :4827 char[128]
        CgsCore::SPrintf(lacResourceName, 128, "%s_list", lacString);

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        // The X360 24-byte type-4 record: {mpUser = &mReceiverQueue, miEventId = the slot
        // index, miPoolId = the request's pool, mResourceId = ID::HashString(list name)}.
        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266F9C0 -- service a LOAD PVS request: stream the world's PVS bundle
    // ("pvs.bndl") into the request's pool. Response id staged at the slot (33).
    void GameDataModule::ProcessLoadPVSRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                               const GameDataIO::GameDataAssetEvent* lpEvent,
                                               s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA,
                   "Invalid asset type for pvs\n", CGS_ARTIST_FILE, 4355);   // X360 line 4355

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        // The X360 148-byte type-2 LoadBundle record: {mpUser = &mReceiverQueue,
        // miEventId = the slot index, filename = the baked PVS bundle name,
        // mbLiveUpdateReplace = false, miPoolId = the request's pool,
        // mbAllowFailiure = the request's fail flag, mbUseHDCache = false}.
        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_PVS_FILENAME, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // @ 0x8266F830 -- service a LOAD world-collision request: stream "worldcol.bin" into the
    // request's pool. Response id staged at the slot (32); ProcessInternalLoadBundleResponse's
    // case 32 is TERMINAL (bump the ref count, reply id 32) -- there is deliberately no paired
    // GET, and the case-57 assert spells out why: the per-zone geometry is acquired afterwards
    // through WorldEntityModule::PrepareZoneCollision's "TRK_CLIL<n>" AcquireResourceList calls.
    //
    // Structurally ProcessLoadPVSRequest with the same 148-byte type-2 LoadBundleRequest build
    // and the same `li r5,2 / li r6,0x94` AddEvent tail, plus one extra leading guard: the
    // collision world must not currently be invalidated (the swap-out/swap-in path sets that
    // flag while the bundle is being replaced).
    void GameDataModule::ProcessLoadWorldCollisionRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                          const GameDataIO::GameDataAssetEvent* lpEvent,
                                                          s32 liEventId, s32 liSlotIndex)
    {
        // X360 line 4326. The flag is a1+475940 -- committed as mbCollisionWorldInvalidated
        // with a FLAGged role name; this assert text is the first real attestation of what it
        // means ("invalidated"), so the role is now confirmed even though the identifier is not.
        CGS_ASSERT_STREAM_AT(mbCollisionWorldInvalidated == 0,
                   "Attempted collision world operation when it is invalidated\n", CGS_ARTIST_FILE, 4326);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_PHYSICS,
                   "Invalid asset type for world collision\n", CGS_ARTIST_FILE, 4327);   // X360 line 4327

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lRequest;
        // lbUseHDCache true: the X360 stores 1 (`li r11,1; stb r11,0x91(sp)`), i.e. worldcol.bin IS
        // routed through the HD cache, the only one of the five LoadBundle builders in this file that sets it.
        lRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_WORLD_COLLISION_FILENAME, lpEvent->miPoolId, false,
                           lpEvent->mbFailFlag, true);

        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lRequest)));
    }

    // @ 0x8266F398 -- service a LOAD traffic-lanes request: stream the traffic lane-graph
    // bundle ("B5Traffic.bndl") into the request's pool. Response id staged at the slot (30);
    // ProcessInternalLoadBundleResponse's case 30 then fires the paired GET (id 55).
    //
    // Store-for-store identical to ProcessLoadPVSRequest @0x8266F9C0 apart from the file name
    // and the assert text -- the asm is the same 148-byte type-2 LoadBundleRequest build with
    // the same field order (mpUser <- &mReceiverQueue @+0x00, miEventId <- the slot index
    // @+0x04, SetFileName, mbLiveUpdateReplace <- 0 @+0x08, miPoolId <- lwz 8(event) @+0x8C,
    // mbAllowFailiure <- lbz 0x1C(event) @+0x90, mbUseHDCache <- 0 @+0x91) and the same
    // `li r5,2 / li r6,0x94` AddEvent tail.
    void GameDataModule::ProcessLoadTrafficLanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                        const GameDataIO::GameDataAssetEvent* lpEvent,
                                                        s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA,
                   "Invalid asset type for traffic lanes\n", CGS_ARTIST_FILE, 4188);   // X360 line 4188 (0x105C)

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_TRAFFIC_DATA_FILENAME, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // @ 0x8266F4B0 -- service a LOAD AI-lanes request: stream the AI section graph
    // ("AI.dat") into the request's pool. Response id staged at the slot (29);
    // ProcessInternalLoadBundleResponse's case 29 then fires the paired GET (id 54).
    // Byte-for-byte the same shape as ProcessLoadTrafficLanesRequest above.
    void GameDataModule::ProcessLoadAILanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                   const GameDataIO::GameDataAssetEvent* lpEvent,
                                                   s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA,
                   "Invalid asset type for AI lanes\n", CGS_ARTIST_FILE, 4216);   // X360 line 4216 (0x1078)

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_AI_DATA_FILENAME, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // @ 0x8266F718 -- service a LOAD surface-list request: stream the world's surface
    // list ("surfacelist.bin") into the request's pool. Response id staged at the slot
    // (37 -- the id the WorldEntityModule surface-list consumer waits on).
    void GameDataModule::ProcessLoadSurfaceListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                                       s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_ATTRIBS,
                   "Invalid asset type for surface list\n", CGS_ARTIST_FILE, 4285);   // X360 line 4285

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPAC_SURFACELIST_FILENAME, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // ProcessLoadPropPhysicsRequest -- service a LOAD prop-physics request: stream the game's
    // single prop-physics bundle into the request's pool. Response id staged at the slot (34);
    // ProcessInternalLoadBundleResponse's case 34 then fires the paired GET (id 61) that
    // acquires "PRP_PHYSICS_" out of it. Producer: PropEntityModule::Prepare @0x82306DB8 ->
    // RequestInterface<1024>::LoadPropPhysics @0x82303DA0.
    //
    // ⚠️ NO OWN X360 ADDRESS. Every other Load handler in this file is a standalone function
    // that ProcessLoadGameDataEvent @0x82671EA0 calls; this one is inlined into that
    // dispatcher, which the export set does not carry (see the file-name constant's
    // provenance note above for how that was established). What IS attested:
    //   * the method exists with exactly this shape -- DecFIGS DWARF BrnGameDataModule.h:608,
    //     `ProcessLoadPropPhysicsRequest(InputBuffer*, const LoadGameDataEvent*, int32_t,
    //     int32_t)`;
    //   * response id 34 -- ProcessInternalLoadBundleResponse @0x82672630 case 0x22 is the
    //     slot state this handler must stage, and it dispatches ProcessGetPropPhysicsRequest
    //     with id 61;
    //   * the body shape -- the canonical 148-byte type-2 LoadBundleRequest build shared
    //     store-for-store by ProcessLoadPVSRequest @0x8266F9C0 / ProcessLoadTrafficLanes-
    //     Request @0x8266F398 / ProcessLoadAILanesRequest @0x8266F4B0 / ProcessLoadSurface-
    //     ListRequest @0x8266F718, all in this TU.
    // What is NOT attested and is therefore ABSENT rather than guessed: the asset-type assert
    // its siblings all open with (the X360 request carries meType == E_ASSETSET_PHYSICS, but
    // the assert text and its presence cannot be read), and any non-default mbUseHDCache
    // (left at the memset default, i.e. false -- the value four of the five siblings use;
    // only worldcol.bin sets it).
    void GameDataModule::ProcessLoadPropPhysicsRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                                       s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, KPC_PROP_PHYSICS_BUNDLE_FILENAME, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // @ 0x8266F178 -- service a LOAD prop-instances request: parse the zone number out of
    // the "PRP_INST_<n>" id, build the zone's prop-instance bundle path
    // ("Props/Instances/TRK_UNIT<n>_PropInstances.bundle") through the StrStream chain,
    // and stream it into the request's pool. Response id staged at the slot (35).
    void GameDataModule::ProcessLoadPropInstancesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                         const GameDataIO::GameDataAssetEvent* lpEvent,
                                                         s32 liEventId, s32 liSlotIndex)
    {
        // DWARF BrnGameDataModule.cpp:4083..4085: char[13] lacResourceName, char[100] lacFilename and
        // the stream over it (its constructor clears the first byte) at function entry.
        char lacResourceName[KI_CGSID_STRING_LEN];
        char lacFilename[100];
        CgsDev::StrStream lFilenameStream(lacFilename, 100);

        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_PHYSICS,
                   "Invalid asset type for prop physics \n", CGS_ARTIST_FILE, 4149);   // X360 line 4149 (verbatim, incl. the space)

        CgsIDConvertToString(lpEvent->mId, lacResourceName);

        // X360 line 4155 (message-less assert: the stringized condition is the message).
        CGS_ASSERT_AT(strncmp(lacResourceName, "PRP_INST_", KU_STRING_INDEX_OF_ZONE_NUMBER) == 0,
                   "strncmp(lacResourceName, \"PRP_INST_\", KU_STRING_INDEX_OF_ZONE_NUMBER) == 0", CGS_ARTIST_FILE, 4155);

        const u32 luZoneId = static_cast<u32>(atoi(&lacResourceName[KU_STRING_INDEX_OF_ZONE_NUMBER]));
        // X360 fires this guard TWICE (lines 4157 and 4160) inside one out-of-range branch;
        // both asserts are reproduced.
        CGS_ASSERT_AT(luZoneId < KU_MAX_ZONES, "luZoneId < KU_MAX_ZONES", CGS_ARTIST_FILE, 4157);
        CGS_ASSERT_AT(luZoneId < KU_MAX_ZONES, "luZoneId < KU_MAX_ZONES", CGS_ARTIST_FILE, 4160);

        lFilenameStream << KPC_PROP_INSTANCES_BUNDLE_FILENAME << luZoneId << "_PropInstances.bundle";

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::LoadBundleRequest lLoadBundleRequest;
        lLoadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacFilename, lpEvent->GetPoolId(), false,
                                     lpEvent->GetFailureFlag(), false);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lLoadBundleRequest),
            2 /*LoadBundle*/, static_cast<s32>(sizeof(lLoadBundleRequest)));
    }

    // ====================================================================================
    // The GET acquire builders the completion routing dispatches (THIS BATCH).
    // ====================================================================================

    // ARTIST 0x82670700. Response 57 diagnoses direct collision GET; normal world loading
    // uses response 32 and the per-zone AcquireResourceList path.
    void GameDataModule::ProcessGetWorldCollisionRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(!mbCollisionWorldInvalidated, "Attempted collision world operation when it is invalidated\n",
            CGS_ARTIST_FILE, 4927);
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_PHYSICS, "Invalid asset type for world collision\n",
            CGS_ARTIST_FILE, 4928);

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), KPC_WORLD_COLLISION_RESOURCENAME);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x82670880 -- service a GET PVS request: acquire the world's zone-list resource
    // ("newgrid" -- see KPC_PVS_RESOURCENAME) from the request's pool. Response id staged
    // at the slot (58).
    void GameDataModule::ProcessGetPVSRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                              const GameDataIO::GameDataAssetEvent* lpEvent,
                                              s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA, "Invalid asset type for pvs\n",
            CGS_ARTIST_FILE, 4957);

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), KPC_PVS_RESOURCENAME);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x826703B0 -- service a GET traffic-lanes request: acquire the "BaseTraffic"
    // TrafficData resource (type 65538) from the request's pool, now that B5Traffic.bndl is
    // resident. Response id staged at the slot (55); ProcessInternalAcquireResponse's
    // case 55 posts the resolved handle back to the requester (WorldMap::LoadData state 3).
    //
    // Store-for-store identical to ProcessGetPVSRequest @0x82670880 apart from the resource
    // name and the assert text.
    //
    // ⚠️ Hex-Rays reads the id store as `HIDWORD(v14) = a1 + 363096` -- i.e. the receiver-queue
    // pointer in the id's HIGH half (known bug class (b)). It is a FUSION ARTIFACT, the same
    // one the WorldMap gate note and BrnWorldModule.cpp:191-194 already call out. The asm has
    // two INDEPENDENT stores to two different slots:
    //     0x82670498  std  r11, var_50(r1)   <- r11 = HashString(...), the 8-byte mResourceId
    //     0x8267049C  stw  r10, var_60(r1)   <- r10 = &mReceiverQueue, mpUser at +0x00
    // and HashString @0x828D84A8 ends `clrldi r3,r11,32`, so the stored id is the ZERO-EXTENDED
    // 32-bit CRC. Nothing is ORed into it.
    void GameDataModule::ProcessGetTrafficLanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                       const GameDataIO::GameDataAssetEvent* lpEvent,
                                                       s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA,
                   "Invalid asset type for traffic lanes\n", CGS_ARTIST_FILE, 4832);   // X360 line 4832 (0x12E0)

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), KPC_TRAFFIC_DATA_RESOURCENAME);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x826704C0 -- service a GET AI-lanes request: acquire the "WorldMapData" AISections
    // resource (type 65537) from the request's pool. Response id staged at the slot (54).
    // Same shape as ProcessGetTrafficLanesRequest above (same Hex-Rays fusion artifact on the
    // id store at 0x826705A8/0x826705AC -- two separate stores in the asm).
    void GameDataModule::ProcessGetAILanesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                  const GameDataIO::GameDataAssetEvent* lpEvent,
                                                  s32 liEventId, s32 liSlotIndex)
    {
        CGS_ASSERT_STREAM_AT(lpEvent->meType == E_ASSETSET_DATA,
                   "Invalid asset type for AI lanes\n", CGS_ARTIST_FILE, 4860);   // X360 line 4860 (0x12FC)

        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), KPC_AI_DATA_RESOURCENAME);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266FBF8 -- service a GET surface-list request: acquire the "surfacelist"
    // resource from the request's pool (no asset-type assert on the X360). Response id
    // staged at the slot (66 == EVENT_GET_SURFACE_LIST -- posted back only once the
    // AttribSys vault registration completes; see ProcessInternalAcquireResponse).
    void GameDataModule::ProcessGetSurfaceListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                                      s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), "surfacelist");
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // ARTIST 8266FD10: acquire the resource named by the ICE request id.
    void GameDataModule::ProcessGetICEMovieRequest(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;
        char lacResourceName[128];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);
        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266FB68 -- service a GET prop-instances request: acquire the resource named by
    // the request's own id string ("PRP_INST_<n>"). Response id staged at the slot (62).
    void GameDataModule::ProcessGetPropInstancesRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                        const GameDataIO::GameDataAssetEvent* lpEvent,
                                                        s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacResourceName[128];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266FC80 -- service a GET prop-graphics-list request: acquire the resource named
    // by the request's own id string ("PRP_GL__<zone>"). Response id staged at the slot (63).
    //
    // Instruction-for-instruction ProcessGetPropInstancesRequest @0x8266FB68 above -- the two
    // asm listings differ only in their entry addresses. Producer side: the "PRP_GL__%d"
    // GetGameDataEvent is built inline by PropEntityModule::PreSceneUpdate @0x82309A40
    // (`CgsCore::SPrintf(..., "PRP_GL__%d", zone)` -> VariableEventQueue<1024,16>::
    // AddEvent<GetGameDataEvent>(..., 49)).
    //
    // [resident-resource note] This GET needs no paired LOAD: the type-0x10010
    // (PropGraphicsList) resource is already inside the zone's world bundle. Verified on the
    // shipped data -- TRK_UNIT100_GR.BNDL carries entry id 0xDF80E759 / type 0x10010 whose
    // ResourceStringTable name is "PRP_GL__100", and CRC32-lowercase("PRP_GL__100") ==
    // 0xDF80E759. Same for every zone.
    void GameDataModule::ProcessGetPropGraphicsListRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                           const GameDataIO::GameDataAssetEvent* lpEvent,
                                                           s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        char lacResourceName[128];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), lacResourceName);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // @ 0x8266FAD8 -- service a GET prop-physics request: acquire the game's ONE PropPhysics
    // resource (type 0x1000F). Response id staged at the slot (61).
    //
    // ⚠️ The one prop GET that does NOT hash its own id. The asm converts the request id into
    // the stack buffer (`ld r3,0x10(event); addi r4,r1,var_B0; bl CgsIDConvertToString`) and
    // then IGNORES the result: HashString is handed the fixed literal instead
    // (`lwz r3, off_82F2A744@l(r11)  # "PRP_PHYSICS_"` at 0x8266FB20). That dead conversion is
    // reproduced here because it is what the binary does -- the prop-physics table is global,
    // not per-zone, so the request's "PRP_PHYS..." id never varies and the copy-pasted
    // conversion was left in the original source. Everything else is store-for-store the
    // prop-instances twin.
    //
    // Hop 2 of a two-hop fetch: ProcessInternalLoadBundleResponse's case 34 dispatches here
    // once PROPS/PROPPHYSICS.BUNDLE is resident (that bundle -- unlike the prop-instance
    // resources -- is a real standalone file on disc, and the LOAD leg is what streams it).
    void GameDataModule::ProcessGetPropPhysicsRequest(CgsResource::ResourceIO::InputBuffer* lpResourceInput,
                                                      const GameDataIO::GameDataAssetEvent* lpEvent,
                                                      s32 liEventId, s32 liSlotIndex)
    {
        mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex))->miResponseEventId = liEventId;

        // Dead in the X360 too (see the banner) -- kept so the reconstruction has no side
        // effect the binary lacks and none the binary has.
        char lacResourceName[128];
        CgsIDConvertToString(lpEvent->mId, lacResourceName);
        (void)lacResourceName;

        CgsResource::Events::AcquireResourceRequest lAcquireRequest;
        lAcquireRequest.Construct(&mReceiverQueue, liSlotIndex, lpEvent->GetPoolId(), KPC_PROP_PHYSICS_RESOURCENAME);
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lAcquireRequest),
            4 /*AcquireResource*/, static_cast<s32>(sizeof(lAcquireRequest)));
    }

    // ====================================================================================
    // The three LIST GET handlers -- @0x82666688 (vehicle, id 52), @0x826667C8 (ICE, id 64)
    // and @0x82666868 (wheel, id 59). All three are 40-instruction leaves.
    //
    // ⚠️ These do NOT stream anything, and that is the whole point: the tables were made
    // resident by Prepare stages 9/12, so the GET just posts a reply whose resource-memory
    // lane is a POINTER TO THE EMBEDDED MANAGER (the console literally stores `this+444336`
    // / `this+458696`) and recycles the slot immediately. Note the two IMMEDIATES the X360
    // bakes into the reply and does NOT take from the request: miPoolId = 5 and mId = the
    // fixed CgsID of the table ("VL__VEHICIST" 0xC98B447411F97E38 / "WL__WHEELIST"
    // 0xCF5D625701228838, both base-40 decoded); meType = 3 likewise.
    //
    // [x64 note] the reply's mHandle.mpResourceMemory carries the manager pointer directly,
    // matching the console's single `stw r11, +0x20` store; mpSourceEntry stays null (the
    // X360 leaves that word untouched -- there is no pool entry behind a resident member).
    // ====================================================================================

    void GameDataModule::ProcessGetVehicleListRequest(
            CgsResource::ResourceIO::InputBuffer* /*lpResourceInput*/,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 /*liEventId*/, s32 liSlotIndex)
    {
        GameDataIO::GetVehicleListResponse lResponse;
        lResponse.Construct(lpEvent->miEventId, &mVehicleList, false);

        lpEvent->mpReceiverQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 52,
            static_cast<s32>(sizeof(lResponse)));

        mGameDataEventSlotPool.PushIndex(static_cast<s16>(liSlotIndex));
    }

    // @ 0x826667C8 -- the ICE take-dictionary list GET (id 64). Instruction-for-instruction
    // the vehicle handler with two different immediates: the reply's mId is the fixed CgsID
    // 0x7DDFC0102EE70838 (base-40 "IL__ICEMLIST" -- the SAME id RequestInterface<512>::
    // GetICEList @0x82256358 puts in the request) and the resource-memory lane carries
    // `this + 457664`, i.e. &mICEList. (X360 `addis r11, r31, 7; addi r11, r11, -0x440` ==
    // this + 0x70000 - 0x440 -- the identical expression PrepareICEList's AddListResource
    // uses, which is what pins the member.)
    void GameDataModule::ProcessGetICEListRequest(
            CgsResource::ResourceIO::InputBuffer* /*lpResourceInput*/,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 /*liEventId*/, s32 liSlotIndex)
    {
        GameDataIO::GetICEListResponse lResponse;
        lResponse.Construct(lpEvent->miEventId, &mICEList, false);

        lpEvent->mpReceiverQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 64,
            static_cast<s32>(sizeof(lResponse)));

        mGameDataEventSlotPool.PushIndex(static_cast<s16>(liSlotIndex));
    }

    // ⭐ @ 0x82666728 -- the FREEBURN CHALLENGE LIST GET (id 53). Instruction-for-instruction
    // the vehicle handler with two different immediates: the reply's mId is the fixed CgsID
    // 0x5AF30CD3F949F838 (the SAME id RequestInterface<N>::GetFreeburnChallengeList
    // @0x8250BBE0 / @0x82396AB8 puts in the request -- see BrnGameDataRequestQueueImpl.h) and
    // the resource-memory lane carries `this + 462800`, i.e. &mChallengeList (X360
    // `addis r11, r31, 7 ; addi r11, r11, 0xFD0` == this + 0x70000 + 0xFD0 -- the identical
    // address PrepareFreeburnChallengeList's AddListResource uses, which is what pins the
    // member). Like its three siblings it streams NOTHING: the table was made resident by
    // Prepare stage 10, so the GET just posts the pointer and recycles the slot.
    //
    // ⭐ THIS REPLY IS THE ONE BrnGui::WorldDataController::Prepare STAGE 9 BLOCKS ON. With it
    // deferred that machine could never reach E_WORLDDATACONTROLLERSTATE_WFPLAYERCARCOLOURS,
    // and every readiness-gated accessor asserted in live play (BrnGuiWorldDataController.cpp:511
    // from SatNavRenderer::RecvEvent, near an event junction). BrnGameState::GameStateModule::
    // Prepare stage 5 wants the same reply.
    void GameDataModule::ProcessGetFreeburnChallengeListRequest(
            CgsResource::ResourceIO::InputBuffer* /*lpResourceInput*/,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 /*liEventId*/, s32 liSlotIndex)
    {
        GameDataIO::GetFreeburnChallengeListResponse lResponse;
        lResponse.Construct(lpEvent->miEventId, &mChallengeList, false);

        lpEvent->mpReceiverQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 53,
            static_cast<s32>(sizeof(lResponse)));

        mGameDataEventSlotPool.PushIndex(static_cast<s16>(liSlotIndex));
    }

    void GameDataModule::ProcessGetWheelListRequest(
            CgsResource::ResourceIO::InputBuffer* /*lpResourceInput*/,
            const GameDataIO::GameDataAssetEvent* lpEvent, s32 /*liEventId*/, s32 liSlotIndex)
    {
        GameDataIO::GetWheelListResponse lResponse;
        lResponse.Construct(lpEvent->miEventId, &mWheelList, false);

        lpEvent->mpReceiverQueue->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lResponse), 59,
            static_cast<s32>(sizeof(lResponse)));

        mGameDataEventSlotPool.PushIndex(static_cast<s16>(liSlotIndex));
    }

    // ====================================================================================
    // The ProcessInternal*Response completion routing (THIS BATCH): Update's receiver
    // drain hands each CgsResource completion here; the staged event slot names the
    // requester and the response id, and the reply is posted back to its receiver queue.
    // ====================================================================================

    namespace
    {
        typedef CgsResource::Events::InvalidatePoolRequest InvalidatePoolRequest;
        typedef CgsResource::Events::InvalidatePoolResponse InvalidatePoolResponse;
        typedef CgsResource::Events::ValidatePoolResponse ValidatePoolResponse;
        typedef GameDataIO::SwapOutCollisionWorldResponse CollisionSwapOutResponse;
        typedef GameDataIO::SwapInCollisionWorldResponse CollisionSwapInResponse;
    }

    // @ 0x82672630 -- a LoadBundle completed: dispatch the paired GET (the resource is now
    // in its pool) or post the failure back to the requester and free the slot. DWARF
    // _compile/BrnResourceUnity.cpp:9337 lists K_NULL_HANDLE (:3116), liSlotIndex (:3120), lpSlot (:3121)
    // and, per arm, a typed response local (:3134 vehicle, :3150 wheel, :3166 traffic vehicle, :3196
    // world unit, :3210 world collision, :3228 ICE movie, :3264 swap-in) built from the slot's captured
    // event; ARTIST holds the null handle in the frame's first 8 bytes (zeroed at entry, 0x82672660).
    // The arms follow ARTIST's code order (jump table 0x82672698): 27, 36, 28, 29, 30, 31, 32, 33, 38, 34, 35,
    // 37, 68.
    void GameDataModule::ProcessInternalLoadBundleResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const CgsResource::Events::LoadBundleResponse* lpResponse)
    {
        CgsResource::ResourceHandle K_NULL_HANDLE;
        K_NULL_HANDLE.Clear();
        const s32 liSlotIndex = lpResponse->GetEventId();
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        switch (lpSlot->miResponseEventId)
        {
        case 27:   // vehicle
            if (lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS)
                ProcessGetVehicleRequest(lpResourceInput, &lpSlot->mEvent, 50, liSlotIndex);
            else
            {
                GameDataIO::GetVehicleGraphicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), K_NULL_HANDLE, true);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 27, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            break;

        case 36:   // wheel
            if (lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS)
                ProcessGetWheelRequest(lpResourceInput, &lpSlot->mEvent, 60, liSlotIndex);
            else
            {
                GameDataIO::GetWheelGraphicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), K_NULL_HANDLE, true);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 36, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            break;

        case 28:   // traffic vehicle
            if (lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS)
                ProcessGetTrafficVehicleRequest(lpResourceInput, &lpSlot->mEvent, 51, liSlotIndex);
            else
            {
                GameDataIO::GetTrafficVehicleGraphicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), K_NULL_HANDLE, true);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 28, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            break;

        case 29:   // AI lanes -- hop 2: AI.dat is resident, acquire "WorldMapData"
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3238);
            ProcessGetAILanesRequest(lpResourceInput, &lpSlot->mEvent, 54, liSlotIndex);
            break;

        case 30:   // traffic lanes -- hop 2: B5Traffic.bndl is resident, acquire "BaseTraffic"
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3245);
            ProcessGetTrafficLanesRequest(lpResourceInput, &lpSlot->mEvent, 55, liSlotIndex);
            break;

        case 31:   // world unit
            if (lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS)
                ProcessGetWorldUnitRequest(lpResourceInput, &lpSlot->mEvent, 56, liSlotIndex);
            else
            {
                GameDataIO::GetWorldUnitGraphicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), K_NULL_HANDLE, true);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 31, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            break;

        case 32:   // world collision -- loaded is the terminal state (acquire rides the
                   // zone-collision AcquireResourceList protocol, not a GET here)
        {
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3268);
            ++miCollisionWorldRefCount;
            GameDataIO::LoadWorldCollisionResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 32, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 33:   // PVS
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3282);
            ProcessGetPVSRequest(lpResourceInput, &lpSlot->mEvent, 58, liSlotIndex);
            break;

        case 38:   // ICE movie: the reply record is sent as the frame holds it (ARTIST 0x82672B90: the
                   // 32 bytes at sp+0x50, nothing stored into them)
        {
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3289);
            GameDataIO::LoadICEMovieResponse lResponse;
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 38, sizeof(lResponse));
            if (--lpSlot->miRefCount == 0)
                mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 34:   // prop physics
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3302);
            ProcessGetPropPhysicsRequest(lpResourceInput, &lpSlot->mEvent, 61, liSlotIndex);
            break;

        case 35:   // prop instances
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3309);
            ProcessGetPropInstancesRequest(lpResourceInput, &lpSlot->mEvent, 62, liSlotIndex);
            break;

        case 37:   // surface list
            CGS_ASSERT_STREAM_AT(lpResponse->meResult == CgsResource::Events::LoadBundleResponse::E_RESULT_SUCCESS,
                "Failed to load\n", CGS_ARTIST_FILE, 3316);
            ProcessGetSurfaceListRequest(lpResourceInput, &lpSlot->mEvent, 66, liSlotIndex);
            break;

        case 68:   // collision world swap-in reload completed (the validate retry path)
        {
            GameDataIO::SwapInCollisionWorldResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId());
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 68, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        default:
            CGS_FAIL_AT("Invalid event type received\n", CGS_ARTIST_FILE, 3335);   // X360 line 3335
            break;
        }
    }

    // @ 0x826736D8 -- an AcquireResource completed: post the resolved handle back to the
    // requester with the staged response id and free the slot. DWARF _compile/BrnResourceUnity.cpp:4159 lists
    // liSlotIndex (:3300) and lpSlot (:3301) and one typed response local per arm (:3321 vehicle graphics,
    // :3328 vehicle physics, :3370 traffic vehicle, :3379 wheel, :3388 ICE movie, :3397 prop physics, :3406 prop
    // instances, :3415 prop graphics list, :3424 AI data, :3433 traffic lanes, :3442 world unit, :3470 PVS), each
    // built by its Construct from the slot's captured event and the response's handle. The AttribSys legs
    // (vehicle vault register 50/meType 4, vehicle vault unregister 40, surface-list vault register
    // 66) forward Register/UnregisterVault into the AttribSys module input with THIS
    // module's attrib receiver as the reply target and the event-slot index as the
    // request's miEventId; the slot stays STAGED until the type-3/5 reply completes it
    // (ProcessAttribSysRegisterVaultResponse / ProcessUnregisterVehicleAttribsResponse).
    // The arms follow ARTIST's code order (jump table 0x82673794): 50, 51, 60, 65, 61, 62, 63, 54, 55, 56, 57,
    // 66, 58, 40.
    void GameDataModule::ProcessInternalAcquireResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInputBuffer,
            const CgsResource::Events::AcquireResourceResponse* lpResponse,
            CgsAttribSys::AttribSysIO::InputBuffer* lpAttribModuleInputBuffer)
    {
        CGS_ASSERT_AT(lpAttribModuleInputBuffer != 0, "lpAttribModuleInputBuffer != NULL", CGS_ARTIST_FILE, 3357);   // X360 line 3357
        const s32 liSlotIndex = lpResponse->GetEventId();
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        // No reply-to queue captured -> nothing to route; just recycle the slot.
        if (lpSlot->mEvent.GetReceiverQueue() == 0)
        {
            mGameDataEventSlotPool.Push(lpSlot);
            return;
        }

        lpAttribModuleInputBuffer->LockForWrite();

        switch (lpSlot->miResponseEventId)
        {
        case 50:   // vehicle
            if (lpSlot->mEvent.GetGameDataType() == E_ASSETSET_GRAPHICS)
            {
                GameDataIO::GetVehicleGraphicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 50, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            else if (lpSlot->mEvent.GetGameDataType() == E_ASSETSET_PHYSICS)
            {
                GameDataIO::GetVehiclePhysicsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                    lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
                lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 50, sizeof(lResponse));
                mGameDataEventSlotPool.Push(lpSlot);
            }
            else if (lpSlot->mEvent.GetGameDataType() == E_ASSETSET_ATTRIBS)
            {
                // ARTIST 0x82673F34..: the vault type is STREAMED unless the resource name starts with "VEH_T"
                // (RESIDENT). DWARF :3341 leVaultType, :3344 lacUnCompressedId[13], :3347 the assert's stream.
                CgsAttribSys::AttribSysIO::EAttribSysVaultType leVaultType = CgsAttribSys::AttribSysIO::E_VAULT_TYPE_STREAMED;
                char lacUnCompressedId[13];
                CgsIDUnCompress(lpSlot->mEvent.GetGameDataId(), lacUnCompressedId);
                CGS_ASSERT_STREAM_AT(lpResponse->GetHandle().mpSourceEntry != 0,
                    "Trying to register handling attrib vault for race car '" << lacUnCompressedId
                        << "', before vault resource has been loaded", CGS_ARTIST_FILE, 3409);
                lacUnCompressedId[5] = 0;
                if (strcmp(lacUnCompressedId, "VEH_T") == 0)
                    leVaultType = CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT;
                lpAttribModuleInputBuffer->GetVaultRequestInterface()->RegisterVault(
                    &mAttribSysReceiverQueue, lpResponse->GetHandle(), liSlotIndex, leVaultType);
            }
            break;

        case 51:   // traffic vehicle
        {
            GameDataIO::GetTrafficVehicleGraphicsResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 51, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 60:   // wheel
        {
            GameDataIO::GetWheelGraphicsResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 60, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 65:   // ICE movie
        {
            GameDataIO::GetICEMovieResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 65, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 61:   // prop physics
        {
            GameDataIO::GetPropPhysicsResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 61, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 62:   // prop instances
        {
            GameDataIO::GetPropInstancesResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 62, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 63:   // prop graphics list
        {
            GameDataIO::GetPropGraphicsListResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 63, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 54:   // AI lanes
        {
            GameDataIO::GetAIDataResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 54, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 55:   // traffic lanes
        {
            GameDataIO::GetTrafficLaneDataResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 55, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 56:   // world unit (the WorldGraphicsStreamer completion)
        {
            GameDataIO::GetWorldUnitGraphicsResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 56, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 57:   // ARTIST reports the unsupported operation without recycling a receiver-backed slot.
            CGS_FAIL_STREAM_AT(
                "GETWORLDCOLLISION request not supported - use Load world collision and then Acquire zone collision\n",
                CGS_ARTIST_FILE, 3517);
            break;

        case 66:   // surface list -> AttribSys RegisterVault(surface vault). X360 case 'B':
                   // RegisterVault(queue = the attrib receiver, handle = the response's
                   // resolved handle, miEventId = the slot index, type 0 RESIDENT); the
                   // id-66 reply to the requester is posted by ProcessAttribSysRegister
                   // VaultResponse (@0x82666590) once registration lands. Slot stays staged.
            lpAttribModuleInputBuffer->GetVaultRequestInterface()->RegisterVault(
                &mAttribSysReceiverQueue, lpResponse->GetHandle(), liSlotIndex,
                CgsAttribSys::AttribSysIO::E_VAULT_TYPE_RESIDENT);
            break;

        case 58:   // PVS zone list uses the DATA asset set.
        {
            GameDataIO::GetPVSResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.GetEventId(), lpSlot->mEvent.GetPoolId(),
                                lpSlot->mEvent.GetGameDataId(), lpResponse->GetHandle(), false);
            lpSlot->mEvent.GetReceiverQueue()->AddEvent(&lResponse, 58, sizeof(lResponse));
            mGameDataEventSlotPool.Push(lpSlot);
            break;
        }

        case 40:   // vehicle unload -> AttribSys UnregisterVault (slot stays staged; the
                   // type-5 reply routes through ProcessUnregisterVehicleAttribsResponse)
            CGS_ASSERT_AT(lpSlot->mEvent.GetGameDataType() == E_ASSETSET_ATTRIBS,
                       "lpSlot->mEvent.GetGameDataType() == E_ASSETSET_ATTRIBS", CGS_ARTIST_FILE, 3542);   // line 3542
            if (lpSlot->mEvent.GetGameDataType() == E_ASSETSET_ATTRIBS)
                lpAttribModuleInputBuffer->GetVaultRequestInterface()->UnregisterVault(
                    &mAttribSysReceiverQueue, lpResponse->GetHandle(), liSlotIndex);
            break;

        default:
            CGS_FAIL_AT("Invalid event type received\n", CGS_ARTIST_FILE, 3559);   // X360 line 3559
            break;
        }
        lpAttribModuleInputBuffer->UnlockForWrite();
    }

    // @ 0x8266E3F0 -- an UnloadBundle completed: the world-collision unload kicks the pool
    // invalidate; the sound batch counts down; everything else echoes the slot back to the
    // requester with the staged response id.
    void GameDataModule::ProcessInternalUnloadResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const CgsResource::Events::UnloadBundleResponse* lpResponse)
    {
        // DWARF lists liSlotIndex (the response's event id) and lpSlot at function scope, and the request block's
        // local as lInvalidPoolRequest.
        const s32 liSlotIndex = lpResponse->miEventId;
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        if (lpSlot->miResponseEventId == 67)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Unload of world collision succesful - invalidating pool\n";
            lpSlot->meStage = GameDataEventSlot::E_DONE;

            InvalidatePoolRequest lInvalidPoolRequest;
            lInvalidPoolRequest.mpUser    = &mReceiverQueue;
            lInvalidPoolRequest.miEventId = mGameDataEventSlotPool.GetObjectIndex(lpSlot);
            lInvalidPoolRequest.miPoolId  = 2;   // the collision pool (X360 immediate)
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lInvalidPoolRequest),
                7 /*InvalidatePool*/, static_cast<s32>(sizeof(lInvalidPoolRequest)));
            return;
        }

        if (lpSlot->miResponseEventId == 45)
        {
            CGS_ASSERT_STREAM_AT(miCollisionWorldRefCount > 0, "Attempt to unload world collision when it already has 0 ref count\n",
                CGS_ARTIST_FILE, 3603);
            --miCollisionWorldRefCount;
        }

        // ARTIST 0x8266E520 tests the queue through the signed accessor compare (cmpwi), the form of
        // `GetReceiverQueue() == NULL` (DWARF BrnGameDataEvents.h:64).
        if (lpSlot->mEvent.GetReceiverQueue() == 0)
        {
            mGameDataEventSlotPool.PushIndex(mGameDataEventSlotPool.GetObjectIndex(lpSlot));
            return;
        }

        if (lpSlot->mEvent.meType == E_ASSETSET_SOUND)
        {
            CGS_ASSERT_AT(muLoadedSoundBundlesCount != 0, "muLoadedSoundBundlesCount != 0", CGS_ARTIST_FILE, 3618);   // line 3618
            if (--muLoadedSoundBundlesCount != 0)
                return;   // more sound bundles still unloading -- keep the slot alive
        }

        // DWARF BrnGameDataModule.cpp:3567 UnloadGameDataResponse::Construct(eventId, poolId, id, type).
        {
            GameDataIO::UnloadGameDataResponse lResponse;
            lResponse.Construct(lpSlot->mEvent.miEventId, lpSlot->mEvent.miPoolId, lpSlot->mEvent.mId,
                                lpSlot->mEvent.meType);
            lpSlot->mEvent.mpReceiverQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lResponse), lpSlot->miResponseEventId,
                static_cast<s32>(sizeof(lResponse)));
        }
        mGameDataEventSlotPool.PushIndex(mGameDataEventSlotPool.GetObjectIndex(lpSlot));
    }

    // @ 0x8266E5D8 -- a pool invalidate completed (the collision swap-out protocol): retry
    // while resources are still loaded, else post the id-67 "swapped out" reply.
    void GameDataModule::ProcessInternalInvalidateResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const CgsModule::Event* lpEvent)
    {
        const InvalidatePoolResponse* lpResponse =
            reinterpret_cast<const InvalidatePoolResponse*>(lpEvent);
        // DWARF BrnGameDataModule.cpp:3593/:3594 (BrnResourceUnity): liSlotIndex (the response's event id) and
        // lpSlot at function scope; the success block (:3601) precedes the InvalidatePoolRequest block (:3650),
        // each calling GetObjectIndex itself. ARTIST tests the result for success first (0x8266E70C bne).
        const s32 liSlotIndex = lpResponse->miEventId;
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        CGS_ASSERT_STREAM_AT(lpSlot->miResponseEventId == 67,
                   "Should only receive invalidate responses to swapping out of collision world\n", CGS_ARTIST_FILE, 3657);   // line 3657
        CGS_ASSERT_STREAM_AT(lpSlot->meStage == GameDataEventSlot::E_DONE,
                   "Should only ever get invalidate responses for 'done' slots\n", CGS_ARTIST_FILE, 3658);   // line 3658

        if (lpResponse->GetResult() == CgsResource::Events::InvalidatePoolResponse::E_RESULT_SUCCESS)
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Attempt to invalidate succeeded\n";

            CollisionSwapOutResponse lReply;
            lReply.Construct(lpSlot->mEvent.miEventId, lpResponse->GetResource(), lpResponse->GetDescriptor());
            lpSlot->mEvent.mpReceiverQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lReply), 67,
                static_cast<s32>(sizeof(lReply)));
            mGameDataEventSlotPool.PushIndex(mGameDataEventSlotPool.GetObjectIndex(lpSlot));
        }
        else
        {
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint
                    << "Attempt to invalidate failed due to resources still loaded - retrying now\n";
            lpSlot->meStage = GameDataEventSlot::E_DONE;

            InvalidatePoolRequest lRequest;
            lRequest.mpUser    = &mReceiverQueue;
            lRequest.miEventId = mGameDataEventSlotPool.GetObjectIndex(lpSlot);
            lRequest.miPoolId  = 2;
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lRequest),
                7 /*InvalidatePool*/, static_cast<s32>(sizeof(lRequest)));
        }
    }

    // @ 0x8266E858 -- a pool validate completed (the collision swap-in protocol): with the
    // collision bundle still ref-counted, reload it (ref count must be exactly 1); else
    // post the id-68 "swapped in" reply.
    void GameDataModule::ProcessInternalValidateResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const CgsModule::Event* lpEvent)
    {
        const ValidatePoolResponse* lpResponse =
            reinterpret_cast<const ValidatePoolResponse*>(lpEvent);
        // DWARF BrnGameDataModule.cpp:3674/:3675 (BrnResourceUnity): the function-scope locals are liSlotIndex
        // (the response's event id) and lpSlot; the reply block (:3685) precedes the LoadBundleRequest block
        // (:3693), whose GetObjectIndex is called inside it. ARTIST reads the slot's index there (0x8266EA48).
        const s32 liSlotIndex = lpResponse->miEventId;
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        CGS_ASSERT_STREAM_AT(lpSlot->miResponseEventId == 68,
                   "Should only receive validate responses to swapping in of collision world\n", CGS_ARTIST_FILE, 3738);   // line 3738
        CGS_ASSERT_STREAM_AT(lpSlot->meStage == GameDataEventSlot::E_DONE,
                   "Should only ever get validate responses for 'done' slots\n", CGS_ARTIST_FILE, 3739);   // line 3739

        mbCollisionWorldInvalidated = 0;

        if (miCollisionWorldRefCount == 0)
        {
            CollisionSwapInResponse lReply;
            lReply.miEventId = lpSlot->mEvent.miEventId;
            lReply.mpReceiverQueue    = 0;
            lpSlot->mEvent.mpReceiverQueue->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lReply), 68,
                static_cast<s32>(sizeof(lReply)));
            mGameDataEventSlotPool.PushIndex(mGameDataEventSlotPool.GetObjectIndex(lpSlot));
        }
        else
        {
            // DWARF :3693: the request is declared first and the assert's stream (:3692) sits inside its block.
            CgsResource::Events::LoadBundleRequest lRequest;
            CGS_ASSERT_STREAM_AT(miCollisionWorldRefCount == 1,
                       "Currently only support swapping out collision world when it's ref count is 1\n", CGS_ARTIST_FILE, 3754);   // line 3754
            lpSlot->meStage = GameDataEventSlot::E_LOADING;   // X360 *slot = 0

            lRequest.Construct(&mReceiverQueue, mGameDataEventSlotPool.GetObjectIndex(lpSlot),
                               KPC_WORLD_COLLISION_FILENAME, 2, false, true, false);
            lpResourceInput->GetResourceQueue()->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&lRequest),
                2 /*LoadBundle*/, static_cast<s32>(sizeof(lRequest)));
        }
    }

    // @ 0x82666590 -- an AttribSys RegisterVault completed (attrib receiver type 3): the
    // 4-byte reply payload is the event-slot index the acquire leg staged. Look the slot
    // up, require its response id to be 50 (vehicle) or 66 (surface list) and its captured
    // asset set to be ATTRIBS (a non-ATTRIBS slot silently returns, slot untouched -- X360
    // `bne cr6 -> epilogue`), then echo the captured request back to the ORIGINAL
    // requester (X360 32-byte build: {miEventId, 0 receiver lane, miPoolId, mId u64,
    // asset-set lane 4, fail 0} -- the typed responses' field set without a handle;
    // the PC struct additionally carries the zeroed handle lanes the X360's 32-byte
    // truncation stops short of) and free the slot.
    void GameDataModule::ProcessAttribSysRegisterVaultResponse(
            CgsResource::ResourceIO::InputBuffer* /*lpResourceInput*/,
            const CgsModule::Event* lpResponse)
    {
        // DWARF BrnGameDataModule.cpp:3717..3739: liSlotIndex, lpSlot, then one inline response block per
        // slot response id (GetVehicleAttribsResponse :3727, GetSurfaceListResponse :3739).
        const s32 liSlotIndex = *reinterpret_cast<const s32*>(lpResponse);
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(static_cast<s16>(liSlotIndex));

        switch (lpSlot->miResponseEventId)
        {
        case 50:
            if (lpSlot->mEvent.meType == E_ASSETSET_ATTRIBS)   // X360: silent return, slot untouched
            {
                GameDataIO::GetVehicleAttribsResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.miEventId, lpSlot->mEvent.miPoolId, lpSlot->mEvent.mId, false);
                lpSlot->mEvent.mpReceiverQueue->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lResponse), 50, sizeof(lResponse));
                mGameDataEventSlotPool.PushIndex(
                    static_cast<s16>(mGameDataEventSlotPool.GetObjectIndex(lpSlot)));
            }
            break;
        case 66:
            if (lpSlot->mEvent.meType == E_ASSETSET_ATTRIBS)
            {
                GameDataIO::GetSurfaceListResponse lResponse;
                lResponse.Construct(lpSlot->mEvent.miEventId, lpSlot->mEvent.miPoolId, lpSlot->mEvent.mId, false);
                lpSlot->mEvent.mpReceiverQueue->AddEvent(
                    reinterpret_cast<const CgsModule::Event*>(&lResponse), 66, sizeof(lResponse));
                mGameDataEventSlotPool.PushIndex(
                    static_cast<s16>(mGameDataEventSlotPool.GetObjectIndex(lpSlot)));
            }
            break;
        default:
            CGS_FAIL_AT("Invalid event type received\n", CGS_ARTIST_FILE, 3817);   // X360 line 3817
            break;
        }
    }

    // @ 0x8266EAA0 -- an AttribSys UnregisterVault completed (attrib receiver type 5): the
    // X360 asserts the slot's asset set is ATTRIBS, rebuilds the vehicle bundle file name
    // ("Vehicles\%s_%s.bin" from the CgsIDUnCompress'd id + the off_82F2A6BC asset-set
    // suffix table) and publishes the type-3 UnloadBundle that completes the vehicle
    // unload chain after the vault is no longer registered.
    void GameDataModule::ProcessUnregisterVehicleAttribsResponse(
            CgsResource::ResourceIO::InputBuffer* lpResourceInput,
            const CgsModule::Event* lpResponse)
    {
        // DWARF BrnGameDataModule.cpp:3782..3785: liSlotIndex, lpSlot, lpEvent, leBundleAssetSet.
        const s16 liSlotIndex = static_cast<s16>(*reinterpret_cast<const s32*>(lpResponse));
        GameDataEventSlot* lpSlot = mGameDataEventSlotPool.GetObject(liSlotIndex);
        GameDataIO::GameDataAssetEvent* lpEvent = &lpSlot->mEvent;
        EAssetSet leBundleAssetSet = lpEvent->GetGameDataType();
        CGS_ASSERT_AT(leBundleAssetSet == E_ASSETSET_ATTRIBS,
                   "leBundleAssetSet == E_ASSETSET_ATTRIBS", CGS_ARTIST_FILE, 3861);   // X360 line 3861
        char lacString[KI_CGSID_STRING_LEN];
        CgsIDConvertToString(lpEvent->GetGameDataId(), lacString);
        char lacResourceName[128];
        CgsCore::SPrintf(lacResourceName, 128, KPC_VEHICLE_FILE_FORMAT,
                         lacString, KAPC_ASSET_SET_SUFFIXES[leBundleAssetSet]);
        CgsResource::Events::UnloadBundleRequest lUnloadBundleRequest;
        lUnloadBundleRequest.Construct(&mReceiverQueue, liSlotIndex, lacResourceName, lpEvent->GetPoolId(), false);
        lpResourceInput->LockForWrite();
        lpResourceInput->GetResourceQueue()->AddEvent(
            reinterpret_cast<const CgsModule::Event*>(&lUnloadBundleRequest), 3, sizeof(lUnloadBundleRequest));
        lpResourceInput->UnlockForWrite();
    }
}

void BrnResource::GameDataModule::RenderDebug(const GameDataIO::InputBuffer* lpInputBuffer)
{
    lpInputBuffer->LockForRead();
    mpDebug2dRenderBuffer = lpInputBuffer->GetIm2dDebugRenderBuffer();
    lpInputBuffer->UnlockForRead();
}

#undef CGS_ARTIST_FILE
