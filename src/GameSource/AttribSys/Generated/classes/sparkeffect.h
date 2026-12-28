#pragma once

// Attrib::Gen::sparkeffect -- generated AttribSys class (spark-effect burst
// parameters, fed to BrnEffects::EffectsModule::Prepare). Reconstructed from
// BURNOUT_X360_ARTIST.XEX:
//   Attrib::Gen::sparkeffect::sparkeffect @ 0x8227EC10
//
// class-sourced (no DWARF for this TU) -- same generated-ctor pattern as the sibling generated classes shotgroup
// / debrisparams / iceanim. The X360 build inlines the generated accessor / `using Instance::...` API away, so
// the constructor is the only sparkeffect function in the ledger (minimal, X360-faithful recon). 0x8227EC10 is
// the keyed constructor; 0x827DCA68 is the (Collection *, void *) one with the class check. Derives from
// Attrib::Instance.
#include "types.hpp"                                                          // u32
#include "rw/math/vpu/types.h"                                                // Vector4 (the colour / lifetime slots)
#include <cstring>                                                            // std::memcpy (TextAt)
#include "types.hpp"                                                            // uintptr_t  (TextAt)
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/common/attribinstance.h"
#include "GameSource/AttribSys/Generated/attrib_findcollection.h"   // Attrib::FindCollection (canonical)

namespace Attrib
{
namespace Gen
{
    class sparkeffect : private Instance
    {
    public:
        // The sparkeffect class key the ctor resolves its collection against. The X360
        // ctor builds this as the low 32 bits of a 64-bit immediate (0xCAF7F032_BCD68E9C);
        // Hex-Rays collapses the call to the single int FindCollection(-1126789476) --
        // the high half is a dead/incidental upper word of the 64-bit immediate load, not
        // a second argument (FindCollection reads only a 32-bit key here, matching the
        // sibling shotgroup ctor's shape).
        static const int KI_SPARKEFFECT_CLASS = -1126789476; // 0xBCD68E9C

        // The FULL 64-bit class key Attrib::FindCollection resolves against -- the
        // doubleword the X360 ctor stages in r3 with lis/ori + insrdi. KI_KI_SPARKEFFECT_CLASS
        // above is only its LOW word (which is what Hex-Rays surfaces, and what this
        // header used to pass to the old one-key FindCollection(int)); the class
        // registry is keyed by the whole doubleword, so the low word alone MISSES.
        static const u64 KU_SPARKEFFECT_CLASS_KEY = 0xCAF7F032BCD68E9CULL;

        // ====================================================================
        // The generated per-attribute accessor API, modelled back out of the
        // X360's inlined reader (the same convention boostparamsasset.h and
        // vehicleengine.h already use). The accessors' names and types are DWARF's
        // (sparkeffect.h); the offsets are the loads of EffectsModule::Prepare
        // 0x8229E910..0x8229E9E0, which copies this 0x90-byte data area into one
        // SparkArray, the colour at +0x30 first.
        // The layout size is the ctor's own DefaultDataArea(0x90) argument.
        // ====================================================================
        static const u32 KU_LAYOUT_SIZE = 0x90;

        // DWARF sparkeffect.h: the accessors read the class layout block, a _LayoutStruct with one member per attribute (largest first, then in
        // reverse-alphabetical order).
        struct _LayoutStruct
        {
            Vector4      SparkRandomColour4;              // +0x00
            Vector4      SparkRandomColour3;              // +0x10
            Vector4      SparkRandomColour2;              // +0x20
            Vector4      SparkRandomColour1;              // +0x30
            rw::math::vpu::Vector4 SparkLifetimes;                  // +0x40
            const char*  TextureName;                     // +0x50
            f32          T1_VelocityInheritanceMin;       // +0x54
            f32          T1_VelocityInheritanceMax;       // +0x58
            f32          SpawnLineLengthMin;              // +0x5C
            f32          SpawnLineLengthMax;              // +0x60
            f32          RadiusVariancePercentage;        // +0x64
            f32          Radius;                          // +0x68
            f32          NumParticlesPerImpactMin;        // +0x6C
            f32          NumParticlesPerImpactMax;        // +0x70
            f32          MotionBlurTime;                  // +0x74
            f32          GravityStrength;                 // +0x78
            f32          DragTerminalVelocityScale;       // +0x7C
            f32          DragInitialVelocityScale;        // +0x80
            f32          DragDuration;                    // +0x84
            f32          Bounciness;                      // +0x88
        };

