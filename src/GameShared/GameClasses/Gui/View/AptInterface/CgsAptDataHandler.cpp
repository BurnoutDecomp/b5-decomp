#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHandler.h"
#include "GameShared/GameClasses/Gui/View/AptInterface/CgsAptDataHeader.h"  // AptDataHeader (the registered header type)

#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"            // CGS_ASSERT, CgsDev::Assert::Begin/Fire/EndAssert
#include "GameShared/GameClasses/Development/CgsStrStream.h"   // CgsDev::StrStream (dynamic assert message)
#include "GameShared/GameClasses/Containers/CgsHash.h"         // CgsContainers::CgsHash::CalculateHash (the name -> hash key)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"                 // CgsDev::Log::gpDebugPrint (RemoveAptData)
#include "GameShared/GameClasses/Development/MessageSystem/CgsMessage.h"   // gxMessageFilterFlags (the debug print gate)

#include <cstddef>   // size_t
#include <cstring>   // strlen (name length for the hash)
#define CGS_ARTIST_FILE_CGSAPTDATAHANDLER_CPP "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptDataHandler.cpp"

// CgsGui::AptDataHandler memory methods, reconstructed from BURNOUT_X360_ARTIST.XEX.
// This TU (class:CgsGui::AptDataHandler) bodies the two X360-emitted methods:
//
//   AptAlloc @ 0x82847250  -> mpAllocator->Malloc(lnSize, 4), guarded
//   AptFree  @ 0x82847390  -> mpAllocator->Free(lpBlock), guarded
//
// X360 store-for-store notes:
//   - Both load the data allocator from `*(this + 1028)` (mpAllocator @ +0x404) and assert
//     it is non-null before use.
//   - AptAlloc: HeapMalloc::Malloc(allocator, lnSize, 4) is a non-static member call (the
//     allocator is `this` in r3), so it maps to mpAllocator->Malloc(lnSize, 4); the 4 is the
//     alignment (CgsMemory::HeapMalloc::KI_DEFAULT_ALIGNMENT). It then asserts the result is
//     non-null, streaming "Allocating <lnSize> bytes" into the assert message.
//   - AptFree: HeapMalloc::Free(allocator, lpBlock) maps to mpAllocator->Free(lpBlock).
//   - ARTIST formats the messages under the assert mutex and reports the original
//     CgsAptDataHandler.h file and lines 130, 140, 156 and 157.

// Layout note: under the X360 ABI mpAllocator sits at +1028 (0x404 == the `*(this + 1028)`
// load in both AptAlloc/AptFree), after the s32 count + the 128-entry 8-byte header table.
// We reconstruct with named members under the host (x64) ABI, where the trailing pointer is
// 8 bytes and the struct is 8-aligned, so its absolute offset differs from the X360's 1028 --
// that is expected and fine (access is by name, never by raw offset).

namespace CgsGui
{
    bool AptDataHandler::Prepare(CgsMemory::HeapMalloc* lpAllocator)
    {
        CGS_ASSERT_STREAM_AT(lpAllocator != 0, "Passed in allocator to AptDataHandler::Prepare is null", "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptDataHandler.cpp", 63);

        mpAllocator = lpAllocator;
        return true;
    }

    void AptDataHandler::Destruct()
    {
        mpAllocator = 0;
    }

    // The asserts of AptAlloc / AptFree name the header (CgsAptDataHandler.h:130 / :140 / :156 / :157, ARTIST
    // 0x820E0D98): the original's __FILE__ for the header, as a literal at each use.
    #define CGS_ARTIST_FILE_CGSAPTDATAHANDLER_H "..\\..\\..\\GameShared\\GameClasses\\Gui/View/AptInterface/CgsAptDataHandler.h"

    // X360 0x82847250; DWARF CgsAptDataHandler.h:128 lpMemory, :130 / :140 lStrStream.
    void* AptDataHandler::AptAlloc(size_t lnSize)
    {
        CGS_ASSERT_STREAM_AT(mpAllocator != 0, "Apts data allocator is invalid in AptDataHandler::AptAlloc",
                             CGS_ARTIST_FILE_CGSAPTDATAHANDLER_H, 130);

        void* lpMemory = mpAllocator->Malloc(static_cast<s32>(lnSize), CgsMemory::HeapMalloc::KI_DEFAULT_ALIGNMENT);
        CGS_ASSERT_STREAM_AT(lpMemory != 0, "AptDataHandler::AptAlloc Failed to allocate memory! Allocating "
                             << static_cast<u32>(lnSize) << " bytes", CGS_ARTIST_FILE_CGSAPTDATAHANDLER_H, 140);
        return lpMemory;
    }

    // X360 0x82847390.
    void AptDataHandler::AptFree(void* lpBlock)
    {
        CGS_ASSERT_STREAM_AT(mpAllocator != 0, "Apts data allocator is invalid in AptDataHandler::AptFree",
                             CGS_ARTIST_FILE_CGSAPTDATAHANDLER_H, 156);
        CGS_ASSERT_STREAM_AT(lpBlock != 0, "AptDataHandler::AptFree passed a null pointer to free",
                             CGS_ARTIST_FILE_CGSAPTDATAHANDLER_H, 157);

        mpAllocator->Free(lpBlock);
    }

