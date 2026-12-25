#pragma once

// Attrib::Gen::debrisparams — generated AttribSys class (debris-burst parameters).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::debrisparams::debrisparams @ 0x8227E9A0
//
// class-sourced (no LegacySrc partial source / DWARF for this TU) — same generated-ctor pattern as
// surfacelist. The X360 build inlines the generated accessor / `using` API away, so the
// constructor is the only debrisparams function in the ledger (minimal X360-faithful
// recon). Derives from Attrib::Instance.
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "SDKs/EATech/include/rw/math/vpu/vector3.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection (the keyed ctor)

namespace Attrib
{
namespace Gen
{
    class debrisparams : private Instance
    {
    public:
        // The 64-bit class key the X360 keyed ctor @0x8227EA48 hands FindCollection:
        // `lis r11,0x26D8 / ori r3,r11,0x1D5F` (the low word, == KU_DEBRISPARAMS_CLASS_KEY
        // below) then `lis r11,0x3024 / ori r11,r11,0xA287 / insrdi r3,r11,32,0` (the high
        // word). EffectsModule::Prepare @0x8229E690 calls it with
        // StringToKey("383338"/"595518"/"608203"). Additive (2026-09-02).
        static const u64 KU_DEBRISPARAMS_CLASS_KEY = 0x3024A28726D81D5FULL;

        explicit debrisparams(Collection* lpCollection = 0, void* lpOwner = 0);
        // @0x8227EA48 -- the keyed form: FindCollection(class, luCollectionKey) then the
        // same Instance chain + 0xE0-byte default data area (no class-check assert there).
        debrisparams(u64 luCollectionKey, void* lpOwner);

