// =============================================================================
// CgsSound::Playback::Module::Module -- out-of-line members.
//
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Module::Module            @ 0x827DFA98  (ctor -- EXECUTED in boot trace)
//   Module::GetEnvironment    @ 0x82694130
//   Module::DumpRegistries    @ 0x82694188
//   Module::ImportStringTable @ 0x826AD6B0
//   Module::AttachVoice       @ 0x826D7D80
//   Module::ConnectVoice      @ 0x826C14E0
//   Module::C  (CreateVoice)  @ 0x826D7B00
//
// Each method bodies store-for-store against the X360 asm. The asserts use the
// project CGS_ASSERT macro (the X360 BeginAssert/FireAssert/EndAssert triple);
// CGS_ASSERT supplies __FILE__/__LINE__ itself, so the original file/line numbers
// are dropped per AGENTS.md.
// =============================================================================

#include "GameShared/GameClasses/Sound/Playback/Module/CgsSoundPlaybackModule.h"
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"

#define CGS_ARTIST_PLAYBACK_MODULE_CPP "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.cpp"

#include "rw/rwcore_structs.h"   // rw::Resource / rw::IResourceAllocator (the Release-machine DoFree wraps)

#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"                 // Prepare's stream-buffer bump path
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // gpDebugPrint / gxMessageFilterFlags
#include "GameShared/GameClasses/Development/PerfMon/Cpu/CgsPerfMonCpu.h"  // the 8 environment CPU monitors
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h" // GetDefaultRwacSystem + RwacSystemLock (phase B4)
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsFactory.h"        // AemsFactory::Create (the stage-3 create, cascade slice 2)
#include "GameShared/GameClasses/Sound/Playback/Splicer/CgsSplicerFactory.h"  // SplicerFactory::Create (the stage-3 create, cascade slice 3)
#include <cstddef>

#include "GameShared/GameClasses/Sound/Playback/Plugins/Streaming/internal/sndplayer1shared.h" // SndPlayer1_CgsStreamMod::SetStreamProvider
#include "GameShared/GameClasses/System/Resource/CgsResourceIOEvents.h"    // OpenReadStreamRequest / ReadStreamEvent (phase B4)
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"          // ID::HashString (DoServiceContentLoadRequest)
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"         // BaseResourcePtr (the type-4 response rebind)

#include <cstring>  // memcpy / memset (the 0xF0 stream-buffer scrub)
#define CGS_ARTIST_CGSHANDLE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsHandle.h"
// DWARF CgsSoundPlaybackModule.cpp:36, ARTIST 0x820AA7B4. UpdateStreamBuffers names it, but its zero comes from the shared literal (0x82001CC0).
extern const f32 KF_GRACE_WAIT_PERIOD_FOR_STREAMS = 0.0f;

