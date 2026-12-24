#include "GameShared/GameClasses/System/Resource/CgsResourceBundle2.h"

#include <cstdlib>   // _byteswap_ushort / _byteswap_ulong / _byteswap_uint64

namespace CgsResource
{
    // ---- BundleV2 header flags: header-inline (DWARF CgsResourceBundle2.h:139-151; ARTIST keeps
    // no out-of-line copy, its callers test muFlags in place, e.g. rlwinm @0x829043B4) ----

    // ---- EndianSwap (the bundle is big-endian); byte-swaps every multi-byte field of the entry ----

    void BundleV2::ResourceEntry::EndianSwap()
    {
        mResourceId.SetHash(_byteswap_uint64(mResourceId.GetHash()));
        muImportHash = _byteswap_uint64(muImportHash);
        for (u32 luMemType = 0; luMemType < BundleV2::E_MEMTYPE_NUMTYPES; ++luMemType)
        {
            mauUncompressedSizeAndAlignment[luMemType] = _byteswap_ulong(mauUncompressedSizeAndAlignment[luMemType]);
            mauSizeAndAlignmentOnDisk[luMemType]       = _byteswap_ulong(mauSizeAndAlignmentOnDisk[luMemType]);
            mauDiskOffset[luMemType]                   = _byteswap_ulong(mauDiskOffset[luMemType]);
        }
        muImportOffset   = _byteswap_ulong(muImportOffset);
        muResourceTypeId = _byteswap_ulong(muResourceTypeId);
        muImportCount    = _byteswap_ushort(muImportCount);
        // muFlags + muStreamIndex are single bytes - no swap.
    }

    void BundleV2::ImportEntry::EndianSwap()
    {
        mResourceId.SetHash(_byteswap_uint64(mResourceId.GetHash()));
        muOffset = _byteswap_ulong(muOffset);
    }
}