        const rw::math::vpu::Vector4& SparkRandomColour1() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SparkRandomColour1; }
        const rw::math::vpu::Vector4& SparkRandomColour2() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SparkRandomColour2; }
        const rw::math::vpu::Vector4& SparkRandomColour3() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SparkRandomColour3; }
        const rw::math::vpu::Vector4& SparkRandomColour4() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SparkRandomColour4; }
        const rw::math::vpu::Vector4& SparkLifetimes() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SparkLifetimes; }
        const char* const& TextureName() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->TextureName; }   // no test for a missing layout: ARTIST 0x8229E958
        const f32& Radius() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Radius; }
        const f32& MotionBlurTime() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->MotionBlurTime; }
        const f32& GravityStrength() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->GravityStrength; }
        const f32& DragTerminalVelocityScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragTerminalVelocityScale; }
        const f32& DragInitialVelocityScale() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragInitialVelocityScale; }
        const f32& DragDuration() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->DragDuration; }
        const f32& Bounciness() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->Bounciness; }

        // ⭐ ADDITIVE 2026-09-06 (spark-producer wave). Six more slots of the SAME 0x90 layout,
        // every one of them a load in BrnEffects::EffectsModule::HandleSparkContacts @0x822906A8
        // off `lwz r10, 4(r30)` with r30 == &mSparkParams[type]:
        //   0x82290878 lfs f0,  0x5C(r10) / 0x82290880 lfs f13, 0x60(r10)
        //        -> min/max of the RANDOM SEGMENT LENGTH the spark line is drawn along
        //           (the result multiplies the normalised friction-stress direction);
        //   0x82290930 lfs f12, 0x70(r8)  / 0x82290934 lfs f0,  0x6C(r8)
        //        -> min/max of the number of sparks, which lands in the event's mfNumSparks;
        //   0x822909D0 lfs f0,  0x54(r10) / 0x82290A0C lfs f0,  0x58(r10)
        //        -> the event's mfVelocityInheritanceMin / Max, copied straight through.
        // ⚠ SAME FLAG AS THE BLOCK ABOVE: the names are the CONSUMER'S, not the schema's.
        const f32& T1_VelocityInheritanceMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->T1_VelocityInheritanceMin; }
        const f32& T1_VelocityInheritanceMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->T1_VelocityInheritanceMax; }
        const f32& SpawnLineLengthMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpawnLineLengthMin; }
        const f32& SpawnLineLengthMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->SpawnLineLengthMax; }
        const f32& NumParticlesPerImpactMin() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumParticlesPerImpactMin; }
        const f32& NumParticlesPerImpactMax() const { return static_cast<const _LayoutStruct*>(GetLayoutPointer())->NumParticlesPerImpactMax; }

        using Instance::IsValid;

        // Construct over the sparkeffect collection, optionally owned by lpOwner.
        // ARTIST 0x827DCA68, called for the four sparkeffect members of EffectsModule (0x827E36EC..0x827E36F8, both arguments 0).
        explicit sparkeffect(Collection* lpCollection = 0, void* lpOwner = 0);
        // The X360 ctor's r4 IS the collection key (it is passed straight through to
        // FindCollection(class, key)); EffectsModule::Prepare @0x8229E690 hands it
        // Attrib::StringToKey("376835"/"376836"/"376837"/"554431"). Additive (2026-09-02).
        sparkeffect(u64 luCollectionKey, void* lpOwner);

    };

    inline sparkeffect::sparkeffect(u64 luCollectionKey, void* lpOwner)
        : Instance(FindCollection(KU_SPARKEFFECT_CLASS_KEY, luCollectionKey), lpOwner)
    {
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x90u);
    }

    // The Instance chain, the class check and the default data area (0x90 bytes), as debrisparams.
    inline sparkeffect::sparkeffect(Collection* lpCollection, void* lpOwner)
        : Instance(lpCollection, lpOwner)
    {
        if (GetClass() != KU_SPARKEFFECT_CLASS_KEY && GetClass() != 0)
            AssertOnClassCheck(GetClass(), KU_SPARKEFFECT_CLASS_KEY, GetCollection());
        if (!mpAttributeData)
            mpAttributeData = DefaultDataArea(0x90u);
    }
}
}
