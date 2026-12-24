#include "GameShared/GameClasses/System/Resource/CgsResourceModule.h"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/System/Resource/CgsPoolModuleIO.h"  // PoolIO::Input/OutputBuffer (shuttle)
#include "GameShared/GameClasses/System/Resource/CgsResourceModuleIO.h" // ResourceIO::InputBuffer (module input)
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"         // MemoryIO buffers + MemoryResponse
#include "GameShared/GameClasses/Module/CgsBaseEventReceiverQueue.h" // receiver-queue forward target
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeRegistry.h" // ResolveResourceType (bundle FixUp resolver)
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"     // Events::PoolEvent (pool response routing)
#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"
#include "rw/rwcore_general_alloc.h"
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePerformanceUtils.h"
#include "GameShared/Jobs/Relocator/CgsRelocator.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include <cstddef>
#include <cstring>                                    // memset (InitOptions zero-init)
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModule.cpp"
#define CGS_RESOURCE_MODULE_ARTIST_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceModule.h"
// CgsResource::ResourceModule: native module lifetime and staged request shuttles.
// Update preserves the loader -> pool -> memory order and delayed pool replies.
namespace CgsResource
{
    s32 ResourceModule::_miResourceUpdatePerfMon = -1;
    s32 ResourceModule::_miProcessResourceRequestsPerfMon = -1;
    s32 ResourceModule::_miUpdateBundleLoaderPerfMon = -1;
    s32 ResourceModule::_miUpdatePoolPerfMon = -1;
    s32 ResourceModule::_miUpdateMemoryPerfMon = -1;
    s32 ResourceModule::_miUpdateFileSystemPerfMon = -1;
    s32 ResourceModule::_miUpdateOutputPerfMon = -1;
    s32 ResourceModule::_miUpdateTrace = -1;



    // ResourceModule::InitOptions ctor - zero-init. The X360 ConstructResourceModule constructs this
    // then memset(0)s the whole 1216B block before filling fields, so a zero-init is the faithful net
    // state. (memset over the already-constructed members matches that ctor-then-memset sequence.)
    ResourceModule::InitOptions::InitOptions()
    {
        // ARTIST 0x828F40EC, 0x828F40F0..0x828F4108 (six words) and 0x828F4118 clear the three option blocks after the
        // embedded descriptor and resource are constructed; macFileSearchPath stays as it is.
        memset(&mMemoryInitOptions, 0, sizeof(mMemoryInitOptions));
        memset(&mLoaderInitOptions, 0, sizeof(mLoaderInitOptions));
        memset(&mPoolInitOptions, 0, sizeof(mPoolInitOptions));
        mpDiskLayout = 0;
        mpcDiskCacheDrive = 0;
        memset(&mDebugParams, 0, sizeof(mDebugParams));
    }

