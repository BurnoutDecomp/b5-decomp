// ============================================================================
// GameSource/Effects/Particles/BrnParticleResourceAccessors.cpp
//
// The out-of-line CgsModule::IOHelper<BrnParticle::ParticleIO::PrepareOutputBuffer>
// constructor ARTIST emits at 0x82295FD0 (baked CgsModuleIOHelper.h:52, "mpStack->
// CreateIOBuffer( &mpBuffer, lpcName )"); its caller BrnEffects::EffectsModule::Prepare
// ("Particles") calls it there, where this tree's EffectsModule.cpp inlines it, so no caller
// object emits the copy yet. The body lives in CgsModuleIOHelper.h; this TU forces just the
// constructor, so the matching DestroyIOBuffer pop (emitted out of line at each EffectsModule
// use site) is not duplicated here.
//
// The SafeResourceHandle<T> accessor copies this file used to force (0x82286548 / 0x822864A0 /
// 0x822867E0 / 0x822865F0 / 0x82286698) are emitted by their callers now: LoadFXBundle
// (0x82286698), StartLionEffect / ResumePlayingEffects (0x822867E0), LionParticleRender
// (0x822865F0, 0x82286130), BrnDebrisArray (0x822864A0) and BrnDebrisRenderer (0x82286548).
// ============================================================================

#include "GameShared/GameClasses/Module/CgsModuleIOHelper.h"            // CgsModule::IOHelper<T>
#include "GameSource/Effects/Particles/ParticleModuleIO.h"             // BrnParticle::ParticleIO::PrepareOutputBuffer (complete)

template
CgsModule::IOHelper<BrnParticle::ParticleIO::PrepareOutputBuffer>::IOHelper(
    CgsModule::IOBufferStack* lpStack, const char* lpcName);
