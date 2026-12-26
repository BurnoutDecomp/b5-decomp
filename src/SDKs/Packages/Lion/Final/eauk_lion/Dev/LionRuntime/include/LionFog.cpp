#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFog.h"

CGS_STATIC_ASSERT((sizeof(cLionFog) == 0x814), "Native Lion fog size");

// ARTIST 0x83122E08 is zero-filled and is passed to the particle renderer.
// DWARF LionFog.cpp:13; its initialiser runs between LionConvert's and LionParticleParser's (CRT slot 0x82CD30B4).
cLionFog cLionFog::mSingleton;
