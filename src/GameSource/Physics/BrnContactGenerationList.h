#pragma once

// =====================================================================================================
// BrnPhysics::ContactGenList -- the fixed 128-slot contact-generation list the deformable-object physics
// fills with collision-pair entries (two volume-instance ids + their per-volume-instance offsets) during
// world-contact generation. Reconstructed from BURNOUT_X360_ARTIST.XEX; layout + method set + line
// numbers grounded by the DecFIGS DWARF (references/DecFIGS/dwarfdump/GameSource/Physics/
// BrnContactGenerationList.h) and the AddEntry asm @0x825B58F0.
//
// Base is CgsModule::IOBuffer (a 1-byte FlagSet8); the first ContactGenEntry lands at this+8 because the
// nested entry's leading VolumeInstanceId (a u64 member) forces 8-byte alignment. Entry stride is 24
// bytes (asm slwi-by-1/add/slwi-by-3 == n*24); miNumEntries sits at this+3080 (8 + 128*24).
//
// Producers: DeformableObject::DoBodyPartWorldContactGeneration / ::DoDetachedWheelWorldContactGeneration
// (one AddEntry per emitted primitive-vs-triangle contact).
// =====================================================================================================

#include "BrnCommonTypes.h"                                       // ::EntityId
#include "GameShared/GameClasses/Module/CgsIOBuffer.h"           // CgsModule::IOBuffer (base)
#include "GameShared/GameClasses/SceneManager/CgsVolumeInstanceId.h" // CgsSceneManager::VolumeInstanceId
#include "GameShared/GameClasses/Core/CgsAssert.h"                   // CGS_ASSERT_AT
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

// ARTIST asserts on this header's own path (string 0x82091448): AddEntry h:60 / h:75, GetEntry h:89.
#define BRN_CONTACTGENERATIONLIST_H_FILE "..\\..\\..\\GameSource\\Physics/BrnContactGenerationList.h"

namespace BrnPhysics
{
    // A class: ARTIST's CreateIOBuffer instantiation is ??$CreateIOBuffer@VContactGenList@BrnPhysics@@@... (0x82614CB0).
    class ContactGenList : public CgsModule::IOBuffer
    {
    public:
        // DWARF miMaxEntries -- the fixed slot count.
        static const s32 KI_MAX_ENTRIES = 128;

        // BrnContactGenerationList.h:41-46 (DWARF). One collision-pair entry; 18 real bytes padded
        // to a locked 24-byte stride (mau8Pad[6]). The two VolumeInstanceIds are 8 bytes each (u64
        // muId, no vptr); the two per-volume-instance offsets are single bytes.
        struct ContactGenEntry
        {
            CgsSceneManager::VolumeInstanceId mIdA;               // +0x00 (8B)
            CgsSceneManager::VolumeInstanceId mIdB;               // +0x08 (8B)
            u8                                mIdAVolInstOffset;  // +0x10
            u8                                mIdBVolInstOffset;  // +0x11
            u8                                mau8Pad[6];         // pad to a 24-byte stride
        };

        void Construct()
        {
            CgsModule::IOBuffer::Construct();
            miNumEntries = 0;
        }

        // @0x825B58F0 -- append one collision-pair entry to the list.
        void AddEntry(CgsSceneManager::VolumeInstanceId lIdA,
                      CgsSceneManager::VolumeInstanceId lIdB,
                      u8 lu8IdAVolInstOffset,
                      u8 lu8IdBVolInstOffset);

        // @0x825B59B0 -- the EntityId overload: each id goes in as a volume-instance id with volume word zero.
        void AddEntry(CgsSceneManager::EntityId lIdA, CgsSceneManager::EntityId lIdB, u8 lu8IdAVolInstOffset, u8 lu8IdBVolInstOffset);

        // DWARF h:84 / h:88, defined in the class: ARTIST has no copy of either and reads the count in
        // line (e.g. StartPartContactGeneration 0x8262C258..0x8262C260 `lwz 0xC08`).
        s32 GetNumEntries() const { return miNumEntries; }
        const ContactGenEntry& GetEntry(s32 liIndex) const
        {
            CGS_ASSERT_AT(liIndex < miNumEntries, "liEntry < miNumEntries", BRN_CONTACTGENERATIONLIST_H_FILE, 89);
            return maEntries[liIndex];
        }

    private:
        ContactGenEntry maEntries[KI_MAX_ENTRIES];   // +0x0008 (stride 24)
        s32             miNumEntries;                // +0x0C08 (3080)
    };

    // Both AddEntry overloads assert on this header's lines :60 / :75, so their bodies are here; ARTIST keeps one
    // out-of-line copy of each beside its callers.
    inline void ContactGenList::AddEntry(CgsSceneManager::VolumeInstanceId lIdA,
                                         CgsSceneManager::VolumeInstanceId lIdB,
                                         u8 lu8IdAVolInstOffset,
                                         u8 lu8IdBVolInstOffset)
    {
        CGS_ASSERT_AT(miNumEntries < KI_MAX_ENTRIES, "miNumEntries < miMaxEntries",
                      BRN_CONTACTGENERATIONLIST_H_FILE, 60);

        // No entry local: ARTIST re-reads miNumEntries and re-forms the element for every field
        // store (0x825B5954.., 0x825B596C.., 0x825B5984..).
        maEntries[miNumEntries].mIdA              = lIdA;
        maEntries[miNumEntries].mIdB              = lIdB;
        maEntries[miNumEntries].mIdAVolInstOffset = lu8IdAVolInstOffset;
        maEntries[miNumEntries].mIdBVolInstOffset = lu8IdBVolInstOffset;

        ++miNumEntries;
    }

    inline void ContactGenList::AddEntry(CgsSceneManager::EntityId lIdA, CgsSceneManager::EntityId lIdB,
                                         u8 lu8IdAVolInstOffset, u8 lu8IdBVolInstOffset)
    {
        CGS_ASSERT_AT(miNumEntries < KI_MAX_ENTRIES, "miNumEntries < miMaxEntries",
                      BRN_CONTACTGENERATIONLIST_H_FILE, 75);

        // Per-field re-indexing as in the VolumeInstanceId overload (0x825B5A1C.., 0x825B5A34..).
        maEntries[miNumEntries].mIdA.muId         = static_cast<u64>(static_cast<u32>(lIdA)) << 32;
        maEntries[miNumEntries].mIdB.muId         = static_cast<u64>(static_cast<u32>(lIdB)) << 32;
        maEntries[miNumEntries].mIdAVolInstOffset = lu8IdAVolInstOffset;
        maEntries[miNumEntries].mIdBVolInstOffset = lu8IdBVolInstOffset;

        ++miNumEntries;
    }
}