    // =========================================================================
    // FindAptData @0x828518F0 -- look up a loaded AptDataHeader by its movie name.
    // DECOMPILED FAITHFULLY from BURNOUT_X360_ARTIST.XEX. Hash the name (CgsHash::
    // CalculateHash over strlen(name)), then linear-scan the (hash,header) table for a
    // matching hash key; return the paired header, or null after 128 misses.
    //
    // The X360 body:
    //   v5 = CalculateHash(a2, strlen(a2));
    //   for (i = a1+4; *i != v5; i += 2) if (++count >= 128) return 0;
    //   return *(a1 + 8*(count+1));                 // == maAptDataHeaderInfo[count].mpAptDataHeader
    // The table stride is one sAptDataHeaderInfo (8 bytes on the console == {u32 hash,
    // u32 header}); here it is addressed by the named member so the x64 widening is exact.
    // =========================================================================
    AptDataHeader* AptDataHandler::FindAptData(const char* lpacName)
    {
        // strlen (the asm's `while (*v2++);` then v2 - a2 - 1).
        const u32 luHash =
            CgsContainers::CgsHash::CalculateHash(const_cast<char*>(lpacName),
                                                  static_cast<int>(std::strlen(lpacName)));

        for (s32 li = 0; li < KI_MAX_LOADED_APT_HEADERS; ++li)
        {
            if (maAptDataHeaderInfo[li].mHashKey == luHash)
                return maAptDataHeaderInfo[li].mpAptDataHeader;
        }
        return 0;   // 128 misses (the asm's `if (++v6 >= 128) return 0`)
    }

    // =========================================================================
    // AddAptData @0x82851990 -- register a loaded AptDataHeader (idempotent by name).
    // DECOMPILED FAITHFULLY from BURNOUT_X360_ARTIST.XEX. FindAptData first; on a miss,
    // assert capacity, hash the name, and append {hash, header} at the next free slot,
    // bumping the count. DecFIGS declares the operation void.
    //
    void AptDataHandler::AddAptData(AptDataHeader* lpHeader)
    {
        // No DWARF entry for this member: ARTIST 0x82851990 keeps no local, it reloads the movie name
        // from the header at 0x828519A4 and again at 0x82851A2C after the assert, and stores the entry's hash and
        // header (0x82851A64, 0x82851A74) before reloading and bumping the count (0x82851A78..0x82851A80).
        if (FindAptData(lpHeader->mpacMovieName))
            return;   // already registered

        CGS_ASSERT_STREAM_AT(miNumLoadedAptData < KI_MAX_LOADED_APT_HEADERS,
                   "Trying to add to many AptDataHeaders in AptDataHandler::AddAptData", CGS_ARTIST_FILE_CGSAPTDATAHANDLER_CPP, 154);

        maAptDataHeaderInfo[miNumLoadedAptData].mHashKey =
            CgsContainers::CgsHash::CalculateHash(lpHeader->mpacMovieName,
                                                  static_cast<int>(std::strlen(lpHeader->mpacMovieName)));
        maAptDataHeaderInfo[miNumLoadedAptData].mpAptDataHeader = lpHeader;
        miNumLoadedAptData++;
    }

    // =========================================================================
    // RemoveAptData @0x8284A338 -- un-register a loaded AptDataHeader by its name hash. No DWARF entry covers this
    // member, so its locals follow ARTIST: the table index and the found flag (r9, set at 0x8284A46C).
    //
    // Scan the live part of the table for the hash; the entry found takes the LAST entry's place (hash, then header),
    // the vacated tail slot is zeroed and the count drops. ARTIST reloads the count at every use (0x8284A464 /
    // 0x8284A48C / 0x8284A49C / 0x8284A4A8), so the last slot is indexed through miNumLoadedAptData each time.
    // FindAptData scans all 128 slots regardless of the count, so zeroing the tail is what makes the entry unreachable.
    //
    // An entry whose header is still ACTIVE (meCurrentState == 2, ARTIST 0x8284A3A4) prints a warning through the
    // debug stream first (gated on gxMessageFilterFlags bit 0, 0x8284A3B4); the hash is printed in hex (the
    // PrintMode stores at 0x8284A444 / 0x8284A454). No match fires the streamed assert at line 202.
    // =========================================================================
    void AptDataHandler::RemoveAptData(u32 luNameHash)
    {
        bool lbRemoved = false;

        for (s32 li = 0; li < miNumLoadedAptData; ++li)
        {
            if (maAptDataHeaderInfo[li].mHashKey != luNameHash)
            {
                continue;
            }

            if (maAptDataHeaderInfo[li].mpAptDataHeader->meCurrentState == AptDataHeader::E_APTDATASTATE_ACTIVE)
            {
                if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                {
                    *CgsDev::Log::gpDebugPrint << "*** WARNING: AptDataHandler: Trying to remove an active AptDataHeader \""
                                               << maAptDataHeaderInfo[li].mpAptDataHeader->mpacMovieName << "\", hash="
                                               << CgsDev::E_PRINTMODE_HEX << luNameHash << CgsDev::E_PRINTMODE_DECIMAL << "\n";
                }
            }

            maAptDataHeaderInfo[li] = maAptDataHeaderInfo[miNumLoadedAptData - 1];
            maAptDataHeaderInfo[miNumLoadedAptData - 1].mHashKey        = 0;
            maAptDataHeaderInfo[miNumLoadedAptData - 1].mpAptDataHeader = 0;
            --miNumLoadedAptData;

            lbRemoved = true;
            break;
        }

        CGS_ASSERT_STREAM_AT(lbRemoved,
                   "Trying to remove non-existent Apt Data in AptDataHandler::RemoveAptData, hash="
                   << CgsDev::E_PRINTMODE_HEX << luNameHash << CgsDev::E_PRINTMODE_DECIMAL << "\n",
                   CGS_ARTIST_FILE_CGSAPTDATAHANDLER_CPP, 202);
    }
}

#undef CGS_ARTIST_FILE_CGSAPTDATAHANDLER_CPP