    // @ 0x828F4140 - resumable bring-up: base module, then Memory -> FileSystem -> Bundle ->
    // Pool, then register the debug component. Re-enters at the current stage if a sub-module
    // is not yet ready.
    bool ResourceModule::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
            mePrepareStage = E_PREPARE_START;
            // fall through
        case E_PREPARE_BASE:
            mePrepareStage = E_PREPARE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                return false;
            // fall through
        case E_PREPARE_MEMORY:
            mePrepareStage = E_PREPARE_MEMORY;
            if (!mMemoryModule.Prepare())
                return false;
            // fall through
        case E_PREPARE_FILESYSTEM:
            mePrepareStage = E_PREPARE_FILESYSTEM;
            if (!mFileSystem.Prepare())
                return false;
            // fall through
        case E_PREPARE_BUNDLE:
            mePrepareStage = E_PREPARE_BUNDLE;
            if (!mBundleLoaderModule.Prepare())
                return false;
            // fall through
        case E_PREPARE_POOL:
            mePrepareStage = E_PREPARE_POOL;
            if (!mPoolModule.Prepare())
                return false;
            mDebugComponent.Register();
            // fall through
        case E_PREPARE_DONE:
            meReleaseStage = E_RELEASE_START;
            mePrepareStage = E_PREPARE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_FILE, 272);
            return false;
        }
    }

    // @ 0x82906570 - resumable tear-down: Pool -> Bundle -> FileSystem -> Memory, then the
    // base module (reverse of Prepare).
    bool ResourceModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASE_START:
            meReleaseStage = E_RELEASE_START;
            // fall through
        case E_RELEASE_POOL:
            meReleaseStage = E_RELEASE_POOL;
            if (!mPoolModule.Release())
                return false;
            // fall through
        case E_RELEASE_BUNDLE:
            meReleaseStage = E_RELEASE_BUNDLE;
            if (!mBundleLoaderModule.Release())
                return false;
            // fall through
        case E_RELEASE_FILESYSTEM:
            meReleaseStage = E_RELEASE_FILESYSTEM;
            if (!mFileSystem.Release())
                return false;
            // fall through
        case E_RELEASE_MEMORY:
            meReleaseStage = E_RELEASE_MEMORY;
            if (!mMemoryModule.Release())
                return false;
            // fall through
        case E_RELEASE_BASE:
            meReleaseStage = E_RELEASE_BASE;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_RELEASE_DONE:
            mePrepareStage = E_PREPARE_START;
            meReleaseStage = E_RELEASE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Invalid stage\n", CGS_ARTIST_FILE, 363);
            return false;
        }
    }

    // ARTIST829055B0: preserve submodule order and construct the dedicated
    // 0x160000-byte general allocator used by filesystem and response storage.
    void ResourceModule::Construct(InitOptions* lpOptions, rw::IResourceAllocator* lpAllocator,
                                   rw::IResourceAllocator* lpDebugAllocator)
    {
        CgsModule::ModuleSingleBuffered::Construct();
        mePrepareStage = E_PREPARE_START;
        meReleaseStage = E_RELEASE_DONE;
        mMemoryModule.Construct(&lpOptions->mMemoryInitOptions, lpAllocator);
        mBundleLoaderModule.Construct(&lpOptions->mLoaderInitOptions, lpAllocator, lpDebugAllocator);
        mPoolModule.Construct(&lpOptions->mPoolInitOptions, lpAllocator, lpDebugAllocator);
        mDebugComponent.Construct(this, &lpOptions->mDebugParams);
        rw::ResourceDescriptor lCapacity;
        lCapacity.m_baseResourceDescriptors[0] = rw::BaseResourceDescriptor(0x160000, 16);
        const rw::ResourceDescriptor lRequired = rw::core::GeneralResourceAllocator::GetResourceDescriptor(lCapacity);
        rw::Resource lResource = lpAllocator->Allocate(lRequired, 0);
        mpFileSystemAllocator = rw::core::GeneralResourceAllocator::Initialize(lResource, lCapacity);
        mFileSystem.Construct(mpFileSystemAllocator, lpDebugAllocator,
                              lpOptions->macFileSearchPath, lpOptions->mpDiskLayout, lpOptions->mpcDiskCacheDrive);
        mPendingFileResponses.Construct();
        // ARTIST8290571C..82906554: preserve idempotent registration order and
        // class-static homes shared with the timed native callers.
        if (ResourceModule::_miResourceUpdatePerfMon == -1)
        {
            ResourceModule::_miResourceUpdatePerfMon = CgsDev::PerfMonCpu::AddMonitor("Resource update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miResourceUpdatePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miResourceUpdatePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 100));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miProcessResourceRequestsPerfMon == -1)
        {
            ResourceModule::_miProcessResourceRequestsPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Process requests", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miProcessResourceRequestsPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miProcessResourceRequestsPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 101));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miUpdateBundleLoaderPerfMon == -1)
        {
            ResourceModule::_miUpdateBundleLoaderPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Bundle loader", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miUpdateBundleLoaderPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miUpdateBundleLoaderPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 102));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miUpdatePoolPerfMon == -1)
        {
            ResourceModule::_miUpdatePoolPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miUpdatePoolPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miUpdatePoolPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 103));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miUpdateMemoryPerfMon == -1)
        {
            ResourceModule::_miUpdateMemoryPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Memory", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miUpdateMemoryPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miUpdateMemoryPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 104));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miUpdateFileSystemPerfMon == -1)
        {
            ResourceModule::_miUpdateFileSystemPerfMon = CgsDev::PerfMonCpu::AddMonitor("  File system", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miUpdateFileSystemPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miUpdateFileSystemPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 105));
                CgsDev::Assert::EndAssert();
            }
        }
        if (ResourceModule::_miUpdateOutputPerfMon == -1)
        {
            ResourceModule::_miUpdateOutputPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Output", CgsDev::E_PMP_1, false, 5.0f, false);
            if (ResourceModule::_miUpdateOutputPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::ResourceModule::_miUpdateOutputPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 106));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleStatePerfMon == -1)
        {
            Pool::_miPoolModuleStatePerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool state update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleStatePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleStatePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 108));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleIdle == -1)
        {
            Pool::_miPoolModuleIdle = CgsDev::PerfMonCpu::AddMonitor("  PS Idle", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleIdle < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleIdle >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 109));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleAllocating == -1)
        {
            Pool::_miPoolModuleAllocating = CgsDev::PerfMonCpu::AddMonitor("  PS Alloc", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleAllocating < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleAllocating >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 110));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleDeallocating == -1)
        {
            Pool::_miPoolModuleDeallocating = CgsDev::PerfMonCpu::AddMonitor("  PS DeAlloc", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleDeallocating < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleDeallocating >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 111));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleLiveupdate == -1)
        {
            Pool::_miPoolModuleLiveupdate = CgsDev::PerfMonCpu::AddMonitor("  PS LiveUpd", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleLiveupdate < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleLiveupdate >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 112));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleIntellifrag == -1)
        {
            Pool::_miPoolModuleIntellifrag = CgsDev::PerfMonCpu::AddMonitor("  PS Intellifrag", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleIntellifrag < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleIntellifrag >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 113));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolModuleEmergencyFrag == -1)
        {
            Pool::_miPoolModuleEmergencyFrag = CgsDev::PerfMonCpu::AddMonitor("  PS Emergencyfrag", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolModuleEmergencyFrag < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolModuleEmergencyFrag >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 114));
                CgsDev::Assert::EndAssert();
            }
        }
        if (CgsMemory::Relocator::_miExecutePerfMon == -1)
        {
            CgsMemory::Relocator::_miExecutePerfMon = CgsDev::PerfMonCpu::AddMonitor("    Relocator Exec", CgsDev::E_PMP_1, false, 5.0f, false);
            if (CgsMemory::Relocator::_miExecutePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsMemory::Relocator::_miExecutePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 115));
                CgsDev::Assert::EndAssert();
            }
        }
        if (CgsMemory::Relocator::_miGPUCopyPerfMon == -1)
        {
            CgsMemory::Relocator::_miGPUCopyPerfMon = CgsDev::PerfMonCpu::AddMonitor("      Relocator GPU", CgsDev::E_PMP_1, false, 5.0f, false);
            if (CgsMemory::Relocator::_miGPUCopyPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsMemory::Relocator::_miGPUCopyPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 116));
                CgsDev::Assert::EndAssert();
            }
        }
        if (CgsMemory::Relocator::_miUpdatePerfMon == -1)
        {
            CgsMemory::Relocator::_miUpdatePerfMon = CgsDev::PerfMonCpu::AddMonitor("    Relocator Update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (CgsMemory::Relocator::_miUpdatePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsMemory::Relocator::_miUpdatePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 117));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolUpdatePerfMon == -1)
        {
            Pool::_miPoolUpdatePerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolUpdatePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolUpdatePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 119));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDeleteHashEntryPerfMon == -1)
        {
            Pool::_miPoolDeleteHashEntryPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Delete hash entry", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDeleteHashEntryPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDeleteHashEntryPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 120));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDeleteMemoryPerfMon == -1)
        {
            Pool::_miPoolDeleteMemoryPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Delete memory", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDeleteMemoryPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDeleteMemoryPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 121));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDeleteResourcePerfMon == -1)
        {
            Pool::_miPoolDeleteResourcePerfMon = CgsDev::PerfMonCpu::AddMonitor("  Delete resource", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDeleteResourcePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDeleteResourcePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 122));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolAllocateResourceListPerfMon == -1)
        {
            Pool::_miPoolAllocateResourceListPerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool alloc list", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolAllocateResourceListPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolAllocateResourceListPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 124));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolFixupPerfMon == -1)
        {
            Pool::_miPoolFixupPerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool fixup", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolFixupPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolFixupPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 138));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolFindByIndexPerfMon == -1)
        {
            Pool::_miPoolFindByIndexPerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool search by index", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolFindByIndexPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolFindByIndexPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 139));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolFixupResourcePerfMon == -1)
        {
            Pool::_miPoolFixupResourcePerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool fixup resource", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolFixupResourcePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolFixupResourcePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 140));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolFindTypePerfMon == -1)
        {
            Pool::_miPoolFindTypePerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool find resource type", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolFindTypePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolFindTypePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 141));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragPerfMon == -1)
        {
            Pool::_miPoolDefragPerfMon = CgsDev::PerfMonCpu::AddMonitor("Pool defrag", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 143));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragWFInitialDeathsPerfMon == -1)
        {
            Pool::_miPoolDefragWFInitialDeathsPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool WF Initial Deaths", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragWFInitialDeathsPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragWFInitialDeathsPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 144));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragMakeTempPerfMon == -1)
        {
            Pool::_miPoolDefragMakeTempPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool defrag make temp", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragMakeTempPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragMakeTempPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 145));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragMoveToTempPerfMon == -1)
        {
            Pool::_miPoolDefragMoveToTempPerfMon = CgsDev::PerfMonCpu::AddMonitor("    Move temp", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragMoveToTempPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragMoveToTempPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 146));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragResolveTempPerfMon == -1)
        {
            Pool::_miPoolDefragResolveTempPerfMon = CgsDev::PerfMonCpu::AddMonitor("    Temp resolve", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragResolveTempPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragResolveTempPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 147));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragWFSourceDeathsPerfMon == -1)
        {
            Pool::_miPoolDefragWFSourceDeathsPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool WF Source Deaths", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragWFSourceDeathsPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragWFSourceDeathsPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 148));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragMakeDestPerfMon == -1)
        {
            Pool::_miPoolDefragMakeDestPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool defrag make dest", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragMakeDestPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragMakeDestPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 149));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragMoveToDestPerfMon == -1)
        {
            Pool::_miPoolDefragMoveToDestPerfMon = CgsDev::PerfMonCpu::AddMonitor("    Move dest", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragMoveToDestPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragMoveToDestPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 150));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragMoveDestRebasePerfMon == -1)
        {
            Pool::_miPoolDefragMoveDestRebasePerfMon = CgsDev::PerfMonCpu::AddMonitor("      Dest rebase", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragMoveDestRebasePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragMoveDestRebasePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 151));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragResolveDestPerfMon == -1)
        {
            Pool::_miPoolDefragResolveDestPerfMon = CgsDev::PerfMonCpu::AddMonitor("    Dest resolve", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragResolveDestPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragResolveDestPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 152));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragWFTempDeathsPerfMon == -1)
        {
            Pool::_miPoolDefragWFTempDeathsPerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool WF Temp Deaths", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragWFTempDeathsPerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragWFTempDeathsPerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 153));
                CgsDev::Assert::EndAssert();
            }
        }
        if (Pool::_miPoolDefragWFDonePerfMon == -1)
        {
            Pool::_miPoolDefragWFDonePerfMon = CgsDev::PerfMonCpu::AddMonitor("  Pool Done", CgsDev::E_PMP_1, false, 5.0f, false);
            if (Pool::_miPoolDefragWFDonePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::Pool::_miPoolDefragWFDonePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 154));
                CgsDev::Assert::EndAssert();
            }
        }
        if (BundleLoaderModule::_miUpdatePerfMon == -1)
        {
            BundleLoaderModule::_miUpdatePerfMon = CgsDev::PerfMonCpu::AddMonitor("Loader update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (BundleLoaderModule::_miUpdatePerfMon < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::BundleLoaderModule::_miUpdatePerfMon >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 156));
                CgsDev::Assert::EndAssert();
            }
        }
        if (BundleLoaderModule::_miStreamUpdate == -1)
        {
            BundleLoaderModule::_miStreamUpdate = CgsDev::PerfMonCpu::AddMonitor("  Stream update", CgsDev::E_PMP_1, false, 5.0f, false);
            if (BundleLoaderModule::_miStreamUpdate < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::BundleLoaderModule::_miStreamUpdate >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 157));
                CgsDev::Assert::EndAssert();
            }
        }
        if (BundleLoaderModule::_miStreamEntryCopy == -1)
        {
            BundleLoaderModule::_miStreamEntryCopy = CgsDev::PerfMonCpu::AddMonitor("    Entry MemCpy", CgsDev::E_PMP_1, false, 5.0f, false);
            if (BundleLoaderModule::_miStreamEntryCopy < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::BundleLoaderModule::_miStreamEntryCopy >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 158));
                CgsDev::Assert::EndAssert();
            }
        }
        if (BundleLoaderModule::_miStreamDataCopy == -1)
        {
            BundleLoaderModule::_miStreamDataCopy = CgsDev::PerfMonCpu::AddMonitor("    Data MemCpy", CgsDev::E_PMP_1, false, 5.0f, false);
            if (BundleLoaderModule::_miStreamDataCopy < 0)
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::Assert::FireAssert("CgsResource::BundleLoaderModule::_miStreamDataCopy >= 0",
                    CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 159));
                CgsDev::Assert::EndAssert();
            }
        }
        ResourceModule::_miUpdateTrace = 0;
        PoolModule::_miAllocateListTraceId = 0;
        PoolModule::_miFixupListTraceId = 0;
        PoolModule::_miAllocateStateTraceId = 0;
        PoolModule::_miIntellifragStateTraceId = 0;
        Pool::_miPoolAddTempTrace = 0;
        Pool::_miResolveAllTrace = 0;
        Pool::_miFixupTrace = 0;
        BundleLoaderModule::_miTraceStreamUpdate_StreamHeader = 0;
        BundleLoaderModule::_miTraceStreamUpdate_StreamEntries = 0;
        BundleLoaderModule::_miTraceStreamUpdate_StreamData = 0;
        mbIsNewModule = true;
        mbPatchRequestPending = false;
    }

    // ARTIST 828F2900, 828F2998, 828F2A30 and 828F2AC8 return lane zero
    // through the typed output slot after the allocator's 16-aligned request.
    template<class Response> void ResourceModule::FileSystemAlloc(Response** lppResponse)
    {
        *lppResponse = static_cast<Response*>(
            mpFileSystemAllocator->AllocateMemoryResource(sizeof(Response), 16, 0));
    }
    template<class Response> void ResourceModule::FileSystemFree(Response* lpResponse)
    {
        mpFileSystemAllocator->FreeMemoryResource(lpResponse);
    }

    // ARTIST828EC6B0 owns no pending-response drain.
    void ResourceModule::Destruct()
    {
        mFileSystem.Destruct();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    void ResourceModule::AssertNativeInitOptions()
    {
        CGS_STATIC_ASSERT(sizeof(CgsMemory::MemoryModule::InitOptions) == 72, "ARTIST memory options");
        CGS_STATIC_ASSERT(offsetof(InitOptions, mLoaderInitOptions) == 72, "ARTIST loader options");
        CGS_STATIC_ASSERT(offsetof(InitOptions, mPoolInitOptions) == 96, "ARTIST pool options");
        CGS_STATIC_ASSERT(offsetof(InitOptions, mpDiskLayout) == 172, "ARTIST disk layout option");
        CGS_STATIC_ASSERT(offsetof(InitOptions, mDebugParams) == 176, "ARTIST debug options");
        CGS_STATIC_ASSERT(offsetof(InitOptions, macFileSearchPath) == 188, "ARTIST file search option");
        CGS_STATIC_ASSERT(sizeof(InitOptions) == 1216, "ARTIST resource options");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mBundleLoaderModule) == 640, "ARTIST bundle module owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mPoolModule) == 181120, "ARTIST pool module owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mMemoryModule) == 288128, "ARTIST memory module owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mFileSystem) == 288816, "ARTIST filesystem owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mDebugComponent) == 339224, "ARTIST resource debug owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mpFileSystemAllocator) == 0x5802c, "ARTIST filesystem allocator owner");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mPendingFileResponses) == 0x58030, "ARTIST pending-response pool");
        CGS_STATIC_ASSERT((sizeof(CgsContainers::IndexedPool8<PendingFileResponse,
            KI_MAX_PENDING_FILE_SYSTEM_RESPONSES>) == 0xdc), "ARTIST pending-response pool and backing");
        CGS_STATIC_ASSERT(sizeof(Events::OpenFileRequest) == 148, "ARTIST open file request");
        CGS_STATIC_ASSERT(sizeof(PendingFileResponse) == 12, "ARTIST pending response stride");
        CGS_STATIC_ASSERT(sizeof(Events::OpenFileResponse) == 16, "ARTIST open file response");
        CGS_STATIC_ASSERT(sizeof(Events::CloseFileResponse) == 16, "ARTIST close file response");
        CGS_STATIC_ASSERT(sizeof(Events::OpenReadStreamResponse) == 12, "ARTIST open read response");
        CGS_STATIC_ASSERT(sizeof(Events::CloseReadStreamResponse) == 12, "ARTIST close read response");
        CGS_STATIC_ASSERT(sizeof(Events::CloseFileRequest) == 16, "ARTIST close file request");
        CGS_STATIC_ASSERT(sizeof(Events::RegisterMemFileRequest) == 272, "ARTIST register memory file request");
        CGS_STATIC_ASSERT(sizeof(Events::UnregisterMemFileRequest) == 256, "ARTIST unregister memory file request");
        CGS_STATIC_ASSERT(sizeof(Events::AddPatchRequest) == 268, "ARTIST patch request copy");
        CGS_STATIC_ASSERT(offsetof(Events::AddPatchRequest, macFileName) == 8, "ARTIST patch path");
        CGS_STATIC_ASSERT(offsetof(Events::AddPatchRequest, miPriority) == 264, "ARTIST patch priority");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mbPatchRequestPending) == 0x5810c, "ARTIST patch response latch");
        CGS_STATIC_ASSERT(offsetof(ResourceModule, mAddPatchRequest) == 0x58110, "ARTIST saved patch request");
        CGS_STATIC_ASSERT(sizeof(ResourceModule) == 0x58280, "ARTIST CheckClassSizes823BEBF0 resource module span");
    }

    // ARTIST82907268: native event sizes are carried by the queue. Pool and
    // memory tags below are the original switch values, not resource tags.
    void ResourceModule::ProcessResourceRequests(const ResourceIO::InputBuffer* lpResIn,
        CgsMemory::MemoryIO::InputBuffer* lpMemIn,
        BundleLoaderIO::InputBuffer_Update* lpLoaderIn, PoolIO::InputBuffer* lpPoolIn)
    {
        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liTag = lpResIn->GetResourceQueue()->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent)
        {
            switch (liTag)
            {
            case ResourceIO::EVENT_CREATEPOOL:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 0, sizeof(Events::CreatePoolRequest));
                break;
            }
            case ResourceIO::EVENT_DELETEPOOL:
                break;
            case ResourceIO::EVENT_LOADBUNDLE:
            {
                BundleLoaderIO::InputBuffer_Update::LoadBundleRequestQueue* lpQueue = lpLoaderIn->GetLoadBundleRequestQueue();
                lpQueue->AddEvent(*reinterpret_cast<const Events::LoadBundleRequest*>(lpEvent));
                break;
            }
            case ResourceIO::EVENT_UNLOADBUNDLE:
            {
                BundleLoaderIO::InputBuffer_Update::UnloadBundleRequestQueue* lpQueue = lpLoaderIn->GetUnloadBundleRequestQueue();
                lpQueue->AddEvent(*reinterpret_cast<const Events::UnloadBundleRequest*>(lpEvent));
                break;
            }
            case ResourceIO::EVENT_ACQUIRERESOURCE:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 4, sizeof(Events::AcquireResourceRequest));
                break;
            }
            case ResourceIO::EVENT_ACQUIRERESOURCELIST:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 5, sizeof(Events::AcquireResourceListRequest));
                break;
            }
            case ResourceIO::EVENT_UNACQUIRERESOURCE:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 8, sizeof(Events::UnacquireResourceRequest));
                break;
            }
            case ResourceIO::EVENT_INVALIDATEPOOL:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 11, sizeof(Events::InvalidatePoolRequest));
                break;
            }
            case ResourceIO::EVENT_VALIDATEPOOL:
            {
                PoolIO::InputBuffer::PoolInputQueue* lpQueue = lpPoolIn->GetPoolInputQueue();
                lpQueue->AddEvent(lpEvent, 12, sizeof(Events::ValidatePoolRequest));
                break;
            }
            case ResourceIO::EVENT_CREATEBANK:
                lpMemIn->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::CreateBankRequest));
                break;
            case ResourceIO::EVENT_DESTROYBANK:
                lpMemIn->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::DestroyBankRequest));
                break;
            case ResourceIO::EVENT_CREATEALLOCATOR:
                lpMemIn->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::CreateAllocatorRequest));
                break;
            case ResourceIO::EVENT_DESTROYALLOCATOR:
                lpMemIn->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::DestroyAllocatorRequest));
                break;
            case ResourceIO::EVENT_CREATERESOURCE:
            case ResourceIO::EVENT_CREATERWLINEARALLOCATOR:
            case ResourceIO::EVENT_CREATERWGENERALALLOCATOR:
                lpMemIn->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::CreateResourceRequest));
                break;
            case ResourceIO::EVENT_OPENREADSTREAM:
                AddOpenReadStreamRequest(reinterpret_cast<const Events::OpenReadStreamRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_OPENWRITESTREAM:
                AddOpenWriteStreamRequest(reinterpret_cast<const Events::OpenWriteStreamRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_CLOSEREADSTREAM:
                AddCloseReadStreamRequest(reinterpret_cast<const Events::CloseReadStreamRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_CLOSEWRITESTREAM:
                AddCloseWriteStreamRequest(reinterpret_cast<const Events::CloseWriteStreamRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_OPENFILE:
                AddOpenFileRequest(reinterpret_cast<const Events::OpenFileRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_CLOSEFILE:
                AddCloseFileRequest(reinterpret_cast<const Events::CloseFileRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_REGISTERMEMFILE:
                AddRegisterMemFileRequest(reinterpret_cast<const Events::RegisterMemFileRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_UNREGISTERMEMFILE:
                AddUnregisterMemFileRequest(reinterpret_cast<const Events::UnregisterMemFileRequest*>(lpEvent));
                break;
            case 25:
                AddAddPatchRequest(reinterpret_cast<const Events::AddPatchRequest*>(lpEvent));
                break;
            default:
                CGS_FAIL_AT("Invalid event id\n", CGS_ARTIST_FILE, 805);
                break;
            }

            liTag = lpResIn->GetResourceQueue()->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // ARTIST82907580..82907630 (export hole).
    void ResourceModule::ProcessBundleLoaderStreamRequests(const BundleLoaderIO::OutputBuffer* lpLoaderOut)
    {
        const BundleLoaderIO::OutputBuffer::StreamRequestQueue* lpQueue = lpLoaderOut->GetStreamRequestQueue();
        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liTag = lpQueue->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent)
        {
            switch (liTag)
            {
            case ResourceIO::EVENT_OPENREADSTREAM:
                AddOpenReadStreamRequest(reinterpret_cast<const Events::OpenReadStreamRequest*>(lpEvent));
                break;
            case ResourceIO::EVENT_CLOSEREADSTREAM:
                AddCloseReadStreamRequest(reinterpret_cast<const Events::CloseReadStreamRequest*>(lpEvent));
                break;
            default:
                CGS_FAIL_AT("Unexpected request from bundle loader\n", CGS_ARTIST_FILE, 858);
                break;
            }
            liTag = lpQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // ARTIST828EC788: bundle replies precede externally addressed pool replies.
    void ResourceModule::ProcessResourceResponses(const BundleLoaderIO::OutputBuffer* lpLoaderOut,
                                                  PoolIO::OutputBuffer* lpPoolOut)
    {
        const BundleLoaderIO::OutputBuffer::LoadBundleResponseQueue* lpLoads = lpLoaderOut->GetLoadBundleResponseQueue();
        for (s32 li = 0; li < lpLoads->GetLength(); ++li)
        {
            const Events::LoadBundleResponse& lrResponse = lpLoads->GetEvent(li);
            if (lrResponse.mpUser)
                lrResponse.mpUser->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lrResponse), 2, sizeof(lrResponse));
        }
        const BundleLoaderIO::OutputBuffer::UnloadBundleResponseQueue* lpUnloads = lpLoaderOut->GetUnloadBundleResponseQueue();
        for (s32 li = 0; li < lpUnloads->GetLength(); ++li)
        {
            const Events::UnloadBundleResponse& lrResponse = lpUnloads->GetEvent(li);
            if (lrResponse.mpUser)
                lrResponse.mpUser->AddEvent(reinterpret_cast<const CgsModule::Event*>(&lrResponse), 3, sizeof(lrResponse));
        }
        static const s32 kaiReceiverTags[15] = {26, 0, 26, 1, 26, 26, 4, 5, 26, 6, 24, 7, 8, 7, 8};
        const PoolIO::OutputBuffer::PoolOutputQueue* lpPoolQueue =
            static_cast<const PoolIO::OutputBuffer&>(*lpPoolOut).GetPoolOutputQueue();
        const CgsModule::Event* lpPoolEvent;
        s32 liPoolEventSize;
        s32 liPoolEventId = lpPoolQueue->GetFirstEvent(&lpPoolEvent, &liPoolEventSize);
        while (liPoolEventSize > 0)
        {
            // DWARF local lpResponse (cpp:980). ARTIST 0x828EC87C tests the GetUser() value
            // itself (signed cmpwi), not a stored copy.
            const Events::PoolEvent* lpResponse = reinterpret_cast<const Events::PoolEvent*>(lpPoolEvent);
            if (lpResponse->GetUser() && liPoolEventId < 15)
                lpResponse->GetUser()->AddEvent(lpPoolEvent, kaiReceiverTags[liPoolEventId], liPoolEventSize);
            liPoolEventId = lpPoolQueue->GetNextEvent(lpPoolEvent, &lpPoolEvent, &liPoolEventSize);
        }
        if (mbPatchRequestPending && !mFileSystem.GetPatchManager()->IsPatching())
        {
            const s32 liEventId = mAddPatchRequest.miEventId;
            mAddPatchRequest.mpUser->AddEvent(
                reinterpret_cast<const CgsModule::Event*>(&liEventId), 25, sizeof(liEventId));
            mbPatchRequestPending = false;
        }
    }

    // ARTIST828FD5C8 retains the complete request until its background scan finishes.
    bool ResourceModule::AddAddPatchRequest(const Events::AddPatchRequest* lpRequest)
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
    bool ResourceModule::AddOpenFileRequest(const Events::OpenFileRequest* lpRequest)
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
            "Failed to allocate temporary memory for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 937);
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        lpResponse->SetFileHandle(lFile);
        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 941);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_OPENFILE;
        lpPending->muFileId = liFileId;
        return true;
    }
    // ARTIST 828F3EE0: build the response, close the handle, and queue completion.
    bool ResourceModule::AddCloseFileRequest(const Events::CloseFileRequest* lpRequest)
    {
        Events::CloseFileResponse* lpResponse;
        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 965);
        const CgsFileSystem::FileHandle lFile = lpRequest->GetFileHandle();
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        lpResponse->SetFileHandle(lFile);
        mFileSystem.Close(lpRequest->GetFileHandle().GetFileId());
        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 971);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_CLOSEFILE;
        lpPending->muFileId = lpRequest->GetFileHandle().GetFileId();
        return true;
    }
    bool ResourceModule::AddRegisterMemFileRequest(const Events::RegisterMemFileRequest* lpRequest)
    {
        return mFileSystem.RegisterMemFile(lpRequest->GetFileName(), lpRequest->GetData(), lpRequest->GetSize());
    }
    bool ResourceModule::AddUnregisterMemFileRequest(const Events::UnregisterMemFileRequest* lpRequest)
    {
        return mFileSystem.UnregisterMemFile(lpRequest->GetFileName());
    }

    // ARTIST @0x829070B0. Start the asynchronous read-stream open, build the
    // response carrying the returned handle, and retain it in the 16-slot
    // pending pool until FileSystem reports the stream OPEN.
    bool ResourceModule::AddOpenReadStreamRequest(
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
            "Failed to allocate temporary memory for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 784);
        const CgsFileSystem::ReadStream lOpenedStream = lStream;
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lOpenedStream);

        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 788);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_OPENREADSTREAM;
        lpPending->muFileId = 0xFFFFFFFFu;
        return lStream.IsValid();
    }

    // ARTIST @0x82905428. Retain the close response and its stream-table index,
    // then begin the asynchronous close. Completion is published only after the
    // FileSystem slot reaches CLOSED.
    bool ResourceModule::AddCloseReadStreamRequest(
        const Events::CloseReadStreamRequest* lpRequest)
    {
        Events::CloseReadStreamResponse* lpResponse;
        FileSystemAlloc(&lpResponse);
        CGS_ASSERT_STREAM_AT(lpResponse != 0,
            "Failed to allocate temporary memory for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 860);
        lpResponse->Construct(lpRequest->GetUser(), lpRequest->GetEventId(), lpRequest->GetStream());

        PendingFileResponse* lpPending = mPendingFileResponses.Pop();
        CGS_ASSERT_STREAM_AT(lpPending != 0,
            "Failed to allocate record for file system request\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 864);
        lpPending->mpResponse = lpResponse;
        lpPending->meEvent = ResourceIO::EVENT_CLOSEREADSTREAM;
        lpPending->muFileId = mFileSystem.GetReadStreamIndex(lpRequest->GetStream());
        mFileSystem.CloseReadStream(lpRequest->GetStream());
        return true;
    }

    // ARTIST @0x828F42B8. Snapshot the live pending records so completing one
    // can safely return its index to the pool during the walk.
    void ResourceModule::ProcessPendingFileSystemResponses()
    {
        // The receiver copies the opaque event bytes using the concrete payload size.
        PendingFileResponse* lapPending[KI_MAX_PENDING_FILE_SYSTEM_RESPONSES];
        const s32 liCount = mPendingFileResponses.GetUsedList(
            lapPending, KI_MAX_PENDING_FILE_SYSTEM_RESPONSES);
        for (s32 liPending = 0; liPending < liCount; ++liPending)
        {
            PendingFileResponse* lpPending = lapPending[liPending];
            switch (lpPending->meEvent)
            {
            case ResourceIO::EVENT_OPENREADSTREAM:
                {
                    Events::OpenReadStreamResponse* lpResponse =
                        static_cast<Events::OpenReadStreamResponse*>(lpPending->mpResponse);
                    if (mFileSystem.IsReadStreamOpen(lpResponse->GetStream()))
                    {
                        if (lpResponse->GetUser())
                            lpResponse->GetUser()->AddEvent(
                                reinterpret_cast<const CgsModule::Event*>(lpResponse),
                                lpPending->meEvent, sizeof(*lpResponse));
                        FileSystemFree(lpResponse);
                        mPendingFileResponses.Push(lpPending);
                    }
                }
                break;
            case ResourceIO::EVENT_CLOSEREADSTREAM:
                {
                    Events::CloseReadStreamResponse* lpResponse =
                        static_cast<Events::CloseReadStreamResponse*>(lpPending->mpResponse);
                    if (mFileSystem.IsReadStreamClosed(lpPending->muFileId))
                    {
                        if (lpResponse->GetUser())
                            lpResponse->GetUser()->AddEvent(
                                reinterpret_cast<const CgsModule::Event*>(lpResponse),
                                lpPending->meEvent, sizeof(*lpResponse));
                        FileSystemFree(lpResponse);
                        mPendingFileResponses.Push(lpPending);
                    }
                }
                break;
            case ResourceIO::EVENT_OPENFILE:
                {
                    Events::OpenFileResponse* lpResponse =
                        static_cast<Events::OpenFileResponse*>(lpPending->mpResponse);
                    if (lpResponse->GetFileHandle().GetStatus() == CgsFileSystem::E_FILESTATE_OPEN)
                    {
                        if (lpResponse->GetUser())
                            lpResponse->GetUser()->AddEvent(
                                reinterpret_cast<const CgsModule::Event*>(lpResponse),
                                lpPending->meEvent, sizeof(*lpResponse));
                        FileSystemFree(lpResponse);
                        mPendingFileResponses.Push(lpPending);
                    }
                }
                break;
            case ResourceIO::EVENT_CLOSEFILE:
                {
                    Events::CloseFileResponse* lpResponse =
                        static_cast<Events::CloseFileResponse*>(lpPending->mpResponse);
                    if (mFileSystem.GetStatus(lpPending->muFileId) == CgsFileSystem::E_FILESTATE_CLOSED)
                    {
                        if (lpResponse->GetUser())
                            lpResponse->GetUser()->AddEvent(
                                reinterpret_cast<const CgsModule::Event*>(lpResponse),
                                lpPending->meEvent, sizeof(*lpResponse));
                        FileSystemFree(lpResponse);
                        mPendingFileResponses.Push(lpPending);
                    }
                }
                break;
            case ResourceIO::EVENT_OPENWRITESTREAM:
            case ResourceIO::EVENT_CLOSEWRITESTREAM:
                break;

            default:
                CGS_FAIL_STREAM_AT("Unexpected pending file response\n", CGS_ARTIST_FILE, 1160);
                break;
            }
        }
    }

    // ARTIST82907948: pump loader, pool and memory in order. Allocation/fixup
    // responses are retained until the next update, as in the original pipeline.
    ResourceModule::EUpdateResult ResourceModule::Update(CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack, const ResourceIO::InputBuffer* lpInput,
        ResourceIO::OutputBuffer* lpOutput)
    {
        // DWARF CgsResourceModule.cpp:400..:522 lists leResult, one ResourcePerfMonHelper per section (:402 the whole
        // update, then :420 / :430 / :455 / :472 / :507 / :522), the six IOHelpers :409..:414 and the record input
        // buffer :490. ARTIST82907948: the buffers belong to this invocation and return to their original stacks in
        // reverse construction order; the monitors read 0x82F34004 (whole update), 0x82F34018 (file system),
        // 0x82F34008 (requests), 0x82F3400C (bundle loader), 0x82F34010 (pool), 0x82F34014 (memory), 0x82F3401C (output).
        EUpdateResult leResult = E_RESULT_OK;

        ResourcePerfMonHelper lPerfHelper(_miResourceUpdatePerfMon);

        CgsModule::IOHelper<CgsMemory::MemoryIO::InputBuffer> lpMemoryModuleInputBuffer(lpInputBufferStack, "Memory");
        CgsModule::IOHelper<BundleLoaderIO::InputBuffer_Update> lpBundleLoaderModuleInputBuffer(lpInputBufferStack, "BundleLoader");
        CgsModule::IOHelper<PoolIO::InputBuffer> lpPoolModuleInputBuffer(lpInputBufferStack, "Pool");
        CgsModule::IOHelper<CgsMemory::MemoryIO::OutputBuffer> lpMemoryModuleOutputBuffer(lpOutputBufferStack, "Memory");
        CgsModule::IOHelper<BundleLoaderIO::OutputBuffer> lpBundleLoaderModuleOutputBuffer(lpOutputBufferStack, "BundleLoader");
        CgsModule::IOHelper<PoolIO::OutputBuffer> lpPoolModuleOutputBuffer(lpOutputBufferStack, "Pool");

        {
            ResourcePerfMonHelper lPerfHelper(_miUpdateFileSystemPerfMon);
            ProcessPendingFileSystemResponses();
        }
        {
            ResourcePerfMonHelper lPerfHelper(_miProcessResourceRequestsPerfMon);
            lpInput->LockForRead();
            lpMemoryModuleInputBuffer->LockForWrite();
            lpBundleLoaderModuleInputBuffer->LockForWrite();
            lpPoolModuleInputBuffer->LockForWrite();
            ProcessResourceRequests(lpInput, lpMemoryModuleInputBuffer, lpBundleLoaderModuleInputBuffer, lpPoolModuleInputBuffer);
            lpPoolModuleInputBuffer->UnlockForWrite();
            lpBundleLoaderModuleInputBuffer->UnlockForWrite();
            lpMemoryModuleInputBuffer->UnlockForWrite();
            lpInput->UnlockForRead();
        }
        {
            ResourcePerfMonHelper lPerfHelper(_miUpdateBundleLoaderPerfMon);
            mBundleLoaderModule.Update(lpInputBufferStack, lpOutputBufferStack, lpBundleLoaderModuleInputBuffer, lpBundleLoaderModuleOutputBuffer);
            lpBundleLoaderModuleOutputBuffer->LockForRead();
            ProcessBundleLoaderStreamRequests(lpBundleLoaderModuleOutputBuffer);
            lpBundleLoaderModuleOutputBuffer->UnlockForRead();
        }
        {
            ResourcePerfMonHelper lPerfHelper(_miUpdatePoolPerfMon);
            CgsModule::LockBuffersForIO(lpPoolModuleInputBuffer, lpBundleLoaderModuleOutputBuffer);
            BridgeBundleLoaderToPool(lpPoolModuleInputBuffer, lpBundleLoaderModuleOutputBuffer);
            CgsModule::UnlockBuffersForIO(lpPoolModuleInputBuffer, lpBundleLoaderModuleOutputBuffer);
            if (mPoolModule.Update(lpInputBufferStack, lpOutputBufferStack, lpPoolModuleInputBuffer, lpPoolModuleOutputBuffer)
                == PoolModule::E_RESULT_REQUIRE_STALL)
            {
                leResult = E_RESULT_REQUIRE_STALL;   // ARTIST 0x82907C88..0x82907C90: `cmpwi r3,1 ; bne ; li r19,1`
            }
        }
        {
            CgsModule::IOHelper<BundleLoaderIO::InputBuffer_Record> lpBundleLoaderModuleRecordInputBuffer(lpInputBufferStack, "BundleLoaderRecord");
            CgsModule::LockBuffersForIO(lpBundleLoaderModuleRecordInputBuffer, lpPoolModuleOutputBuffer);
            BridgePoolToBundleLoader(lpBundleLoaderModuleRecordInputBuffer, lpPoolModuleOutputBuffer);
            CgsModule::UnlockBuffersForIO(lpBundleLoaderModuleRecordInputBuffer, lpPoolModuleOutputBuffer);
            mBundleLoaderModule.RecordPostUpdateEvents(lpBundleLoaderModuleRecordInputBuffer);
        }
        {
            ResourcePerfMonHelper lPerfHelper(_miUpdateMemoryPerfMon);
            CgsModule::LockBuffersForIO(lpMemoryModuleInputBuffer, lpPoolModuleOutputBuffer);
            ProcessPoolResourceRequests(lpMemoryModuleInputBuffer, lpPoolModuleOutputBuffer);
            CgsModule::UnlockBuffersForIO(lpMemoryModuleInputBuffer, lpPoolModuleOutputBuffer);
            mMemoryModule.Update(lpInputBufferStack, lpOutputBufferStack, lpMemoryModuleInputBuffer, lpMemoryModuleOutputBuffer);
        }
        {
            ResourcePerfMonHelper lPerfHelper(_miUpdateOutputPerfMon);
            lpMemoryModuleOutputBuffer->LockForRead();
            ProcessMemoryResponses(lpMemoryModuleOutputBuffer);
            lpMemoryModuleOutputBuffer->UnlockForRead();
            lpPoolModuleOutputBuffer->LockForRead();
            lpBundleLoaderModuleOutputBuffer->LockForRead();
            ProcessResourceResponses(lpBundleLoaderModuleOutputBuffer, lpPoolModuleOutputBuffer);
            lpBundleLoaderModuleOutputBuffer->UnlockForRead();
            lpPoolModuleOutputBuffer->UnlockForRead();
            lpOutput->LockForWrite();
            lpOutput->GetFileSystemStatusInterface()->SetDiskErrorOccured(mFileSystem.HasDiskErrorOccured());
            lpOutput->UnlockForWrite();
        }
        return leResult;
    }

    // ARTIST 0x828F4558: hand the visitor to the pool module.
    void ResourceModule::DebugReportPools(PoolModule::FPoolReportCallback lpfCallback, void* lpUserData)
    {
        mPoolModule.DebugReport(lpfCallback, lpUserData);
    }

    // ARTIST 0x829019F0 forwards the pool's typed create-resource and destroy-bank requests.
    void ResourceModule::ProcessPoolResourceRequests(CgsMemory::MemoryIO::InputBuffer* lpMemInput,
                                                     PoolIO::OutputBuffer* lpPoolOutput)
    {
        const PoolIO::OutputBuffer::PoolResourceRequestQueue* lpQueue =
            static_cast<const PoolIO::OutputBuffer&>(*lpPoolOutput).GetPoolResourceRequestQueue();
        const CgsModule::Event* lpEvent;
        s32 liSize;
        s32 liTag = lpQueue->GetFirstEvent(&lpEvent, &liSize);
        while (lpEvent)
        {
            switch (liTag)
            {
            case 10:
                lpMemInput->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::CreateResourceRequest));
                break;
            case 13:
                lpMemInput->GetMemoryRequestQueue()->AddEvent(lpEvent, 1, sizeof(CgsMemory::MemoryIO::DestroyBankRequest));
                break;
            default:
                CGS_FAIL_AT("Unexpected request from bundle loader\n", CGS_ARTIST_FILE, 913);
                break;
            }
            liTag = lpQueue->GetNextEvent(lpEvent, &lpEvent, &liSize);
        }
    }

    // @ 0x828EC6F0 - route each MemoryModule response to its originating receiver queue (the request's
    // reply target, response->GetUser()) tagged for that response type. The X360 indexes a static table
    // dword_820F71D0[meEventType]; the pool-create flow carries only CREATE_RESOURCE(6) -> CreatePool(10).
    void ResourceModule::ProcessMemoryResponses(CgsMemory::MemoryIO::OutputBuffer* lpMemOutput)
    {
        // DWARF CgsResourceModule.cpp:559..:564 (liEventSize, liEventId, lpEvent, lpResponse). ARTIST 0x828EC70C..0x828EC77C
        // fetches the response queue before the first event and again before each next event, and its loop tests the
        // event pointer (0x828EC720 / 0x828EC778), not the returned id.
        s32 liEventSize;
        s32 liEventId;
        const CgsModule::Event* lpEvent;
        liEventId = static_cast<const CgsMemory::MemoryIO::OutputBuffer&>(*lpMemOutput).GetMemoryResponseQueue()
                        ->GetFirstEvent(&lpEvent, &liEventSize);
        while (lpEvent != 0)
        {
            const CgsMemory::MemoryIO::MemoryResponse* lpResponse =
                static_cast<const CgsMemory::MemoryIO::MemoryResponse*>(lpEvent);
            // ARTIST 0x828EC734 tests the GetUser() value itself (signed cmpwi), not a stored copy.
            if (lpResponse->GetUser())
            {
                // ARTIST820F71D0; CREATE_RESOURCE6->10 is the pool-create path.
                static const s32 kaiReceiverTags[7] = {9,13,11,12,14,15,10};
                const s32 liReceiverTag = kaiReceiverTags[lpResponse->GetEventType()];
                lpResponse->GetUser()->AddEvent(lpEvent, liReceiverTag, liEventSize);
            }
            liEventId = static_cast<const CgsMemory::MemoryIO::OutputBuffer&>(*lpMemOutput).GetMemoryResponseQueue()
                            ->GetNextEvent(lpEvent, &lpEvent, &liEventSize);
        }
    }

    // @ 0x828D8310 - write streams are deprecated: unconditionally assert and reject. The
    // request param is unused (ARTIST streams the rejection diagnostic and returns false).
    bool ResourceModule::AddOpenWriteStreamRequest(const Events::OpenWriteStreamRequest* /*lpRequest*/)
    {
        CGS_FAIL_STREAM_AT("Write streams deprecated\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 840);
        return false;
    }

    // @ 0x828D83A0 - write streams are deprecated: unconditionally assert and reject. The
    // request param is unused (ARTIST streams the rejection diagnostic and returns false).
    bool ResourceModule::AddCloseWriteStreamRequest(const Events::CloseWriteStreamRequest* /*lpRequest*/)
    {
        CGS_FAIL_STREAM_AT("Write streams deprecated\n", CGS_RESOURCE_MODULE_ARTIST_HEADER, 903);
        return false;
    }
}

#undef CGS_RESOURCE_MODULE_ARTIST_HEADER
#undef CGS_ARTIST_FILE
