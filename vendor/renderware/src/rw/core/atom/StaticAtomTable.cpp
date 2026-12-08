#include "rw/core/atom/StaticAtomTable.h"

#include "rw/RwHash32String.h"  // rw::RwHash32String (the hashing primitive @ 0x82BBC458)
#include <string.h>

// ===========================================================================
// rw::core::atom::StaticAtomTable -- out-of-line member home.
//
// Reconstructed store-for-store from BURNOUT_X360_ARTIST.XEX:
//     HashIDArrayIndex  @ 0x82C478A8
//     Register          @ 0x82C47900
//     FindID            @ 0x82C47A40
//     At                @ 0x82C47B88
//
// All four are scalar integer code (no VMX). The table is an open-addressing
// linear-probe hash of NUL-terminated names to 16-bit atom ids; see the layout
// and per-member notes in rw/core/atom/StaticAtomTable.h.
// ===========================================================================

namespace rw
{
namespace core
{
namespace atom
{

// ---------------------------------------------------------------------------
// HashIDArrayIndex @ 0x82C478A8
//   v3 = RwHash32String(key, 0x811C9DC5)        ; FNV-1 over the name
//   v4 = mpData->muHashSlotCount  (lhz +0x10)
//   return (v3 % v4)                              ; divwu, result masked to 16 bits
// ---------------------------------------------------------------------------
uint16_t StaticAtomTable::HashIDArrayIndex(const char* lpcKey) const
{
    const uint32_t luHash = rw::RwHash32String(lpcKey, KU_FNV_OFFSET_BASIS);
    const uint32_t luSlotCount = mpData->muHashSlotCount;
    return static_cast<uint16_t>(luHash % luSlotCount);
}

// ---------------------------------------------------------------------------
// FindID @ 0x82C47A40
//
//   slot = startSlot = HashIDArrayIndex(key)
//   loop:
//     id = mpData->mpHashSlots[slot];  *lpuOutId = id      (sth +0x0C[2*slot])
//     if (id == 0xFFFF) return false                       ; empty slot: miss
//     s = mpData->mpStringPoolBase + mpData->mpIdToOffset[id]   (offset 4*id)
//     compare s against key byte-by-byte (break at the key's NUL)
//     if (equal) return true
//     slot = (slot + 1) % mpData->muHashSlotCount          ; linear probe
//     if (slot == startSlot) return false                  ; wrapped: full miss
// ---------------------------------------------------------------------------
bool StaticAtomTable::FindID(const char* lpcKey, uint16_t* lpuOutId) const
{
    uint32_t luSlot = HashIDArrayIndex(lpcKey);
    const uint32_t luStartSlot = luSlot;

    // ARTIST 0x82C47AD8-0x82C47AEC stores the probed ID before entering
    // the loop, and 0x82C47A74 reads that ID back for the string lookup.
    while ((*lpuOutId = mpData->mpHashSlots[luSlot]) != KU_EMPTY_SLOT)
    {
        // The byte difference and termination tests at 0x82C47A8C-0x82C47AB4
        // use strcmp semantics on the two pointers.
        if (strcmp(lpcKey, At(*lpuOutId)) == 0)
        {
            return true;
        }

        luSlot = (luSlot + 1) % mpData->muHashSlotCount;
        if (luStartSlot == luSlot)
        {
            break;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// At @ 0x82C47B88
//   FindID(key, &id);  return id;                  (lhz the u16 the probe wrote)
// Returns the atom id FindID stored (0xFFFF when it stopped on an empty slot).
// ---------------------------------------------------------------------------
uint16_t StaticAtomTable::At(const char* lpcKey) const
{
    uint16_t luId;
    FindID(lpcKey, &luId);
    return luId;
}

// ---------------------------------------------------------------------------
// Register @ 0x82C47900
//
//   slot = startSlot = HashIDArrayIndex(key)
//   if (mpHashSlots[slot] == 0xFFFF) -> insert at `slot`
//   else linear-probe: for each occupied slot compare the stored key; if it
//        matches, this key is already interned -> stop; otherwise advance the
//        slot (mod slotCount) until an empty slot is found -> insert there.
//
//   insert:
//     len = strlen(key)
//     mpHashSlots[slot] = luAtomId                         (sth, 2*slot)
//     mpIdToOffset[luAtomId] = cursor - poolBase            (stw, 4*id)
//     copy key (incl. NUL) to cursor
//     cursor += len + 1
//     --mpData->muFreeSlots                                 (sth +0x12)
// ---------------------------------------------------------------------------
void StaticAtomTable::Register(const char* lpcKey, uint32_t luAtomId)
{
    uint32_t luSlot = HashIDArrayIndex(lpcKey);

    uint16_t luSlotId = mpData->mpHashSlots[luSlot];
    if (luSlotId != KU_EMPTY_SLOT)
    {
        // ARTIST 0x82C47938-0x82C47978 inlines the string lookup and strcmp.
        do
        {
            if (strcmp(lpcKey, At(luSlotId)) == 0)
            {
                return;
            }

            luSlot = (luSlot + 1) % mpData->muHashSlotCount;
            luSlotId = mpData->mpHashSlots[luSlot];
        }
        while (luSlotId != KU_EMPTY_SLOT);
    }

    // The scan through the terminator at 0x82C479A4-0x82C479C8 is strlen.
    // The XDK still assigns different registers to the slot and string-length scan.
    const size_t luLength = strlen(lpcKey);

    // ARTIST 0x82C479C4 indexes the offset table with the low 16 bits of the ID.
    // DecFIGS staticatomtable.h:74 declares a 16-bit AtomID. Narrow the stored ID
    // and offset-table index while the owning header still takes a 32-bit argument.
    mpData->mpHashSlots[luSlot] = static_cast<uint16_t>(luAtomId);
    mpData->mpIdToOffset[static_cast<uint16_t>(luAtomId)] =
        static_cast<uint32_t>(mpData->mpStringPoolCursor - mpData->mpStringPoolBase);

    // Treat the pool cursor as a C string destination, including the NUL
    // written by the byte-copy loop at 0x82C479F0-0x82C47A0C.
    strcpy(reinterpret_cast<char*>(mpData->mpStringPoolCursor), lpcKey);

    mpData->mpStringPoolCursor += luLength + 1;
    --mpData->muFreeSlots;
}

// ---------------------------------------------------------------------------
// Register (auto-id overload)
//
//   if (FindID(key, &id)) return id                        ; already interned
//   id = mpData->muNextAvailableID                          (lhz +0x14)
//   while (mpData->mpIdToOffset[id] != 0xFFFFFFFF) ++id     ; 16-bit wrap
//   Register(key, id)
//   mpData->muNextAvailableID = id + 1                      (sth +0x14)
//   return id
// ---------------------------------------------------------------------------
uint16_t StaticAtomTable::Register(const char* lpcKey)
{
    uint16_t luId;
    if (FindID(lpcKey, &luId))
    {
        return luId;
    }

    luId = mpData->muNextAvailableID;
    while (mpData->mpIdToOffset[luId] != 0xFFFFFFFFu)
    {
        luId = static_cast<uint16_t>(luId + 1);
    }

    Register(lpcKey, luId);
    mpData->muNextAvailableID = static_cast<uint16_t>(luId + 1);
    return luId;
}

// The process-wide atom table (a handle whose data block is installed at
// runtime; null until then).
StaticAtomTable globalAtomTable;

}  // namespace atom
}  // namespace core
}  // namespace rw
