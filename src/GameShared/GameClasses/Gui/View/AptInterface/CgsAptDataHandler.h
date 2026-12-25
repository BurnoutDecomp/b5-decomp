#pragma once

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"
#include "types.hpp"
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"   // CgsMemory::HeapMalloc (mpAllocator)

// CgsGui::AptDataHandler - the registry/allocator front-end the GUI's APT (movie)
// interface uses to load, look up and free APT data headers. It owns a fixed table of
// (hash -> AptDataHeader*) entries plus the HeapMalloc the APT runtime allocates its
// data blocks from. Member set, order, types and offsets are from the DecFIGS DWARF
// (CgsAptDataHandler.h:45-108); the two methods bodied in CgsAptDataHandler.cpp are
// grounded store-for-store against the X360 ARTIST binary:
//   AptAlloc @ 0x82847250   AptFree @ 0x82847390
//
// Layout (DWARF CgsAptDataHandler.h, matched to the X360 `*(this + 1028)` allocator load):
//   miNumLoadedAptData   [+0x000]  s32                              (h:97)
//   maAptDataHeaderInfo  [+0x004]  sAptDataHeaderInfo[128]          (h:105; 128 * 8 == 0x400)
//   mpAllocator          [+0x404]  CgsMemory::HeapMalloc*           (h:108; == +1028)
namespace CgsGui
{
    // Forward declaration: the APT data header the loader registers/returns. AptDataHandler
    // only stores/returns AptDataHeader* (the two memory methods here never dereference it),
    // so an incomplete type suffices for this slice. Its full home is its own TU.
    struct AptDataHeader;

    struct AptDataHandler
    {
        // CgsAptDataHandler.h:94 (DWARF) - capacity of the loaded-header table.
        static const s32 KI_MAX_LOADED_APT_HEADERS = 128;

        // CgsAptDataHandler.h:102 (DWARF) - one (hash, header) table entry.
        struct sAptDataHeaderInfo
        {
            u32            mHashKey;        // +0x0 (h:103)
            AptDataHeader* mpAptDataHeader; // +0x4 (h:104)
        };

        // ----- methods bodied by class:CgsGui::AptDataHandler (CgsAptDataHandler.cpp) -----

        // Inlined in ARTIST AptAux::Construct @ 0x82860020-28.
        void Construct()
        {
            mpAllocator = 0;
            miNumLoadedAptData = 0;
        }

        // CgsAptDataHandler.h:86 (DWARF). X360 0x82847250: asserts the data allocator is
        // valid (mpAllocator != null), allocates lnSize bytes 4-aligned from it, asserts
        // the allocation succeeded, returns the block. The X360 calls the member
        // mpAllocator->Malloc(lnSize, 4).
        void* AptAlloc(size_t lnSize);

        // CgsAptDataHandler.h:90 (DWARF). X360 0x82847390: asserts the data allocator is
        // valid and the block pointer is non-null, then frees it via mpAllocator->Free.
        void  AptFree(void* lpBlock);

        // X360 0x8284A290. Install the allocator used by AptAlloc/AptFree.
        bool Prepare(CgsMemory::HeapMalloc* lpAllocator);

        // DWARF CgsAptDataHandler.h:62, body CgsAptDataHandler.cpp:91 (PS3 0xB72CF8: `mpAllocator = 0`).
        // ARTIST has no out-of-line copy; ViewModule::Destruct 0x82858688 expands it (0x828586C8, +0xE420).
        void Destruct();

        // X360 0x828518F0 (CgsAptDataHandler.cpp). Look up a registered AptDataHeader by its
        // movie name (hash the name, linear-scan the (hash,header) table); null if absent.
        AptDataHeader* FindAptData(const char* lpacName);

        // ARTIST82851990: use the relocated movie name and append a missing header.
        // DecFIGS declares this operation void.
        void AddAptData(AptDataHeader* lpHeader);

        // X360 0x8284A338 (CgsAptDataHandler.cpp). Un-register a loaded AptDataHeader BY ITS
        // NAME HASH -- the counterpart to AddAptData, and the one this table was missing.
        // AddAptData is idempotent by name, so without this a movie whose bundle has been
        // unloaded stays registered and a later reload hands every consumer the STALE header.
        // Its sole console caller is ViewModule::ProcessIncomingUnloadRequestNotification
        // @0x828586E8, which passes the unload notification's muFileNameHash. Body in
        // CgsAptDataHandler.cpp.
        void RemoveAptData(u32 luNameHash);



    private:
        s32                 miNumLoadedAptData;                      // +0x000 (h:97)
        sAptDataHeaderInfo  maAptDataHeaderInfo[KI_MAX_LOADED_APT_HEADERS]; // +0x004 (h:105)
        CgsMemory::HeapMalloc* mpAllocator;                          // +0x404 (h:108, == +1028)
    };
}

#ifndef CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE
#define CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptDataHandler.h"   // the path these bodies' asserts carry in ARTIST
#endif

namespace CgsGui {
    // X360 0x82847250; DWARF CgsAptDataHandler.h:128 lpMemory, :130 / :140 lStrStream.
    inline void* AptDataHandler::AptAlloc(size_t lnSize)
    {
        CGS_ASSERT_STREAM_AT(mpAllocator != 0, "Apts data allocator is invalid in AptDataHandler::AptAlloc",
                             CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE, 130);

        void* lpMemory = mpAllocator->Malloc(static_cast<s32>(lnSize), CgsMemory::HeapMalloc::KI_DEFAULT_ALIGNMENT);
        CGS_ASSERT_STREAM_AT(lpMemory != 0, "AptDataHandler::AptAlloc Failed to allocate memory! Allocating "
                             << static_cast<u32>(lnSize) << " bytes", CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE, 140);
        return lpMemory;
    }

    // X360 0x82847390.
    inline void AptDataHandler::AptFree(void* lpBlock)
    {
        CGS_ASSERT_STREAM_AT(mpAllocator != 0, "Apts data allocator is invalid in AptDataHandler::AptFree",
                             CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE, 156);
        CGS_ASSERT_STREAM_AT(lpBlock != 0, "AptDataHandler::AptFree passed a null pointer to free",
                             CGS_ARTIST_CGSAPTDATAHANDLER_H_FILE, 157);

        mpAllocator->Free(lpBlock);
    }
}
