#include "rw/core/base/rwptr/ptrnative.h"
#include "SharedClasses/Graphics/VFXPropsResourceType.h"
#include "GameSource/Effects/Props/PropCollisions.h"
#include "rw/rwcore_structs.h"                        // rw::Resource complete for FixUp
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"    // CGS_ASSERT
#include "types.hpp"

// Reconstructed from BURNOUT_X360_ARTIST.XEX
//   BrnParticle::VFXPropCollectionResourceType::GetSerialisedResourceDescriptor @ 0x8267C488
//   BrnParticle::VFXPropCollectionResourceType::DeSerialise      @ 0x826757D8
//   BrnParticle::VFXPropCollectionResourceType::FixUp            @ 0x82678588
//   BrnParticle::VFXPropCollectionResourceType::GetImportPointer @ 0x826759A8
//   BrnParticle::VFXPropCollectionResourceType::GetTypeID        @ 0x82675998
//   BrnParticle::VFXPropCollectionResourceType::Serialise        @ 0x82675958
//
// A serialised VFXPropCollection is a header of six (table-base, count) pairs plus
// a version word; FixUp rebases the table-base pointers to the loaded address (the
// delta is the first word of the rw::Resource arg) and converts each table entry's
// stored file-relative index into an absolute pointer. The collection is accessed
// by raw dword offset (the serialised header layout, not a host struct).

// ⭐⭐ CORRECTED 2026-09-02 (tyre-mark wave) -- THE ICF FOLD WAS READ AS A CALL.
// The banner above said DeSerialise's "body merged with CgsSound::Playback::Content::
// DoOnPostLoad (identical machine code at the folded address)" and reproduced that by
// CALLING a __debugbreak() stub. It is not a call to un-decompiled sound code, and the
// fold does not make it one. DeSerialise @0x826757D8 is ONE instruction:
//     0x826757D8  48 5B 3E F0     b  0x82C296C8
// and the target is the universal ICF thunk:
//     0x82C296C8  38 60 00 01     li  r3, 1
//     0x82C296CC  4E 80 00 20     blr
// (read straight out of the image with tools/re/x360rd.py). So the console body is
// `return true` -- IDA merely named the shared thunk after one of the many functions
// folded onto it. The trap was REACHABLE: it fired the moment particles.bundle was
// fixed up, taking the boot down inside CgsResource::Pool::FixUpEntry (measured).

#define CGS_VFX_PROPS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gamesource\\unity\\../../SharedClasses/Graphics/VFXPropsResourceType.cpp"

namespace BrnParticle
{
    static const uint32_t KU_VFX_PROP_COLLECTION_RESOURCE_TYPE_ID = 65563;  // 0x1001B
    static const uint32_t KU_VFX_PROP_COLLECTION_VERSION_CURRENT  = 3;      // E_VERSION_CURRENT

    // DecFIGS VFXPropsResourceType.cpp:46. ARTIST 0x826785CC–0x82678640 inlines the guards and address adds.
    template <class T>
    void _FixUpPointer(T*& lpPtr, u32 luBaseAddress)
    {
        if (lpPtr)
            lpPtr = rw::RwPtrAddOffset(lpPtr, luBaseAddress);
    }

    // VFXPropsResourceType.cpp:34 (DWARF): the inverse of _FixUpPointer.
    template <class T>
    void _FixDownPointer(T*& lpPtr, u32 luBaseAddress)
    {
        if (lpPtr)
            lpPtr = rw::RwPtrSubtractOffset(lpPtr, luBaseAddress);
    }

    uint32_t VFXPropCollectionResourceType::GetTypeID() const
    {
        return KU_VFX_PROP_COLLECTION_RESOURCE_TYPE_ID;
    }

    // DecFIGS VFXPropsResourceType.cpp:276–281. ARTIST aligns the total and sets lane zero at 0x8267C548–0x8267C55C.
    CgsResource::ResourceDescriptor
    VFXPropCollectionResourceType::GetSerialisedResourceDescriptor(const void* lpResource) const
    {
        const VFXPropCollection* lpVFXPropCollection = static_cast<const VFXPropCollection*>(lpResource);
        u32 luSizeOfVFXPropCollection = lpVFXPropCollection->SizeOf();
        CgsResource::ResourceDescriptor lResourceDescriptor(
            rw::BaseResourceDescriptor::SizeAlign(luSizeOfVFXPropCollection, 16u), 16u);
        return lResourceDescriptor;
    }

    // The folded ICF thunk: `return true`. (Was "X360 passes `this` to Content::DoOnPostLoad
    // view; lpResource is unused (matches the ParticleDescription precedent).
    bool VFXPropCollectionResourceType::DeSerialise(void* /*lpResource*/) const
    {
        // `b 0x82C296C8` -> `li r3,1; blr`. See the ICF note at the top of this file.
        return true;
    }

