#include "GameSource/Sound/Module/BrnRootSoundModule.h"
#include "GameShared/GameClasses/System/CgsHardwareSku.h"
#include "GameShared/GameClasses/Module/CgsModuleUtils.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"              // CGS_ASSERT + ARTIST locations
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h" // AddMonitor (START stage)
#include "GameShared/GameClasses/Sound/CgsTestBedAllocator.h"            // CgsSound::TestBed::Allocator (the four carve globals)
#include "GameShared/GameClasses/Sound/Playback/CgsSubmixVoice.h"         // CgsSound::Playback::K_DefaultSendName
#include "GameSource/Resource/SharedIO/BrnGameDataAllocatorList.h"       // AllocatorList (the bank carves)
#include "rw/rwcore_general_alloc.h"                                     // rw::core::GeneralResourceAllocator (bank 0x18/0x19)
#include "rw/audio/core/PlugIn.h"                                        // rw::audio::core::System (CreateInstance/Lock/...)
#include "SDKs/Csis/CsisSystem.h"                                        // Csis::System::SetAllocator / Init
#include "GameShared/GameClasses/Sound/Playback/Plugins/Streaming/internal/sndplayer1shared.h" // spPathPrefix
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"   // the audio-stream LinearMalloc (PLAYBACK stage)
#include "coreallocator/icoreallocator_interface.h"                      // EA::Allocator::ICoreAllocator (the bridge base)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"               // gpDebugPrint (bring-up trace)
#include "GameSource/Resource/SharedIO/BrnGameDataRequestQueueImpl.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\""../Sound/Module/BrnRootSoundModule.cpp"
#include <cstring>
#define CGS_ARTIST_BRNROOTSOUNDMODULE_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Module/BrnRootSoundModule.cpp"
// BrnSound::Module::RootSoundModule -- see the header. Reconstructed from BURNOUT_X360_ARTIST.XEX
// (ctor 0x827E4808, Construct 0x826AF350, Prepare 0x826FABF8), cross-checked against the DecFIGS
// PS3 build (0x8D0570) whose symbols name every store this TU makes.
#define CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h"
// ---------------------------------------------------------------------------------------------
// File-scope globals (DWARF BrnRootSoundModule.cpp:50-64; the PS3 Prepare names all four
// allocators). Each Prepare stage carves one RW general resource out of the game-data
// AllocatorList and hands it to the matching subsystem through one of these testbed wrappers:
//   gRwacTestBedAlloc     X360 0x82FFBF78  (RWAC stage, bank 0x18 -> rw::audio::core::System)
//   gCsisTestBedAlloc     X360 0x830086F0  (RWAC stage, bank 9    -> Csis::System)
//   gPlaybackTestBedAlloc X360 0x8300A6F8  (PLAYBACK stage, bank 9)
//   gLogicTestBedAlloc    X360 0x830060D0  (LOGIC stage, bank 0x19)
//   KB_TESTBED_ALLOCATORS_VERBOSE / _SANITY  X360 0x82FFB810/0x82FFB811 (debug toggles, off)
//   KI_DEBUG_PRINT_AUDIO_ALLOCATIONS         (debug toggle, off)
// ---------------------------------------------------------------------------------------------
bool KB_TESTBED_ALLOCATORS_VERBOSE = false;
bool KB_TESTBED_ALLOCATORS_SANITY  = false;
s32 KI_DEBUG_PRINT_AUDIO_ALLOCATIONS = 0;

// ARTIST's block holds a 1.0 at 0x820AA45C, between cTime.h's 3000.0 and Matrix.h's gSelectXYZ. PROVISIONAL NAME: the likely constant
// is DWARF's kfSteeringPower (GameInputActions.h:113, 1.0), but nothing in this unit reads the word, and an unread word stays in the
// block only when the constant is external.
extern const f32 KF_UNREAD_820AA45C = 1.0f;

namespace BrnSound
{
namespace Module
{
    // DWARF BrnRootSoundModule.cpp: RegistryBootInfo[33] maRegistryBootInfo and [6] maRegistrySpeech, both external and
    // writable (ARTIST .data 0x82F2CA00 / 0x82F2CB90).
    struct RegistryBootInfo
    {
        u32         mu32RegistryId;
        const char* mpcBundleName;
        const char* mpcResourceName;
    };

    RegistryBootInfo maRegistryBootInfo[33] =
    {
        {1, "PlaybackRegistry.bundle", "Registry"},
        {1, "Sound\\SoundEntity.bundle", "SoundEntity"},
        {3, "RwacFeatureRegistry.bundle", "RwacFeatureRegistry"},
        {1, "sound\\aems\\Csis.bundle", "BoostCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "BoostCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "BoostCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "TrafficCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "TrafficCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "TrafficCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "SkidsCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "SkidsCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "SkidsCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "HornsCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "HornsCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "HornsCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "ScrapesCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "ScrapesCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "ScrapesCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "InAirCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "InAirCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "InAirCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "SurfaceCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "SurfaceCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "SurfaceCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "TurboCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "TurboCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "TurboCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "GearWhineCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "GearWhineCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "GearWhineCsisFactoryReg"},
        {1, "sound\\aems\\Csis.bundle", "CrumpleCsisEntityReg"},
        {1, "sound\\aems\\Csis.bundle", "CrumpleCsisVoiceReg"},
        {2, "sound\\aems\\Csis.bundle", "CrumpleCsisFactoryReg"},
    };

