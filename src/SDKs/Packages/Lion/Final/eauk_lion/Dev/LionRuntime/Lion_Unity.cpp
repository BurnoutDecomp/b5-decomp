// Lion_Unity: one of ARTIST's unity translation units (DWARF compile unit Lion_Unity.cpp),
// ARTIST 0x82908240-0x829157B8. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820FEDD8: ...sdks\packages\lion\final\eauk_lion\dev\lionruntime\include/LionBlockAlloc.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 53/61 transitions forward); first member from GCC's _GLOBAL__I_cLionBindings::Init (DecFIGS).

// LionConvert, LionParticleParser and LionTextParser hold only start-up data (key and token tables): ARTIST's
// initialisers for them sit between LionChunkManager's and LionTokeniser's (_cinit slots 0x82CD30A8..0x82CD30FC),
// so they are members of this unit; of their functions only the AppInits are in the image, expanded in cParticleSystem::AppInit and
// cLionFX::Init, as is LionProxy's.
// Gropers (ext-include) is the last member: DecFIGS lists its functions in this compile unit and gives the unit's
// start-up function Gropers.cpp's last line (PS3 0xD34568, Gropers.cpp:4346). ARTIST agrees: its table objects
// (0x82F36A5C..) directly follow LionTokeniser's while its arrays (0x82F36220..) precede LionChunkManager's table object
// (0x82F369AC), and its atexit thunks (0x82C75858..88) precede ParticleEmitter's (0x82C75890, _cinit slot 0x82CD311C).

// The XDK's inline vector maths (XM_NO_MISALIGNED_VECTOR_ACCESS) is set for this library in build_x360.py PATH_FLAGS (ARTIST 0x82910118 evidence there).
#include "include/ParticleRandomSeed.cpp"
#include "include/LionEffect.cpp"
#include "include/LionEffectManager.cpp"
#include "include/LionBindings.cpp"
#include "include/LionBlockAlloc.cpp"
#include "include/LionChunkManager.cpp"
#include "include/LionConvert.cpp"
#include "include/LionFog.cpp"
#include "include/LionFX.cpp"
#include "include/LionParticleEffect.cpp"
#include "include/LionParticleEffectManager.cpp"
#include "include/LionParticleParser.cpp"
#include "include/LionProxy.cpp"
#include "include/LionSerialiser.cpp"
#include "include/LionSmallAlloc.cpp"
#include "include/LionTextParser.cpp"
#include "include/LionTokeniser.cpp"
#include "include/ParticleBehaviour.cpp"
#include "include/ParticleBucket.cpp"
#include "include/ParticleBucketManager.cpp"
#include "include/ParticleDescriptor.cpp"
#include "include/ParticleEmitter.cpp"
#include "include/ParticleEmitterManager.cpp"
#include "include/ParticleLocator.cpp"
#include "include/ParticleMaterial.cpp"
#include "include/ParticleWaveForm.cpp"
#include "include/ParticleSystem.cpp"
#include "source/ParticleRender/ParticleRender.cpp"
#include "ext-include/Gropers/Gropers.cpp"
