#pragma once

#include <cstddef>   // offsetof (the _AssertLayout pins)

#include "types.hpp"
#include "SharedClasses/Physics/Props/BrnPhysicsPropTypeData.h"   // PropTypeData, PropPartTypeData, KU_MAX_PROP_TYPES, KU_MAX_PROP_PART_TYPES
#include "GameShared/GameClasses/Core/CgsAssert.h"                 // CgsDev::Assert (GetType bounds asserts)
#include "rw/rwcore_structs.h"                                      // rw::Resource (FixUp/FixDown declarations)
#define CGS_ARTIST_BRNPROPPHYSICSDATAHEADER_H_FILE "..\\..\\..\\SharedClasses\\Physics\\Props\\BrnPropPhysicsDataHeader.h"   // ARTIST 0x82277C50's assert path (line layout below stays)
// BrnPhysics::Props::PropPhysicsDataHeader — the prop-physics resource header, and the whole
// content of PROPS/PROPPHYSICS.BUNDLE (resource 0xD75C5932, type 0x1000F). Four leading
// uint32_t counts/size, three FIXED-SIZE pointer arrays (prop types / part types / collision
// volumes), then a build timestamp; the records those arrays point at live in an arena
// immediately after the header, inside the same resource.
//
// Member set and array bounds are DecFIGS DWARF ground truth
// (references/DecFIGS/dwarfdump/.../BrnPropPhysicsDataHeader.h: `PropTypeData *[500]`,
// `PropPartTypeData *[300]`, `VolRef::Volume *[2048]`, trailing `uint32_t muTimeStamp`), and
// every one of those bounds is independently pinned by the array base offsets in the X360
// FixUp @0x8267F570: +0x10, +0x7E0, +0xC90 -- i.e. 500 and 300 four-byte slots between them.
//
// LOADED IN PLACE: the native resource blob is this object. FixUp only adds
// the resource load base to each serialised offset slot. _AssertLayout pins
// the ARTIST table offsets and native 0x2C94-byte header.
//
// Line layout: the declarations sit on their DecFIGS DWARF lines (KU_MAX_PROP_PHYSICS_VOLUMES
// h:41, class h:55, methods h:60..h:102, members h:131..h:142) and GetType's two asserts on
// h:173/h:174, the lines ARTIST bakes into its out-of-line copy (0x82277C50) and every inlined
// one (PropCellManager::ActivateCell, PropEntityModule::GenerateDispatchLists, ...).

namespace BrnPhysics
{

namespace Props
{





static const uint32_t KU_MAX_PROP_PHYSICS_VOLUMES = 2 * 1024;

// GetType @ 0x82277C50 (an out-of-line copy of the header inline) overrides the LegacySrc
// version: TWO bounds asserts -- liTypeId < KU_MAX_PROP_TYPES (0x1F4 == 500) and
// liTypeId < muNumberOfPropTypes -- then `return mapPropTypes[liTypeId];` unconditionally
// (no null-on-overflow guard). Construct/Prepare/Release/Destruct/GetSizeInBytes/Refix are
// declared per the DWARF and bodied by their own recon passes.






class PropPhysicsDataHeader
{
public:



    void Construct();



    bool Prepare();



    bool Release();



    void Destruct();


    inline uint32_t GetSizeInBytes() const;



    void FixUp(const rw::Resource& lBaseResource);



    void FixDown(const rw::Resource& lBaseResource);




    void Refix(const void* lpSrc, void* lpDest);



    inline const PropTypeData* GetType(uint32_t liTypeId) const;


    inline uint32_t GetNumberOfPropTypes() const;



    inline const PropPartTypeData* GetPartType(uint32_t liPartTypeId) const;

    // The data compiler's build stamp; the shipped resource carries 0x47AAE3EA == 2008-02-07.
    inline uint32_t GetTimeStamp() const;

    // Compile-time-only layout pin (see the block at the bottom of this header).
    static void _AssertLayout();
























private:
    uint32_t muNumberOfPropTypes;        // +0x00
    uint32_t muNumberOfVolumeTypes;      // +0x04
    uint32_t muNumberOfPartTypes;        // +0x08

    uint32_t muSizeInBytes;              // +0x0C

    PropTypeData* mapPropTypes[KU_MAX_PROP_TYPES];                    // +0x10

    PropPartTypeData* mapPropPartTypes[KU_MAX_PROP_PART_TYPES];       // native +0x7E0

