#include "GameShared/GameClasses/Sound/Playback/CgsRegistry.h"
#include "GameShared/GameClasses/Sound/Playback/CgsDataStructures.h"

#include <cstddef>
#include <cstring>
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint ([registry-stale])
#define CGS_ARTIST_CGSREGISTRY_FILE "..\\..\\..\\GameShared\\GameClasses\\Sound/Playback/CgsRegistry.cpp"
// CgsSound::Playback::Registry out-of-line members.
//
// Reconstructed store-for-store from the X360:
//   Registry::Registry(const RegistrySpec&)  @ 0x82692C38
//   Registry::AddEntity(const Entity&)        @ 0x82692DA0
//
// HOST-WIDTH FLAG: on X360 the table is carved in place out of the Registry's own
// memory image -- the slot array, the entity data blob, and the string table all
// live contiguously after the 7-word header (the asm forms mpu8Data as
// `this + (capacity + 7) words` and mpcStringTable as `mpu8Data + muDataSize`).
// That byte arithmetic is 4-byte-pointer specific. The reconstruction keeps the
// SEMANTICS by NAME (slots cleared, data ptr just past the slots, string-table
// ptr just past the data) but derives the data pointer from the named slot array,
// not from a hand-computed `(capacity + 7) * 4` offset, so it is faithful on the
// 64-bit host. FLAGGED where the absolute X360 offset would have been assumed.
namespace CgsSound
{
namespace Playback
{
// =============================================================================
// Registry::Registry  @ 0x82692C38
// =============================================================================
Registry::Registry(const RegistrySpec& lSpec)
{
    // *a1 = 0; a1[1] = *a2; a1[2] = a2[1]; a1[4] = a2[2].
    mu32EntityCount    = 0;
    mu32EntityCapacity = lSpec.mu32EntityCount;
    muDataSize         = lSpec.muDataSize;
    muStringTableSize  = lSpec.muStringTableSize;

    // Zero every hash-table slot. X360: the `do { *v3 = 0; ... } while (v4 <
    // capacity)` loop over a1[7..7+capacity).
    const Entity** lppSlot = GetFirstEntity();
    for (u32 luI = 0; luI < mu32EntityCapacity; ++luI)
    {
        lppSlot[luI] = 0;
    }

    // mpu8Data = address just past the slot array (X360: this + (capacity + 7)
    // words). FLAG (host-width): derived from the named slot array end rather than
    // the X360 `4 * (capacity + 7)` byte offset.
    mpu8Data = GetDataStart();

    // mpcStringTable = mpu8Data + muDataSize when a string table exists, else null.
    // X360: `if (muStringTableSize) v9 = a1 + muDataSize + v7; else v9 = 0`.
    mpcStringTable = GetStringTableStart();   // null when there is no string table (the accessor's own test)

    // assert rw::IsMemAligned(mpu8Data, KU32_DEFAULT_ALIGNMENT) (CgsRegistry.h:289).
    // X360: `(v8 & 3) != 0` -> the data pointer must be 4-byte aligned. FLAG: the
    // rw::IsMemAligned/KU32_DEFAULT_ALIGNMENT pair is not yet homed in src; the
    // low-2-bits test below is the faithful X360 predicate for the default
    // (4-byte) alignment it was instantiated with.
    CGS_ASSERT_AT((reinterpret_cast<uintptr_t>(mpu8Data) & 3u) == 0u,
               "rw::IsMemAligned(mpu8Data, KU32_DEFAULT_ALIGNMENT)", CGS_ARTIST_CGSREGISTRY_H_FILE, 289);

    // assert capacity > 0 and a power of two (CgsRegistry.h:293).
    // X360: fail when `!v10 || ((v10 - 1) & v10) != 0`.
    CGS_ASSERT_STREAM_AT(mu32EntityCapacity != 0 &&
                   ((mu32EntityCapacity - 1) & mu32EntityCapacity) == 0,
               "Length of hash table must be more than 0 and a power of 2\n", CGS_ARTIST_CGSREGISTRY_H_FILE, 293);

    // a1[6] = capacity - 1.
    muNameHashMask = mu32EntityCapacity - 1;
}

// =============================================================================
// Registry::AddEntity  @ 0x82692DA0
// =============================================================================
bool Registry::AddEntity(const Entity& lEntity)
{
    if (mu32EntityCount < mu32EntityCapacity)
    {
        CGS_ASSERT_STREAM_AT(lEntity.mTypeName.GetValue() != 0, "Improperly initialized Entity.",
                             CGS_ARTIST_CGSREGISTRY_H_FILE, 305);

        uintptr_t luNameHash = lEntity.mName.GetValue();
        uintptr_t luMaskedHash = (luNameHash >> 1) & muNameHashMask;
        CGS_ASSERT_STREAM_AT(luMaskedHash < mu32EntityCapacity, "Masked hash has gone out of range\n",
                             CGS_ARTIST_CGSREGISTRY_H_FILE, 311);

        // The first empty slot from the masked hash on, wrapping round to the start.
        u32 luStart = static_cast<u32>(luMaskedHash);
        u32 luIndex;
        const Entity** lppEntity = GetFirstEntity();
        for (luIndex = luStart; luIndex < mu32EntityCapacity; ++luIndex)
        {
            if (lppEntity[luIndex] == 0)
            {
                lppEntity[luIndex] = &lEntity;
                ++mu32EntityCount;
                return true;
            }
        }
        for (luIndex = 0; luIndex < luStart; ++luIndex)
        {
            if (lppEntity[luIndex] == 0)
            {
                lppEntity[luIndex] = &lEntity;
                ++mu32EntityCount;
                return true;
            }
        }
    }
    return false;
}

void Registry::FixUp()
{

    const uintptr_t luBase = reinterpret_cast<uintptr_t>(this);
    mpcStringTable = reinterpret_cast<char*>(
        luBase + reinterpret_cast<uintptr_t>(mpcStringTable));
    mpu8Data = reinterpret_cast<u8*>(
        luBase + reinterpret_cast<uintptr_t>(mpu8Data));

    const Entity** lppEntity = GetFirstEntity();
    for (u32 luI = 0; luI < mu32EntityCapacity; ++luI)
    {
        if (lppEntity[luI] == 0)
            continue;

        lppEntity[luI] = reinterpret_cast<const Entity*>(
            luBase + reinterpret_cast<uintptr_t>(lppEntity[luI]));
        // ARTIST 0x826A2374..0x826A2388 dispatches directly through the fixer.
        const IEntityFixer* lpFixer = IEntityFixer::GetFixer(lppEntity[luI]->mTypeName);
        lpFixer->FixUp(*const_cast<Entity*>(lppEntity[luI]));
    }
}

void Registry::Resolve(const Registry& arRegistry)
{
    const Entity* const* lppEntity = GetFirstEntity();
    for (u32 luI = 0; luI < mu32EntityCapacity; ++luI)
    {
        if (lppEntity[luI] == 0)
            continue;

        // ARTIST 0x82689CA4..0x82689CC0 reloads the slot after looking up its fixer.
        const IEntityFixer* lpFixer = IEntityFixer::GetFixer(lppEntity[luI]->mTypeName);
        lpFixer->Resolve(*const_cast<Entity*>(lppEntity[luI]), arRegistry);
    }
}

const Entity* Registry::Import(u8* apu8Base, const Entity& arEntity,
                               const Registry& arFrom) const
{
    const std::ptrdiff_t liOffset =
        reinterpret_cast<const u8*>(&arEntity) - arFrom.GetDataStart();
    Entity* lpImported = reinterpret_cast<Entity*>(apu8Base + liOffset);
    // DWARF CgsRegistry.cpp:97 liRelocation, :99 lpEntity, :103 lpFixer: ARTIST (0x826A22A8) calls Relocate straight
    // off GetFixer's result, with no null test of its own.
    const IEntityFixer* lpFixer = IEntityFixer::GetFixer(arEntity.mTypeName);
    lpFixer->Relocate(*lpImported, apu8Base, *this, arFrom);
    return lpImported;
}

Registry& Registry::operator+=(Registry& lOther)
{
    lOther.Resolve(*this);

    CGS_ASSERT_AT(mpu8Data, "mpu8Data", CGS_ARTIST_CGSREGISTRY_FILE, 45);
    CGS_ASSERT_AT(lOther.mpu8Data, "lOther.mpu8Data", CGS_ARTIST_CGSREGISTRY_FILE, 46);
    CGS_ASSERT_STREAM_AT(lOther.GetEntityCount() <= GetAvailableEntityCount(),
        "The Registry has overgrown it's entity limits by ["
            << lOther.mu32EntityCount - GetAvailableEntityCount() << "] entities.",
        CGS_ARTIST_CGSREGISTRY_FILE, 58);
    CGS_ASSERT_STREAM_AT(lOther.GetUsedSpace() <= GetAvailableSpace(),
        "The Registry has overgrown it's size by ["
            << lOther.GetUsedSpace() - GetAvailableSpace() << " ] bytes.",
        CGS_ARTIST_CGSREGISTRY_FILE, 62);

    const Entity** lppOtherEntity = lOther.GetFirstEntity();

    std::memcpy(mpu8Data, lOther.GetDataStart(), lOther.GetUsedSpace());
    u8* lpu8BaseAddress = mpu8Data;
    mpu8Data += lOther.GetUsedSpace();

    // The strings are copied only when they fit (0x826C0654).
    if (lOther.GetUsedStringTable() <= GetAvailableStringTable())
    {
        std::memcpy(mpcStringTable, lOther.GetStringTableStart(), lOther.GetUsedStringTable());
        mpcStringTable += lOther.GetUsedStringTable();
    }

    for (u32 lu32I = 0; lu32I < lOther.mu32EntityCapacity; ++lu32I)
    {
        if (lppOtherEntity[lu32I] != 0)
        {
            const Entity* lpkEntity = Import(lpu8BaseAddress, *lppOtherEntity[lu32I], lOther);
            AddEntity(*lpkEntity);
        }
    }
    return *this;
}

// =============================================================================
// Registry::Dump
//
// Debug TTY dump: one line per occupied slot (index, entity name, entity type), the
// slot occupancy, then the data-blob usage. A slot whose value lies below the
// registry itself still holds a fixed-down offset; it is rebased for the print and
// the blob usage is then computed in the fixed-down (offset) form.
// =============================================================================
void Registry::Dump()
{
    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        *CgsDev::Log::gpDebugPrint << "Dumping Registry (" << static_cast<void*>(this) << ")\n";

    const Entity** lppFirstEntity = GetFirstEntity();
    bool lbFixedDown = false;
    for (u32 luI = 0; luI < mu32EntityCapacity; ++luI)
    {
        const Entity* lpEntity = lppFirstEntity[luI];
        if (lpEntity == 0)
            continue;

        if (reinterpret_cast<uintptr_t>(lpEntity) < reinterpret_cast<uintptr_t>(this))
        {
            lpEntity = reinterpret_cast<const Entity*>(
                reinterpret_cast<uintptr_t>(this) + reinterpret_cast<uintptr_t>(lpEntity));
            lbFixedDown = true;
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "  " << luI << ": Name " << lpEntity->GetName()
                                       << " Type " << lpEntity->GetTypeName() << "\n";
        }
    }

    if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint << "Used " << mu32EntityCount << " of " << mu32EntityCapacity
                                   << " entries\n";
    }

    // In the fixed-down form, mpu8Data is relative to the header and slot table.
    if (lbFixedDown)
    {
        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
        {
            *CgsDev::Log::gpDebugPrint
                << "Used " << static_cast<u32>(reinterpret_cast<uintptr_t>(mpu8Data)
                    - mu32EntityCapacity * sizeof(*GetFirstEntity()) - offsetof(Registry, mapEntity))
                << " of " << static_cast<u32>(muDataSize)
                << " bytes available space; Registry is fixed down\n";
        }
    }
    else if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
    {
        *CgsDev::Log::gpDebugPrint
            << "Used " << static_cast<s32>(mpu8Data - GetDataStart())
            << " of " << static_cast<u32>(muDataSize)
            << " bytes available space\n";
    }
}

}
}