    RegistryBootInfo maRegistrySpeech[6] =
    {
        {1, "sound\\streams\\StreamsRegistry.bundle",    "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_FR.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_IT.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_DE.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_ES.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_JP.bundle", "StreamsRegistry"},
    };

}}

// DecFIGS declares K_DefaultSendName in CgsSubmixVoice.h:29. ARTIST's XCU
// initializer for dword_8300A6E0 immediately precedes the root allocator
// initializers; this TU placement preserves that startup adjacency without
// claiming the original ARTIST object-file owner.
namespace CgsSound
{
namespace Playback
{
const Name K_DefaultSendName("Send01");
}
}

// DecFIGS BrnRootSoundModule.cpp:57..60 places these shared objects at :: scope.
// Statistics and the original memory-dump action read the same live allocators.
// Static-init names from X360 82C61A88/AC8/B08; gRwac's missing exporter row is
// still FLAG: name spelling unverified against the binary string at82C61A48.
CgsSound::TestBed::Allocator gRwacTestBedAlloc("RWAC", 0);
CgsSound::TestBed::Allocator gLogicTestBedAlloc("Logic", 0);
CgsSound::TestBed::Allocator gPlaybackTestBedAlloc("Playback", 0);
CgsSound::TestBed::Allocator gCsisTestBedAlloc("Csis", 0);

// ARTIST826AF288. The apparent int return is the final unused log/guard return;
// DecFIGS declares void. Keep original dump, sorted dump and sanity-check order.
void DebugAudioMemoryDump()
{
    gRwacTestBedAlloc.SafeDump();
    gPlaybackTestBedAlloc.SafeDump();
    gLogicTestBedAlloc.SafeDump();
    gCsisTestBedAlloc.SafeDump();
    gRwacTestBedAlloc.SortedDump();
    gPlaybackTestBedAlloc.SortedDump();
    gLogicTestBedAlloc.SortedDump();
    gCsisTestBedAlloc.SortedDump();
    gRwacTestBedAlloc.SanityCheck();
    gPlaybackTestBedAlloc.SanityCheck();
    gLogicTestBedAlloc.SanityCheck();
    gCsisTestBedAlloc.SanityCheck();
    if (CgsDev::Message::gxMessageFilterFlags & 1)
        *CgsDev::Log::gpDebugPrint << "--------------------------------------------------------------------------------\nEnd of DebugAudioMemoryDump()\n";
}

// The Csis mutex thunks the hooks below forward to (rw::audio::core, System.cpp).
namespace rw { namespace audio { namespace core {
    void CsisMutexLock();
    void CsisMutexUnlock();
} } }

namespace BrnSound
{
namespace Module
{
    // DWARF BrnRootSoundModule.cpp:133 (X360 dword_82FFB818).
    s32 RootSoundModule::msiMutexLockCount = 0;

    // The Csis mutex callbacks the RWAC stage installs into mpSystem's lock hooks
    // (+0x40/+0x44/+0x3C). Bodied 2026-08-25, faithful-audio-engine phase A4:
    //   MutexLockFn @0x82682A20:     bl CsisMutexLock ; ++dword_82FFB818
    //   MutexUnlockFn (X360 Prepare installs it at +0x44; its standalone
    //   export is absent): DecFIGS 0x822B78 stores the decremented count
    //   at 0x822B90 BEFORE calling CsisMutexUnlock at 0x822B94.
    //   MutexIsLockedFn @0x82682A68: return dword_82FFB818 > 0
    void RootSoundModule::MutexLockFn()
    {
        rw::audio::core::CsisMutexLock();
        ++msiMutexLockCount;
    }
    void RootSoundModule::MutexUnlockFn()
    {
        --msiMutexLockCount;
        rw::audio::core::CsisMutexUnlock();
    }
    bool RootSoundModule::MutexIsLockedFn()
    {
        return msiMutexLockCount > 0;
    }

    // 0x827E4808. The full X360 body:
    //   *this = &off_820CE500;            base ModuleSingleBuffered subobject ctor -> installs the
    //   RWMutex(this+0x10, 0, 1);         base vtable and default-constructs the input/output
    //   RWMutex(this+0x118, 0, 1);        RWMutexes (all produced by the base ctor here)
    //   *this = off_820D1100;             our own vtable (emitted implicitly)
    //   SoundLogicModule(this+0x280);     mLogicModule   (member ctor, implicit)
    //   DebugComponent(this+0x14D38);     mDebugComponent (member ctor, implicit)
    // Nothing else: the X360 ctor leaves every state field (mpSystem, the stage words, the
    // perfmon handles) untouched -- Construct() seeds them and always runs first on the module
    // path, so this ctor body is intentionally empty.
    // 0x826AF350 (vtable slot 0). Steps, in X360 order:
    //   [0] the listing opens with `CgsSceneManager::CgsCollision::BaseCollisionGenerator::
    //       Destruct(3)` -- a Hex-Rays/ICF artifact (r3 = the constant 3, not a `this`); the
    //       folded callee is a no-op frame. Not a real call; nothing to reproduce.
    void RootSoundModule::Construct()
    {
        // [1] *(this+0x14D18) = 0 -- clear the RWAC system handle before anything else.
        mpSystem = 0;

        // [2] the module base (resets the prepare/release stage machines, constructs the two
        //     DataBuffers, clears mbIsNewModule).
        CgsModule::ModuleSingleBuffered::Construct();

        // [3] (*(vtbl(this+0x4B8) + 0x40))(this+0x4B8, 6) -- virtual-init the PLAYBACK module
        //     (mLogicModule's CgsSound::Logic::Module engine base embeds it at +0x238 --
        //     REAL since phase B5) with module-id 6.
        mLogicModule.GetPlaybackModule().Construct(6);

        // [4] (*(vtbl(this+0x280)))(this+0x280) -- the logic module's Construct (vtable slot 0).
        mLogicModule.Construct();

        // [5]+[6] BrnSound::Debug::DebugComponent::Construct(&mDebugComponent, this+0x4B8,
        //     this+0x280) + CgsDev::DebugComponent::Register(&mDebugComponent) -- wire the sound
        //     debug pages to the playback + logic modules and register the component.
        mDebugComponent.Construct(&mLogicModule.GetPlaybackModule(), &mLogicModule);
        mDebugComponent.Register();

        // [7] the event-receiver queue @ this+0x13900: capacity 5120, align 16, bind + Clear.
        mReceiverQueue.Construct();

        // [8] seed the stage machines + registry cursors (X360 this+0x14D1C..+0x14D2C).
        mePrepareStage      = E_PREPARESTAGE_START;
        meReleaseStage      = E_RELEASESTAGE_DONE;
        meResourceStage     = E_RESOURCE_LOAD_NOT_STARTED;
        mu32CurrentRegistry = 0;
        meCurrentRegistry   = 0;

        // [9] *(this+4) = 1 -- the CgsModule::Module "new module" flag: this module runs the
        //     IOBufferStack path, so the base ModuleSingleBuffered::Prepare/Release skip their
        //     legacy DataBuffer stages for it (which is exactly what makes the SELF stage below
        //     complete).
        mbIsNewModule = true;
    }

