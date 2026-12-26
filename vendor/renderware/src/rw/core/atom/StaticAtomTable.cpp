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
// linear-probe hash of NUL-terminated names to 16-bit atom ids (DecFIGS
// staticatomtable.h, atomsettings.h:98); see the layout and per-member notes in
// rw/core/atom/StaticAtomTable.h.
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
//   v4 = table->numAtomIDs  (lhz +0x10)
//   return (v3 % v4)                              ; divwu, result masked to 16 bits
// ---------------------------------------------------------------------------
StaticAtomTable::Members::AtomID StaticAtomTable::HashIDArrayIndex(const char* lpcKey) const
{
    const uint32_t luHash = rw::RwHash32String(lpcKey, KU_FNV_OFFSET_BASIS);
    const uint32_t luSlotCount = table->numAtomIDs;
    return static_cast<Members::AtomID>(luHash % luSlotCount);
}

// ---------------------------------------------------------------------------
// FindID @ 0x82C47A40
//
//   slot = startSlot = HashIDArrayIndex(key)
//   loop:
//     id = table->idArray[slot];  lrOutId = id             (sth +0x0C[2*slot])
//     if (id == 0xFFFF) return false                       ; empty slot: miss
//     s = table->atomNames + table->stringIndex[id]        (offset 4*id)
//     compare s against key byte-by-byte (break at the key's NUL)
//     if (equal) return true
//     slot = (slot + 1) % table->numAtomIDs                ; linear probe
//     if (slot == startSlot) return false                  ; wrapped: full miss
// ---------------------------------------------------------------------------
bool StaticAtomTable::FindID(const char* lpcKey, Members::AtomID& lrOutId) const
{
    uint32_t luSlot = HashIDArrayIndex(lpcKey);
    const uint32_t luStartSlot = luSlot;

    // ARTIST 0x82C47AD8-0x82C47AEC stores the probed ID before entering
    // the loop, and 0x82C47A74 reads that ID back for the string lookup.
    while ((lrOutId = table->idArray[luSlot]) != KU_EMPTY_SLOT)
    {
        // The byte difference and termination tests at 0x82C47A8C-0x82C47AB4
        // use strcmp semantics on the two pointers.
        if (strcmp(lpcKey, At(lrOutId)) == 0)
        {
            return true;
        }

        luSlot = (luSlot + 1) % table->numAtomIDs;
        if (luStartSlot == luSlot)
        {
            break;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// At @ 0x82C47B88
//   FindID(key, id);  return id;                   (lhz the u16 the probe wrote)
// Returns the atom id FindID stored (0xFFFF when it stopped on an empty slot).
// ---------------------------------------------------------------------------
StaticAtomTable::Members::AtomID StaticAtomTable::At(const char* lpcKey) const
{
    Members::AtomID luId;
    FindID(lpcKey, luId);
    return luId;
}

// ---------------------------------------------------------------------------
// Register @ 0x82C47900
//
//   slot = startSlot = HashIDArrayIndex(key)
//   if (idArray[slot] == 0xFFFF) -> insert at `slot`
//   else linear-probe: for each occupied slot compare the stored key; if it
//        matches, this key is already interned -> stop; otherwise advance the
//        slot (mod slotCount) until an empty slot is found -> insert there.
//
//   insert:
//     len = strlen(key)
//     idArray[slot] = luAtomId                             (sth, 2*slot)
//     stringIndex[luAtomId] = cursor - poolBase             (stw, 4*id)
//     copy key (incl. NUL) to cursor
//     cursor += len + 1
//     --table->freeAtomIDs                                  (sth +0x12)
// ---------------------------------------------------------------------------
void StaticAtomTable::Register(const char* lpcKey, Members::AtomID luAtomId)
{
    uint32_t luSlot = HashIDArrayIndex(lpcKey);

    Members::AtomID luSlotId = table->idArray[luSlot];
    if (luSlotId != KU_EMPTY_SLOT)
    {
        // ARTIST 0x82C47938-0x82C47978 inlines the string lookup and strcmp.
        do
        {
            if (strcmp(lpcKey, At(luSlotId)) == 0)
            {
                return;
            }

            luSlot = (luSlot + 1) % table->numAtomIDs;
            luSlotId = table->idArray[luSlot];
        }
        while (luSlotId != KU_EMPTY_SLOT);
    }

    // The scan through the terminator at 0x82C479A4-0x82C479C8 is strlen.
    // The XDK still assigns different registers to the slot and string-length scan.
    const size_t luLength = strlen(lpcKey);

    // ARTIST 0x82C479C4 indexes the offset table with the id's low 16 bits: the id is the
    // 16-bit AtomID of DecFIGS staticatomtable.h:74 (atomsettings.h:98).
    table->idArray[luSlot] = luAtomId;
    table->stringIndex[luAtomId] = static_cast<uint32_t>(table->atomNameTail - table->atomNames);

    // Treat the pool cursor as a C string destination, including the NUL
    // written by the byte-copy loop at 0x82C479F0-0x82C47A0C.
    strcpy(table->atomNameTail, lpcKey);

    table->atomNameTail += luLength + 1;
    --table->freeAtomIDs;
}

// ---------------------------------------------------------------------------
// Register (auto-id overload)
//
//   if (FindID(key, id)) return id                         ; already interned
//   id = table->nextAvailableID                             (lhz +0x14)
//   while (table->stringIndex[id] != 0xFFFFFFFF) ++id       ; 16-bit wrap
//   Register(key, id)
//   table->nextAvailableID = id + 1                         (sth +0x14)
//   return id
// ---------------------------------------------------------------------------
StaticAtomTable::Members::AtomID StaticAtomTable::Register(const char* lpcKey)
{
    Members::AtomID luId;
    if (!FindID(lpcKey, luId))
    {
        luId = table->nextAvailableID;
        while (table->stringIndex[luId] != 0xFFFFFFFFu)
        {
            luId = static_cast<Members::AtomID>(luId + 1);
        }

        Register(lpcKey, luId);
        table->nextAvailableID = static_cast<Members::AtomID>(luId + 1);
    }
    return luId;
}

// The process-wide atom table (a handle whose data block is installed at
// runtime; null until then).
StaticAtomTable globalAtomTable;

}  // namespace atom
}  // namespace core
}  // namespace rw
