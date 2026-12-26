#ifndef CGS_SOUND_PLAYBACK_AEMS_CGSAEMSFACTORY_H
#define CGS_SOUND_PLAYBACK_AEMS_CGSAEMSFACTORY_H

#include <new>      // placement new (Create)
#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsInterfaceImplementation.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsCsisCommandQueue.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"
#include "GameShared/GameClasses/Sound/Playback/CgsHandle.h"

namespace Csis { struct ClassData; }

namespace CgsSound
{
namespace Playback
{

class GenericRwacFactory;

// CgsAemsFactory.h:68 (DecFIGS). One registered AEMS patch monitor.
struct PatchMonitor
{
    const char* mpName;
    void      (*mpClientFunc)(void*);   // the module program the timer runs (DWARF Module::TIMERCLIENTFN*)
    void*       mpClientData;
    s32         miPerfmon;
};

const u32 KU_MAX_PATCH_MONITORS = 16;

struct AemsFactorySpec
{
    Handle<GenericRwacFactory> mhRwacFactory;   // CgsAemsFactory.h:278
    RegistrySpec               mRegistrySpec;   // CgsAemsFactory.h:279
};

// ARTIST @0x826DAAD0 / 0x826DAC28. AEMS owns the CSIS command ring and
// delegates the ordinary audio graph to the retained GenericRwacFactory.
class AemsFactory : public AemsRWSampleFactory
{
public:
    // DWARF CgsAemsFactory.cpp:48 `extern const Name SK_NAME` (public static data member). ARTIST dword_83008664,
    // initialised from "~AemsFactory::SK_NAME~" by sub_82C65788; every reader loads the global directly (the
    // `lwz r5, -0x799c(r30)` of TrafficStateManager::ResourcesAreReady 0x826CB314).
    static const Name SK_NAME;

    // The library's update function type (DWARF: the parameter of FindPatchMonitor, Module::TIMERCLIENTFN).
    typedef void TIMERCLIENTFN(void*);

    // DWARF CgsAemsFactory.h:412 (the body's line, PS3 :415): the object, then its registry's header, slots, data and strings.
    static size_t GetAllocationSize(const AemsFactorySpec& akrSpec)
    {
        return sizeof(AemsFactory) + Registry::GetAllocationSize(akrSpec.mRegistrySpec);
    }
    static Handle<AemsFactory> Create(Environment& arEnvironment,
                                      const AemsFactorySpec& akrSpec);
    AemsFactory(Environment& arEnvironment, const AemsFactorySpec& akrSpec);
    virtual ~AemsFactory();   // CgsAemsFactory.cpp:96

    // DWARF CgsAemsFactory.h:420, header-inline; the assert names the header as ARTIST spells
    // it ("Aems", string 0x820AB1A8, line 422: AemsPlayerVoice::GetClientAllocationSize
    // 0x826A2BA4, the AemsPlayerVoice ctor 0x826DA50C).
    Registry& GetRegistry()
    {
        CGS_ASSERT_AT(mpRegistry, "mpRegistry",
                      "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/Aems/CgsAemsFactory.h", 422);
        return *mpRegistry;
    }
    // Inlined into Module::AddRegistry (0x826C7C84 loads mpRegistry and merges, with no null assert).
    void AddRegistry(Registry& lRegistry) { *mpRegistry += lRegistry; }
    CsisCommandQueue& GetCommandQueue() { return mCommandQueue; }
    Handle<GenericRwacFactory> GetRwacFactory() const { return mhRwacFactory; }

protected:
    virtual bool DoCreateVoice(const VoiceSpec& akrSpec,
                               Handle<Voice>& arHandleOut,
                               u32 au32Ident);
    virtual bool DoCreateContent(const ContentSpec& akrSpec,
                                 Handle<Content>& arHandleOut,
                                 u32 au32Ident);
    virtual void DoUpdate(f32 lf32TimeStep);

    static void CsisPrint(const char* lpcText);
    void AddPatchMonitor(Csis::ClassData* lpClassData);
    PatchMonitor* FindPatchMonitor(TIMERCLIENTFN* lpClientFunc);
    PatchMonitor* FindPatchMonitor(const char* lpcName);
    void UpdateAEMSPatches(f32 lf32TimeStep);

private:
    static const uintptr_t SKU_COMMAND_SIZE = 16;

    u32 muPatchMonitorCount;
    Registry* mpRegistry;
    Handle<GenericRwacFactory> mhRwacFactory;   // CgsAemsFactory.h:367
    CsisCommandQueue mCommandQueue;
    PatchMonitor maPatchMonitors[KU_MAX_PATCH_MONITORS];
};

} // namespace Playback
} // namespace CgsSound

namespace CgsSound { namespace Playback {
inline Handle<AemsFactory> AemsFactory::Create(Environment& arEnvironment,
                                        const AemsFactorySpec& akrSpec)
{
    void* lpvMem = arEnvironment.Allocate(static_cast<u32>(GetAllocationSize(akrSpec)), 4, "AemsFactory");   // DWARF :89
    return Handle<AemsFactory>(::new (lpvMem) AemsFactory(arEnvironment, akrSpec));
}
}}

#endif