    // 0x826FABF8 (vtable +64). DWARF-true signature (BrnRootSoundModule.cpp:249). A resumable
    // stage machine, run forward from mePrepareStage each call; each attempted stage stamps
    // mePrepareStage first and stamps meReleaseStage (the "last completed stage" the Release
    // machine unwinds from) on success. Any stage that reports "still preparing" falls to the
    // common exit, which destroys this call's scratch IO buffers and returns false so
    // LoadSoundModule retries next frame. Case order follows the X360 EXECUTION order
    // (0,1,2,3,6,4,7 -- fallthrough follows source order, not case value).
    bool RootSoundModule::RegistryLoad(Io::LogicOutputBuffer* lpLogicOutputBuffer)
    {
        const u32 KU_USER_EVENT_ID = 1;
        RegistryBootInfo* lpInfo = 0;

        switch (meCurrentRegistry)
        {
        case 0:
            lpInfo = &maRegistryBootInfo[mu32CurrentRegistry];
            break;
        case 1:
        {
            CgsLanguage::ELanguage leSystemLanguage =
                static_cast<CgsLanguage::ELanguage>(CgsSystem::HardwareSku::FindLanguage());
            switch (leSystemLanguage)
            {
            case 7:
            case 8:
                lpInfo = &maRegistrySpeech[0];
                break;
            case 10:
                lpInfo = &maRegistrySpeech[1];
                break;
            case 15:
                lpInfo = &maRegistrySpeech[2];
                break;
            case 11:
                lpInfo = &maRegistrySpeech[3];
                break;
            case 22:
                lpInfo = &maRegistrySpeech[4];
                break;
            case 16:
                lpInfo = &maRegistrySpeech[5];
                break;
            default:
                CGS_FAIL_STREAM_AT("Unhandled Language when loading Sound Streams Registry.\n",
                                   CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1148);
                break;
            }
            break;
        }
        }

        switch (meResourceStage)
        {
        case E_RESOURCE_LOAD_NOT_STARTED:
        {
            u32 luIdx;
            bool lbBundleAlreadyLoaded = false;
            for (luIdx = 0; luIdx < mu32CurrentRegistry && meCurrentRegistry != 1; ++luIdx)
            {
                RegistryBootInfo* lpOldInfo = &maRegistryBootInfo[luIdx];
                if (strcmp(lpInfo->mpcBundleName, lpOldInfo->mpcBundleName) == 0)
                {
                    lbBundleAlreadyLoaded = true;
                    break;
                }
            }

            if (!lbBundleAlreadyLoaded)
            {
                lpLogicOutputBuffer->LockForWrite();
                mReceiverQueue.Clear();
                lpLogicOutputBuffer->GetResourceRequestInterface()->LoadBundle(&mReceiverQueue, KU_USER_EVENT_ID, 6,
                                                                              lpInfo->mpcBundleName, false);
                lpLogicOutputBuffer->UnlockForWrite();
                meResourceStage = E_RESOURCE_LOAD_REQUESTED;
            }
            else
            {
                meResourceStage = E_RESOURCE_ACQUIRE_NOT_STARTED;
                return false;
            }
        }
        // falls through (0x826EBCB4)
        case E_RESOURCE_LOAD_REQUESTED:
            if (mReceiverQueue.GetCount() < 1)
            {
                return false;
            }
            mReceiverQueue.Clear();
            meResourceStage = E_RESOURCE_ACQUIRE_NOT_STARTED;
        // falls through
        case E_RESOURCE_ACQUIRE_NOT_STARTED:
            lpLogicOutputBuffer->LockForWrite();
            lpLogicOutputBuffer->mResourceRequestInterface.AcquireResource(&mReceiverQueue, lpInfo->mu32RegistryId, 6,
                                                                           lpInfo->mpcResourceName);
            lpLogicOutputBuffer->UnlockForWrite();
            meResourceStage = E_RESOURCE_ACQUIRE_REQUESTED;
        // falls through
        case E_RESOURCE_ACQUIRE_REQUESTED:
        {
            if (mReceiverQueue.GetCount() < 1)
            {
                return false;
            }

            const CgsModule::Event* lpEvent;
            const CgsResource::Events::AcquireResourceResponse* lpAcquire;
            s32 liEventSize;
            mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
            while (lpEvent)
            {
                lpAcquire = static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
                CGS_ASSERT_AT(lpAcquire, "lpAcquire", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1240);
                CgsSound::Playback::Module::ERegistryDestination leDestination =
                    static_cast<CgsSound::Playback::Module::ERegistryDestination>(lpAcquire->miEventId);
                switch (static_cast<u32>(leDestination))
                {
                case 0:
                    break;
                case 1:
                case 2:
                case 3:
                {
                    CgsResource::ResourcePtr<CgsSound::Playback::Registry> lpRegistry(lpAcquire->GetHandle());
                    mLogicModule.GetPlaybackModule().AddRegistry(*lpRegistry, leDestination);
                    lpRegistry = CgsResource::NULLResourcePtr;
                    break;
                }
                default:
                    CGS_FAIL_AT("RootSoundModule::RegistryLoad have received a resource with an ID that wasn't requested",
                                CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1277);
                    break;
                }
                mReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &liEventSize);
            }
            mReceiverQueue.Clear();
            break;
        }
        case E_RESOURCE_ACQUIRE_COUNT:
            break;
        default:
            CGS_FAIL_AT("RootSoundModule::LoadLoopModelResouces in a weird state", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1300);
            break;
        }

