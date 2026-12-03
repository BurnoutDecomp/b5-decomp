#include "GameSource/Physics/BrnContactGenerationList.h"
#include "GameShared/GameClasses/SceneManager/CgsEntityId.h"   // CgsSceneManager::EntityId

#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT

// Both AddEntry overloads assert on their header lines (BrnContactGenerationList.h:60 / :75,
// BRN_CONTACTGENERATIONLIST_H_FILE in the header) while ARTIST keeps them out of line.

// =====================================================================================================
// BrnPhysics::ContactGenList::AddEntry(VolumeInstanceId, VolumeInstanceId, u8, u8)  @0x825B58F0
//
// Append one collision-pair entry (two volume-instance ids + their per-volume-instance offsets) to the
// fixed 128-slot contact-generation list. Producers: DeformableObject::DoBodyPartWorldContactGeneration
// and ::DoDetachedWheelWorldContactGeneration (one call per emitted primitive-vs-triangle contact).
//
// asm-exact store-for-store (0x825B58F0):
//   * assert miNumEntries < miMaxEntries (128) BEFORE the write (non-gating FireAssert; the blt skips
//     only the assert block, then falls through to the stores -- the write runs regardless).
//   * std r30,8(24n+this)  => maEntries[n].mIdA (8B, arg r4)
//   * std r29,0x10(...)    => maEntries[n].mIdB (8B, arg r5)
//   * stbx r28 @24(n+1)... => maEntries[n].mIdAVolInstOffset (arg r6, entry+16)
//   * stb  r27,0x19(24n)   => maEntries[n].mIdBVolInstOffset (arg r7, entry+17)
//   * lwz/addi+1/stw 0xC08 => ++miNumEntries.
// The EntityId (4-byte) overload is a separate console symbol -- declared, not homed by this TU.
// =====================================================================================================
namespace BrnPhysics
{
    void ContactGenList::AddEntry(CgsSceneManager::VolumeInstanceId lIdA,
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

    // =================================================================================================
    // ContactGenList::Construct -- the X360 CreateIOBuffer<ContactGenList> template runs
    // T::Construct after the alloc, and so does the PC one now: CreateIOBuffer<T> runs
    // T::Construct (2026-08-15).
    // The console inline (@0x8262AFC8..0x8262AFD4): `stw 0, 0xC08(list)` (miNumEntries = 0) +
    // the IOBuffer status raise (`li 1 ; stb 0(list)`).
    // =================================================================================================
    void ContactGenList::Construct()
    {
        CgsModule::IOBuffer::Construct();
        miNumEntries = 0;
    }

    // =================================================================================================
    // ContactGenList::AddEntry(EntityId, EntityId, u8, u8)  @0x825B59B0 -- the 4-byte-entity-id
    // overload. asm-exact:
    //   * assert miNumEntries < 128 BEFORE the writes (non-gating; header line :75);
    //   * mIdA = (u64)lIdA << 32 (`sldi r30,32 ; std +8`), mIdB = (u64)lIdB << 32 (`std +0x10`)
    //     -- an entity-only volume-instance id (volume word zero);
    //   * the two offset bytes at entry+16/+17; then ++miNumEntries.
    // Callers: StartVehicleContactGeneration (the two simple-traffic pair-list markers) + the
    // Do*ContactGeneration family.
    // =================================================================================================
    void ContactGenList::AddEntry(CgsSceneManager::EntityId lIdA, CgsSceneManager::EntityId lIdB,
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

    // GetNumEntries / GetEntry are header-inline (BrnContactGenerationList.h).
}