    // FixDown @ 0x826788C0 (vtable slot 0x820A177C; DWARF .cpp:408): each record's pointers become indices into their tables
    // again (-1 for none), then the tables' own pointers become offsets from the resource.
    void VFXPropCollectionResourceType::FixDown(void* lpResource, const rw::Resource& /*lrResource*/) const
    {
        VFXPropCollection* lpVFXPropCollection = static_cast<VFXPropCollection*>(lpResource);   // :410

        for (u32 i = 0; i < lpVFXPropCollection->muCoronaTableSize; ++i)   // :434
        {
            u32 lIndex = lpVFXPropCollection->mpCoronaTable[i].mpTypeData
                ? lpVFXPropCollection->mpCoronaTable[i].mpTypeData - lpVFXPropCollection->mpCoronaTypeDataTable : -1;   // :439
            lpVFXPropCollection->mpCoronaTable[i].mpTypeData = reinterpret_cast<VFXCoronaTypeData*>(lIndex);
        }

        for (u32 i = 0; i < lpVFXPropCollection->muMaterialTableSize; ++i)   // :471
        {
            u32 lIndex = lpVFXPropCollection->mpMaterialTable[i].mpLocators
                ? lpVFXPropCollection->mpMaterialTable[i].mpLocators - lpVFXPropCollection->mpLocatorTable : -1;   // :476
            lpVFXPropCollection->mpMaterialTable[i].mpLocators = reinterpret_cast<VFXLocator*>(lIndex);
        }

        for (u32 i = 0; i < lpVFXPropCollection->muPropStateTableSize; ++i)   // :497
        {
            u32 lIndex = lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial
                ? lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial - lpVFXPropCollection->mpMaterialTable : -1;   // :502
            lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial = reinterpret_cast<VFXMaterial*>(lIndex);

            lIndex = lpVFXPropCollection->mpPropStateTable[i].mpCoronaType
                ? lpVFXPropCollection->mpPropStateTable[i].mpCoronaType - lpVFXPropCollection->mpCoronaTable : -1;
            lpVFXPropCollection->mpPropStateTable[i].mpCoronaType = reinterpret_cast<VFXCoronaType*>(lIndex);
        }

        for (u32 i = 0; i < lpVFXPropCollection->muPropTableSize; ++i)   // :535
        {
            lpVFXPropCollection->mpPropTable[i].mpPropStates = reinterpret_cast<VFXPropState*>(
                lpVFXPropCollection->mpPropTable[i].mpPropStates - lpVFXPropCollection->mpPropStateTable);
        }

        const u32 luBaseAddress = rw::RwPtrToOffset(lpResource);   // :544
        _FixDownPointer(lpVFXPropCollection->mpPropTable, luBaseAddress);
        _FixDownPointer(lpVFXPropCollection->mpPropStateTable, luBaseAddress);
        _FixDownPointer(lpVFXPropCollection->mpMaterialTable, luBaseAddress);
        _FixDownPointer(lpVFXPropCollection->mpLocatorTable, luBaseAddress);
        _FixDownPointer(lpVFXPropCollection->mpCoronaTable, luBaseAddress);
        _FixDownPointer(lpVFXPropCollection->mpCoronaTypeDataTable, luBaseAddress);
    }

