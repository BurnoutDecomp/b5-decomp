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

namespace
{
    struct RegistryBootInfo
    {
        u32         mu32RegistryId;
        const char* mpcBundleName;
        const char* mpcResourceName;
    };

    const RegistryBootInfo skaBaseRegistryInfo[] =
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

    const RegistryBootInfo skaLocalizedRegistryInfo[] =
    {
        {1, "sound\\streams\\StreamsRegistry.bundle",    "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_FR.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_IT.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_DE.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_ES.bundle", "StreamsRegistry"},
        {1, "sound\\streams\\StreamsRegistry_JP.bundle", "StreamsRegistry"},
    };

}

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
        const RegistryBootInfo* lpInfo = 0;
        if (meCurrentRegistry == 0)
        {
            CGS_ASSERT_AT(mu32CurrentRegistry <
                           sizeof(skaBaseRegistryInfo) / sizeof(skaBaseRegistryInfo[0]),
                       "mu32CurrentRegistry < RegistryBootInfo count", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1240);
            lpInfo = &skaBaseRegistryInfo[mu32CurrentRegistry];
        }
        else if (meCurrentRegistry == 1)
        {
            u32 luLanguageIndex = 0;
            switch (CgsSystem::HardwareSku::FindLanguage())
            {
            case 7:
            case 8:  luLanguageIndex = 0; break;
            case 10: luLanguageIndex = 1; break;
            case 15: luLanguageIndex = 2; break;
            case 11: luLanguageIndex = 3; break;
            case 22: luLanguageIndex = 4; break;
            case 16: luLanguageIndex = 5; break;
            default:
                CGS_FAIL_STREAM_AT("Unhandled Language when loading Sound Streams Registry.\n",
                    CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1148);
                return false;
            }
            lpInfo = &skaLocalizedRegistryInfo[luLanguageIndex];
        }
        else
        {
            CGS_FAIL_AT("RootSoundModule::LoadLoopModelResouces in a weird state", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1300);
            return false;
        }

        typedef BrnResource::GameDataIO::RequestInterface<4096> ResourceRequests;

        switch (meResourceStage)
        {
        case E_RESOURCE_LOAD_NOT_STARTED:
        {
            bool lbBundleAlreadyRequested = false;
            if (meCurrentRegistry == 0)
            {
                for (u32 luI = 0; luI < mu32CurrentRegistry; ++luI)
                {
                    if (std::strcmp(skaBaseRegistryInfo[luI].mpcBundleName,
                                    lpInfo->mpcBundleName) == 0)
                    {
                        lbBundleAlreadyRequested = true;
                        break;
                    }
                }
            }

            if (!lbBundleAlreadyRequested)
            {
                lpLogicOutputBuffer->LockForWrite();
                mReceiverQueue.Clear();
                ResourceRequests* lpRequests = reinterpret_cast<ResourceRequests*>(
                    lpLogicOutputBuffer->GetResourceRequestInterface());
                lpRequests->LoadBundle(&mReceiverQueue, 1, 6,
                                       lpInfo->mpcBundleName, false);
                lpLogicOutputBuffer->UnlockForWrite();
                meResourceStage = E_RESOURCE_LOAD_REQUESTED;
            }
            else
            {
                meResourceStage = E_RESOURCE_ACQUIRE_NOT_STARTED;
            }
        }
        // fall through
        case E_RESOURCE_LOAD_REQUESTED:
            if (meResourceStage == E_RESOURCE_LOAD_REQUESTED)
            {
                if (mReceiverQueue.GetCount() < 1)
                    return false;
                mReceiverQueue.Clear();
                meResourceStage = E_RESOURCE_ACQUIRE_NOT_STARTED;
            }
            // fall through
        case E_RESOURCE_ACQUIRE_NOT_STARTED:
        {
            lpLogicOutputBuffer->LockForWrite();
            ResourceRequests* lpRequests = reinterpret_cast<ResourceRequests*>(
                lpLogicOutputBuffer->GetResourceRequestInterface());
            lpRequests->AcquireResource(&mReceiverQueue,
                                        static_cast<s32>(lpInfo->mu32RegistryId),
                                        6, lpInfo->mpcResourceName);
            lpLogicOutputBuffer->UnlockForWrite();
            meResourceStage = E_RESOURCE_ACQUIRE_REQUESTED;
        }
        // fall through
        case E_RESOURCE_ACQUIRE_REQUESTED:
            if (mReceiverQueue.GetCount() < 1)
                return false;

            {
                const CgsModule::Event* lpEvent = 0;
                s32 liEventSize = 0;
                mReceiverQueue.GetFirstEvent(&lpEvent, &liEventSize);
                while (lpEvent != 0)
                {
                    const CgsResource::Events::AcquireResourceResponse* lpResponse =
                        reinterpret_cast<const CgsResource::Events::AcquireResourceResponse*>(
                            lpEvent);
                    const u32 luRegistryId =
                        static_cast<u32>(lpResponse->miEventId);
                    if (luRegistryId >= 1 && luRegistryId < 4)
                    {
                        CgsResource::ResourceHandle lHandle;
                        lHandle = lpResponse->GetHandle();
                        // DWARF CgsResourceIOEvents.h:816 GetHandle()
                        CgsResource::ResourcePtr<CgsSound::Playback::Registry>
                            lRegistry(lHandle);
                        mLogicModule.GetPlaybackModule().AddRegistry(
                            *lRegistry, static_cast<CgsSound::Playback::Module::ERegistryDestination>(luRegistryId));
                    }
                    else if (luRegistryId >= 4)
                    {
                        CGS_FAIL_AT(
                            "RootSoundModule::RegistryLoad have received a resource with an ID that wasn't requested", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 1277);
                    }

                    const CgsModule::Event* lpNext = 0;
                    mReceiverQueue.GetNextEvent(lpEvent, &lpNext, &liEventSize);
                    lpEvent = lpNext;
                }
            }
            mReceiverQueue.Clear();
            // fall through
        case E_RESOURCE_ACQUIRE_COUNT:
            meResourceStage = E_RESOURCE_LOAD_NOT_STARTED;
            ++mu32CurrentRegistry;
            if (meCurrentRegistry == 0)
            {
                if (mu32CurrentRegistry ==
                    sizeof(skaBaseRegistryInfo) / sizeof(skaBaseRegistryInfo[0]))
                {
                    mu32CurrentRegistry = 0;
                    meCurrentRegistry = 1;
                }
                return false;
            }

            mLogicModule.GetPlaybackModule().GetEnvironment().GetRegistry().Resolve(
                mLogicModule.GetPlaybackModule().GetEnvironment().GetRegistry());
            return true;
        default:
            CGS_FAIL("RootSoundModule::LoadLoopModelResouces in a weird state");
            return false;
        }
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

        // Per-call scratch IO buffers -- all three REAL since phase B5:
        //   Io::LogicOutputBuffer                        on the OUTPUT stack ("SoundLogic")
        //   CgsSound::Playback::Module::Io::InputBuffer  on the INPUT stack  ("SoundPlayback")
        //   CgsSound::Playback::Module::Io::OutputBuffer on the OUTPUT stack ("SoundPlayback"),
        //     then Clear()ed (its queue Clear + freed-array count zero).
        Io::LogicOutputBuffer* lpLogicOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer<Io::LogicOutputBuffer>(&lpLogicOutputBuffer, "SoundLogic");
        CgsSound::Playback::Module::Io::InputBuffer* lpPlaybackInputBuffer = 0;
        lpInputBufferStack->CreateIOBuffer<CgsSound::Playback::Module::Io::InputBuffer>(
            &lpPlaybackInputBuffer, "SoundPlayback");
        CgsSound::Playback::Module::Io::OutputBuffer* lpPlaybackOutputBuffer = 0;
        lpOutputBufferStack->CreateIOBuffer<CgsSound::Playback::Module::Io::OutputBuffer>(
            &lpPlaybackOutputBuffer, "SoundPlayback");
        if (lpPlaybackOutputBuffer)
            lpPlaybackOutputBuffer->Clear();

        bool lbPrepared = false;
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            // 5-arg AddMonitor (asm 0x826FAD88: r4=0xE page, r5=0 minimum, f1=2.0 budget,
            // r7=1 libperf-tagged; r6 is the float's reserved GPR slot, not an argument).
            // Page 14 is the sound page of the perfmon overlay; only GENERAL(0)/MAX(24) are
            // named in the recovered PerfMonCpuPage enum so far.
            miLogicUpdate = CgsDev::PerfMonCpu::AddMonitor(
                "Sound Logic", (CgsDev::PerfMonCpuPage)14, false, 2.0f, true);
            // fall through
        case E_PREPARESTAGE_SELF:
            mePrepareStage = E_PREPARESTAGE_SELF;
            // The module base's own prepare. Completes immediately for this module: Construct
            // set mbIsNewModule, so the base skips its legacy DataBuffer stages.
            if (!CgsModule::ModuleSingleBuffered::Prepare())
                break;
            meReleaseStage = E_RELEASESTAGE_SELF;
            // fall through
        case E_PREPARESTAGE_RWAC:
        {
            mePrepareStage = E_PREPARESTAGE_RWAC;
            // The RWAC + Csis bring-up, REAL since 2026-08-25 (faithful-audio-engine phase
            // A4 -- the vendor System.cpp + Csis::System::SetAllocator + the mounted
            // rw/audio subset retired the old "console-only middleware" gate). X360 order
            // preserved; two asm-verified corrections vs the old comment recipe:
            // Init(SetAllocator(...)) is ONE expression, and VectorToCsisMutex runs BEFORE
            // the three hook stores (the stores overwrite what it vectored).

            // * carve bank 0x18 (GetRWGeneralResource 0x823F3F98) -> gRwacTestBedAlloc.
            //   [deferred slice] the console also puts the carve's linear heap in
            //   no-coalesce mode first (rw::LinearResourceAllocator::GetLinearHeapBase
            //   @0x82BBC488 + EA::Allocator::GeneralAllocator::SetOption(1,0) @0x82B4DF60)
            //   -- a heap-tuning step whose EA-GeneralAllocator plumbing is not homed on
            //   the host GeneralResourceAllocator yet; behaviourally inert for bring-up.
            rw::core::GeneralResourceAllocator* lpRwacBank =
                lpAllocatorList->GetRWGeneralResourceAllocator(0x18);
            gRwacTestBedAlloc.SetAllocator(lpRwacBank);
            gRwacTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gRwacTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

            // * rw::audio::core::System::CreateInstance(&gRwacTestBedAlloc, 0x30000) ->
            //   mpSystem (assert "mpSystem", cpp:336). IResourceAllocator is the
            //   Paradise ICoreAllocator-derived interface, so the same testbed object is passed.
            //   byte_82FFBF89 = 1 == the testbed's rwac-locked test toggle.
            mpSystem = rw::audio::core::System::CreateInstance(&gRwacTestBedAlloc, 196608);
            CGS_ASSERT_AT(mpSystem != 0, "mpSystem", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 336);
            gRwacTestBedAlloc.EnableRwacLockedTest(true);

            // Bring-up trace (host log line; the console has no equivalent print).
            *CgsDev::Log::gpDebugPrint << "[rwac] System::CreateInstance -> "
                                       << (mpSystem ? "LIVE" : "NULL")
                                       << " (bank 0x18 carve "
                                       << (lpRwacBank ? "present" : "MISSING") << ")\n";

            // * the Csis side. The console first carves bank 9 into a dedicated
            //   "CsisPrivateHeap" sub-allocator (GetResourceDescriptor 0x2000/4 + the
            //   bank allocator's virtual CreateAllocator + Initialize). The host uses
            //   the same bank-9 resource allocator directly; CSIS now allocates its
            //   native Class records through this testbed wrapper and returns them on
            //   the zero-reference path.
            gCsisTestBedAlloc.SetAllocator(
                lpAllocatorList->GetRWGeneralResourceAllocator(9));
            gCsisTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gCsisTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);
            Csis::System::SetAllocator(&gCsisTestBedAlloc);
            Csis::System::Init();

            // * VectorToCsisMutex FIRST, then the three hook installs overwrite what it
            //   vectored (the X360 store order); then the locked tuning pair.
            rw::audio::core::System::VectorToCsisMutex(mpSystem);
            mpSystem->mpfnLock     = &RootSoundModule::MutexLockFn;
            mpSystem->mpfnUnlock   = &RootSoundModule::MutexUnlockFn;
            mpSystem->mpfnIsLocked = &RootSoundModule::MutexIsLockedFn;
            mpSystem->Lock();
            mpSystem->mfCpuLoadPercent = 100.0f;   // *(mpSystem+0x10CC), the DAC watermark
            rw::audio::core::System::SetThreadProcessor(mpSystem, 4);
            mpSystem->Unlock();

            // * the stream-file path prefix (X360 dword_82FFBA08).
            rw::audio::core::SndPlayer1_CgsStreamMod::spPathPrefix = "SOUND\\STREAMS\\";

            meReleaseStage = E_RELEASESTAGE_RWAC;
            // fall through
        }
        case E_PREPARESTAGE_PLAYBACK_MODULE:
        {
            mePrepareStage = E_PREPARESTAGE_PLAYBACK_MODULE;
            // REAL since phase B5. X360: carve bank 9 ("Playback") -> gPlaybackTestBedAlloc;
            // mpSystem->Lock(); virtual Prepare on the playback module (this+0x4B8,
            // vtable +0x44 = CgsSound::Playback::Module::Prepare 0x826E90C0) with
            // (&gPlaybackTestBedAlloc, the audio-stream LinearMalloc @ AllocatorList +660);
            // Unlock. A false return unwinds to the common exit (still preparing).
            // [deferred slice] the console's no-coalesce heap tuning on the bank-9 carve is
            // elided here for the same reason as the RWAC stage's (see above).
            gPlaybackTestBedAlloc.SetAllocator(
                lpAllocatorList->GetRWGeneralResourceAllocator(9));
            gPlaybackTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gPlaybackTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

            CgsMemory::LinearMalloc* lpStreamMalloc = lpAllocatorList->GetAudioStreamAllocator();

            mpSystem->Lock();
            const bool lbPlaybackPrepared = mLogicModule.GetPlaybackModule().Prepare(
                &gPlaybackTestBedAlloc, lpStreamMalloc);
            mpSystem->Unlock();
            if (!lbPlaybackPrepared)
                break;

            meReleaseStage = E_RELEASESTAGE_PLAYBACK_MODULE;
            // fall through
        }
        case E_PREPARESTAGE_REGISTRY_LOAD:
            mePrepareStage = E_PREPARESTAGE_REGISTRY_LOAD;
            // X360 RegistryLoad @0x826EBA08: merge the converted native registries
            // into Playback, forwarding any outstanding resource requests before
            // retrying this stage.
            if (!RegistryLoad(lpLogicOutputBuffer))
            {
                lpSoundModuleOutputBuffer->LockForWrite();
                lpLogicOutputBuffer->LockForRead();
                BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
                lpLogicOutputBuffer->UnlockForRead();
                lpSoundModuleOutputBuffer->UnlockForWrite();
                break;
            }
            meReleaseStage = E_RELEASESTAGE_REGISTRY_LOAD;
            // fall through
        case E_PREPARESTAGE_LOGIC_MODULE:
        {
            mePrepareStage = E_PREPARESTAGE_LOGIC_MODULE;
            // The allocator carve, REAL since 2026-08-25 (phase A4): bank 0x19 ->
            // gLogicTestBedAlloc. [deferred slice] the console's no-coalesce heap tuning
            // is elided here for the same reason as the RWAC stage's (see above).
            gLogicTestBedAlloc.SetAllocator(
                lpAllocatorList->GetRWGeneralResourceAllocator(0x19));
            gLogicTestBedAlloc.SetVerbose(KB_TESTBED_ALLOCATORS_VERBOSE);
            gLogicTestBedAlloc.SetSanityCheck(KB_TESTBED_ALLOCATORS_SANITY);

            // The logic module's own prepare (X360: virtual, this+0x280 vtable +0x58 =
            // SoundLogicModule::Prepare 0x82703C18) with the logic allocator, the ROOT input
            // buffer and this call's logic-output scratch. The X360 treats a false return as
            // "still preparing" -- but only AFTER the bridge/dispatch block below runs, so the
            // module's resource requests still flow out while it loads.
            bool lbLogicPrepared = mLogicModule.Prepare(
                &gLogicTestBedAlloc, lpSoundModuleInputBuffer, lpLogicOutputBuffer);

            // [gated] the per-call bridge + playback dispatch (X360, in order):
            //   LockForWrite(lpSoundModuleOutputBuffer);
            //   LockBuffersForIO(playbackIn, lpLogicOutputBuffer);        (CgsModuleUtils.h:259)
            //   BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
            //   UnlockBuffersForIO(playbackIn, lpLogicOutputBuffer);      (CgsModuleUtils.h:272)
            //   UnlockForWrite(lpSoundModuleOutputBuffer);
            //   playback module Update (this+0x4B8 vtable +0x48) with (playbackIn, playbackOut);
            //   LockForWrite(lpSoundModuleOutputBuffer);
            //   LockBuffersForIO(lpSoundModuleInputBuffer, playbackOut);
            //   RootOutputBuffer::GetReso... queue Append<4096,16> from the playback output's
            //   event queue + Array<u32,3>::AppendArray(this->..., playbackOut+4);
            //   UnlockBuffersForIO + UnlockForWrite.
            // Blocked on: the playback Io pair + the RootOutputBuffer request interfaces +
            // CgsModuleUtils.h (LockBuffersForIO). All land with the playback-module TU group.

            lpLogicOutputBuffer->LockForRead();
            lpSoundModuleOutputBuffer->LockForWrite();
            lpPlaybackInputBuffer->LockForWrite();
            BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
            lpLogicOutputBuffer->UnlockForRead();
            lpSoundModuleOutputBuffer->UnlockForWrite();
            lpPlaybackInputBuffer->UnlockForWrite();

            mLogicModule.GetPlaybackModule().Update(
                lpPlaybackInputBuffer, lpPlaybackOutputBuffer);

            lpSoundModuleOutputBuffer->LockForWrite();
            lpPlaybackOutputBuffer->LockForRead();
            lpSoundModuleOutputBuffer->GetResourceRequestInterface()->mRequestQueue.Append(
                lpPlaybackOutputBuffer->GetResourceRequestQueue());
            mLogicModule.GetFreedStreamBufferIds().AppendArray(
                lpPlaybackOutputBuffer->GetStreamBuffersFreed());
            lpPlaybackOutputBuffer->UnlockForRead();
            lpSoundModuleOutputBuffer->UnlockForWrite();

            if (!lbLogicPrepared)
                break;
            meReleaseStage = E_RELEASESTAGE_LOGIC_MODULE;
            // fall through
        }
        case E_PREPARESTAGE_DONE:
            // Fully prepared: the release machine now covers everything (START) and the prepare
            // machine parks at DONE (a re-entered Prepare returns true again, as on the X360).
            meReleaseStage = E_RELEASESTAGE_START;
            mePrepareStage = E_PREPARESTAGE_DONE;
            lbPrepared = true;
            break;
        default:
            // X360 BrnRootSoundModule.cpp:576.
            CGS_FAIL_AT("Invalid Stage\n", CGS_ARTIST_BRNROOTSOUNDMODULE_FILE, 576);
            break;
        }

        // Common exit (X360 LABEL_24/LABEL_26): destroy this call's scratch IO buffers -- the
        // playback output, the playback input, then the logic output (LIFO, all three real
        // since phase B5) -- and report the machine's verdict.
        lpOutputBufferStack->DestroyIOBuffer<CgsSound::Playback::Module::Io::OutputBuffer>(
            &lpPlaybackOutputBuffer);
        lpInputBufferStack->DestroyIOBuffer<CgsSound::Playback::Module::Io::InputBuffer>(
            &lpPlaybackInputBuffer);
        lpOutputBufferStack->DestroyIOBuffer<Io::LogicOutputBuffer>(&lpLogicOutputBuffer);
        return lbPrepared;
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
        lpSoundModuleOutputBuffer->GetResourceRequestInterface()->mRequestQueue.Append(
            lpPlaybackOutputBuffer->GetResourceRequestQueue());
        mLogicModule.GetFreedStreamBufferIds().AppendArray(
            lpPlaybackOutputBuffer->GetStreamBuffersFreed());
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
    //   [4] the playback time-pair store (AdvanceTime: mf32TimeStep = gameDt,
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
                            lpSoundModuleInputBuffer, lpLogicOutputBuffer,
                            leUpdateSet);
        CgsDev::PerfMonCpu::StopMonitor(miLogicUpdate);

        lpLogicOutputBuffer->LockForRead();
        lpSoundModuleOutputBuffer->LockForWrite();
        lpPlaybackInputBuffer->LockForWrite();
        BridgeLogicToRoot(lpLogicOutputBuffer, lpSoundModuleOutputBuffer);
        lpLogicOutputBuffer->UnlockForRead();
        lpSoundModuleOutputBuffer->UnlockForWrite();
        lpPlaybackInputBuffer->UnlockForWrite();

        mLogicModule.GetPlaybackModule().AdvanceTime(af32GameTimeStep);
        mLogicModule.GetPlaybackModule().Update(lpPlaybackInputBuffer, lpPlaybackOutputBuffer);

        lpSoundModuleOutputBuffer->LockForWrite();
        lpPlaybackOutputBuffer->LockForRead();
        lpSoundModuleOutputBuffer->GetResourceRequestInterface()->mRequestQueue.Append(
            lpPlaybackOutputBuffer->GetResourceRequestQueue());
        mLogicModule.GetFreedStreamBufferIds().AppendArray(
            lpPlaybackOutputBuffer->GetStreamBuffersFreed());
        lpPlaybackOutputBuffer->UnlockForRead();
        lpSoundModuleOutputBuffer->UnlockForWrite();

        CGS_ASSERT(mpSystem == 0 || mpSystem->muDeferredRingHighWater < 157286u,
                   "Command buffer high water mark. Possibly SPU crashed.");

        // ARTIST826FB52C..826FB5B4: statistics, allocator checks, then one-shot dump.
        mDebugComponent.mStatistics.Update();
        gLogicTestBedAlloc.SanityCheck();
        gPlaybackTestBedAlloc.SanityCheck();
        rw::audio::core::System* lpRwacSystem = CgsSound::Playback::GetDefaultRwacSystem();
        CGS_ASSERT_AT(lpRwacSystem, "mpSystem", CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE, 59);
        lpRwacSystem->Lock();
        gRwacTestBedAlloc.SanityCheck();
        lpRwacSystem->Unlock();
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
