#ifndef PARTICLE_DESCRIPTION_RESOURCE_TYPE_H
#define PARTICLE_DESCRIPTION_RESOURCE_TYPE_H

#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"
#include "GameSource/Effects/Particles/BrnParticleDescription.h"   // BrnParticle::ParticleDescription

namespace BrnParticle
{
// ============================================================================
// BrnParticle::ParticleDescriptionCollection -- the serialised .lef import table
// PARTICLES.BUNDLE carries, and the table BrnParticle::ParticleModule::StartLionEffect
// @0x82289F50 searches by effect-name hash. Declaration from the DecFIGS DWARF
// (ParticleDescriptionResourceType.h:69): the private members mpTable (:107) and
// muTableSize (:110) behind GetTable() const (:82) / SetTable (:87) / GetTableSize() (:92) /
// SetTableSize (:97).
//
// LAYOUT, from the three handlers (which are the only code that shapes it):
//   Serialise @0x826782B8      lpDst[1] = lpSrc[1] (the count); lpDst[0] = lpDst + 2, i.e.
//                              the table pointer is written to point at +8; then `count`
//                              4-byte entries are copied there.
//   FixUp @0x8267DF40          `*(u32*)res += (u32)res` -- the +0 word is stored
//                              file-relative and rebased in place.
//   GetImportPointer @0x826757E8  entry i is `*(u32*)(table + 4*i)` and its patch offset is
//                              `4*(i + 2)` -- confirming 4-byte entries starting at +8.
//   StartLionEffect @0x82289F50   GetTable() = `*collection`, GetTableSize() =
//                              `*(collection + 4)`, then `**entry` (entry i's first word
//                              == ParticleDescription::muHashedGDBURI).
//
//   +0x00 mpTable      -- byte address of the entry table (== this + 8 after FixUp)
//   +0x04 muTableSize  -- number of entries
//   +0x08 ParticleDescription* [muTableSize] -- one import slot per .lef
// ============================================================================
struct ParticleDescriptionCollection
{
private:
    // GetSerialisedResourceDescriptor 0x8267C1C8 holds a const collection (DWARF .cpp:128) and GetTableSize is not const, so it
    // reads muTableSize itself. DWARF does not list friends: the friendship is inferred from that.
    friend class ParticleDescriptionCollectionResourceType;

    ParticleDescription** mpTable;   // +0x00 (DWARF :107)
    uint32_t muTableSize;            // +0x04 (DWARF :110)

public:
    // :72 -- declared in the header; nothing in the image calls it.
    ~ParticleDescriptionCollection() {}

    ParticleDescription** GetTable() const { return mpTable; }                // :82
    void SetTable(ParticleDescription** lpTable) { mpTable = lpTable; }       // :87
    uint32_t GetTableSize() { return muTableSize; }                           // :92
    void SetTableSize(uint32_t luTableSize) { muTableSize = luTableSize; }    // :97
};

// Resource-type handlers for particle descriptions, deriving from CgsResource::Type.
// GetTypeID/FixUp/GetImportPointer/DeSerialise are virtual overrides; Serialise is
// the type's own virtual. Base/signatures recovered from the DecFIGS DWARF
// (ParticleDescriptionResourceType.h).
class ParticleDescriptionCollectionResourceType : public CgsResource::Type
{
public:
    uint32_t GetTypeID() const ;
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const ;
    void     FixDown(void* lpResource, const rw::Resource& lrResource) const ;
    void     FixUp(void* lpResource, const rw::Resource& lrResource) const ;
    uint32_t GetImportCount(const void* lpResource) const ;
    void     GetImportPointer(const void* lpResource, uint32_t luIndex, uint32_t* lpuOffset, const void** lppValue) const ;
    virtual void* Serialise(const void* lpResource, const rw::Resource& lrDest) const;
};

class ParticleDescriptionResourceType : public CgsResource::Type
{
public:
    CgsResource::ResourceDescriptor GetSerialisedResourceDescriptor(const void* lpResource) const;
    uint32_t GetTypeID() const ;

    // ⭐ ADDED 2026-09-03. This override was MISSING, and its absence is why every .lef
    // failed to load: without it the base no-op FixUp runs, the definition slot keeps the
    // file's offset 16, and cLionFX::BinLoad is handed a pointer to address 16.
    //
    // It is not in the ledger under this class's name because ICF folded it: the X360
    // vtable settles it. ParticleDescriptionResourceType's vtable is at 0x820A1694 (its
    // GetTypeID 0x82675858 sits at +0x40 of the 0x820A16D4 window) and the sibling
    // ParticleDescriptionCollectionResourceType's is 0x34 words earlier; the two have the
    // SAME shape, and the slot four words after GetTypeID -- the collection's FixUp slot,
    // 0x8267DF40 -- holds 0x8267DF60 for the description type. 0x8267DF60 is exported
    // under the name of the class it was folded with, BrnProgression::
    // ProfileUpgradeResourceType::FixUp, and its whole body is `*(result + 4) += result;`
    // -- i.e. rebase the SECOND word, which is exactly the description's blob slot.
    void     FixUp(void* lpResource, const rw::Resource& lrResource) const ;

    bool     DeSerialise(void* lpResource) const ;
    virtual void* Serialise(const void* lpResource, const rw::Resource& lrDest) const;
};
}

#endif