        meResourceStage = E_RESOURCE_LOAD_NOT_STARTED;
        ++mu32CurrentRegistry;

        switch (meCurrentRegistry)
        {
        case 0:
            if (mu32CurrentRegistry == sizeof(maRegistryBootInfo) / sizeof(maRegistryBootInfo[0]))
            {
                mu32CurrentRegistry = 0;
                meCurrentRegistry = 1;
            }
            break;
        case 1:
        {
            CgsSound::Playback::Registry& lRegistry = mLogicModule.GetPlaybackModule().GetEnvironment().GetRegistry();
            lRegistry.Resolve(lRegistry);
            return true;
        }
        }
        return false;
    }

    bool RootSoundModule::Prepare(const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
                                  CgsModule::IOBufferStack* lpInputBufferStack,
                                  CgsModule::IOBufferStack* lpOutputBufferStack,
                                  Io::RootInputBuffer* lpSoundModuleInputBuffer,
                                  Io::RootOutputBuffer* lpSoundModuleOutputBuffer)
    {
        // X360 BrnRootSoundModule.cpp:256-259.
        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 256);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 257);
        CGS_ASSERT_AT(lpSoundModuleInputBuffer != 0, "lpSoundModuleInputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 258);
        CGS_ASSERT_AT(lpSoundModuleOutputBuffer != 0, "lpSoundModuleOutputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 259);

        // Sample the optional diagnostic switch before creating the System/device callbacks.

        Io::LogicInputBuffer* lpLogicInputBuffer = lpSoundModuleInputBuffer;
        Io::LogicOutputBuffer* lpLogicOutputBuffer = 0;
        CgsSound::Playback::Module::Io::InputBuffer* lpPlaybackInputBuffer = 0;
        CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer(&lpLogicOutputBuffer, "SoundLogic");
        lpInputBufferStack->CreateIOBuffer(&lpPlaybackInputBuffer, "SoundPlayback");
        lpOutputBufferStack->CreateIOBuffer(&lpPlaybackOutputBuffer, "SoundPlayback");
        lpPlaybackOutputBuffer->Clear();

        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            // Page 14 is the sound page of the performance monitor; the budget is 2.0 (0x82001D9C).
            miLogicUpdate = CgsDev::PerfMonCpu::AddMonitor(
                "Sound Logic", (CgsDev::PerfMonCpuPage)14, false, 2.0f, true);
        // falls through
        case E_PREPARESTAGE_SELF:
            mePrepareStage = E_PREPARESTAGE_SELF;
            if (!CgsModule::ModuleSingleBuffered::Prepare())
            {
                break;
            }
            meReleaseStage = E_RELEASESTAGE_SELF;
        // falls through
        case E_PREPARESTAGE_RWAC:
        {
            mePrepareStage = E_PREPARESTAGE_RWAC;
            rw::IResourceAllocator* lpRwacAllocator = lpAllocatorList->GetRWGeneralResourceAllocator(0x18);
            static_cast<rw::core::GeneralResourceAllocator*>(lpRwacAllocator)->GetGeneralAllocator().SetOption(1, 0);
            gRwacTestBedAlloc.SetAllocator(lpRwacAllocator);
            gRwacTestBedAlloc.EnableThreadSafety(false);
            gRwacTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gRwacTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);
            mpSystem = rw::audio::core::System::CreateInstance(&gRwacTestBedAlloc, 0x30000);
            CGS_ASSERT_AT(mpSystem, "mpSystem", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 336);
            gRwacTestBedAlloc.EnableRwacLockedTest(true);

            {
                // Csis allocates from its own heap of 0x2000 bytes, carved out of the playback bank (0x826FAE5C).
                rw::core::GeneralResourceAllocator* lpPlaybackAllocator = lpAllocatorList->GetRWGeneralResourceAllocator(9);
                rw::ResourceDescriptor lCsisDesc(0x2000, 4);
                rw::ResourceDescriptor lCsisResourceDescriptor =
                    rw::core::GeneralResourceAllocator::GetResourceDescriptor(lCsisDesc);
                rw::Resource lCsisResource = lpPlaybackAllocator->Allocate(lCsisResourceDescriptor, "CsisPrivateHeap");
                rw::IResourceAllocator* lpCsisAllocator =
                    rw::core::GeneralResourceAllocator::Initialize(lCsisResource, lCsisDesc);
                gCsisTestBedAlloc.SetAllocator(lpCsisAllocator);
                gCsisTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
                gCsisTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);
                Csis::System::SetAllocator(&gCsisTestBedAlloc);
                Csis::System::Init();
            }

            // VectorToCsisMutex comes first: the three hooks replace what it installed.
            rw::audio::core::System::VectorToCsisMutex(mpSystem);
            mpSystem->mpfnLock     = &RootSoundModule::MutexLockFn;
            mpSystem->mpfnUnlock   = &RootSoundModule::MutexUnlockFn;
            mpSystem->mpfnIsLocked = &RootSoundModule::MutexIsLockedFn;
            mpSystem->Lock();
            mpSystem->mfCpuLoadPercent = 100.0f;   // 0x820049E0
            rw::audio::core::System::SetThreadProcessor(mpSystem, 4);
            mpSystem->Unlock();

            rw::audio::core::SndPlayer1_CgsStreamMod::spPathPrefix = "SOUND\\STREAMS\\";
            meReleaseStage = E_RELEASESTAGE_RWAC;
        }
        // falls through
        case E_PREPARESTAGE_PLAYBACK_MODULE:
        {
            mePrepareStage = E_PREPARESTAGE_PLAYBACK_MODULE;
            rw::IResourceAllocator* lpPlaybackAllocator = lpAllocatorList->GetRWGeneralResourceAllocator(9);
            CgsMemory::LinearMalloc* lpStreamLinearMalloc = lpAllocatorList->GetAudioStreamAllocator();
            static_cast<rw::core::GeneralResourceAllocator*>(lpPlaybackAllocator)->GetGeneralAllocator().SetOption(1, 0);
            gPlaybackTestBedAlloc.SetAllocator(lpPlaybackAllocator);
            gPlaybackTestBedAlloc.EnableThreadSafety(false);
            gPlaybackTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gPlaybackTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

            mpSystem->Lock();
            if (!mLogicModule.GetPlaybackModule().Prepare(&gPlaybackTestBedAlloc, lpStreamLinearMalloc))
            {
                mpSystem->Unlock();
                break;
            }
            mpSystem->Unlock();
            meReleaseStage = E_RELEASESTAGE_PLAYBACK_MODULE;
        }
        // falls through
        case E_PREPARESTAGE_REGISTRY_LOAD:
            mePrepareStage = E_PREPARESTAGE_REGISTRY_LOAD;
            if (!RegistryLoad(lpLogicOutputBuffer))
            {
                lpSoundModuleOutputBuffer->LockForWrite();
                lpLogicOutputBuffer->LockForRead();
                BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
                lpSoundModuleOutputBuffer->UnlockForWrite();
                lpLogicOutputBuffer->UnlockForRead();
                break;
            }
            meReleaseStage = E_RELEASESTAGE_REGISTRY_LOAD;
        // falls through
        case E_PREPARESTAGE_LOGIC_MODULE:
        {
            mePrepareStage = E_PREPARESTAGE_LOGIC_MODULE;
            rw::IResourceAllocator* lpLogicAllocator = lpAllocatorList->GetRWGeneralResourceAllocator(0x19);
            static_cast<rw::core::GeneralResourceAllocator*>(lpLogicAllocator)->GetGeneralAllocator().SetOption(1, 0);
            gLogicTestBedAlloc.SetAllocator(lpLogicAllocator);
            gLogicTestBedAlloc.EnableThreadSafety(false);
            gLogicTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gLogicTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

            bool lbPrepareResult = mLogicModule.Prepare(&gLogicTestBedAlloc, lpLogicInputBuffer, lpLogicOutputBuffer);

            // The requests flow out and the playback module runs whether or not the logic module is ready.
            lpSoundModuleOutputBuffer->LockForWrite();
            CgsModule::LockBuffersForIO(lpPlaybackInputBuffer, lpLogicOutputBuffer);
            BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
            CgsModule::UnlockBuffersForIO(lpPlaybackInputBuffer, lpLogicOutputBuffer);
            lpSoundModuleOutputBuffer->UnlockForWrite();

            mLogicModule.GetPlaybackModule().Update(lpPlaybackInputBuffer, lpPlaybackOutputBuffer);

            lpSoundModuleOutputBuffer->LockForWrite();
            CgsModule::LockBuffersForIO(lpSoundModuleInputBuffer, lpPlaybackOutputBuffer);
            BridgePlaybackToRoot(lpPlaybackOutputBuffer, lpSoundModuleOutputBuffer);
            BridgePlaybackCommandBufferToLogic(lpPlaybackOutputBuffer, mLogicModule);
            CgsModule::UnlockBuffersForIO(lpSoundModuleInputBuffer, lpPlaybackOutputBuffer);
            lpSoundModuleOutputBuffer->UnlockForWrite();

            if (!lbPrepareResult)
            {
                break;
            }
            meReleaseStage = E_RELEASESTAGE_LOGIC_MODULE;
        }
        // falls through
        case E_PREPARESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_START;
            mePrepareStage = E_PREPARESTAGE_DONE;
            lpOutputBufferStack->DestroyIOBuffer(&lpPlaybackOutputBuffer);
            lpInputBufferStack->DestroyIOBuffer(&lpPlaybackInputBuffer);
            lpOutputBufferStack->DestroyIOBuffer(&lpLogicOutputBuffer);
            return true;
        default:
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 576);
            break;
        }

        lpOutputBufferStack->DestroyIOBuffer(&lpPlaybackOutputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpPlaybackInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpLogicOutputBuffer);
        return false;
    }

    // ARTIST 0x82704188. Both retry and success publish logic and playback output.
    bool RootSoundModule::PrepareOnEnteringGameplay(
        const BrnResource::GameDataIO::AllocatorList* lpAllocatorList,
        CgsModule::IOBufferStack* lpInputBufferStack,
        CgsModule::IOBufferStack* lpOutputBufferStack,
        Io::RootInputBuffer* lpSoundModuleInputBuffer,
        Io::RootOutputBuffer* lpSoundModuleOutputBuffer)
    {
        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 609);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 610);
        CGS_ASSERT_AT(lpSoundModuleInputBuffer != 0, "lpSoundModuleInputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 611);
        CGS_ASSERT_AT(lpSoundModuleOutputBuffer != 0, "lpSoundModuleOutputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 612);

        Io::LogicOutputBuffer* lpLogicOutputBuffer = 0;
        CgsSound::Playback::Module::Io::InputBuffer* lpPlaybackInputBuffer = 0;
        CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer(&lpLogicOutputBuffer, "SoundLogic");
        lpInputBufferStack->CreateIOBuffer(&lpPlaybackInputBuffer, "SoundPlayback");
        lpOutputBufferStack->CreateIOBuffer(&lpPlaybackOutputBuffer, "SoundPlayback");
        lpPlaybackOutputBuffer->Clear();

        rw::core::GeneralResourceAllocator* lpLogicBank =
            lpAllocatorList->GetRWGeneralResourceAllocator(0x19);
        lpLogicBank->GetGeneralAllocator().SetOption(1, 0);
        gLogicTestBedAlloc.SetAllocator(lpLogicBank);
        gLogicTestBedAlloc.EnableThreadSafety(false);
        gLogicTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
        gLogicTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

        const bool lbPrepared = mLogicModule.PrepareOnEnteringGameplay(
            &gLogicTestBedAlloc, lpSoundModuleInputBuffer, lpLogicOutputBuffer);
        lpSoundModuleOutputBuffer->LockForWrite();
        CgsModule::LockBuffersForIO(lpPlaybackInputBuffer, lpLogicOutputBuffer);
        BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
        CgsModule::UnlockBuffersForIO(lpPlaybackInputBuffer, lpLogicOutputBuffer);
        lpSoundModuleOutputBuffer->UnlockForWrite();

        mLogicModule.GetPlaybackModule().Update(lpPlaybackInputBuffer, lpPlaybackOutputBuffer);
        lpSoundModuleOutputBuffer->LockForWrite();
        CgsModule::LockBuffersForIO(lpSoundModuleInputBuffer, lpPlaybackOutputBuffer);
        BridgePlaybackToRoot(lpPlaybackOutputBuffer, lpSoundModuleOutputBuffer);
        BridgePlaybackCommandBufferToLogic(lpPlaybackOutputBuffer, mLogicModule);
        CgsModule::UnlockBuffersForIO(lpSoundModuleInputBuffer, lpPlaybackOutputBuffer);
        lpSoundModuleOutputBuffer->UnlockForWrite();

        lpOutputBufferStack->DestroyIOBuffer(&lpPlaybackOutputBuffer);
        lpInputBufferStack->DestroyIOBuffer(&lpPlaybackInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer(&lpLogicOutputBuffer);
        return lbPrepared;
    }

    // X360 0x826EB928 (bodied 2026-08-25, faithful-audio-engine phase C1). The
    // per-frame PRE-update chain: scratch LogicPreUpdateOutputBuffer -> the logic
    // module publishes its block -> the (locked) bridge copy into the caller's
    // root pre-update output -> destroy the scratch.
    void RootSoundModule::PreUpdate(CgsModule::IOBufferStack* lpOutputBufferStack,
                                    Io::RootPreUpdateOutputBuffer* lpRootPreUpdateOutput)
    {
        CGS_ASSERT_AT(lpOutputBufferStack != 0,
            "0 != lpOutputBufferStack",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                "../Sound/Module/BrnRootSoundModule.cpp", 829 /* ARTIST 0x826EB958 */);
        CGS_ASSERT_AT(lpRootPreUpdateOutput != 0,
            "0 != lpRootPreUpdateOutput",
                "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\"
                "../Sound/Module/BrnRootSoundModule.cpp", 830 /* ARTIST 0x826EB97C */);

        Io::LogicPreUpdateOutputBuffer* lpLogicPreUpdateOutput = 0;
        lpOutputBufferStack->CreateIOBuffer<Io::LogicPreUpdateOutputBuffer>(
            &lpLogicPreUpdateOutput, "SoundLogicPreUpdateOutput");

        mLogicModule.PreUpdate(lpLogicPreUpdateOutput);

        lpLogicPreUpdateOutput->LockForRead();
        lpRootPreUpdateOutput->LockForWrite();
        BridgeLogicToRootPreUpdate(lpLogicPreUpdateOutput, lpRootPreUpdateOutput);
        lpRootPreUpdateOutput->UnlockForWrite();
        lpLogicPreUpdateOutput->UnlockForRead();

        lpOutputBufferStack->DestroyIOBuffer<Io::LogicPreUpdateOutputBuffer>(&lpLogicPreUpdateOutput);
    }

    // DWARF BrnRootSoundModule.h:163 (phase C1) -- the copy step the console
    // inlines in PreUpdate: the (ICF-folded Root) GetPreUpdateOutput read + the
    // SetPreUpdateOutput @0x826E0C10 copy.
    void RootSoundModule::BridgeLogicToRootPreUpdate(
        const Io::LogicPreUpdateOutputBuffer* lpLogicPreUpdateOutput,
        Io::RootPreUpdateOutputBuffer* lpRootPreUpdateOutput) const
    {
        lpRootPreUpdateOutput->SetPreUpdateOutput(lpLogicPreUpdateOutput->GetPreUpdateOutput());
    }

    // X360 0x826FB238 (bodied 2026-08-25, faithful-audio-engine phase C2). The
    // per-frame pump, console step-for-step:
    //   [1] asserts cpp:880-883; the three per-call scratch buffers (logic output
    //       "SoundLogic"; playback in/out "SoundPlayback").
    //   [2] miLogicUpdate monitor bracket around the LOGIC module Update (the
    //       engine virtual vtbl+0x5C: game/sim dts + the ROOT input buffer as its
    //       input and the logic-output scratch as its output).
    //   [3] BridgeLogicToRoot under the console's lock set -- logic-out READ,
    //       root-out WRITE, playback-in WRITE (the console brackets the playback
    //       input for the frame even though this build's bridge writes none of
    //       it), unlocked in the console's exact order.
    //   [4] the playback time-pair store (SetTimeStep: mf32TimeStep = gameDt,
    //       mf32TotalTime += gameDt) then the playback Module::Update virtual
    //       (vtbl+0x48) with the playback scratch pair.
    //   [5] root-out WRITE + playback-out READ: append the playback output's
    //       resource-request queue into the root output's 4096 interface and its
    //       freed-stream-buffer ids into the logic module's freed-id list
    //       (Array<u32,3>::AppendArray, X360 root+0x5460).
    //   [6] the command-ring high-water assert ("Command buffer high water mark.
    //       Possibly SPU crashed." cpp:977; muDeferredRingHighWater >= 157286 of
    //       the 0x30000 ring).
    //   [7] the debug tail -- Debug::Statistics::Update, the three TestBed
    //       SanityChecks (logic/playback banks + the RWAC bank under the system
    //       lock), and the one-shot registry/memory dump flag. These use the same
    //       live allocator objects as Prepare and Statistics. The dump clears
    //       X360 dword_82FFB814 after DumpRegistries and DebugAudioMemoryDump.
    //   [8] destroy the scratches (playback in, playback out, logic out).
    // The root itself does not inspect BrnUpdateSet, but forwards it in r8 to
    // SoundLogicModule::Update exactly as the console does.
    void RootSoundModule::Update(f32 af32GameTimeStep, f32 af32SimTimeStep,
                                 CgsModule::IOBufferStack* lpInputBufferStack,
                                 CgsModule::IOBufferStack* lpOutputBufferStack,
                                 Io::RootInputBuffer* lpSoundModuleInputBuffer,
                                 Io::RootOutputBuffer* lpSoundModuleOutputBuffer,
                                 BrnUpdateSet leUpdateSet)
    {
        CGS_ASSERT_AT(lpInputBufferStack != 0, "lpInputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 880);
        CGS_ASSERT_AT(lpOutputBufferStack != 0, "lpOutputBufferStack != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 881);
        CGS_ASSERT_AT(lpSoundModuleInputBuffer != 0, "lpSoundModuleInputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 882);
        CGS_ASSERT_AT(lpSoundModuleOutputBuffer != 0, "lpSoundModuleOutputBuffer != NULL", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 883);

        Io::LogicInputBuffer* lpLogicInputBuffer = lpSoundModuleInputBuffer;
        Io::LogicOutputBuffer* lpLogicOutputBuffer = 0;
        CgsSound::Playback::Module::Io::InputBuffer* lpPlaybackInputBuffer = 0;
        CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer<Io::LogicOutputBuffer>(&lpLogicOutputBuffer, "SoundLogic");
        lpInputBufferStack->CreateIOBuffer<CgsSound::Playback::Module::Io::InputBuffer>(
            &lpPlaybackInputBuffer, "SoundPlayback");
        lpOutputBufferStack->CreateIOBuffer<CgsSound::Playback::Module::Io::OutputBuffer>(
            &lpPlaybackOutputBuffer, "SoundPlayback");

        CgsDev::PerfMonCpu::StartMonitor(miLogicUpdate);
        mLogicModule.Update(af32GameTimeStep, af32SimTimeStep,
                            lpLogicInputBuffer, lpLogicOutputBuffer,
                            leUpdateSet);
        CgsDev::PerfMonCpu::StopMonitor(miLogicUpdate);

        lpLogicOutputBuffer->LockForRead();
        lpSoundModuleOutputBuffer->LockForWrite();
        lpPlaybackInputBuffer->LockForWrite();
        BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
        lpLogicOutputBuffer->UnlockForRead();
        lpSoundModuleOutputBuffer->UnlockForWrite();
        lpPlaybackInputBuffer->UnlockForWrite();

        mLogicModule.GetPlaybackModule().SetTimeStep(af32GameTimeStep);
        mLogicModule.GetPlaybackModule().Update(lpPlaybackInputBuffer, lpPlaybackOutputBuffer);

        lpSoundModuleOutputBuffer->LockForWrite();
        lpPlaybackOutputBuffer->LockForRead();
        BridgePlaybackToRoot(lpPlaybackOutputBuffer, lpSoundModuleOutputBuffer);
        BridgePlaybackCommandBufferToLogic(lpPlaybackOutputBuffer, mLogicModule);
        lpPlaybackOutputBuffer->UnlockForRead();
        lpSoundModuleOutputBuffer->UnlockForWrite();

        // 157286 (0x26666, 0x826FB490) of the ring's 0x30000 bytes: four fifths.
        CGS_ASSERT_STREAM_AT(rw::audio::core::System::GetInstance()->GetCommandBufferHighWater() < 157286,
            "Command buffer high water mark. Possibly SPU crashed."
                << rw::audio::core::System::GetInstance()->GetCommandBufferHighWater(),
            CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 977);

        mDebugComponent.mStatistics.Update();
        gLogicTestBedAlloc.SanityCheck();
        gPlaybackTestBedAlloc.SanityCheck();
        {
            CgsSound::Playback::RwacLock lLock(0);
            gRwacTestBedAlloc.SanityCheck();
        }
        if (KI_DEBUG_PRINT_AUDIO_ALLOCATIONS != 0)
        {
            mLogicModule.GetPlaybackModule().DumpRegistries();
            DebugAudioMemoryDump();
            KI_DEBUG_PRINT_AUDIO_ALLOCATIONS = 0;
        }

        lpInputBufferStack->DestroyIOBuffer<CgsSound::Playback::Module::Io::InputBuffer>(
            &lpPlaybackInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer<CgsSound::Playback::Module::Io::OutputBuffer>(
            &lpPlaybackOutputBuffer);
        lpOutputBufferStack->DestroyIOBuffer<Io::LogicOutputBuffer>(&lpLogicOutputBuffer);
    }

    // X360 0x826EBF18 (bodied phase C1). The logic -> root output bridge: the two
    // request-queue appends (4096 resource / 2048 AttribSys -- the same pairs
    // SoundLogicModule::ResourceBridging fills) + the replay request-interface
    // merge (BrnReplays::ReplayIO::RequestInterface::Append @0x823A6868).
    void RootSoundModule::BridgeLogicToRoot(const Io::LogicOutputBuffer* lpLogicOutputBuffer,
                                            Io::RootOutputBuffer* lpRootOutputBuffer)
    {
        lpRootOutputBuffer->GetResourceRequestInterface()->mRequestQueue.Append(
            lpLogicOutputBuffer->GetResourceRequestInterface()->mRequestQueue);

        lpRootOutputBuffer->GetAttribSysRequestInterface()->mRequestQueue.Append(
            lpLogicOutputBuffer->GetAttribSysRequestInterface()->mRequestQueue);

        lpRootOutputBuffer->GetReplayRequestInterface()->Append(
            lpLogicOutputBuffer->GetReplayRequestInterface());
    }

    // DWARF BrnRootSoundModuleBridges.cpp:111 and :132; ARTIST inlines both (0x826FB460, 0x826FB470).
    void RootSoundModule::BridgePlaybackToRoot(const CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer,
                                               Io::RootOutputBuffer* lpRootOutputBuffer)
    {
        lpRootOutputBuffer->GetResourceRequestInterface()->mRequestQueue.Append(
            lpPlaybackOutputBuffer->GetResourceRequestQueue());
    }

    void RootSoundModule::BridgePlaybackCommandBufferToLogic(
        const CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer, SoundLogicModule& lLogicModule)
    {
        lLogicModule.GetFreedStreamBufferIds().AppendArray(lpPlaybackOutputBuffer->GetStreamBuffersFreed());
    }

    // ARTIST 0x826829C8.
    void RootSoundModule::Destruct()
    {
        mLogicModule.Destruct();
        mLogicModule.GetPlaybackModule().Destruct();
        CgsModule::ModuleSingleBuffered::Destruct();
    }

    // ARTIST 0x82682898. Pending releases resume at the recorded stage.
    bool RootSoundModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
        case E_RELEASESTAGE_LOGIC_MODULE:
            meReleaseStage = E_RELEASESTAGE_LOGIC_MODULE;
            mePrepareStage = E_PREPARESTAGE_LOGIC_MODULE;
            // fall through
        case E_RELEASESTAGE_PLAYBACK_MODULE:
        case E_RELEASESTAGE_REGISTRY_LOAD:
            meReleaseStage = E_RELEASESTAGE_PLAYBACK_MODULE;
            if (!mLogicModule.GetPlaybackModule().Release())
                return false;
            mePrepareStage = E_PREPARESTAGE_PLAYBACK_MODULE;
            // fall through
        case E_RELEASESTAGE_RWAC:
            meReleaseStage = E_RELEASESTAGE_SELF;
            if (mpSystem)
            {
                rw::audio::core::System::Release(mpSystem);
                mpSystem = 0;
            }
            mePrepareStage = E_PREPARESTAGE_RWAC;
            // fall through
        case E_RELEASESTAGE_SELF:
            meReleaseStage = E_RELEASESTAGE_SELF;
            if (!CgsModule::ModuleSingleBuffered::Release())
                return false;
            mePrepareStage = E_PREPARESTAGE_SELF;
            // fall through
        case E_RELEASESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_START;
            meReleaseStage = E_RELEASESTAGE_DONE;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            CgsDev::Assert::FireAssert("Invalid Stage\n",
                CGS_ASSERT_LOCATION("d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../Sound/Module/BrnRootSoundModule.cpp",
                779));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }
}
}

#undef CGS_ARTIST_FILE
