#pragma once

// Attrib::Gen::nativeparticleparams -- generated AttribSys class: the authored parameters of one
// native simple-particle array (impact smoke, crash impact dust, the ten skid-smoke surfaces).
// Consumer: BrnParticle::Native::BrnSimpleParticleArray::UpdateParams @0x8228C6E0, fed by
// BrnEffects::EffectsModule::LoadNativeParticleParams @0x82290510.
//
// The X360 inlines this class entirely (it has no out-of-line ctor in the ARTIST ledger):
// LoadNativeParticleParams builds each instance by hand --
//     0x82290620  bl  Attrib::StringToKey                (the collection key, e.g. "504146")
//     0x82290624  lis r11,-0x17CA ; ori r3,r11,0x238A     -> r3  = 0xE836238A
//     0x82290630  lis r11,0x43DA  ; ori r11,r11,0x904B    -> r11 = 0x43DA904B
//     0x82290638  insrdi r3, r11, 32, 0                   -> r3  = 0x43DA904B_E836238A
//     0x8229063C  bl  Attrib::FindCollection
//     0x8229064C  bl  Attrib::Instance::Instance(.., collection, 0)
//     0x82290654  (mpAttributeData == 0) -> Attrib::DefaultDataArea(0x90)
// -- which is exactly the sparkeffect keyed-ctor shape, reproduced here as that ctor.
// ⚠ The old LoadNativeParticleParams note spelled the low word 0xE836C90A; the immediate is
// 0x238A (the ori at 0x8229062C), i.e. -399105142 == 0xE836238A.
//
// Corroborated by the ported vault: build/game/POSTFX/POSTFXVAULT.BIN carries the little-endian
// class key 8A 23 36 E8 4B 90 DA 43 exactly twelve times -- one collection per array 1..12.
//
// ⚠ FLAG -- THE ACCESSOR NAMES ARE THE CONSUMER'S, NOT THE SCHEMA'S (the same caveat
// sparkeffect.h records: AttribSys keys attributes by hash and the shipped schema carries no
// strings). What is recovered exactly is which layout slot feeds which member of
// CB4ParticleArrayStandardParams -- every offset below is one load in UpdateParams, named for the
// member it is stored into:
//   +0x00/+0x10/+0x20  start / mid / end colour (Vector4, 0..1 -> *255 bytes)
//   +0x30 texture name (32-bit PtrN)   +0x34 use-drag (byte)     +0x38 start size
//   +0x3C/+0x40 rotation speed min/max +0x44 blend mode          +0x48/+0x4C tiles wide/high
//   +0x50 near fade  +0x54 near clip   +0x58 mid time            +0x5C mid size
//   +0x60 max screen size              +0x64/+0x68 lighting min/max
//   +0x6C life time  +0x70 gravity     +0x74 far fade            +0x78 far clip
//   +0x7C end size   +0x80 drag terminal velocity scale          +0x84 drag initial velocity scale
//   +0x88 drag duration
// The layout size is the ctor's DefaultDataArea(0x90) argument.
#include "types.hpp"                                                          // u32 / u64
#include "rw/math/vpu/types.h"                                                // Vector4
#include "types.hpp"                                                            // uintptr_t  (TextAt)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"             // Attrib::FindCollection

namespace Attrib
{
namespace Gen
{
    class nativeparticleparams : private Instance
    {
    public:
        // The full 64-bit class key (LoadNativeParticleParams @0x82290624..0x82290638).
        static const u64 KU_NATIVEPARTICLEPARAMS_CLASS_KEY = 0x43DA904BE836238AULL;
        static const u32 KU_LAYOUT_SIZE = 0x90;

        // DWARF nativeparticleparams.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute, at the offsets ARTIST reads.
        struct _LayoutStruct
        {
            rw::math::vpu::Vector4 StartColour;                     // +0x00
            rw::math::vpu::Vector4 MidColour;                       // +0x10
            rw::math::vpu::Vector4 EndColour;                       // +0x20
            const char*  TextureName;                     // +0x30
            bool         UseDrag;                         // +0x34
            u8 mau8Unlisted35[0x3];
            f32          StartSize;                       // +0x38
            f32          RotationalSpeedMin;              // +0x3C
            f32          RotationalSpeedMax;              // +0x40
            u32          ParticleBlend;                   // +0x44
            u32          NumberOfUVTilesWide;             // +0x48
            u32          NumberOfUVTilesHigh;             // +0x4C
            f32          NearFade;                        // +0x50
            f32          NearClip;                        // +0x54
            f32          MidTime;                         // +0x58
            f32          MidSize;                         // +0x5C
            f32          MaxScreenSize;                   // +0x60
            f32          LightingMin;                     // +0x64
            f32          LightingMax;                     // +0x68
            f32          LifeTime;                        // +0x6C
            f32          Gravity;                         // +0x70
            f32          FarFade;                         // +0x74
            f32          FarClip;                         // +0x78
            f32          EndSize;                         // +0x7C
            f32          DragTerminalVelocityScale;       // +0x80
            f32          DragInitialVelocityScale;        // +0x84
            f32          DragDuration;                    // +0x88
        };

        // UpdateParams converts the colours straight out of the layout, lane by lane (ARTIST 0x8228C704..0x8228C83C).
        const rw::math::vpu::Vector4& StartColour() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StartColour; }
        const rw::math::vpu::Vector4& MidColour() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MidColour; }
        const rw::math::vpu::Vector4& EndColour() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EndColour; }
        const char* const& TextureName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TextureName; }
        const bool& UseDrag() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->UseDrag; }   // lbz / stb, 0x8228C858
        const f32& StartSize() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->StartSize; }
        const f32& RotationalSpeedMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationalSpeedMin; }
        const f32& RotationalSpeedMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->RotationalSpeedMax; }
        const u32& ParticleBlend() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->ParticleBlend; }
        const u32& NumberOfUVTilesWide() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumberOfUVTilesWide; }
        const u32& NumberOfUVTilesHigh() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumberOfUVTilesHigh; }
        const f32& NearFade() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NearFade; }
        const f32& NearClip() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NearClip; }
        const f32& MidTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MidTime; }
        const f32& MidSize() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MidSize; }
        const f32& MaxScreenSize() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MaxScreenSize; }
        const f32& LightingMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LightingMin; }
        const f32& LightingMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LightingMax; }
        const f32& LifeTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->LifeTime; }
        const f32& Gravity() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Gravity; }
        const f32& FarFade() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FarFade; }
        const f32& FarClip() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->FarClip; }
        const f32& EndSize() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->EndSize; }
        const f32& DragTerminalVelocityScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragTerminalVelocityScale; }
        const f32& DragInitialVelocityScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragInitialVelocityScale; }
        const f32& DragDuration() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragDuration; }

        using Instance::IsValid;

        // The keyed ctor LoadNativeParticleParams inlines: resolve (class, luCollectionKey),
        // wrap it, and fall back to a zeroed 0x90-byte data area when the collection is absent.
        nativeparticleparams(u64 luCollectionKey, void* lpOwner)
            : Instance(FindCollection(KU_NATIVEPARTICLEPARAMS_CLASS_KEY, luCollectionKey), lpOwner)
        {
            if (!mpAttributeData)
                mpAttributeData = DefaultDataArea(KU_LAYOUT_SIZE);
        }

    };
}
}
