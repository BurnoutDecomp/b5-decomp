#include "SharedClasses/Graphics/ParticleDescriptionResourceType.h"
#include "rw/core/base/rwptr/ptrnative.h"   // rw::RwPtrSubtractBasePtr
#include "rw/rwcore_structs.h"   // rw::Resource complete for the bodies
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionFX.h"       // cLionFX
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionEffect.h"   // cLionEffectDefinition
#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionSerialiser.h" // iLionBinWriter
#include <cstring>   // memcpy (SerialMemoryWriter::Write)

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnParticle::ParticleDescriptionCollectionResourceType::FixUp            @ 0x8267DF40
//   BrnParticle::ParticleDescriptionCollectionResourceType::GetImportPointer @ 0x826757E8
//   BrnParticle::ParticleDescriptionCollectionResourceType::GetTypeID        @ 0x826757C8
//   BrnParticle::ParticleDescriptionCollectionResourceType::Serialise        @ 0x826782B8
//   BrnParticle::ParticleDescriptionResourceType::DeSerialise                @ 0x82675868
//   BrnParticle::ParticleDescriptionResourceType::GetTypeID                  @ 0x82675858
//   BrnParticle::ParticleDescriptionResourceType::Serialise                  @ 0x8267C220
//
// The collection is a serialised table of per-description pointers (count at +4,
// table at +0); single descriptions wrap a LionFX binary payload. Serialise writes
// to the destination resource's buffer (the leading word of the rw::Resource).
// Serialised tables are accessed by offset.

// ⭐ 2026-09-03: cLionFX::BinLoad / ::BinSave used to be declared and defined RIGHT HERE
// as free functions in a local `namespace cLionFX`, with __debugbreak bodies. That is an
// ODR fork as well as a stub: the real cLionFX is a struct with static members (the asm
// passes no `this`), so those two definitions could never have satisfied a call from any
// other TU. Both now come from the class's own home.

namespace BrnParticle
{
    static const uint32_t KU_PARTICLE_DESCRIPTION_COLLECTION_RESOURCE_TYPE_ID = 65544;
    static const uint32_t KU_PARTICLE_DESCRIPTION_RESOURCE_TYPE_ID = 65565;

    uint32_t ParticleDescriptionCollectionResourceType::GetTypeID() const
    {
        return KU_PARTICLE_DESCRIPTION_COLLECTION_RESOURCE_TYPE_ID;
    }

    // GetSerialisedResourceDescriptor @ 0x8267C1C8. The collection serialises to one
    // main block: a 16-byte header followed by a count-pointer table of `count`
    // dwords (count == muTableSize), padded up to a 16-byte boundary. So slot0 =
    // { 16 + ((4*count + 15) & ~15), align 16 }; the remaining four slots carry no
    // sub-allocation ({size 0, align 1}). The X360 packs slot0 as a single qword
    // store (LODWORD=16 align, HIDWORD=size) after the size arithmetic; reproduced
    // field-for-field here.
    CgsResource::ResourceDescriptor
    ParticleDescriptionCollectionResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const ParticleDescriptionCollection* lpParticleDescriptionCollection =
            static_cast<const ParticleDescriptionCollection*>(lpResource);   // DWARF :128
        u32 luSizeOfParticleDescriptionCollection =
            rw::BaseResourceDescriptor::SizeAlign(sizeof(ParticleDescriptionCollection), 16);   // DWARF :132
        luSizeOfParticleDescriptionCollection += rw::BaseResourceDescriptor::SizeAlign(
            lpParticleDescriptionCollection->muTableSize * sizeof(ParticleDescription*), 16);

