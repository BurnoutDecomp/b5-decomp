#pragma once

// ============================================================================
// GameSource/Effects/Particles/BrnParticleDescription.h
//
// BrnParticle::ParticleDescription -- the named-effect description record the
// particle subsystem looks up by name. Declaration from the DecFIGS DWARF
// (SharedClasses/Graphics/ParticleDescriptionResourceType.h:35): the two members are
// muHashedGDBURI (:60) and mpLionEffectDefinition (:61), HashString is static (:38).
//
// Layout and what ARTIST does with the two words:
//   ParticleDescriptionResourceType::Serialise   @0x8267C220
//        lpDst[0] = lpSrc[0]                      -- the effect-name hash
//        lpDst[1] = (u32)lpDst + 16               -- the saved LION blob, which BinSave
//                                                    then writes at +16
//   ParticleDescriptionResourceType::DeSerialise @0x82675868
//        *(res + 4) = cLionFX::BinLoad(*(res + 4))
//   ParticleModule::StartLionEffect @0x82289F50 matches its hash against the first word
//   and reads the second as the cLionEffectDefinition.
//
//   +0x00  u32                    muHashedGDBURI         -- HashString(gdb path)
//   +0x04  cLionEffectDefinition* mpLionEffectDefinition -- the .lef blob: the file holds the
//                                  OFFSET 16, FixUp rebases it to `this + 16`, DeSerialise
//                                  then replaces it with BinLoad's return
//   +0x10  the cLionEffectDefinition itself
// ============================================================================

#include "types.hpp"

struct cLionEffectDefinition;   // SDKs/.../LionRuntime/include/LionEffect.h (pointer-only)

namespace BrnParticle
{
    struct ParticleDescription
    {
        // BrnParticle::ParticleDescription::HashString @ 0x82276FF8 (DWARF :38). Case-insensitive
        // FNV-1a hash of a NUL-terminated effect name; the effects code precomputes the
        // name key with this before looking a description up. Callers (X360 xrefs)
        // include BrnEffects::EffectsModule and BrnEffects::BrnEffectsGlassManager.
        static u32 HashString( const char* lpcName );

        u32 muHashedGDBURI;                           // +0x00 (DWARF :60)
        cLionEffectDefinition* mpLionEffectDefinition; // +0x04 (DWARF :61)
    };
}
