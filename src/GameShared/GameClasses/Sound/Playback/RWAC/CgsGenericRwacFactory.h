#ifndef CGS_SOUND_PLAYBACK_RWAC_CGSGENERICRWACFACTORY_H
#define CGS_SOUND_PLAYBACK_RWAC_CGSGENERICRWACFACTORY_H

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"   // Factory base + Environment
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"  // Registry + RegistrySpec (the in-place carve)
#include "GameShared/GameClasses/Sound/Playback/CgsHandle.h"    // Handle<GenericRwacFactory>
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacCommands.h"
#include "rw/audio/core/PlugIn.h"   // rw::audio::core::System (RwacLock)

// ============================================================================
// CgsGenericRwacFactory.h  (home for RwacLock + GenericRwacFactory).
//
// Reconstructed functions homed here (AEMS-cascade wave 2026-08-28; the full
// register-level decode is progress/scratch_dossiers/aems_factory_cascade_codex.md):
//   CgsSound::Playback::RwacLock::RwacLock(System*)              @ 0x826810F8
//   GenericRwacFactory::Create(Environment&, spec)               @ 0x826C7AD0
//   GenericRwacFactory::GenericRwacFactory(Environment&, spec)   @ 0x826C17A0
//
// RwacLock is a stack RAII guard holding the RenderWare audio-core System locked for
// the lifetime of the guard (~RwacLock unlocks). A null System argument uses the
// process-wide RenderWare default.
// ============================================================================

#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "rw/audio/core/PlugIn.h"   // rw::audio::core::System (RwacLock's bodies)

namespace rw
{
namespace audio
{
namespace core
{
    class System;   // vendor home rw/audio/core/PlugIn.h (forward-declared here).

    // Engine entry: take the audio-core System lock (X360 System::Lock). Declared-only.
    void RwacSystemLock(System* apSystem);
}
}
}

namespace CgsSound
{
namespace Playback
{

struct GenericRwacVoice;
struct GenericRwacVoiceConfig;
struct GenericRwacFeatureImplementation;

// The process-wide default RWAC System (X360 off_83271928). Declared-only; bodied in
// the RWAC System singleton TU.
rw::audio::core::System* GetDefaultRwacSystem();

// CgsGenericRwacFactory.h:49 (DWARF). Scoped RAII lock on the audio-core System.
class RwacLock
{
public:
    // @ 0x826810F8. Store the System (falling back to the default when null), assert
    // one is available, and take its lock.
    RwacLock(rw::audio::core::System* apSystem)
        : mpSystem(apSystem)
    {
        if (mpSystem == 0)
        {
            mpSystem = rw::audio::core::System::GetInstance();
            CGS_ASSERT_AT(mpSystem, "mpSystem",
                "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h", 59);
        }
        mpSystem->Lock();
    }

    ~RwacLock() { mpSystem->Unlock(); }   // CgsGenericRwacFactory.h:66

private:
    rw::audio::core::System* mpSystem;   // +0x00  CgsGenericRwacFactory.h:72 (DWARF)
};

// The sizing spec Create/ctor consume (console spec words +0 mpSystem / +4
// entityCount / +8 dataBytes / +0xC stringBytes -- the by-value r5:r6 packing at
// the @0x826E92B8 Prepare build site; null mpSystem resolves to off_83271928).
struct GenericRwacFactorySpec
{
    rw::audio::core::System* mpSystem;            // +0x00
    RegistrySpec             mRegistrySpec;       // +0x04
};

// ---------------------------------------------------------------------------
// GenericRwacFactory -- the RWAC (RenderWare Audio Core) playback factory: the
// bridge between the playback Environment's factory table and the vendor
// rw::audio::core engine. Constructed into a single carve from the environment's
// allocator: [fixed head][in-place Registry header][entity slots][data][strings]
// (console fixed head 0x4020 + registry header 0x1C == the create's 0x100F-word
// term; host uses its own sizeofs, the Environment::operator-new precedent).
//
// LAYOUT (console offsets documentary; host members by NAME + SEQUENCE):
//   Factory base                      @ +0x00 (vtable/refcount/name/environment)
//   mpSystem                          @ +0x10
//   mau8CommandQueueStorage[0x4000]   @ +0x14  (the RwacCommandQueue ring payload;
//                                     the ctor does NOT touch it -- only the two
//                                     control words below are zeroed)
//   mu32CommandQueueWriteCursor       @ +0x4014 (:= 0)
//   mu32CommandQueueReadCursor        @ +0x4018 (:= 0)
//   mpRegistry                        @ +0x401C (-> the in-place Registry @ +0x4020)
// ---------------------------------------------------------------------------
class GenericRwacFactory : public Factory
{
public:
    // The interned factory name ("~GenericRwacFactory::SK_NAME~"), interned at static init.
    static const Name SK_NAME;

    // @ 0x826C7AD0. Resolve the spec's system (off_83271928 fallback + the
    // "lSpec.mpSystem" assert), size the carve (console 4*(entities+0x100F)+data+
    // strings; host sizeofs), allocate through the ENVIRONMENT's allocator with
    // the five-pair descriptor tagged "GenericRwacFactory", construct, and return
    // the handle with one explicit Acquire (the interim plain-store Handle model:
    // the create's ref becomes the stored handle's owned ref).
    // DWARF CgsGenericRwacFactory.h: the object, then its registry's header, slots, data and strings.
    static size_t GetAllocationSize(const GenericRwacFactorySpec& akrSpec)
    {
        return sizeof(GenericRwacFactory) + Registry::GetAllocationSize(akrSpec.mRegistrySpec);
    }
    static Handle<GenericRwacFactory> Create(Environment& arEnvironment,
                                             GenericRwacFactorySpec aSpec);

