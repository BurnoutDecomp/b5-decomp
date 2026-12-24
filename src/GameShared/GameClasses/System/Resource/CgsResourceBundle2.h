#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/Resource/CgsResourceID.h"     // ID (embedded by value)
#include "GameShared/GameClasses/System/Resource/CgsResourceType.h"   // ResourceDescriptor (rw::BaseResourceDescriptors<5>)
#include "GameShared/GameClasses/System/Resource/CgsSmallResource.h"  // SmallResourceDescriptor (Entry::ResourceDescriptor)
#include "GameShared/GameClasses/Core/CgsAssert.h"                    // CGS_ASSERT_AT (memory-type bounds)
#include "rw/rwcore_structs.h"                                        // rw::BaseResourceDescriptor (descriptor fill)

#define CGS_ARTIST_BUNDLE_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourceBundle2.h"

// CgsResource::BundleV2 - the on-disk resource bundle (version 2): a 40-byte header followed by an array
// of ResourceEntry (one per packed resource) and per-resource ImportEntry tables (cross-resource
// references = the fix-ups). Each resource declares its size/alignment + disk offset for each of the
// three memory pools (E_MEMTYPE_NUMTYPES). Reconstructed from the DecFIGS DWARF (CgsResourceBundle2.h)
// + the X360 (GetDiskSize 0x828D62F8 / GetUncompresssedResourceDescriptor 0x828E0B10 / the header
// validation in ProcessBundleHeader 0x828D7A90).
//
// The bundle is big-endian (X360); EndianSwap byte-swaps an entry for opposite-endian reads. The
// platform-specific data handling is out of scope here (the systems are reconstructed faithfully; the
// data side is handled separately).

namespace CgsResource
{
    struct BundleV2
    {
        // CgsResourceBundle2.h:153-157
        static const u32 KU_VERSION                          = 2;
        // ARTIST ProcessBundleHeader 0x828D7AE4 requires platform 2 (X360).
        static const u32 KU_PLATFORM                         = 2;
        static const u32 KU_MAINMEM_OPTIMISATION_ALIGNMENT   = 16;
        static const u32 KU_GRAPHICSMEM_OPTIMISATION_ALIGNMENT = 128;
        static const u32 KU_SIZE_MASK                        = 0x0FFFFFFFu;   // low 28 bits = size
        static const u32 KU_ALIGNMENT_MASK                   = 0xF0000000u;   // high 4 bits = log2(alignment)

        // The bundle stores size/alignment/offset per memory pool; the resource mem-type count is 3.
        static const u32 E_MEMTYPE_NUMTYPES = 3;

        enum  Flags : u32
        {
            KU_FLAG_IS_COMPRESSED           = 0x1,
            KU_FLAG_MAIN_MEM_OPTIMISED     = 0x2,
            KU_FLAG_GRAPHICS_MEM_OPTIMISED = 0x4,
            KU_FLAG_CONTAINS_DEBUG_DATA      = 0x8,
        };

        // CgsResourceBundle2.h:63 - one packed resource. A size/alignment word packs the size in the low
        // 28 bits and log2(alignment) in the high 4 (so alignment = 1 << (word >> 28)).
        struct ResourceEntry
        {
            ID  mResourceId;
            u64 muImportHash;
            u32 mauUncompressedSizeAndAlignment[E_MEMTYPE_NUMTYPES];
            u32 mauSizeAndAlignmentOnDisk[E_MEMTYPE_NUMTYPES];
            u32 mauDiskOffset[E_MEMTYPE_NUMTYPES];
            u32 muImportOffset;
            u32 muResourceTypeId;
            u16 muImportCount;
            u8  muFlags;
            u8  muStreamIndex;

            void EndianSwap();

            u32  GetDiskSize(u32 luMemType) const;                 // 0x828D62F8
            u32  GetDiskAlignment(u32 luMemType) const;
            u32  GetUncompressedSize(u32 luMemType) const;
            u32  GetUncompresssedAlignment(u32 luMemType) const;
            void GetDiskResourceDescriptor(SmallResourceDescriptor* lpDescriptor) const;   // DWARF: Entry::ResourceDescriptor (the three-lane form)
            void GetUncompresssedResourceDescriptor(SmallResourceDescriptor* lpDescriptor) const;  // 0x828E0B10

            // SetDiskSizeDescriptor / SetUncompressedSizeDescriptor are the bundle-packer (offline) side;
            // the runtime only reads. Reconstructed when a writer path needs them.
        };

        // CgsResourceBundle2.h:106 - a cross-resource reference: the imported resource's id + the byte
        // offset within this resource where its pointer is fixed up.
        struct ImportEntry
        {
            ID  mResourceId;
            u32 muOffset;

