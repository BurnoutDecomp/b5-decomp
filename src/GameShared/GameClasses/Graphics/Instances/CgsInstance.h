#ifndef CGS_GRAPHICS_INSTANCES_CGS_INSTANCE_H
#define CGS_GRAPHICS_INSTANCES_CGS_INSTANCE_H

// =============================================================================
// CgsGraphics::Instance / InstanceList
//   GameShared/GameClasses/Graphics/Instances/CgsInstance.h
//
// PROMOTED 2026-07-24 from the CgsInstance.cpp-local declarations (the
// WorldEntityModule TU needs the element layout by name). Reconstructed from
// BURNOUT_X360_ARTIST.XEX.
//
// Instance is the 80-byte (X360 on-disk) world-instance element. Field map
// attested by the WorldEntityModule consumers (RenderInstance @cpp:134 inline,
// LoadBackdropForZone @0x822EDBC8, UpdateBackdropSceneEntities @0x822D8730,
// GenerateDispatchLists @0x822D5AB0):
//   +0x00 model handle -> fixed up to the Model* at load (FixDown clears it)
//   +0x04 mi16BackdropZoneID (-1 = none) -- the zone this backdrop
//         stand-in represents
//   +0x08 muZoneNumber
//   +0x0C mfMaxDrawDistanceSq (compared against the scaled camera distance^2)
//   +0x10 mTransform (Matrix44Affine; world position = .Pos())
//
// The instance lists stream inside the TRK_UNIT%d_GR bundles; instances
// [0, muNumInstances) are the complete/real entries, and the tail
// [muNumInstances, muArraySize) holds the backdrop stand-in entries the world
// module swaps in for unloaded neighbour zones.
//
// *** ON-DISC LAYOUT (PVS wave 2026-07-27) ***
// These two structs are NOT host objects -- they ARE the streamed resource body
// (CgsGraphics::InstanceListResourceType relocates them in place, and the world
// data porter emits them as a byte-exact endian flip of the console blob). So
// every pointer field is a 32-BIT SLOT, resolved through the project's low-4 GB
// PointerFromU32 convention (the engine's whole root allocation is reserved
// below 4 GB -- CgsMemory::LowMemory). Declaring them with host-width pointers
// made sizeof(Instance) 96 instead of the console's 80 and put muArraySize at
// byte +8 instead of +4, so the InstanceList header read back as
// mpaInstances == (arraySize << 32 | instanceOffset) -- an immediate access
// violation in InstanceListResourceType::PostFixUp on the first TRK_UNIT load.
// Ptr32<T> keeps every `instance->mpModel->...` call site source-compatible
// while pinning the slot to 4 bytes; the static_asserts below are the
// regression tripwires.
// =============================================================================

#include "types.hpp"
#include "BrnCommonTypes.h"   // Matrix44Affine
#include "GameShared/GameClasses/Graphics/CgsSerialisedPtr.h"   // Ptr32<T> (the 32-bit slot)

#include <cstddef>
#include "types.hpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT_AT (GetInstanceModel's bounds check)

// ARTIST's assert string for the header's own bodies (0x828E5CA0: the relative include spelling).
#ifndef CGS_ARTIST_CGSINSTANCE_H_PATH
#define CGS_ARTIST_CGSINSTANCE_H_PATH "..\\..\\..\\GameShared\\GameClasses\\Graphics/Instances/CgsInstance.h"
#endif

namespace CgsGraphics
{
    const u32 KU_INSTANCE_DATA_VERSION_NUMBER = 1;   // DWARF CgsInstance.h:34

    struct Model;

    struct Instance
    {
        Ptr32<Model>   mpModel;               // +0x00 (fixed-up model pointer, 4-byte slot)
        s16            mi16BackdropZoneID;    // +0x04 (DWARF CgsInstance.h:90; -1 = not a backdrop link, ARTIST lhz at 0x822D8838)
        u16            mu16Pad;               // +0x06 (h:91)
        u32            muZoneNumber;          // +0x08
        f32            mfMaxDrawDistanceSq;   // +0x0C
        Matrix44Affine mTransform;            // +0x10 (position = .Pos())

        void FixUp(void* lpBaseAddress);
        void FixDown(void* lpBaseAddress);
        Model* GetModel() const { return mpModel.Get(); }   // DWARF CgsInstance.h:72, header-inline
        const Matrix44Affine& GetTransform() { return mTransform; }   // h:79
        s16 GetBackdropZoneID() { return mi16BackdropZoneID; }        // h:82
    };

    struct InstanceList
    {
        Instance* mpaInstances;    // 0x00 base of the instance buffer (DWARF CgsInstance.h:178; a 4-byte slot on X360)
        u32       muArraySize;     // 0x04 total Instance entries
        u32       muNumInstances;  // 0x08 complete Instance entries
        u32       muVersionNumber; // 0x0C

        // X360 0x827F9318 / 0x827F9478 -- the load-base relocation pair for the instance
        // buffer slot (FixUp also tripwires muVersionNumber == 1).
        void FixUp(void* lpBaseAddress);
        void FixDown(void* lpBaseAddress);
        Instance*     GetInstance(u32 luIndex) const;

        // DWARF CgsInstance.h:139, header-inline (no .cpp definition in any dump).
        u32 GetNumInstances() const { return muNumInstances; }
        u32 GetNumBackdrops() const { return muArraySize - muNumInstances; }   // DWARF header list

        // DWARF CgsInstance.h:159; defined in the header (its bounds check names CgsInstance.h:288 in
        // ARTIST: CountInstancesThatUseTexture 0x828E5C68 loads "Instance index out of range" with
        // `li r5,0x120` and keeps no out-of-line copy). Declared after Instance, which it indexes.
        const Model* const GetInstanceModel(u32 luIndex) const;
    };

    // Assert line :268, element line :271. ARTIST keeps the copy 0x822A3D90 and expands it in Load / UnloadBackdropForZone.
    inline Instance* InstanceList::GetInstance(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muArraySize, "Instance index out of range", CGS_ARTIST_CGSINSTANCE_H_PATH, 268);
        return &mpaInstances[luIndex];
    }

    inline const Model* const InstanceList::GetInstanceModel(u32 luIndex) const
    {
        CGS_ASSERT_AT(luIndex < muArraySize, "Instance index out of range", CGS_ARTIST_CGSINSTANCE_H_PATH, 288);
        return mpaInstances[luIndex].GetModel();   // DWARF CgsInstance.h:72 Instance::GetModel; ties at 98.5 with the raw slot read
    }

    // The console stride/offsets this whole subsystem is walked with.
    CGS_STATIC_ASSERT((sizeof(Instance) == 80), "Instance must be the console's 80-byte on-disc element");
    CGS_STATIC_ASSERT((sizeof(InstanceList) == 16), "InstanceList must be the console's 16-byte on-disc header");
    CGS_STATIC_ASSERT((offsetof(Instance, mTransform) == 0x10), "Instance::mTransform must be at +0x10");
}

#endif // CGS_GRAPHICS_INSTANCES_CGS_INSTANCE_H
