// BrnEffectsUnity: one of ARTIST's unity translation units (DWARF compile unit BrnEffectsUnity.cpp,
// references/DecFIGS/dwarfdump/_compile/BrnEffectsUnity.cpp), ARTIST 0x82278C98-0x8229F610.
// Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (d:\p4\b5_main\burnout\main\code\gamesource\unity\../Effects/EffectsModule.cpp,
// and ...\unity\../../SDKs/RenderEngineClub/MAIN/components/src/coronas/rwgcoronabuffer.cpp for the SDK members).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 76/83 transitions forward, 8 passes; scratch unity/UNITY_MAP.md "BrnEffectsUnity").

// Every ResourcePtr copy ARTIST holds in this range (0x82285DB8 StreamedDeformationSpec::operator->, 0x82286740
// VFXPropCollection::GetMemoryResource, 0x822868E0 PropPhysicsDataHeader::operator->, and the one inlined into
// PropCollisions::BuildPropToMaterialTable 0x82288640) loads the GameShared-relative CgsResourcePtr.h spelling
// (string 0x82007258), so the unit reads the header with the relative selector.
#define CGS_RESOURCE_PTR_MATCH_RELATIVE_ASSERTS
#include "../Effects/BrnEffectsDebugComponent.cpp"
#include "../Effects/BrnEffectsUtils.cpp"
#include "../Effects/BrnEffectsBuildUVData.cpp"  // BrnEffectsUtils.cpp (x360 tree split)
#include "../Effects/BrnEffectsDebrisColourRandomiser.cpp"  // BrnEffectsUtils.h (x360 tree split)
#include "../Effects/ActiveRaceCarData.cpp"
// ARTIST's `../Effects/BrnEffectsFrame.cpp` member (UNITY_MAP.md BrnEffectsUnity member 2; one function:
#include "../Effects/ParticleEffectHelper.cpp"  // ParticleEffectHelper.h (x360 tree split)
// BrnEffectsFrame::Construct 0x822791E8, DWARF Effects/BrnEffectsFrame.cpp:36). `../Graphics/BrnEffectsArbitrator.cpp`
// stood in for it here until the XEX link of x360 84792887a: the EffectsArbitrator members (ARTIST 0x823F77C8 /
// 0x824008C0, BrnGraphicsUnity member 8) were then defined in both unity objects (10 duplicate symbols).
#include "../Effects/BrnEffectsFrame.cpp"
#include "../Effects/EffectsModule.cpp"
#include "../Effects/SharedIO/BrnEffectsModuleIO_DispatchInputBuffer.cpp"  // EffectsModuleIO.cpp (x360 tree split)
#include "../Effects/SharedIO/BrnEffectsModuleIO_OutputBuffer.cpp"  // EffectsModuleIO.cpp (x360 tree split)
#include "../Effects/SharedIO/BrnEffectsModuleIO_InputBuffer_Accessors.cpp"  // EffectsModuleIO.cpp (x360 tree split)
#include "../Effects/EffectsStateMachine.cpp"
#include "../Effects/Boost/BoostStateMachine.cpp"
#include "../Effects/Props/PropCollisions.cpp"
#include "../Effects/Jump/JumpStateMachine.cpp"
#include "../Effects/Wheel/WheelStateMachine.cpp"
#include "../Effects/Particles/EffectsVertexBuffer.cpp"
#include "../Effects/Particles/EffectsVertexBufferManager.cpp"
#include "../Effects/Particles/LionParticleRender.cpp"
#include "../Effects/Particles/Native/BrnNativeParticleVertex.cpp"
#include "../Effects/Particles/LionPerfMon.cpp"
#include "../Effects/Particles/ParticleCpuMonitors.cpp"  // ParticleModule.cpp (x360 tree split)
#include "../Effects/Particles/ParticleModule_InternalAllocator.cpp"  // ParticleModule.cpp (x360 tree split; DWARF ParticleModule.cpp:108)
#include "../Effects/Particles/ParticleModule.cpp"
#include "../Effects/Particles/ParticleModule_Lifecycle.cpp"  // ParticleModule.cpp (x360 tree split)
#include "../Effects/Particles/ParticleModule_SparkEvents.cpp"  // ParticleModule.cpp (x360 tree split)
#include "../Effects/Particles/ParticleModule_DebrisSpawn.cpp"  // ParticleModule.cpp (x360 tree split)
#include "../Effects/Particles/Native/BrnDebrisRenderer.cpp"
#include "../Effects/Particles/Native/BrnDebrisArray.cpp"  // BrnDebrisRenderer.cpp (x360 tree split)
#include "../Effects/Particles/Native/BrnIm3dTexPlusLighting.cpp"
#include "../Effects/Particles/Native/BrnIm3dSkidsRenderer.cpp"
#include "../Effects/Particles/Native/BrnLionBlendVertex.cpp"  // BrnLionBlendVertex.h (x360 tree split)
#include "../Effects/Particles/Native/BrnLionBlendIm3d.cpp"
#include "../Effects/Particles/Native/BrnLionBlendRenderer.cpp"
#include "../Effects/Particles/Native/BrnIm3dSmokeRenderer.cpp"
#include "../Effects/Particles/Native/BrnSparkRenderer.cpp"
#include "../Effects/Particles/Native/BrnSparkRenderer_Render.cpp"  // BrnSparkRenderer.cpp (x360 tree split)
#include "../Effects/Particles/Native/BrnTrailRender.cpp"
#include "../Effects/Particles/Native/BrnTrailSystem.cpp"
#include "../Effects/Particles/Native/BrnSimpleParticleRenderer.cpp"
#include "../Effects/Particles/Native/BrnSimpleParticleArray.cpp"  // BrnSimpleParticleRenderer.cpp (x360 tree split)
#include "../Effects/Particles/Native/FXBuckets.cpp"
#include "../Effects/BrnCrashTriangleCache.cpp"
#include "../Effects/BrnEffectsGlassManager.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/coronas/rwgcoronabuffer.cpp"
#include "../../SDKs/RenderEngineClub/MAIN/components/src/coronas/rwgcoronarenderer.cpp"
