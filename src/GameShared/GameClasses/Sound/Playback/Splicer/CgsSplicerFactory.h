#ifndef CGS_SOUND_PLAYBACK_SPLICER_CGSSPLICERFACTORY_H
#define CGS_SOUND_PLAYBACK_SPLICER_CGSSPLICERFACTORY_H

#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/CgsFactory.h"   // Factory (base)
#include "GameShared/GameClasses/Sound/Playback/RWAC/CgsGenericRwacFactory.h"  // GenericRwacFactory (complete: the member handle's destructor releases it)
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"  // Registry
#include "GameShared/GameClasses/Sound/Playback/CgsHandle.h"    // Handle<GenericRwacFactory>

struct SpliceManager;

// ============================================================================
// CgsSplicerFactory.h  (MINIMAL home for the SplicerFactory destructor TU).
//
//   CgsSound::Playback::SplicerFactory::`scalar deleting destructor'  @ 0x826DB0E0
//
// DWARF (CgsSplicerFactory.h:58): SplicerFactory : public Factory, with three
// trivially-destructible members. The class destructor body is empty -- the Factory
// base dtor does the teardown; MSVC re-synthesises the scalar-deleting thunk from the
// out-of-line dtor. Members pinned BY NAME (host-width FLAG).
// ============================================================================

namespace CgsSound
{
namespace Playback
{

class GenericRwacFactory;
struct SplicerContent;

// The sizing spec Create/ctor consume. DWARF CgsSplicerFactory.h:44: the retained RWAC factory
// handle (+0x00, :45) and the registry's own RegistrySpec (+0x04, :46: entity count, data bytes,
// string bytes); ARTIST's constructor passes `&spec.mRegistrySpec` (`addi r4, r30, 4`) straight to
// Registry::Registry.
struct SplicerFactorySpec
{
    Handle<GenericRwacFactory> mhRwacFactory;   // CgsSplicerFactory.h:45
    RegistrySpec               mRegistrySpec;   // CgsSplicerFactory.h:46
};

struct SplicerFactory : public Factory
{
    // DWARF CgsSplicerFactory.cpp:38 `extern const Name SK_NAME` (public static, external linkage): the
    // interned factory name ("~SplicerFactory::SK_NAME~"), written at static init (ARTIST dword_83008404,
    // sub_82C65938) and loaded by every effect that builds a splicer voice.
    static const Name SK_NAME;

    // @ 0x826DB130 (AEMS-cascade slice 3; full decode progress/scratch_dossiers/
    // aems_factory_cascade_codex.md). Carve (console 4*(entities+0x1C0)+data+
    // strings at host widths: the fixed head + the in-place Registry + the
    // trailing SpliceManager arena) through the ENVIRONMENT's allocator tagged
    // "SplicerFactory"; construct; return the handle with one explicit Acquire.
    // DWARF: the object, its registry's header, slots, data and strings, and the trailing SpliceManager.
    static size_t GetAllocationSize(const SplicerFactorySpec& akrSpec);
    static Handle<SplicerFactory> Create(Environment& arEnvironment,
                                         const SplicerFactorySpec& akrSpec);

    // @ 0x826DB010. Base (Name = the "~SplicerFactory::SK_NAME~" intern ==
    // console dword_83008404, writer sub_82C65938), the RWAC retain, the
    // in-place Registry (+0x1C), the trailing SpliceManager (mono 0x40 / stereo
    // 0x18 pool counts) and the manager's assert-sink install (+0x610 :=
    // &SplicerAssertFunc). Body in CgsSplicerFactory.cpp.
    SplicerFactory(Environment& arEnvironment, const SplicerFactorySpec& akrSpec);

    // @ 0x826DB0E0. Empty out-of-line dtor (Factory base dtor runs implicitly).
    virtual ~SplicerFactory();

    // ARTIST 0x8268ABA0: one-argument callback stored at manager +0x610.
    static void SplicerAssertFunc(char* lpExpression);

    // The nested registry (console +0x10), by name.
    Registry* GetRegistry() { return mpRegistry; }

    // DWARF CgsSplicerFactory.h:96 (its assert's line).
    SpliceManager& GetSpliceManager()
    {
        CGS_ASSERT_AT(mpManager, "mpManager",
                      "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Splicer/CgsSplicerFactory.h", 96);
        return *mpManager;
    }
    // Header-inline: ARTIST expands the copy and the release of the returned handle at each use (0x826E1348..0x826E1404).
    Handle<GenericRwacFactory> GetRwacFactory() const { return mhRwacFactory; }

protected:
    virtual bool DoCreateVoice(const VoiceSpec& akrSpec,
                               Handle<Voice>& arHandleOut, u32 au32Ident);
    virtual bool DoCreateContent(const ContentSpec& akrSpec,
                                 Handle<Content>& arHandleOut, u32 au32Ident);
    virtual void DoUpdate(f32 af32DeltaTime);

private:
    Registry*      mpRegistry;     // CgsSplicerFactory.h:128 (console +0x10 -> the in-place Registry @ +0x1C)
    Handle<GenericRwacFactory> mhRwacFactory;  // CgsSplicerFactory.h:129 (console +0x14; ~Handle releases it)
    SpliceManager* mpManager;      // CgsSplicerFactory.h:130 (console +0x18 -> the trailing arena)
};

} // namespace Playback
} // namespace CgsSound

namespace CgsSound { namespace Playback {
inline Handle<SplicerFactory> SplicerFactory::Create(Environment& arEnvironment,
                                              const SplicerFactorySpec& akrSpec)
{
    void* lpvMem = arEnvironment.Allocate(static_cast<u32>(GetAllocationSize(akrSpec)), 4, "SplicerFactory");   // DWARF :80
    return Handle<SplicerFactory>(::new (lpvMem) SplicerFactory(arEnvironment, akrSpec));
}
}}

#endif // CGS_SOUND_PLAYBACK_SPLICER_CGSSPLICERFACTORY_H