    void VFXPropCollectionResourceType::FixUp(void* lpResource, const rw::Resource& lrResource) const
    {
        // DecFIGS VFXPropsResourceType.cpp:316/:319. The on-disk pointer words hold byte offsets or element indices.
        u32 luBaseValue = rw::RwPtrToOffset(lrResource.GetMemoryResource());
        VFXPropCollection* lpVFXPropCollection = static_cast<VFXPropCollection*>(lpResource);

        CGS_ASSERT_AT(lpVFXPropCollection->muVersion == KU_VFX_PROP_COLLECTION_VERSION_CURRENT,
            "lpVFXPropCollection->muVersion == BrnParticle::VFXPropCollection::E_VERSION_CURRENT", CGS_VFX_PROPS_ARTIST_FILE, 322);

        _FixUpPointer(lpVFXPropCollection->mpPropTable, luBaseValue);
        _FixUpPointer(lpVFXPropCollection->mpMaterialTable, luBaseValue);
        _FixUpPointer(lpVFXPropCollection->mpPropStateTable, luBaseValue);
        _FixUpPointer(lpVFXPropCollection->mpLocatorTable, luBaseValue);
        _FixUpPointer(lpVFXPropCollection->mpCoronaTable, luBaseValue);
        _FixUpPointer(lpVFXPropCollection->mpCoronaTypeDataTable, luBaseValue);

        for (u32 i = 0; i < lpVFXPropCollection->muPropTableSize; ++i)
        {
            lpVFXPropCollection->mpPropTable[i].mpPropStates = &lpVFXPropCollection->mpPropStateTable[
                reinterpret_cast<u32>(lpVFXPropCollection->mpPropTable[i].mpPropStates)];
        }

        for (u32 i = 0; i < lpVFXPropCollection->muMaterialTableSize; ++i)
        {
            s32 lIndex = reinterpret_cast<s32>(lpVFXPropCollection->mpMaterialTable[i].mpLocators);
            if (lIndex == -1)
                lpVFXPropCollection->mpMaterialTable[i].mpLocators = 0;
            else
            {
                CGS_ASSERT_AT((lIndex >= 0) && (lIndex < static_cast<s32>(lpVFXPropCollection->muLocatorTableSize)),
                    "( lIndex >= 0 ) && ( lIndex < static_cast<int32_t>( lpVFXPropCollection->muLocatorTableSize ) )",
                    CGS_VFX_PROPS_ARTIST_FILE, 346);
                lpVFXPropCollection->mpMaterialTable[i].mpLocators = &lpVFXPropCollection->mpLocatorTable[lIndex];
            }
        }

        for (u32 i = 0; i < lpVFXPropCollection->muPropStateTableSize; ++i)
        {
            s32 lIndex = reinterpret_cast<s32>(lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial);
            if (lIndex == -1)
                lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial = 0;
            else
            {
                CGS_ASSERT_AT((lIndex >= 0) && (lIndex < static_cast<s32>(lpVFXPropCollection->muMaterialTableSize)),
                    "( lIndex >= 0 ) && ( lIndex < static_cast<int32_t>( lpVFXPropCollection->muMaterialTableSize ) )",
                    CGS_VFX_PROPS_ARTIST_FILE, 361);
                lpVFXPropCollection->mpPropStateTable[i].mpVFXMaterial = &lpVFXPropCollection->mpMaterialTable[lIndex];
            }

            lIndex = reinterpret_cast<s32>(lpVFXPropCollection->mpPropStateTable[i].mpCoronaType);
            if (lIndex == -1)
                lpVFXPropCollection->mpPropStateTable[i].mpCoronaType = 0;
            else
            {
                CGS_ASSERT_AT((lIndex >= 0) && (lIndex < static_cast<s32>(lpVFXPropCollection->muCoronaTableSize)),
                    "( lIndex >= 0 ) && ( lIndex < static_cast<int32_t>( lpVFXPropCollection->muCoronaTableSize ) )",
                    CGS_VFX_PROPS_ARTIST_FILE, 373);
                lpVFXPropCollection->mpPropStateTable[i].mpCoronaType = &lpVFXPropCollection->mpCoronaTable[lIndex];
            }
        }

        for (u32 i = 0; i < lpVFXPropCollection->muCoronaTableSize; ++i)
        {
            s32 lIndex = reinterpret_cast<s32>(lpVFXPropCollection->mpCoronaTable[i].mpTypeData);
            if (lIndex == -1)
                lpVFXPropCollection->mpCoronaTable[i].mpTypeData = 0;
            else
            {
                CGS_ASSERT_AT((lIndex >= 0) && (lIndex < static_cast<s32>(lpVFXPropCollection->muCoronaDataTableSize)),
                    "( lIndex >= 0 ) && ( lIndex < static_cast<int32_t>( lpVFXPropCollection->muCoronaDataTableSize ) )",
                    CGS_VFX_PROPS_ARTIST_FILE, 388);
                lpVFXPropCollection->mpCoronaTable[i].mpTypeData = &lpVFXPropCollection->mpCoronaTypeDataTable[lIndex];
            }
        }
    }

    // No import pointers for this resource type.
    void VFXPropCollectionResourceType::GetImportPointer(const void* /*lpResource*/, uint32_t /*luIndex*/,
                                                         uint32_t* lpuOffset, const void** lppValue) const
    {
        *lppValue = 0;
        *lpuOffset = 0;
    }

    // Non-tool builds never serialise; the X360 fires a single assert and returns null.
    void* VFXPropCollectionResourceType::Serialise(const void* /*lpResource*/, const rw::Resource& /*lrDest*/) const
    {
        CGS_FAIL_AT(
            "Didn't expect to call this function in non-tool builds.",
                CGS_VFX_PROPS_ARTIST_FILE, 248 /* ARTIST 0x8267596C */);

        return 0;
    }
}