    // @ 0x826C17A0. Factory base (Name = the "~GenericRwacFactory::SK_NAME~"
    // intern == console dword_83008650), the member stores above, the in-place
    // Registry, then -- under the RwacLock guard -- the full plug-in/decoder
    // registration pass (the 25 RegisterPlugInRunTime calls + the standard
    // decoder set; see the .cpp).
    GenericRwacFactory(Environment& arEnvironment, const GenericRwacFactorySpec& akrSpec);
    virtual ~GenericRwacFactory();

    Registry& GetRegistry()
    {
        CGS_ASSERT_AT(mpRegistry, "mpRegistry",
                      "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h", 926);
        return *mpRegistry;
    }
    rw::audio::core::System* GetSystem() const { return mpSystem; }
    RwacCommandQueue& GetCommandQueue() { return mCommandQueue; }

    // @0x826C1AE8. Resolve serialized plug-in handles, then merge the registry.
    void AddRegistry(Registry& arRegistry);

protected:
    virtual bool DoCreateVoice(const VoiceSpec& akrSpec,
                               Handle<Voice>& arHandleOut,
                               u32 au32Ident);
    virtual bool DoCreateContent(const ContentSpec& akrSpec,
                                 Handle<Content>& arHandleOut,
                                 u32 au32Ident);
    virtual void DoUpdate(f32 af32DeltaTime);

private:
    friend struct GenericRwacVoice;

    GenericRwacVoiceConfig* SetupConfig(const VoiceSpec& akrSpec,
                                        Voice& arBaseVoice,
                                        GenericRwacVoice& arVoiceOut);
    static const uintptr_t SKU_COMMAND_SIZE = 16;   // DWARF CgsGenericRwacFactory.h:851
    void HandlePluginEvent(uintptr_t luCommandSize, uintptr_t* lauCommandBuffer);
    const GenericRwacFeatureImplementation& GetFeatureImplementation(Name aName);

    // DWARF CgsGenericRwacFactory.h:949 (private member template; locals lhVoice :951,
    // lBaseVoice :958). ARTIST instances 0x826EB528 (PlayerVoice), 0x826EB5F0 (SubmixVoice),
    // 0x826EB6B8 (MasterVoice): the FactoryNew<T> handle assigned into lhVoice; inside the
    // validity test (the operator-> / operator* asserts fold away) the RWAC instance is
    // created on the voice's GenericRwacVoice half; the live handle is returned on success,
    // an empty one otherwise.
    template <class T>
    Handle<T> CreateVoiceInternal(const VoiceSpec& lVoiceSpec, uint32_t luiIdent)
    {
        Handle<T> lhVoice;
        lhVoice = FactoryNew<T>(lVoiceSpec, luiIdent);
        if (lhVoice)
        {
            Voice& lBaseVoice = *lhVoice;
            if (lhVoice->CreateVoiceInstance(lVoiceSpec, lBaseVoice, *this,
                                             lhVoice->GetSubmixAddress()))
            {
                return lhVoice;
            }
        }
        return Handle<T>();
    }

    rw::audio::core::System* mpSystem;                    // console +0x10
    RwacCommandQueue mCommandQueue;                       // console +0x14
    Registry* mpRegistry;                                 // console +0x401C
};

} // namespace Playback
} // namespace CgsSound

// CgsGenericRwacFactory.cpp:89. Record the submix the Snd9 system initialises onto (its
// submix plug-in slot); the handle's reference is released on return.
void HACK_SetSnd9InitSubmix(CgsSound::Playback::Handle<CgsSound::Playback::SubmixVoice> ahSubmix);

#ifndef CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE
#define CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Rwac/CgsGenericRwacFactory.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsSound { namespace Playback {
// @ 0x826C7AD0. The console lowers the 16-byte spec BY VALUE in r5:r6 (unlike the
// AEMS/Splicer ref-spec creates); the hidden return-storage handle receives the
// object pointer + one explicit refcount increment (+0x04 -- the Factory-at-offset-
// zero Object count).
inline Handle<GenericRwacFactory> GenericRwacFactory::Create(Environment& arEnvironment,
                                                      GenericRwacFactorySpec aSpec)
{
    // Null-system resolution: System::GetInstance() (0x83271928), asserted (console "lSpec.mpSystem",
    // CgsGenericRwacFactory.h:906).
    if (aSpec.mpSystem == 0)
    {
        aSpec.mpSystem = rw::audio::core::System::GetInstance();
        CGS_ASSERT_AT(aSpec.mpSystem != 0, "lSpec.mpSystem", CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE, 906);
    }

    void* lpvMem = arEnvironment.Allocate(static_cast<u32>(GetAllocationSize(aSpec)), 4, "GenericRwacFactory");   // DWARF h:909
    return Handle<GenericRwacFactory>(::new (lpvMem) GenericRwacFactory(arEnvironment, aSpec));
}

// CgsGenericRwacFactory.h. Look the feature implementation up in the factory
// registry by name; a miss fires the streamed "Rwac Factory: Can't find
// implementation for <name>" assert (CgsGenericRwacFactory.h).
inline const GenericRwacFeatureImplementation&
GenericRwacFactory::GetFeatureImplementation(Name aName)
{
    const GenericRwacFeatureImplementation* lpImplementation =
        mpRegistry->GetEntity<GenericRwacFeatureImplementation>(aName);
    CGS_ASSERT_STREAM_AT(lpImplementation != 0, "Rwac Factory: Can't find implementation for " << aName << "\n",
                         CGS_ARTIST_CGSGENERICRWACFACTORY_H_FILE, 939);
    return *lpImplementation;
}
}}

#endif // CGS_SOUND_PLAYBACK_RWAC_CGSGENERICRWACFACTORY_H
