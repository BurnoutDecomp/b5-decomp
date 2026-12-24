#ifndef CGS_SOUND_PLAYBACK_AEMS_CGSAEMSFACTORY_H
#define CGS_SOUND_PLAYBACK_AEMS_CGSAEMSFACTORY_H

#include "types.hpp"

#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsAemsInterfaceImplementation.h"
#include "GameShared/GameClasses/Sound/Playback/AEMS/CgsCsisCommandQueue.h"
#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"
#include "GameShared/GameClasses/Sound/Playback/CgsHandle.h"

namespace CgsSound
{
namespace Playback
{

class GenericRwacFactory;

// CgsAemsFactory.h:68 (DecFIGS). One registered AEMS patch monitor.
struct PatchMonitor
{
    const char* mpName;
    void*       mpClientFunc;
    void*       mpClientData;
    s32         miPerfmon;
};

const u32 KU_MAX_PATCH_MONITORS = 16;

struct AemsFactorySpec
{
    Factory* mpRwacFactory;
    u32 mu32EntityCount;
    u32 mu32DataSize;
    u32 mu32StringTableSize;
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

    static Handle<AemsFactory> Create(Environment& arEnvironment,
                                      const AemsFactorySpec& akrSpec);
    AemsFactory(Environment& arEnvironment, const AemsFactorySpec& akrSpec);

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
    GenericRwacFactory& GetRwacFactory() const { return *mpRwacFactory; }

protected:
    virtual bool DoCreateVoice(const VoiceSpec& akrSpec,
                               Handle<Voice>& arHandleOut,
                               u32 au32Ident);
    virtual bool DoCreateContent(const ContentSpec& akrSpec,
                                 Handle<Content>& arHandleOut,
                                 u32 au32Ident);
    virtual void DoUpdate(f32 af32DeltaTime);

    static void CsisPrint(const char* lpcText);
    PatchMonitor* FindPatchMonitor(const char* lpcName);

private:
    u32 muPatchMonitorCount;
    Registry* mpRegistry;
    GenericRwacFactory* mpRwacFactory;
    CsisCommandQueue mCommandQueue;
    PatchMonitor maPatchMonitors[KU_MAX_PATCH_MONITORS];
};

} // namespace Playback
} // namespace CgsSound

#endif