        // The attributes DecFIGS debrisparams.h:504..:554 names. The generator lays a class out in reverse alphabetical order after its
        // vectors (as class surface): ARTIST reads the burst interval at +0x84 (ProcessRaceCarContacts) and the speed ramp at
        // +0xB8..+0xCC (EffectsModule::HandleBurstDebris 0x82290C00..0x82290CD8), where this order puts them.
        const rw::math::vpu::Vector3& EmitterHalfExtents() const { return *static_cast<const rw::math::vpu::Vector3*>(GetLayoutPointer()); }
        const f32& Trail_VelocityMin() const { return FloatAt(0x10u); }
        const f32& Trail_VelocityMax() const { return FloatAt(0x14u); }
        const f32& Trail_ParticleSizeMin_Smoke() const { return FloatAt(0x18u); }
        const f32& Trail_ParticleSizeMin_Shiny() const { return FloatAt(0x1Cu); }
        const f32& Trail_ParticleSizeMin_HighDetail() const { return FloatAt(0x20u); }
        const f32& Trail_ParticleSizeMin_GlassChunk() const { return FloatAt(0x24u); }
        const f32& Trail_ParticleSizeMin_Dark() const { return FloatAt(0x28u); }
        const f32& Trail_ParticleSizeMin_Coloured() const { return FloatAt(0x2Cu); }
        const f32& Trail_ParticleSizeMax_Smoke() const { return FloatAt(0x30u); }
        const f32& Trail_ParticleSizeMax_Shiny() const { return FloatAt(0x34u); }
        const f32& Trail_ParticleSizeMax_HighDetail() const { return FloatAt(0x38u); }
        const f32& Trail_ParticleSizeMax_GlassChunk() const { return FloatAt(0x3Cu); }
        const f32& Trail_ParticleSizeMax_Dark() const { return FloatAt(0x40u); }
        const f32& Trail_ParticleSizeMax_Coloured() const { return FloatAt(0x44u); }
        const f32& Trail_MasterEmissionRate_Smoke() const { return FloatAt(0x48u); }
        const f32& Trail_MasterEmissionRate_Shiny() const { return FloatAt(0x4Cu); }
        const f32& Trail_MasterEmissionRate_HighDetail() const { return FloatAt(0x50u); }
        const f32& Trail_MasterEmissionRate_GlassChunk() const { return FloatAt(0x54u); }
        const f32& Trail_MasterEmissionRate_Dark() const { return FloatAt(0x58u); }
        const f32& Trail_MasterEmissionRate_Coloured() const { return FloatAt(0x5Cu); }
        const f32& Trail_EmissionThreshold_Shiny() const { return FloatAt(0x60u); }
        const f32& Trail_EmissionThreshold_HighDetail() const { return FloatAt(0x64u); }
        const f32& Trail_EmissionThreshold_GlassChunk() const { return FloatAt(0x68u); }
        const f32& Trail_EmissionThreshold_Dark() const { return FloatAt(0x6Cu); }
        const f32& Trail_EmissionThreshold_Coloured() const { return FloatAt(0x70u); }
        const f32& Trail_EmissionStartSpeed() const { return FloatAt(0x74u); }
        const f32& Trail_EmissionMaxSpeed() const { return FloatAt(0x78u); }
        const f32& Burst_VelocityMin() const { return FloatAt(0x7Cu); }
        const f32& Burst_VelocityMax() const { return FloatAt(0x80u); }
        const f32& Burst_TimeBetweenBursts() const { return FloatAt(0x84u); }
        const f32& Burst_ParticleSizeMin_Shiny() const { return FloatAt(0x88u); }
        const f32& Burst_ParticleSizeMin_HighDetail() const { return FloatAt(0x8Cu); }
        const f32& Burst_ParticleSizeMin_Dark() const { return FloatAt(0x90u); }
        const f32& Burst_ParticleSizeMin_Coloured() const { return FloatAt(0x94u); }
        const f32& Burst_ParticleSizeMax_Shiny() const { return FloatAt(0x98u); }
        const f32& Burst_ParticleSizeMax_HighDetail() const { return FloatAt(0x9Cu); }
        const f32& Burst_ParticleSizeMax_Dark() const { return FloatAt(0xA0u); }
        const f32& Burst_ParticleSizeMax_Coloured() const { return FloatAt(0xA4u); }
        const s32& Burst_NumParticles_Shiny() const { return IntAt(0xA8u); }
        const s32& Burst_NumParticles_HighDetail() const { return IntAt(0xACu); }
        const s32& Burst_NumParticles_Dark() const { return IntAt(0xB0u); }
        const s32& Burst_NumParticles_Coloured() const { return IntAt(0xB4u); }
        const f32& Burst_MinimumPercentage() const { return FloatAt(0xB8u); }
        const f32& Burst_MinimumEmissionSpeed() const { return FloatAt(0xBCu); }
        const f32& Burst_MidPointPercentage() const { return FloatAt(0xC0u); }
        const f32& Burst_MidPointEmissionSpeed() const { return FloatAt(0xC4u); }
        const f32& Burst_MaximumPercentage() const { return FloatAt(0xC8u); }
        const f32& Burst_MaximumEmissionSpeed() const { return FloatAt(0xCCu); }
        const f32& Burst_EmissionAngleVariance() const { return FloatAt(0xD0u); }
        const f32& Burst_CameraDirectedBurstProbability() const { return FloatAt(0xD4u); }

    private:
        const f32& FloatAt(u32 luOffset) const { return *reinterpret_cast<const f32*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset); }
        const s32& IntAt(u32 luOffset) const { return *reinterpret_cast<const s32*>(static_cast<const u8*>(GetLayoutPointer()) + luOffset); }
    };

    inline debrisparams::debrisparams(u64 luCollectionKey, void* lpOwner)
        : Instance(FindCollection(KU_DEBRISPARAMS_CLASS_KEY, luCollectionKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0xE0u);
    }

    // Chain the Instance ctor, assert the collection's class is ClassName::debrisparams,
    // then give the instance a default data area (0xE0 bytes) if it has none.
    inline debrisparams::debrisparams(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {

        if (GetClass() != KU_DEBRISPARAMS_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_DEBRISPARAMS_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0xE0u);
    }
}
}
