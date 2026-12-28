#pragma once

// Attrib::Gen::debrisparams — generated AttribSys class (debris-burst parameters).
// Reconstructed from BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::debrisparams::debrisparams @ 0x8227E9A0
//
// class-sourced (no DWARF for this TU) — same generated-ctor pattern as surfacelist. The X360 build
// inlines the generated accessor / `using` API away, so the constructor is the only debrisparams
// function in the ledger (minimal X360-faithful recon). Derives from Attrib::Instance.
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

        // DWARF debrisparams.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute, at the offsets ARTIST reads.
        struct _LayoutStruct
        {
            rw::math::vpu::Vector3 EmitterHalfExtents;              // +0x00
            f32          Trail_VelocityMin;               // +0x10
            f32          Trail_VelocityMax;               // +0x14
            f32          Trail_ParticleSizeMin_Smoke;     // +0x18
            f32          Trail_ParticleSizeMin_Shiny;     // +0x1C
            f32          Trail_ParticleSizeMin_HighDetail; // +0x20
            f32          Trail_ParticleSizeMin_GlassChunk; // +0x24
            f32          Trail_ParticleSizeMin_Dark;      // +0x28
            f32          Trail_ParticleSizeMin_Coloured;  // +0x2C
            f32          Trail_ParticleSizeMax_Smoke;     // +0x30
            f32          Trail_ParticleSizeMax_Shiny;     // +0x34
            f32          Trail_ParticleSizeMax_HighDetail; // +0x38
            f32          Trail_ParticleSizeMax_GlassChunk; // +0x3C
            f32          Trail_ParticleSizeMax_Dark;      // +0x40
            f32          Trail_ParticleSizeMax_Coloured;  // +0x44
            f32          Trail_MasterEmissionRate_Smoke;  // +0x48
            f32          Trail_MasterEmissionRate_Shiny;  // +0x4C
            f32          Trail_MasterEmissionRate_HighDetail; // +0x50
            f32          Trail_MasterEmissionRate_GlassChunk; // +0x54
            f32          Trail_MasterEmissionRate_Dark;   // +0x58
            f32          Trail_MasterEmissionRate_Coloured; // +0x5C
            f32          Trail_EmissionThreshold_Shiny;   // +0x60
            f32          Trail_EmissionThreshold_HighDetail; // +0x64
            f32          Trail_EmissionThreshold_GlassChunk; // +0x68
            f32          Trail_EmissionThreshold_Dark;    // +0x6C
            f32          Trail_EmissionThreshold_Coloured; // +0x70
            f32          Trail_EmissionStartSpeed;        // +0x74
            f32          Trail_EmissionMaxSpeed;          // +0x78
            f32          Burst_VelocityMin;               // +0x7C
            f32          Burst_VelocityMax;               // +0x80
            f32          Burst_TimeBetweenBursts;         // +0x84
            f32          Burst_ParticleSizeMin_Shiny;     // +0x88
            f32          Burst_ParticleSizeMin_HighDetail; // +0x8C
            f32          Burst_ParticleSizeMin_Dark;      // +0x90
            f32          Burst_ParticleSizeMin_Coloured;  // +0x94
            f32          Burst_ParticleSizeMax_Shiny;     // +0x98
            f32          Burst_ParticleSizeMax_HighDetail; // +0x9C
            f32          Burst_ParticleSizeMax_Dark;      // +0xA0
            f32          Burst_ParticleSizeMax_Coloured;  // +0xA4
            s32          Burst_NumParticles_Shiny;        // +0xA8
            s32          Burst_NumParticles_HighDetail;   // +0xAC
            s32          Burst_NumParticles_Dark;         // +0xB0
            s32          Burst_NumParticles_Coloured;     // +0xB4
            f32          Burst_MinimumPercentage;         // +0xB8
            f32          Burst_MinimumEmissionSpeed;      // +0xBC
            f32          Burst_MidPointPercentage;        // +0xC0
            f32          Burst_MidPointEmissionSpeed;     // +0xC4
            f32          Burst_MaximumPercentage;         // +0xC8
            f32          Burst_MaximumEmissionSpeed;      // +0xCC
            f32          Burst_EmissionAngleVariance;     // +0xD0
            f32          Burst_CameraDirectedBurstProbability; // +0xD4
        };

        // The attributes DecFIGS debrisparams.h:504..:554 names. The generator lays a class out in reverse alphabetical order after its
        // vectors (as class surface): ARTIST reads the burst interval at +0x84 (ProcessRaceCarContacts) and the speed ramp at
        // +0xB8..+0xCC (EffectsModule::HandleBurstDebris 0x82290C00..0x82290CD8), where this order puts them.
        const rw::math::vpu::Vector3& EmitterHalfExtents() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EmitterHalfExtents; }
        const f32& Trail_VelocityMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_VelocityMin; }
        const f32& Trail_VelocityMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_VelocityMax; }
        const f32& Trail_ParticleSizeMin_Smoke() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_Smoke; }
        const f32& Trail_ParticleSizeMin_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_Shiny; }
        const f32& Trail_ParticleSizeMin_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_HighDetail; }
        const f32& Trail_ParticleSizeMin_GlassChunk() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_GlassChunk; }
        const f32& Trail_ParticleSizeMin_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_Dark; }
        const f32& Trail_ParticleSizeMin_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMin_Coloured; }
        const f32& Trail_ParticleSizeMax_Smoke() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_Smoke; }
        const f32& Trail_ParticleSizeMax_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_Shiny; }
        const f32& Trail_ParticleSizeMax_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_HighDetail; }
        const f32& Trail_ParticleSizeMax_GlassChunk() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_GlassChunk; }
        const f32& Trail_ParticleSizeMax_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_Dark; }
        const f32& Trail_ParticleSizeMax_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_ParticleSizeMax_Coloured; }
        const f32& Trail_MasterEmissionRate_Smoke() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_Smoke; }
        const f32& Trail_MasterEmissionRate_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_Shiny; }
        const f32& Trail_MasterEmissionRate_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_HighDetail; }
        const f32& Trail_MasterEmissionRate_GlassChunk() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_GlassChunk; }
        const f32& Trail_MasterEmissionRate_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_Dark; }
        const f32& Trail_MasterEmissionRate_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_MasterEmissionRate_Coloured; }
        const f32& Trail_EmissionThreshold_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionThreshold_Shiny; }
        const f32& Trail_EmissionThreshold_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionThreshold_HighDetail; }
        const f32& Trail_EmissionThreshold_GlassChunk() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionThreshold_GlassChunk; }
        const f32& Trail_EmissionThreshold_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionThreshold_Dark; }
        const f32& Trail_EmissionThreshold_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionThreshold_Coloured; }
        const f32& Trail_EmissionStartSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionStartSpeed; }
        const f32& Trail_EmissionMaxSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Trail_EmissionMaxSpeed; }
        const f32& Burst_VelocityMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_VelocityMin; }
        const f32& Burst_VelocityMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_VelocityMax; }
        const f32& Burst_TimeBetweenBursts() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_TimeBetweenBursts; }
        const f32& Burst_ParticleSizeMin_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMin_Shiny; }
        const f32& Burst_ParticleSizeMin_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMin_HighDetail; }
        const f32& Burst_ParticleSizeMin_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMin_Dark; }
        const f32& Burst_ParticleSizeMin_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMin_Coloured; }
        const f32& Burst_ParticleSizeMax_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMax_Shiny; }
        const f32& Burst_ParticleSizeMax_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMax_HighDetail; }
        const f32& Burst_ParticleSizeMax_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMax_Dark; }
        const f32& Burst_ParticleSizeMax_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_ParticleSizeMax_Coloured; }
        const s32& Burst_NumParticles_Shiny() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_NumParticles_Shiny; }
        const s32& Burst_NumParticles_HighDetail() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_NumParticles_HighDetail; }
        const s32& Burst_NumParticles_Dark() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_NumParticles_Dark; }
        const s32& Burst_NumParticles_Coloured() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_NumParticles_Coloured; }
        const f32& Burst_MinimumPercentage() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MinimumPercentage; }
        const f32& Burst_MinimumEmissionSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MinimumEmissionSpeed; }
        const f32& Burst_MidPointPercentage() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MidPointPercentage; }
        const f32& Burst_MidPointEmissionSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MidPointEmissionSpeed; }
        const f32& Burst_MaximumPercentage() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MaximumPercentage; }
        const f32& Burst_MaximumEmissionSpeed() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_MaximumEmissionSpeed; }
        const f32& Burst_EmissionAngleVariance() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_EmissionAngleVariance; }
        const f32& Burst_CameraDirectedBurstProbability() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Burst_CameraDirectedBurstProbability; }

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
