// Lion_Unity: one of ARTIST's unity translation units (DWARF compile unit Lion_Unity.cpp),
// ARTIST 0x82908240-0x829157B8. Each member also compiles on its own; this file holds only their includes.
// Include form from ARTIST's __FILE__ strings (0x820FEDD8: ...sdks\packages\lion\final\eauk_lion\dev\lionruntime\include/LionBlockAlloc.cpp).
// Order: ARTIST's emission passes over the range (MSVC emits bottom-up over the call graph, each
// level in definition order: 53/61 transitions forward); first member from GCC's _GLOBAL__I_cLionBindings::Init (DecFIGS).

// The XDK's own switch for its inline vector maths: <xboxmath.h> defines XMINLINE as __forceinline when
// XM_NO_MISALIGNED_VECTOR_ACCESS is set (xboxmath.h:XMINLINE) and as plain __inline otherwise. ARTIST expands
// XMVectorSinCos's body (the XDK's xmvector.inl series over the tables at 0x82000BD0..0x82000C20, one `vrfin` range
// reduction per angle) inline in cParticleEmitter::ParticleBuild (0x82910118: three per Euler matrix, 0x82910568 /
// 0x829106E0 / 0x82910800 and the tip's 0x82910AD4 / 0x82910BD4 / 0x82910C94), while a plain `__inline` XMVectorSinCos
// stays a call in the XDK compiler (toy compile, msgs/net-r69-toy.py: g = 3 instructions plus a call).
// It must precede the first <xtl.h> / <xboxmath.h> include of the unit.
#define XM_NO_MISALIGNED_VECTOR_ACCESS
#include "include/ParticleRandomSeed.cpp"
#include "include/LionEffect.cpp"
#include "include/LionEffectManager.cpp"
#include "include/LionBindings.cpp"
#include "include/LionBlockAlloc.cpp"
#include "include/LionChunkManager.cpp"
#include "include/LionFX.cpp"
#include "include/LionParticleEffect.cpp"
#include "include/LionParticleEffectManager.cpp"
#include "include/LionSerialiser.cpp"
#include "include/LionSmallAlloc.cpp"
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