namespace CgsSound
{
namespace Playback
{
namespace Module
{
#define CGS_ARTIST_CGSSOUNDPLAYBACKMODULE_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.h"
namespace
{
}
#define CGS_ARTIST_CGSENVIRONMENT_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsEnvironment.h"
// ---------------------------------------------------------------------------
// Module::Module  @ 0x827DFA98
//
// The X360 ctor runs the ModuleSingleBuffered base ctor (the intermediate vtable
// off_820CE500 + the two RWMutex(NULL, true) builds @+0x10/+0x118 -- since phase
// B1 that IS the inherited base ctor here), installs the two interface-base
// vptrs (off_820CE350/58, overwritten with the final off_820CFA24/20 by the
// derived hand-off -- since phase B4 those ARE the real IStreamProvider /
// IContentLoadService base sub-objects, and the paired installs are exactly the
// compiler's MI base-then-derived construction), zeroes the environment +
// factory handles, builds the stream mutex (Mutex(NULL, true) -- asm r4=0,
// r5=1), zeroes the deferred queue's leading count byte (+0x2298; the queue's
// Construct() re-establishes it), and nulls the string-table head.
// ---------------------------------------------------------------------------
Module::Module()
    : CgsModule::ModuleSingleBuffered()
    , mhEnvironment()        // X360 +0x2258 = 0
    , mhRwacFactory()        // X360 +0x225C = 0
    , mhAemsFactory()        // X360 +0x2260 = 0
    , mhSplicerFactory()     // X360 +0x2264 = 0 (DWARF h:374)
    , mStreamMutex(0, true)  // X360 +0x2268: Mutex(NULL, true) (DWARF h:379)
{
    // mpStringTable (+0x26FC, DWARF h:489) is left to Construct (ARTIST 0x827DFA98 never stores it).
}
#define CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h"
#define CGS_ARTIST_FILE_CGSSOUNDPLAYBACKMODULE_CPP "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.cpp"
// ---------------------------------------------------------------------------
// Module::Construct(int)  @ 0x826C0EC0  (vtable +0x40; RootSoundModule::Construct
// step [3] calls it with module-id 6)
//
// Store map (console offsets; every store lands on a named member):
//   +0x2700 mf32TimeStep = 0.0    +0x2708 mi32PoolId = a2   +0x2704 mf32TotalTime = 0.0
//   +0x26F0/F4/F8 sizes + flag = 0
//   ModuleSingleBuffered::Construct(this)
//   +0x230 mePrepareStage = 0     +0x234 meReleaseStage = 6 (DONE)
//   receiver queue: cap 0x2000 @+0x248, align 16 @+0x24C, storage this+0x250
//     @+0x238, then Clear  == EventReceiverQueue<0x2000,16>::Construct()
//   +0x26FC mpStringTable = 0     +0x2250/+0x2254 in/out buffers = 0
//   VariableEventQueue<1024,16>::Construct(+0x2298)
//   the 3 StreamBuffer records: {0, 4, 0, 0, 0, 0.0} each
//   +4 mbIsNewModule = 1 (base)
// ---------------------------------------------------------------------------
void Module::Construct(s32 li32PoolId)
{
    mf32TimeStep  = 0.0f;
    mi32PoolId    = li32PoolId;
    mf32TotalTime = 0.0f;

    muStreamBufferSize          = 0;
    muStreamNumBlocks           = 0;
    mbStreamsUsingMainAllocator = false;

    CgsModule::ModuleSingleBuffered::Construct();

    mePrepareStage = E_PREPARESTAGE_START;
    meReleaseStage = E_RELEASESTAGE_DONE;

    mResourceReceiverQueue.Construct();

    mpStringTable  = 0;
    mpInputBuffer  = 0;
    mpOutputBuffer = 0;

    mDeferredResourceRequestQueue.Construct();

    for (s32 lIndex = 0; lIndex < static_cast<s32>(SKU_NUMBER_OF_STREAM_BUFFERS); ++lIndex)   // DWARF CgsSoundPlaybackModule.cpp:103
    {
        maStreamBuffers[lIndex].Construct();   // {0, E_FREE_BUFFER, 0, 0, false, 0.0}
    }

    mbIsNewModule = true;
}

// ---------------------------------------------------------------------------
// Module::Prepare  @ 0x826E90C0  (DWARF: Prepare(rw::IResourceAllocator*,
// CgsMemory::LinearMalloc*); bodied 2026-08-25, faithful-audio-engine phase B3)
//
// The stage machine (each rung bumps mePrepareStage via the @0x82681C70
// operator and lowers the meReleaseStage countdown cursor):
//   0 -> 1: bump.
//   1: base Prepare + receiver Clear + deferred-queue Prepare (either false ->
//      still preparing); release cursor = 5.
//   2: Environment::Create with the DWARF-constant spec {allocator,
//      SKU32_FACTORY_COUNT=4, SKU32_VOICE_COUNT=192, SKU32_CONTENT_COUNT=128,
//      {SKU32_MAIN_REGISTRY_ENTITY_COUNT=2048, SKU_MAIN_REGISTRY_DATA_SIZE=
//      388608, 0}} -> mhEnvironment (assert cpp:177) + the filtered debug size
//      print; release cursor = 3.
//   3: the three factory creates + the stream-buffer carve + the 8 environment
//      CPU monitors; release cursor = 2 (via the raw bump + the .h:500 assert).
//   4 (DONE): release cursor = 0; return true.
//
// Stage 3 creates the three factories through GenericRwacFactory::Create
// (spec {default RWAC system, 128 entities, 32384 data}), AemsFactory::Create and
// SplicerFactory::Create (each spec carrying the RWAC factory, 128, 32384), all
// carved from the environment's allocator, asserting mhRwacFactory /
// mhAemsFactory / mhSplicerFactory, then publishes the
// module's stream-provider sub-object (+0x228) to the stream-provider global.
// ---------------------------------------------------------------------------
bool Module::Prepare(rw::IResourceAllocator* lpAllocator,
                     CgsMemory::LinearMalloc* lpStreamLinearMalloc)
{
    CGS_ASSERT_AT(lpAllocator != 0, "lpAllocator", CGS_ARTIST_PLAYBACK_MODULE_CPP, 132);

    switch (mePrepareStage)
    {
    case E_PREPARESTAGE_START:
        mePrepareStage++;
        // fall through
    case E_PREPARESTAGE_MANAGER:
        if (!CgsModule::ModuleSingleBuffered::Prepare())
            return false;
        mResourceReceiverQueue.Clear();
        if (!mDeferredResourceRequestQueue.Prepare())
            return false;
        mePrepareStage++;
        meReleaseStage = E_RELEASESTAGE_MANAGER;
        // fall through
    case E_PREPARESTAGE_ENVIRONMENT:
    {
        EnvironmentSpec lEnvironmentSpec;
        lEnvironmentSpec.mpAllocator      = lpAllocator;
        lEnvironmentSpec.mu32FactoryCount = 4;      // SKU32_FACTORY_COUNT (DWARF h:346)
        lEnvironmentSpec.mu32VoiceCount   = 192;    // SKU32_VOICE_COUNT (h:348)
        lEnvironmentSpec.mu32ContentCount = 128;    // SKU32_CONTENT_COUNT (h:347)
        lEnvironmentSpec.mRegistrySpec.mu32EntityCount = 2048;    // SKU32_MAIN_REGISTRY_ENTITY_COUNT (h:349)
        lEnvironmentSpec.mRegistrySpec.muDataSize      = 0x5EE00; // SKU_MAIN_REGISTRY_DATA_SIZE (h:350)

        mhEnvironment = Environment::Create(lEnvironmentSpec);
        CGS_ASSERT_AT(mhEnvironment, "mhEnvironment", CGS_ARTIST_PLAYBACK_MODULE_CPP, 177);

        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "Sound Playback - Environment (+ Registry) is "
                << static_cast<s32>(mhEnvironment->GetAllocatedSize())
                << " bytes in size.\n";
        }

        mePrepareStage++;
        meReleaseStage = E_RELEASESTAGE_ENVIRONMENT;
        // fall through
    }
    case E_PREPARESTAGE_FACTORIES:
    {
        {
            GenericRwacFactorySpec lSpec;
            lSpec.mpSystem                      = rw::audio::core::System::GetInstance();
            lSpec.mRegistrySpec.mu32EntityCount = 128;
            lSpec.mRegistrySpec.muDataSize      = 32384;
            mhRwacFactory = GenericRwacFactory::Create(GetEnvironment(), lSpec);
            CGS_ASSERT_AT(mhRwacFactory, "mhRwacFactory", CGS_ARTIST_PLAYBACK_MODULE_CPP, 196);
        }
        {
            AemsFactorySpec lSpec;
            lSpec.mhRwacFactory                 = mhRwacFactory;
            lSpec.mRegistrySpec.mu32EntityCount = 128;
            lSpec.mRegistrySpec.muDataSize      = 32384;
            mhAemsFactory = AemsFactory::Create(GetEnvironment(), lSpec);
            CGS_ASSERT_AT(mhAemsFactory, "mhAemsFactory", CGS_ARTIST_PLAYBACK_MODULE_CPP, 207);
        }
        {
            SplicerFactorySpec lSpec;
            lSpec.mhRwacFactory                 = mhRwacFactory;
            lSpec.mRegistrySpec.mu32EntityCount = 128;
            lSpec.mRegistrySpec.muDataSize      = 32384;
            mhSplicerFactory = SplicerFactory::Create(GetEnvironment(), lSpec);
            CGS_ASSERT_AT(mhSplicerFactory, "mhSplicerFactory", CGS_ARTIST_PLAYBACK_MODULE_CPP, 219);
        }

        rw::audio::core::SndPlayer1_CgsStreamMod::SetStreamProvider(static_cast<IStreamProvider*>(this));

        // The stream buffers come out of the caller's linear heap, or out of the main allocator without one.
        if (lpStreamLinearMalloc)
        {
            lpStreamLinearMalloc->SetAlignment(16);
            muStreamBufferSize          = lpStreamLinearMalloc->GetSize() / SKU_NUMBER_OF_STREAM_BUFFERS;
            muStreamNumBlocks           = 2;
            mbStreamsUsingMainAllocator = false;
        }
        else
        {
            muStreamBufferSize          = 0x20000;
            muStreamNumBlocks           = 4;
            mbStreamsUsingMainAllocator = true;
        }

        for (s32 lIndex = 0; lIndex < SKU_NUMBER_OF_STREAM_BUFFERS; ++lIndex)
        {
            void* lpvStreamBuffer;
            if (mbStreamsUsingMainAllocator)
                lpvStreamBuffer = lpAllocator->AllocateMemoryResource(muStreamBufferSize, 16,
                                                                      "SndPlayer1_CgsStreamMod Stream Buffer");
            else
                lpvStreamBuffer = lpStreamLinearMalloc->Malloc(muStreamBufferSize);
            maStreamBuffers[lIndex].Prepare(lpvStreamBuffer);
        }

        CpuMonitors& lMonitors = GetEnvironment().GetCpuMonitors();
        lMonitors.miModule = CgsDev::PerfMonCpu::AddMonitor(
            "Playback", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miEnvironmentUpdate = CgsDev::PerfMonCpu::AddMonitor(
            " Environment", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miAemsFactoryUpdate = CgsDev::PerfMonCpu::AddMonitor(
            "  Aems factory", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miRwacFactoryUpdate = CgsDev::PerfMonCpu::AddMonitor(
            "  Rwac factory", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miSplicerFactoryUpdate = CgsDev::PerfMonCpu::AddMonitor(
            "  Splicer factory", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miContentUpdate = CgsDev::PerfMonCpu::AddMonitor(
            "  Content update", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miVoiceUpdate = CgsDev::PerfMonCpu::AddMonitor(
            "  Voice update", static_cast<CgsDev::PerfMonCpuPage>(14), false, 1.0f, true);
        lMonitors.miAemsFactoryUpdate2 = CgsDev::PerfMonCpu::AddMonitor(
            "Aems Update", static_cast<CgsDev::PerfMonCpuPage>(19), false, 1.0f, true);

        mePrepareStage++;   // the raw bump with the .h:500 bound assert (inlined op++)
        meReleaseStage = E_RELEASESTAGE_FACTORIES;
        // fall through
    }
    case E_PREPARESTAGE_DONE:
        meReleaseStage = E_RELEASESTAGE_START;
        return true;
    default:
        CGS_FAIL_AT("Invalid Prepare Stage", CGS_ARTIST_PLAYBACK_MODULE_CPP, 283);
        return false;
    }
}

// ---------------------------------------------------------------------------
// Module::Release  @ 0x826C0FB8  (the release COUNTDOWN machine, run forward
// from meReleaseStage; each rung bumps the cursor via the @0x82681CD0 operator)
// ---------------------------------------------------------------------------
bool Module::Release()
{
    rw::IResourceAllocator* lpMainAllocator = 0;

    switch (meReleaseStage)
    {
    case 0:
        meReleaseStage++;
        // fall through
    case 1:
        // Free the string-table chain through the environment allocator's DoFree
        // (each chunk wrapped as a {ptr, 0 x4} resource -- the wave-3 dispose idiom).
        while (mpStringTable)
        {
            StringTable* lpStringTable = mpStringTable->mpNext;
            GetEnvironment().Free(mpStringTable);
            mpStringTable = lpStringTable;
        }
        meReleaseStage++;
        // fall through
    case 2:
        // The AEMS handle releases through the sample-player factory interface.
        mhRwacFactory    = Handle<GenericRwacFactory>();
        mhAemsFactory    = Handle<AemsFactory>();
        mhSplicerFactory = Handle<SplicerFactory>();
        meReleaseStage++;
        // fall through
    case 3:
        // Snapshot the main allocator BEFORE dropping the environment handle (the
        // stream-buffer frees below need it once the environment is gone).
        lpMainAllocator = GetEnvironment().GetAllocator();
        mhEnvironment = Handle<Environment>();
        meReleaseStage++;
        // fall through
    case 4:
        for (s32 lIndex = 0; lIndex < 3; ++lIndex)
        {
            void* lpvStreamBuffer = maStreamBuffers[lIndex].mpBuffer;
            maStreamBuffers[lIndex].mReadStream = static_cast<CgsFileSystem::StreamDeviceDiskRead*>(0);   // the console +8 word zero
            maStreamBuffers[lIndex].mpBuffer = 0;
            if (mbStreamsUsingMainAllocator)
            {
                CGS_ASSERT_AT(lpMainAllocator != 0, "lpMainAllocator", CGS_ARTIST_PLAYBACK_MODULE_CPP, 359);
                lpMainAllocator->FreeMemoryResource(lpvStreamBuffer);
            }
        }
        meReleaseStage++;   // the inlined @0x82681CD0 bump (bound assert inside)
        // fall through
    case 5:
        if (!mDeferredResourceRequestQueue.Release())
            return false;
        if (!mResourceReceiverQueue.Release())
            return false;
        if (!CgsModule::ModuleSingleBuffered::Release())
            return false;
        meReleaseStage++;
        // fall through
    case E_RELEASESTAGE_DONE:
        mePrepareStage = E_PREPARESTAGE_START;
        return true;
    default:
        CGS_FAIL_AT("Invalid Release Stage", CGS_ARTIST_PLAYBACK_MODULE_CPP, 402);
        return false;
    }
}

// ---------------------------------------------------------------------------
// Module::Destruct  @ 0x826C1268
// ---------------------------------------------------------------------------
void Module::Destruct()
{
    mDeferredResourceRequestQueue.Destruct();
    mResourceReceiverQueue.Clear();
    CgsModule::ModuleSingleBuffered::Destruct();
}

// ---------------------------------------------------------------------------
// Module::GetEnvironment  @ 0x82694130
// Asserts the environment handle is non-null (CgsHandle.h:305 -> "mpObject") then
// returns the owned Environment pointer.
// ---------------------------------------------------------------------------
Environment& Module::GetEnvironment()
{
    // DWARF: Environment& GetEnvironment(); the assert is Handle::operator*'s (CgsHandle.h:305).
    return *mhEnvironment;
}

// ---------------------------------------------------------------------------
// Module::DumpRegistries  @ 0x82694188
// Dumps the registries owned by the environment, the RWAC factory and the AEMS
// factory in turn. Each owning object is asserted non-null ("mpObject") and each
// registry pointer is asserted non-null ("mpRegistry") before the dump.
//
// X360 member reads: a1[2198] = mhEnvironment (env, registry @ env+0x4C),
// a1[2199] = mhRwacFactory (factory, registry @ +0x401C),
// a1[2200] = mhAemsFactory (factory, registry @ +0x60).
// ---------------------------------------------------------------------------
void Module::DumpRegistries()
{
    GetEnvironment().GetRegistry().Dump();
    mhRwacFactory->GetRegistry().Dump();
    mhAemsFactory->GetRegistry().Dump();
}

// ---------------------------------------------------------------------------
// Module::ImportStringTable  @ 0x826AD6B0
//
// Imports a CSIS string-table resource: if the resource has a populated string
// region, allocate an environment-owned chunk of (size + 4) bytes, push it onto the
// mpStringTableHead list, copy the string bytes in, then walk every NUL-terminated
// string in the copied region and intern it via Name::MakeHash.
//
// The resource layout the asm reads (a2 = lpStringTableResource):
//   a2[4]            (+0x10) -- "has string region" flag (the outer `if`)
//   a2[5]            (+0x14) -- end pointer of the string region (v4)
//   a2[1], a2[2]     (+0x04, +0x08) -- count and byte-offset used to compute the
//                      start pointer:  start = &a2[a2[1] + 7] + a2[2]
//                      i.e. base = (const char*)a2 + (a2[1] + 7) * 4 + a2[2]
//   size = end - start  (v6, the byte length to copy)
// ---------------------------------------------------------------------------
// Module::AttachVoice  @ 0x826D7D80  (DWARF h:345)
// Attaches lphContent to the named slot lu32SlotName on lphVoice (the real
// Voice::Attach(Name, Handle<Content>&) -- the u32 the asm builds on the stack and
// passes by reference IS the interned slot Name), then releases the transient
// references held by both handles (the X360 drops a ref on each owned object).
// ---------------------------------------------------------------------------
void Module::AttachVoice(Handle<Voice> lhVoice, Handle<Content> lhContent, u32 lu32SlotName)
{
    CGS_ASSERT_AT(lhVoice, "lhVoice", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1128);
    CGS_ASSERT_AT(lhContent, "lhContent", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1129);

    const Name lSlotName(static_cast<uintptr_t>(lu32SlotName));
    const bool lbAttached = lhVoice->Attach(lSlotName, lhContent);
    CGS_ASSERT_AT(lbAttached, "lhVoice->Attach(lSlotName, lhContent)", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1130);
    // The by-value handles release their references as they are destroyed
    // (ARTIST 0x826D7E58..0x826D7E74).
}

// ---------------------------------------------------------------------------
// Module::ConnectVoice  @ 0x826C14E0
// Resolves the submix voice for lu32SubmixId out of the environment, takes a
// reference on it, connects lphVoice's send lu32SendName to it, then releases the
// transient references.
// ---------------------------------------------------------------------------
void Module::ConnectVoice(Handle<Voice> lhVoice, u32 lu32SendName, u32 lu32SubmixId)
{
    // GetVoice (the IDA-truncated `GetV`, DWARF h:289) returns a temporary
    // Handle<Voice> (ARTIST var_80); its object is copied into the SubmixVoice handle
    // through the CgsHandle.h:239 view (one reference, 0x826C1548), then the temporary
    // is destroyed (0x826C155C).
    Handle<SubmixVoice> lhSubmixVoice = GetEnvironment().GetVoice(lu32SubmixId);

    CGS_ASSERT_AT(lhVoice, "lhVoice", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1151);
    CGS_ASSERT_STREAM_AT(lhSubmixVoice, "Submix ID: " << lu32SubmixId,
                         CGS_ARTIST_PLAYBACK_MODULE_CPP, 1152);

    // The real Voice::Connect(Name, Handle<SubmixVoice>&) @0x826ACC90.
    Name lSendName(static_cast<uintptr_t>(lu32SendName));
    const bool lbConnected = lhVoice->Connect(lSendName, lhSubmixVoice);
    CGS_ASSERT_AT(lbConnected, "lhVoice->Connect(lSendName, lhSubmixVoice)",
                  CGS_ARTIST_PLAYBACK_MODULE_CPP, 1153);
}

// ---------------------------------------------------------------------------
// Module::CreateVoice  @ 0x826D7B00  (the IDA-truncated "Module::C"; DWARF h:318,
// cpp:1022 `Handle<Voice> CreateVoice(uint32_t, uint32_t, uint32_t)`)
//
// Resolve the owning factory (by name) and the voice spec (by name) out of the
// environment, ask the factory to create the voice for the requested ident, stamp
// the ident, hand the reserved init-submix ident's voice to the Snd9 hack, and
// return the voice. Any failure streams the spec name into the assert and returns
// an empty handle. The handles' constructors and destructors carry every reference
// (ARTIST: the out-of-line Handle<Factory>/<Voice>::operator-> at 0x826D7BF4 /
// 0x826D7C14, the copy into HACK_SetSnd9InitSubmix's by-value parameter at
// 0x826D7C54, the returned copy at 0x826D7C78, then lhVoice's and lhFactory's
// releases).
// ---------------------------------------------------------------------------
Handle<Voice> Module::CreateVoice(u32 lu32Ident, u32 lu32FactoryName, u32 lu32VoiceSpecName)
{
    Handle<Factory> lhFactory = GetEnvironment().GetFactory(Name(lu32FactoryName));
    if (lhFactory)
    {
        Name lVoiceSpecName(lu32VoiceSpecName);
        const VoiceSpec* lpVoiceSpec =
            GetEnvironment().GetRegistry().GetEntity<VoiceSpec>(lVoiceSpecName);
        if (lpVoiceSpec)
        {
            Handle<Voice> lhVoice;
            if (lhFactory->CreateVoice<Voice>(*lpVoiceSpec, lhVoice, lu32Ident) !=
                static_cast<u32>(-1))
            {
                // The `*(voice+12) = ident` store: Voice::SetIdent (DWARF CgsVoice.h:567).
                lhVoice->SetIdent(lu32Ident);

                if (lu32Ident == KU_INIT_SND9_SUBMIX_IDENT)
                {
                    CGS_ASSERT_AT(GenericRwacFactory::SK_NAME == Name(lu32FactoryName),
                                  "GenericRwacFactory::SK_NAME == lFactoryName",
                                  CGS_ARTIST_PLAYBACK_MODULE_CPP, 1051);
                    ::HACK_SetSnd9InitSubmix(lhVoice);
                }
                return lhVoice;
            }
        }
    }

    CGS_FAIL_STREAM_AT("E_COMMAND_VOICE_CREATE failed: VoiceSpec"
                           << Name(lu32VoiceSpecName) << "\n",
                       CGS_ARTIST_PLAYBACK_MODULE_CPP, 1063);
    return Handle<Voice>();
}

// ---------------------------------------------------------------------------
// Module::CreateContent  @ 0x826C12A8  (DWARF h:327, cpp:1075 `Handle<Content>
// CreateContent(uint32_t, uint32_t, uint32_t)`)
//
// The content mirror of CreateVoice: resolve the owning factory (by class name) and
// the ContentSpec (by name), ask the factory to create the content, wire the
// created content's ident (+0x10 mIdent) and owner interface (+0x14 mpLoadService,
// the IContentLoadService base at this+0x22C when non-null), and return it.
// ---------------------------------------------------------------------------
Handle<Content> Module::CreateContent(u32 lu32Ident, u32 lu32ContentClassName,
                                      u32 lu32ContentSpecName)
{
    Handle<Factory> lhFactory = GetEnvironment().GetFactory(Name(lu32ContentClassName));
    if (lhFactory)
    {
        Name lContentSpecName(lu32ContentSpecName);
        const ContentSpec* lpContentSpec =
            GetEnvironment().GetRegistry().GetEntity<ContentSpec>(lContentSpecName);
        if (lpContentSpec)
        {
            Handle<Content> lhContent;
            if (lhFactory->CreateContent(*lpContentSpec, lhContent, lu32Ident) !=
                static_cast<u32>(-1))
            {
                lhContent->mIdent = lu32Ident;                                       // Content +0x10
                lhContent->SetLoadService(static_cast<IContentLoadService*>(this));  // Content +0x14
                return lhContent;
            }
        }
    }

    CGS_FAIL_STREAM_AT("E_COMMAND_CONTENT_CREATE failed with content spec "
                           << Name(lu32ContentSpecName) << "\n",
                       CGS_ARTIST_PLAYBACK_MODULE_CPP, 1108);
    return Handle<Content>();
}


// ---------------------------------------------------------------------------
// Module::Update  @ 0x826E9700  (bodied 2026-08-25, faithful-audio-engine
// phase B4 -- the per-frame pump)
//
// Console offsets, all closed by name: env handle +0x2258 (each read re-guarded
// through the CgsHandle.h:305 assert == GetEnvironment()), the env's
// miModule/miEnvironmentUpdate monitors (env+8/+16), buffers +0x2250/+0x2254,
// the output queue Clear + freed-count zero (== OutputBuffer::Clear), the
// deferred-queue drain (Append<1024,16> into the 4096 queue) + stream tick
// under mStreamMutex, the receiver drain, then Environment::Update(+0x2700
// mf32TimeStep).
// ---------------------------------------------------------------------------
void Module::Update(Io::InputBuffer* apInputBuffer, Io::OutputBuffer* apOutputBuffer)
{
    CgsDev::PerfMonCpu::StartMonitor(GetEnvironment().GetCpuMonitors().miModule);

    mpInputBuffer  = apInputBuffer;
    mpOutputBuffer = apOutputBuffer;
    apInputBuffer->LockForRead();
    apOutputBuffer->LockForWrite();

    apOutputBuffer->Clear();   // queue Clear + freed-array count zero (the console inline)

    mStreamMutex.Lock();
    apOutputBuffer->GetResourceRequestQueue().Append(mDeferredResourceRequestQueue);
    mDeferredResourceRequestQueue.Clear();
    UpdateStreamBuffers(apOutputBuffer->GetStreamBuffersFreed());
    mStreamMutex.Unlock();

    apInputBuffer->UnlockForRead();

    ProcessResourceReceiverQueue();

    CgsDev::PerfMonCpu::StartMonitor(GetEnvironment().GetCpuMonitors().miEnvironmentUpdate);
    GetEnvironment().Update(mf32TimeStep);
    CgsDev::PerfMonCpu::StopMonitor(GetEnvironment().GetCpuMonitors().miEnvironmentUpdate);

    apOutputBuffer->UnlockForWrite();
    mpInputBuffer  = 0;
    mpOutputBuffer = 0;

    CgsDev::PerfMonCpu::StopMonitor(GetEnvironment().GetCpuMonitors().miModule);
}

// ---------------------------------------------------------------------------
// Module::ProcessResourceReceiverQueue  @ 0x826A25C0  (bodied phase B4)
//
// Drain mResourceReceiverQueue (see the header note per arm), then Clear it.
// The stream arms run under the RWAC system lock + the stream mutex, exactly
// bracketing the console's Lock/Unlock pairs.
// ---------------------------------------------------------------------------
void Module::ProcessResourceReceiverQueue()
{
    const CgsModule::Event* lpEvent;   // :581
    s32 li32EventType;                 // :582
    s32 li32EventSize;                 // :583
    li32EventType = mResourceReceiverQueue.GetFirstEvent(&lpEvent, &li32EventSize);
    while (lpEvent)
    {
        switch (li32EventType)                                                                                // :588
        {
        case 4:
        {
            const CgsResource::Events::AcquireResourceResponse* lpResponse =                                  // :592
                static_cast<const CgsResource::Events::AcquireResourceResponse*>(lpEvent);
            // The request carries the caller's resource pointer in the event id (ARTIST 0x826A2880).
            *reinterpret_cast<CgsResource::ResourcePtr<CgsResource::BinaryFileResource>*>(
                static_cast<uintptr_t>(static_cast<u32>(lpResponse->GetEventId()))) = lpResponse->GetHandle();
            CGS_ASSERT_AT(lpResponse->GetHandle().GetResource()->GetMemoryResource(),
                          "lpResponse->GetHandle().GetResource()->GetMemoryResource()", CGS_ARTIST_PLAYBACK_MODULE_CPP, 598);
            break;
        }

        case 16:
        {
            const CgsResource::Events::OpenReadStreamResponse* lpResponse =                                   // :605
                static_cast<const CgsResource::Events::OpenReadStreamResponse*>(lpEvent);
            RwacLock lLock(0);                                                                                // :607
            EA::Thread::AutoMutex lAutoMutex(mStreamMutex);                                                   // :608
            s32 liIndex = lpResponse->GetEventId();                                                           // :610
            CGS_ASSERT_AT((liIndex >= 0) && (liIndex < SKU_NUMBER_OF_STREAM_BUFFERS),
                          "( liIndex >= 0 ) && ( liIndex < SKU_NUMBER_OF_STREAM_BUFFERS )", CGS_ARTIST_PLAYBACK_MODULE_CPP, 611);
            maStreamBuffers[liIndex].SetReadStream(lpResponse->GetStream());                                  // :614
            maStreamBuffers[liIndex].SetStatus(StreamBuffer::E_STREAM_OPEN);
            break;
        }

        case 18:
        {
            const CgsResource::Events::CloseReadStreamResponse* lpResponse =                                  // :625
                static_cast<const CgsResource::Events::CloseReadStreamResponse*>(lpEvent);
            RwacLock lLock(0);                                                                                // :627
            EA::Thread::AutoMutex lAutoMutex(mStreamMutex);                                                   // :628
            s32 lIndex = lpResponse->GetEventId();                                                            // :630
            CGS_ASSERT_AT((lIndex >= 0) && (lIndex < SKU_NUMBER_OF_STREAM_BUFFERS),
                          "( lIndex >= 0 ) && ( lIndex < SKU_NUMBER_OF_STREAM_BUFFERS )", CGS_ARTIST_PLAYBACK_MODULE_CPP, 632);
            CGS_ASSERT_AT(StreamBuffer::E_WAITING_FOR_CLOSE == maStreamBuffers[lIndex].GetStatus(),
                          "StreamBuffer::E_WAITING_FOR_CLOSE == mStreamBuffers[ lIndex ].GetStatus()", CGS_ARTIST_PLAYBACK_MODULE_CPP, 633);
            maStreamBuffers[lIndex].SetStatus(StreamBuffer::E_WAITING_GRACE_PERIOD);
            CgsCore::MemSet(maStreamBuffers[lIndex].GetBuffer(), 0xF0, muStreamBufferSize);
            break;
        }

        default:
            CGS_FAIL_STREAM_AT("Unanticiapated Resource Response. Eek.\n", CGS_ARTIST_PLAYBACK_MODULE_CPP, 652);
            break;
        }
        li32EventType = mResourceReceiverQueue.GetNextEvent(lpEvent, &lpEvent, &li32EventSize);
    }
    mResourceReceiverQueue.Clear();
}

// StreamBuffer::ReleaseBuffer: PS3 line table CgsSoundPlaybackModule.cpp:1339..1343; inlined into
// Module::UpdateStreamBuffers (0x826A2B20..0x826A2B38). The buffer itself stays.
void Module::StreamBuffer::ReleaseBuffer()
{
    mReadStream.Construct(0);
    mBufferStatus    = E_FREE_BUFFER;
    mfGraceWaitTime  = 0.0f;
    mVoiceId         = 0;
    mbQueuedForClose = false;
}

// ---------------------------------------------------------------------------
// Module::UpdateStreamBuffers  @ 0x826A28E8  (bodied phase B4; caller holds
// mStreamMutex)
//
// Per record: a queued close on a now-open stream re-dispatches the virtual
// DoCloseStream (the console `vtbl+4` on the +0x228 IStreamProvider sub-object);
// an E_WAITING_GRACE_PERIOD record accumulates mf32TimeStep, stomp-scans its
// 0xF0-scrubbed buffer (assert "STOMP OCCURRED" -- the console streams the
// time and the buffer index), and after the first tick appends its voice
// id to the freed list and resets to E_FREE_BUFFER (mpBuffer kept).
// ---------------------------------------------------------------------------
void Module::UpdateStreamBuffers(Io::OutputBuffer::FreedBuffersArray& lFreedBufferArray)
{
    for (s32 liCount = 0; liCount < static_cast<s32>(SKU_NUMBER_OF_STREAM_BUFFERS); ++liCount)
    {
        if (maStreamBuffers[liCount].GetQueuedForClose() &&
            maStreamBuffers[liCount].GetStatus() == StreamBuffer::E_STREAM_OPEN)
        {
            DoCloseStream(&maStreamBuffers[liCount].GetReadStream());
        }

        if (maStreamBuffers[liCount].GetStatus() == StreamBuffer::E_WAITING_GRACE_PERIOD)
        {
            maStreamBuffers[liCount].mfGraceWaitTime += mf32TimeStep;

            u8* lpu8Memory = static_cast<u8*>(maStreamBuffers[liCount].GetBuffer());
            bool lbStompOccurred = false;
            for (u32 lu32Offset = 0; lu32Offset < muStreamBufferSize; ++lu32Offset)
            {
                if (lpu8Memory[lu32Offset] != 0xF0u)
                    lbStompOccurred = true;
            }
            CGS_ASSERT_STREAM_AT(!lbStompOccurred, "****[" << mf32TotalTime << "] STOMP OCCURRED: " << liCount << "\n",
                                 CGS_ARTIST_FILE_CGSSOUNDPLAYBACKMODULE_CPP, 1395);

            if (maStreamBuffers[liCount].mfGraceWaitTime > KF_GRACE_WAIT_PERIOD_FOR_STREAMS)
            {
                lFreedBufferArray.Append(maStreamBuffers[liCount].GetVoiceId());
                maStreamBuffers[liCount].ReleaseBuffer();
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Module::FindStreamBuffer  @ 0x82689CE0  (bodied phase B4)
//   index = (lpReadStream - &maStreamBuffers[0].mReadStream) / record; -1 when
//   the pointer is not one of the 3 records' mReadStream members.
// ---------------------------------------------------------------------------
s32 Module::FindStreamBuffer(const CgsFileSystem::ReadStream* lpReadStream)
{
    // ARTIST assertion at 0x82689D0C.
    CGS_ASSERT_AT(lpReadStream != 0,
        "0 != lpReadStream",
        "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.cpp", 1426);

    for (s32 li = 0; li < static_cast<s32>(SKU_NUMBER_OF_STREAM_BUFFERS); ++li)
    {
        if (&maStreamBuffers[li].mReadStream == lpReadStream)  // FAKEMATCH: ARTIST compares the member first.
            return li;
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Module::DoServiceContentLoadRequest  @ 0x826F9F88  (the IContentLoadService
// override; bodied phase B4)
//
// RESOURCE_MODULE loads only: assert the user data (cpp:1171), hash the content
// name, and post the AcquireResourceRequest {&mResourceReceiverQueue, lpUserData
// in the event-id word, mi32PoolId, hash64} as event type 4 into the attached
// output buffer's request queue. The console widens the 32-bit hash into the
// trailing 64-bit id slot.
// ---------------------------------------------------------------------------
bool Module::DoServiceContentLoadRequest(u32 lu32Ident, EContentLoadMethod leMethod,
                                         const char* lpcName, void* lpUserData)
{
    if (leMethod == E_CONTENT_LOAD_RESOURCE_MODULE)
    {
        CGS_ASSERT_AT(lpUserData != 0, "lpUserData", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1171);

        CgsResource::Events::AcquireResourceRequest lRequest;
        lRequest.Construct(&mResourceReceiverQueue, reinterpret_cast<s32>(lpUserData), mi32PoolId, lpcName);
        return mpOutputBuffer->GetResourceRequestQueue().AcquireResource(lRequest);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Module::DoOpenStream  @ 0x826FA020  (the IStreamProvider override; bodied
// phase B4 -- see the header note for the full contract)
// ---------------------------------------------------------------------------
CgsFileSystem::ReadStream* Module::DoOpenStream(IStreamProvider::StreamSpec& lrSpec)
{
    // DWARF BrnSoundUnity locals: lRequest (cpp:1202), lAutoMutex (cpp:1203, the scoped
    // stream lock), liBufferToUse / liCount, lHandle (cpp:1226).
    CgsResource::Events::OpenReadStreamRequest lRequest;
    EA::Thread::AutoMutex lAutoMutex(mStreamMutex);

    // First free record.
    s32 liBufferToUse = -1;
    s32 liCount;
    for (liCount = 0; liCount < static_cast<s32>(SKU_NUMBER_OF_STREAM_BUFFERS); ++liCount)
    {
        if (maStreamBuffers[liCount].GetStatus() == StreamBuffer::E_FREE_BUFFER)
        {
            liBufferToUse = liCount;
            break;
        }
    }
    if (liBufferToUse == -1)
    {
        CGS_FAIL_STREAM_AT("We've run out of Audio Stream Buffers.", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1219);
        return 0;
    }

    // Resolve the requesting plug-in's owning voice out of the environment.
    Handle<Voice> lHandle =
        GetEnvironment().GetRwacVoiceByPlugin(lrSpec.mpPlugin);
    CGS_ASSERT_AT(lHandle.GetObject() != 0, "lHandle", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1227);

    // Seed the record and hand the carve buffer back through the spec.
    maStreamBuffers[liBufferToUse].AquireBuffer(lHandle->GetIdent());
    *lrSpec.mppvBuffer = maStreamBuffers[liBufferToUse].GetBuffer();

    // Build + post the open request (event type 16) into the deferred queue.
    lRequest.Construct(&mResourceReceiverQueue, liBufferToUse, lrSpec.mpFilename, *lrSpec.mppvBuffer,
                       muStreamBufferSize, muStreamNumBlocks, lrSpec.mi32PriorityLow,
                       lrSpec.mi32PriorityHigh, false);

    if (!mDeferredResourceRequestQueue.OpenReadStream(lRequest))
    {
        CGS_FAIL_AT("mDeferredResourceRequestQueue.OpenReadStream( lRequest )", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1240);
    }

    // lHandle releases the voice, then lAutoMutex unlocks (ARTIST 0x826FA250..0x826FA2A8).
    return &maStreamBuffers[liBufferToUse].GetReadStream();
}

// DWARF CgsSoundPlaybackModule.h:414 (StreamBuffer::AquireBuffer; ARTIST has no out-of-line copy, DoOpenStream inlines
// it: 0x826FA1BC..0x826FA1CC): hand a free record out to a voice.
void Module::StreamBuffer::AquireBuffer(Ident lVoiceId)
{
    mfGraceWaitTime  = 0.0f;
    mReadStream.Construct(0);   // DWARF's AquireBuffer call list: ReadStream::Construct
    mBufferStatus    = E_USING_BUFFER;
    mVoiceId         = lVoiceId;
    mbQueuedForClose = false;
}

// ---------------------------------------------------------------------------
// Module::DoCloseStream  @ 0x826FA2B8  (the IStreamProvider override; bodied
// phase B4 -- see the header note for the full contract)
// ---------------------------------------------------------------------------
void Module::DoCloseStream(const CgsFileSystem::ReadStream* lpReadStream)
{
    mStreamMutex.Lock();

    const s32 lIndex = FindStreamBuffer(lpReadStream);
    CGS_ASSERT_STREAM_AT(lIndex != -1, "Can't Find this Stream Index", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1262);

    if (maStreamBuffers[lIndex].GetStatus() != StreamBuffer::E_STREAM_OPEN)
    {
        CGS_ASSERT_AT(maStreamBuffers[lIndex].GetStatus() == StreamBuffer::E_USING_BUFFER,
                      "StreamBuffer::E_USING_BUFFER == mStreamBuffers[ lIndex ].GetStatus()",
                      CGS_ARTIST_PLAYBACK_MODULE_CPP, 1268);
        StreamBuffer& lrBuffer = maStreamBuffers[lIndex];
        lrBuffer.SetQueuedForClose();
    }
    else
    {
        CgsResource::Events::CloseReadStreamRequest lRequest;
        lRequest.Construct(&mResourceReceiverQueue, lIndex, maStreamBuffers[lIndex].GetReadStream());
        CGS_ASSERT_AT(mDeferredResourceRequestQueue.CloseReadStream(lRequest),
                      "mDeferredResourceRequestQueue.CloseReadStream( lRequest )", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1278);
        maStreamBuffers[lIndex].SetStatus(StreamBuffer::E_WAITING_FOR_CLOSE);
    }

    mStreamMutex.Unlock();
}

// StreamBuffer::Construct: the statement order the PS3 line table gives the definition
// (CgsSoundPlaybackModule.cpp:1291..1296: ReadStream, status, buffer, grace time, voice id, close flag);
// ARTIST's three inlined copies in Module::Construct 0x826C0EC0 store in that order.
void Module::StreamBuffer::Construct()
{
    mReadStream.Construct(0);
    mBufferStatus    = E_FREE_BUFFER;
    mpBuffer         = 0;
    mfGraceWaitTime  = 0.0f;
    mVoiceId         = 0;
    mbQueuedForClose = false;
}

// DWARF CgsSoundPlaybackModule.cpp:1301 (its assert is ARTIST's line 1303, 0x826E9508); inlined into Module::Prepare.
bool Module::StreamBuffer::Prepare(void* lpBuffer)
{
    CGS_ASSERT_AT(lpBuffer != 0, "lpBuffer", CGS_ARTIST_PLAYBACK_MODULE_CPP, 1303);
    mpBuffer      = lpBuffer;
    mBufferStatus = E_FREE_BUFFER;
    return true;
}

// ---------------------------------------------------------------------------
// operator++(Module::EPrepareStage&, int)  @ 0x82681C70
//   old=*a1; new=old+1; *a1=new (stored UNCONDITIONALLY, before the guard);
//   assert(new <= E_PREPARESTAGE_DONE); return old. The increment applies even on the
//   assert path; the return is always the saved OLD stage.
// ---------------------------------------------------------------------------
Module::EPrepareStage operator++(Module::EPrepareStage& leEnumIndex, int)
{
    const Module::EPrepareStage leOldEnumIndex = leEnumIndex;
    leEnumIndex = static_cast<Module::EPrepareStage>(static_cast<s32>(leEnumIndex) + 1);

    CGS_ASSERT_AT(leEnumIndex <= Module::E_PREPARESTAGE_DONE,
        "leEnumIndex <= Module::E_PREPARESTAGE_DONE",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.h", 500 /* ARTIST 0x82681C9C */);


    return leOldEnumIndex;
}

// ---------------------------------------------------------------------------
// operator++(Module::EReleaseStage&, int)  @ 0x82681CD0
//   Same shape as the prepare sibling: store the incremented cursor
//   UNCONDITIONALLY, assert the bound (CgsSoundPlaybackModule.h:501,
//   "leEnumIndex <= Module::E_RELEASESTAGE_DONE" == 6), return the saved OLD
//   value. Release's case-4 rung inlines this exact sequence.
// ---------------------------------------------------------------------------
Module::EReleaseStage operator++(Module::EReleaseStage& leEnumIndex, int)
{
    const Module::EReleaseStage leOldEnumIndex = leEnumIndex;
    leEnumIndex = static_cast<Module::EReleaseStage>(static_cast<s32>(leEnumIndex) + 1);

    CGS_ASSERT_AT(leEnumIndex <= Module::E_RELEASESTAGE_DONE,
        "leEnumIndex <= Module::E_RELEASESTAGE_DONE",
            "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Module/CgsSoundPlaybackModule.h", 501);

    return leOldEnumIndex;
}

} // namespace Module
} // namespace Playback
} // namespace CgsSound

#undef CGS_ARTIST_FILE_CGSSOUNDPLAYBACKMODULE_CPP