    rw::collision::Volume* mapVolumeTypes[KU_MAX_PROP_PHYSICS_VOLUMES];  // native +0xC90
    uint32_t muTimeStamp;                // native +0x2C90
};

// DWARF BrnPropPhysicsDataHeader.h:75. The serialised total (header + record arena), which
// is what PropPhysicsResourceType::GetSerialisedResourceDescriptor reports as entry0's size.
//
// DATA NOTE: on the X360 disk this word is written LITTLE-endian while the three counts
// beside it are big-endian (an ARTIST bake-tool anomaly, same class as the PropGraphicsList
// one) -- so the console would read 0xE0360100 for a 0x136E0-byte resource and this accessor
// is effectively dead there. The converter recomputes it correctly for the widened blob, so
// on PC it really is the resource size.
inline uint32_t
PropPhysicsDataHeader::GetSizeInBytes() const
{
    return muSizeInBytes;
}

inline uint32_t
PropPhysicsDataHeader::GetTimeStamp() const
{
    return muTimeStamp;
}




// 0x82277C50 - reconstructed store-for-store from the X360 asm (OVERRIDES the reference inline).
inline const PropTypeData*
PropPhysicsDataHeader::GetType(uint32_t liTypeId) const
{

    CGS_ASSERT_AT(liTypeId < KU_MAX_PROP_TYPES, "liTypeId < KU_MAX_PROP_TYPES", CGS_ARTIST_BRNPROPPHYSICSDATAHEADER_H_FILE, 173);
    CGS_ASSERT_AT(liTypeId < muNumberOfPropTypes, "liTypeId < muNumberOfPropTypes", CGS_ARTIST_BRNPROPPHYSICSDATAHEADER_H_FILE, 174);
    return mapPropTypes[liTypeId];
}

inline uint32_t
PropPhysicsDataHeader::GetNumberOfPropTypes() const
{
    return muNumberOfPropTypes;
}

// GetPartType's reference inline used CgsDev::Assert::PrintStringed directly -- replaced by the
// project CGS_ASSERT front-end. (No ARTIST copy bakes its line.)
inline const PropPartTypeData*
PropPhysicsDataHeader::GetPartType(uint32_t liPartTypeId) const
{
    CGS_ASSERT(liPartTypeId < muNumberOfPartTypes, "liPartTypeId < muNumberOfPartTypes");
    return mapPropPartTypes[liPartTypeId];
}

// Native table bases are used directly by ARTIST FixUp/FixDown @0x8267F570/658.
inline void PropPhysicsDataHeader::_AssertLayout()
{
    PropTypeData::_AssertLayout();
    PropPartTypeData::_AssertLayout();
    CGS_STATIC_ASSERT((KU_MAX_PROP_TYPES == 500), "mapPropTypes[500]");
    CGS_STATIC_ASSERT((KU_MAX_PROP_PART_TYPES == 300), "mapPropPartTypes[300]");
    CGS_STATIC_ASSERT((KU_MAX_PROP_PHYSICS_VOLUMES == 2048), "mapVolumeTypes[2048]");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, muNumberOfPropTypes) == 0x0), "PropPhysicsDataHeader::muNumberOfPropTypes @0x0");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, muNumberOfVolumeTypes) == 0x4), "PropPhysicsDataHeader::muNumberOfVolumeTypes @0x4");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, muNumberOfPartTypes) == 0x8), "PropPhysicsDataHeader::muNumberOfPartTypes @0x8");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, muSizeInBytes) == 0xC), "PropPhysicsDataHeader::muSizeInBytes @0xC");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, mapPropTypes) == 0x10), "PropPhysicsDataHeader::mapPropTypes @0x10");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, mapPropPartTypes) == 0x7E0), "PropPhysicsDataHeader::mapPropPartTypes @0x7E0");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, mapVolumeTypes) == 0xC90), "PropPhysicsDataHeader::mapVolumeTypes @0xC90");
    CGS_STATIC_ASSERT((offsetof(PropPhysicsDataHeader, muTimeStamp) == 0x2C90), "PropPhysicsDataHeader::muTimeStamp @0x2C90");
    CGS_STATIC_ASSERT((sizeof(PropPhysicsDataHeader) == 0x2C94), "native prop physics header size");
    CGS_STATIC_ASSERT((__alignof(PropPhysicsDataHeader) == 4), "native prop physics header alignment");
}

}
}