            void EndianSwap();
        };

        char macMagicNumber[4];
        u32  muVersion;
        u32  muPlatform;
        u32  muDebugDataOffset;
        u32  muResourceEntriesCount;
        u32  muResourceEntriesOffset;
        u32  mauResourceDataOffset[E_MEMTYPE_NUMTYPES];
        u32  muFlags;

        bool IsFlagSet(u32 luFlag) const      { return (muFlags & luFlag) != 0; }
        bool IsCompressed() const           { return IsFlagSet(static_cast<u32>(KU_FLAG_IS_COMPRESSED)); }
        bool IsMainMemOptimised() const     { return IsFlagSet(static_cast<u32>(KU_FLAG_MAIN_MEM_OPTIMISED)); }
        bool IsGraphicsMemOptimised() const { return IsFlagSet(static_cast<u32>(KU_FLAG_GRAPHICS_MEM_OPTIMISED)); }
        bool ContainsDebugData() const      { return IsFlagSet(static_cast<u32>(KU_FLAG_CONTAINS_DEBUG_DATA)); }
    };

    // ---- ResourceEntry size/alignment (a packed word: size in the low 28 bits, log2(align) in the
    // high 4, so size = word & KU_SIZE_MASK and alignment = 1 << (word >> 28)). Header-inline: DWARF
    // CgsResourceBundle2.h:294 / :311 / :328, and ARTIST expands GetDiskSize in MoveToNextResource (0x828D7D30),
    // StreamDataFunc (0x82904760) and StreamCompressedDataAsJobFunc (0x829011BC) with this header's assert path. ----

    inline u32 BundleV2::ResourceEntry::GetDiskSize(u32 luMemType) const   // 0x828D62F8
    {
        CGS_ASSERT_AT(luMemType < BundleV2::E_MEMTYPE_NUMTYPES,
                      "luMemType < E_MEMTYPE_NUMTYPES",
                      CGS_ARTIST_BUNDLE_HEADER, 294);
        return mauSizeAndAlignmentOnDisk[luMemType] & BundleV2::KU_SIZE_MASK;
    }

    inline u32 BundleV2::ResourceEntry::GetDiskAlignment(u32 luMemType) const
    {
        CGS_ASSERT(luMemType < BundleV2::E_MEMTYPE_NUMTYPES, "luMemType < E_MEMTYPE_NUMTYPES");
        return 1u << (mauSizeAndAlignmentOnDisk[luMemType] >> 28);
    }

    inline u32 BundleV2::ResourceEntry::GetUncompressedSize(u32 luMemType) const
    {
        CGS_ASSERT_AT(luMemType < BundleV2::E_MEMTYPE_NUMTYPES,
                      "luMemType < E_MEMTYPE_NUMTYPES",
                      CGS_ARTIST_BUNDLE_HEADER, 328);
        return mauUncompressedSizeAndAlignment[luMemType] & BundleV2::KU_SIZE_MASK;
    }

    inline u32 BundleV2::ResourceEntry::GetUncompresssedAlignment(u32 luMemType) const
    {
        CGS_ASSERT_AT(luMemType < BundleV2::E_MEMTYPE_NUMTYPES,
                      "luMemType < E_MEMTYPE_NUMTYPES",
                      CGS_ARTIST_BUNDLE_HEADER, 311);
        return 1u << (mauUncompressedSizeAndAlignment[luMemType] >> 28);
    }

    inline void BundleV2::ResourceEntry::GetDiskResourceDescriptor(SmallResourceDescriptor* lpDescriptor) const
    {
        for (u32 luMemType = 0; luMemType < BundleV2::E_MEMTYPE_NUMTYPES; ++luMemType)
        {
            lpDescriptor->m_baseResourceDescriptors[luMemType].m_size      = GetDiskSize(luMemType);
            lpDescriptor->m_baseResourceDescriptors[luMemType].m_alignment = GetDiskAlignment(luMemType);
        }
    }

    // ARTIST 0x828E0B10 uses signed pool induction and each packed-word getter.
    inline void BundleV2::ResourceEntry::GetUncompresssedResourceDescriptor(SmallResourceDescriptor* lpDescriptor) const
    {
        for (s32 liMemType = 0; liMemType < static_cast<s32>(BundleV2::E_MEMTYPE_NUMTYPES); ++liMemType)
        {
            lpDescriptor->m_baseResourceDescriptors[liMemType].m_size      = GetUncompressedSize(liMemType);
            lpDescriptor->m_baseResourceDescriptors[liMemType].m_alignment = GetUncompresssedAlignment(liMemType);
        }
    }
}

#undef CGS_ARTIST_BUNDLE_HEADER