        CgsResource::ResourceDescriptor lResourceDescriptor(luSizeOfParticleDescriptionCollection, 16);   // DWARF :150
        return lResourceDescriptor;
    }

    // The table pointer is stored file-relative; FixUp rebases it to the loaded
    // address (the resource's own base); the rw::Resource argument is unused.
    // FixDown @ 0x8267DF50 (vtable slot 0x820A16AC; DWARF .cpp:228, local :234).
    void ParticleDescriptionCollectionResourceType::FixDown(void* lpResource, const rw::Resource& /*lrResource*/) const
    {
        ParticleDescriptionCollection* lpParticleDescriptionCollection = static_cast<ParticleDescriptionCollection*>(lpResource);
        lpParticleDescriptionCollection->SetTable(
            rw::RwPtrSubtractBasePtr(lpParticleDescriptionCollection->GetTable(), lpResource));
    }

    // GetImportCount @ 0x826757E0 (vtable slot 0x820A16BC; DWARF .cpp:306): one import per description.
    uint32_t ParticleDescriptionCollectionResourceType::GetImportCount(const void* lpResource) const
    {
        return static_cast<const ParticleDescriptionCollection*>(lpResource)->muTableSize;
    }

    void ParticleDescriptionCollectionResourceType::FixUp(void* lpResource, const rw::Resource&) const
    {
        uintptr_t lRes = reinterpret_cast<uintptr_t>(lpResource);
        *reinterpret_cast<u32*>(lRes) += static_cast<u32>(lRes);
    }

    void ParticleDescriptionCollectionResourceType::GetImportPointer(const void* lpResource, uint32_t luIndex,
                                                                     uint32_t* lpuOffset, const void** lppValue) const
    {
        uintptr_t lRes = reinterpret_cast<uintptr_t>(lpResource);
        u32 luTable = *reinterpret_cast<const u32*>(lRes);
        *lppValue = reinterpret_cast<const void*>(*reinterpret_cast<const u32*>(luTable + 4 * luIndex));
        *lpuOffset = 4 * (luIndex + 2);
    }

    void* ParticleDescriptionCollectionResourceType::Serialise(const void* lpResource, const rw::Resource& lSerialisedResource) const
    {
        // DecFIGS ParticleDescriptionResourceType.cpp:46 uses the mutable collection accessor.
        // ARTIST 0x826782C0 and 0x826782E0 only read the input collection.
        ParticleDescriptionCollection* lpParticleDescriptionCollectionIn =
            static_cast<ParticleDescriptionCollection*>(const_cast<void*>(lpResource));
        ParticleDescriptionCollection* lpParticleDescriptionCollectionOut =
            static_cast<ParticleDescriptionCollection*>(lSerialisedResource.GetMemoryResource());

        lpParticleDescriptionCollectionOut->SetTableSize(lpParticleDescriptionCollectionIn->GetTableSize());
        // ARTIST 0x826782C4 places the pointer array immediately after the collection.
        lpParticleDescriptionCollectionOut->SetTable(
            reinterpret_cast<ParticleDescription**>(lpParticleDescriptionCollectionOut + 1));
        for (u32 luIndex = 0; luIndex < lpParticleDescriptionCollectionOut->GetTableSize(); ++luIndex)
            lpParticleDescriptionCollectionOut->GetTable()[luIndex] = lpParticleDescriptionCollectionIn->GetTable()[luIndex];

        // ARTIST 0x82678304 reads the resource again for the return value.
        return lSerialisedResource.GetMemoryResource();
    }

    // ARTIST 0x8267C288. The sizing pass uses the Lion definition helper
    // named in DecFIGS ParticleDescriptionResourceType.cpp:381-396. ARTIST
    // inlines it at 0x8267C2C8-0x8267C2DC.
    CgsResource::ResourceDescriptor
    ParticleDescriptionResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const ParticleDescription* lpParticleDescription = static_cast<const ParticleDescription*>(lpResource);
        u32 luSizeOfParticleDescription;   // DWARF :385
        cLionSerialiser lSerialiser;
        lSerialiser.Init();
        if (lpParticleDescription->mpLionEffectDefinition)
        {
            lpParticleDescription->mpLionEffectDefinition->GetSerialiseSize(lSerialiser);
        }
        // ARTIST 0x8267C2E0-0x8267C308: the effect's two sizes, rounded up to 16, then the 16-byte header.
        luSizeOfParticleDescription = lSerialiser.mDataSize + lSerialiser.mStringSize;
        luSizeOfParticleDescription = rw::BaseResourceDescriptor::SizeAlign(luSizeOfParticleDescription, 16);
        luSizeOfParticleDescription += rw::BaseResourceDescriptor::SizeAlign(sizeof(ParticleDescription), 16);

        CgsResource::ResourceDescriptor lResourceDescriptor(luSizeOfParticleDescription, 16);
        return lResourceDescriptor;
    }

    uint32_t ParticleDescriptionResourceType::GetTypeID() const
    {
        return KU_PARTICLE_DESCRIPTION_RESOURCE_TYPE_ID;
    }

    // FixUp @0x8267DF60 (ICF-folded; see the header's note for how the vtable pins it).
    // `*(result + 4) += result` -- the blob slot is stored as the byte offset 16 and is
    // rebased to `this + 16`, which is where ParticleDescriptionResourceType::Serialise
    // @0x8267C220 put the cLionEffectDefinition. It runs immediately before DeSerialise
    // (Pool::FixUpEntry @0x828EB860 calls FixUp then DeSerialise), which is the only
    // reason DeSerialise can hand BinLoad a real address.
    void ParticleDescriptionResourceType::FixUp(void* lpResource, const rw::Resource&) const
    {
        ParticleDescription* lpDescription = static_cast<ParticleDescription*>(lpResource);
        lpDescription->mpLionEffectDefinition = reinterpret_cast<cLionEffectDefinition*>(
            reinterpret_cast<u32>(lpDescription->mpLionEffectDefinition) + reinterpret_cast<u32>(lpResource));
    }

    // DeSerialise @0x82675868, in full:
    //     *(res + 4) = cLionFX::BinLoad(*(res + 4));
    //     return Type::DeSerialise(lpResource);
    // The record's second word is the saved LION blob (Serialise wrote `(u32)this + 16`
    // there); BinLoad rebases the effect graph inside it and hands back the blob itself
    // as a cLionEffectDefinition*, which is stored straight back over the word.
    //
    // BinLoad returning NULL is the native outcome for an invalid LION effect.
    // Store it unchanged and take the same successful post-load tail.
    bool ParticleDescriptionResourceType::DeSerialise(void* lpResource) const
    {
        ParticleDescription* lpDescription = static_cast<ParticleDescription*>(lpResource);
        lpDescription->mpLionEffectDefinition = cLionFX::BinLoad(lpDescription->mpLionEffectDefinition);

        // The inherited DeSerialise slot in BrnVehicle::GraphicsSpecResourceType
        // at 0x820A1648 identifies the ICF body called at 0x8267589C.
        return CgsResource::Type::DeSerialise(lpResource);
    }

    void* ParticleDescriptionResourceType::Serialise(const void* lpResource, const rw::Resource& lrDest) const
    {
        ParticleDescription* lpDst = static_cast<ParticleDescription*>(lrDest.GetMemoryResource());
        const ParticleDescription* lpSrc = static_cast<const ParticleDescription*>(lpResource);

        // The LION writer BinSave appends each saved block through: DWARF
        // ParticleDescriptionResourceType.cpp:347-362 (_compile/BrnSharedClassesUnity.cpp), a
        // local struct deriving iLionBinWriter, with mpDestinationData (:362), the constructor
        // (:350), Write (:352) and GetDataPointer (:358). PS3 symtab names its vtable
        // _ZTVZNK11BrnParticle31ParticleDescriptionResourceType9Serialise...E18SerialMemoryWriter;
        // ARTIST's is 0x820A7F30 (IDA off_820A7F30), whose one slot is Write at 0x82675808:
        // memcpy, then advance the cursor by the size rounded up to 16 (clrrwi 4).
        struct SerialMemoryWriter : public iLionBinWriter
        {
        public:
            SerialMemoryWriter(u8* pDest) : mpDestinationData(pDest) {}

            virtual void Write(void* apData, u32 aSize)
            {
                memcpy(mpDestinationData, apData, aSize);
                mpDestinationData += (aSize + 15) & ~15u;
            }

            u8* GetDataPointer() { return mpDestinationData; }

        private:
            u8* mpDestinationData;
        };

        u8* lpDestination = reinterpret_cast<u8*>(lpDst) + 16;
        lpDst->muHashedGDBURI = lpSrc->muHashedGDBURI;
        SerialMemoryWriter lWriter(lpDestination);
        lpDst->mpLionEffectDefinition = reinterpret_cast<cLionEffectDefinition*>(lpDestination);
        cLionFX::BinSave(lpSrc->mpLionEffectDefinition, 1, &lWriter);
        // ARTIST 0x8267C26C re-reads the destination from the resource after the call.
        return lrDest.GetMemoryResource();
    }
}
