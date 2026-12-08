#ifndef RW_CORE_ATOM_STATICATOMTABLE_H
#define RW_CORE_ATOM_STATICATOMTABLE_H

#include "types.hpp"

// ===========================================================================
// rw::core::atom::StaticAtomTable -- the RenderWare core "atom" string-interning
// table: a fixed-capacity open-addressing (linear-probe) hash table mapping a
// NUL-terminated byte string to a 16-bit atom id, backed by a packed string
// pool and an id->offset side table.
//
// OWNING HOME for the four X360 members (all scalar integer code):
//     rw::core::atom::StaticAtomTable::HashIDArrayIndex  @ 0x82C478A8
//     rw::core::atom::StaticAtomTable::Register          @ 0x82C47900
//     rw::core::atom::StaticAtomTable::FindID            @ 0x82C47A40
//     rw::core::atom::StaticAtomTable::At                @ 0x82C47B88
// plus the auto-id Register(const char*) overload and the id->string At(AtomID)
// accessor the runtime atom fix-up callbacks inline.
//
// DECLARATION (DecFIGS staticatomtable.h:70 / :115..:125, atomsettings.h:98): the object is a thin
// handle holding one pointer, `table`, to its Members block, dereferenced as `*this` at the head of
// every member (`lwz r11, 0(r3)`). AtomID is the 16-bit `uint16_t` typedef of atomsettings.h:98,
// declared inside Members; every id the members take, return or store has that type:
//   Register(const RwChar *, AtomID), AtomID Register(const RwChar *), AtomID At(const RwChar *) const,
//   const RwChar * At(AtomID) const, bool FindID(const RwChar *, AtomID &) const,
//   AtomID HashIDArrayIndex(const RwChar *) const (private).
//
//   StaticAtomTable                 (the `this` handle)
//     +0   Members* table
//
//   Members                         (the data block reached via table)
//     +0x00  RwChar*   atomNames        ; base of the packed NUL-terminated names
//     +0x04  RwChar*   atomNameTail     ; write cursor (== base + used bytes)
//     +0x08  uint32_t* stringIndex      ; id -> byte offset into the string pool
//                                       ;   (indexed by atom id, 4-byte stride)
//     +0x0C  AtomID*   idArray          ; hash slot -> atom id (2-byte stride);
//                                       ;   0xFFFF marks an empty slot
//     +0x10  AtomID    numAtomIDs       ; number of hash slots (the probe modulus)
//     +0x12  AtomID    freeAtomIDs      ; remaining insert capacity (Register --)
//     +0x14  AtomID    nextAvailableID  ; auto-id Register probe start
//
// All four members are integer/byte code (lwz/lhz/lbz/sth/stb/stw + divwu); no
// VMX. The hash is rw::RwHash32String seeded with the 32-bit FNV-1 offset basis
// (0x811C9DC5), reduced modulo numAtomIDs to a starting slot.
// ===========================================================================

namespace rw
{
namespace core
{
namespace atom
{

class StaticAtomTable
{
public:
    // The block of arrays/counters the handle points at (DecFIGS staticatomtable.h:115). Member-by-name
    // access; the X360 offsets are reproduced by field declaration order.
    struct Members
    {
        char*     atomNames;         // +0x00 (RwChar *)
        char*     atomNameTail;      // +0x04
        uint32_t* stringIndex;       // +0x08
        typedef uint16_t AtomID;     // atomsettings.h:98
        AtomID*   idArray;           // +0x0C
        AtomID    numAtomIDs;        // +0x10
        AtomID    freeAtomIDs;       // +0x12
        AtomID    nextAvailableID;   // +0x14 first id the auto-id Register probes
    };

    // Empty-slot sentinel stored in idArray (the X360 0xFFFF compare).
    static const Members::AtomID KU_EMPTY_SLOT = 0xFFFFu;

    // Intern a key under the explicit atom id `luAtomId`: linear-probe from the
    // hash slot; if the key is already present return its (matching) string ptr,
    // otherwise claim the first empty slot, append the key to the string pool,
    // record its id->offset, and decrement the free-slot counter.
    // (X360 @ 0x82C47900.)
    void Register(const char* lpcKey, Members::AtomID luAtomId);

    // Intern a key under the next free atom id and return its id. A key that is
    // already interned returns its existing id; otherwise the id slots are probed
    // upward from nextAvailableID for the first one whose string offset is
    // still 0xFFFFFFFF, the key is registered there and nextAvailableID moves
    // one past it.
    Members::AtomID Register(const char* lpcKey);

    // The interned string of atom luAtomId: string pool base + its id->offset
    // entry. No range or presence check, matching the inlined console reads.
    const char* At(Members::AtomID luAtomId) const
    {
        return table->atomNames + table->stringIndex[luAtomId];
    }

    // Look up `lpcKey`: linear-probe from the hash slot. On a hit, write the
    // matching atom id through lrOutId and return true; on a full-cycle miss or
    // an empty slot, write that slot's content through lrOutId and return false.
    // (X360 @ 0x82C47A40, returns 1/0.)
    bool FindID(const char* lpcKey, Members::AtomID& lrOutId) const;

    // Convenience lookup: return the atom id FindID writes (0xFFFF on an
    // empty-slot miss). (X360 @ 0x82C47B88.)
    Members::AtomID At(const char* lpcKey) const;

private:
    // @ 0x82C478A8. The modulo result is a 16-bit slot index, as in DecFIGS.
    Members::AtomID HashIDArrayIndex(const char* lpcKey) const;

    Members* table;  // +0
};

// The process-wide atom table the runtime atom fix-up callbacks
// (rw::core::arena::DefaultRuntimeAtomFixup / DefaultRuntimeUnfixRefixAtoms)
// intern into and read from.
extern StaticAtomTable globalAtomTable;

}  // namespace atom
}  // namespace core
}  // namespace rw

#endif  // RW_CORE_ATOM_STATICATOMTABLE_H
