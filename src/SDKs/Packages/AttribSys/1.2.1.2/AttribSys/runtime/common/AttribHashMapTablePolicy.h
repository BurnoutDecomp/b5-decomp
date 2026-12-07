#pragma once

#include "types.hpp"
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysMemoryManager.h"   // GetAttribSysAllocator
#include "GameShared/GameClasses/System/AttribSys/CgsAttribSysPackageAllocator.h" // AttribSysPackageAllocator::Free
#include "SDKs/Packages/AttribSys/1.2.1.2/AttribSys/runtime/attribsysallochooks.h"  // Attrib::Alloc

// Attrib::HashMapTablePolicy -- the AttribSys hash-map's allocation policy.
//
// AttribSys's internal HashMapTable (the open-addressing bucket array behind a
// Collection's / Class's attribute lookup) is parameterised on an allocation
// policy, EASTL-style. HashMapTablePolicy is that policy: a namespace-of-statics
// helper that routes every bucket-array (re)allocation through the engine's
// AttribSys package allocator and keeps a running byte census so the AttribSys
// memory report can show the hash-map overhead.
//
// Recovered from BURNOUT_X360_ARTIST.XEX. Only Free is X360-ledger attested:
//   Free(void*, size_t)  @ 0x82804690
// Allocate (the malloc-side counterpart that bumps smCurrentMemory the other way
// and forwards onto AttribSysPackageAllocator::Malloc) is declared so the
// HashMapTable container compiles against the real policy interface; its body
// lives in its own TU and is not part of this group.
//
// The two byte counters are the X360 file-scope statics that sit beside the
// AttribSys database singleton pointer:
//   smCurrentMemory  (dword_83011BFC)  -- live bytes the hash-map policy holds
//   smPeakMemory     (dword_83011BF8)  -- high-water mark of smCurrentMemory
// The "Attrib::HashMapTable" string is the diagnostic tag handed to the package
// allocator's tagged Free overload on release.
namespace Attrib
{
    class HashMapTablePolicy
    {
    public:
        // DWARF attribhashmap.h:370 / :371 (header-inline: ARTIST holds a standalone Free, 0x82804690, and
        // inlines both into HashMap::RebuildTable 0x82807C18 / Add / Collection::Collection).
        //
        // Alloc: the bucket-array allocation, the "Attrib::HashMapTable" tag at the generic AttribSys hook.
        static void* Alloc(size_t liBytes)
        {
            return Attrib::Alloc(liBytes, "Attrib::HashMapTable");
        }

        // Release a bucket allocation and update the live-byte census (0x82804690).
        //
        // Store-for-store from the X360: decrement the live-byte census by liSize, refresh
        // the peak against the post-decrement total (the X360 reuses one census-update
        // sequence for both alloc and free, so the high-water store is left in on the free
        // path), then -- only when both the block and the size are non-zero -- hand the
        // block back to the AttribSys package allocator under the "Attrib::HashMapTable"
        // diagnostic tag.
        static void Free(void* lpBlock, size_t liSize)
        {
            const u32 luPreviousPeak = smCensus.muPeakMemory;
            const u32 luNewCurrent = smCensus.muCurrentMemory - static_cast<u32>(liSize);
            smCensus.muCurrentMemory = luNewCurrent;
            if (luNewCurrent > luPreviousPeak)
                smCensus.muPeakMemory = luNewCurrent;

            if (lpBlock != NULL && liSize != 0)
            {
                CgsAttribSys::AttribSysMemoryManager::GetAttribSysAllocator()->Free(
                    lpBlock, static_cast<s32>(liSize), "Attrib::HashMapTable");
            }
        }

        // The bare census-and-free sequence the AttribSys deleting destructors
        // inline at their `operator delete` sites (Attrib::Database @ 0x828057A8,
        // Attrib::ClassExportPolicy @ 0x82808018, CollectionExportPolicy @ 0x82808098,
        // DatabaseExportPolicy @ 0x82807F98). Those sites touch the very same two
        // file-scope counters this policy owns (dword_83011BFC / dword_83011BF8) and
        // call the same GetAttribS()->Free(block, size, tag) inner free, but with the
        // census update done UNCONDITIONALLY (they are already inside the should-free
        // branch) and a caller-supplied diagnostic tag (NULL at those object-delete
        // sites, vs the "Attrib::HashMapTable" tag the bucket-array Free above passes).
        // Exposed here so the census counters stay defined exactly once; the helper is
        // additive (no data members, layout/sizeof unchanged). Returns lpBlock.
        static void* FreeWithCensus(void* lpBlock, size_t liSize, const char* lpcTag);

        // The null-guarded variant of FreeWithCensus. Same shared census update
        // (decrement smCurrentMemory by liSize, refresh smPeakMemory against the
        // post-decrement total) done UNCONDITIONALLY, but the inner package-allocator
        // Free is emitted only when both lpBlock and liSize are non-zero -- the shape
        // MSVC synthesises for `delete p` on a vtbl'd AttribSys impl object whose
        // deleting-destructor thunk null-checks the block before operator delete
        // (e.g. Attrib::DatabasePrivate @ 0x8280CA40, free size 172, NULL tag).
        // Returns lpBlock. Additive (no data members; layout/sizeof unchanged).
        static void* FreeWithCensusIf(void* lpBlock, size_t liSize, const char* lpcTag);

        // The malloc-side counterpart (bumps smCurrentMemory / smPeakMemory the other
        // way and forwards onto AttribSysPackageAllocator::Malloc). Body in its own TU.
        static void* Allocate(size_t liSize, size_t liAlignment, size_t liOffset, int liFlags);

        // DWARF attribhashmap.h:373 / :374 / :375 (header-inline: ARTIST holds no function of
        // either name, the unity DWARF lists them inlined into HashMap::Add, FindIndex,
        // CountSearchCacheLines, Transfer, UpdateSearchLength and RebuildTable).
        //
        // GrowRequest: the new table size for a table that holds luEntries nodes. Zero asks for one
        // bucket; otherwise (20 * n) / 16 + 3 rounded down to a multiple of four, in SIGNED int
        // arithmetic (HashMap::Add 0x82809580: `cmpwi`, `srawi 4` + `addze`, `addi 3`, `rlwinm ..0..29`).
        static unsigned int GrowRequest(unsigned int luCurrentEntries, bool /*lbCollisionOverflow*/)
        {
            const int liEntries = static_cast<int>(luCurrentEntries);
            if (liEntries == 0)
                return 1;
            const int liExpanded = (20 * liEntries) / 16;
            return static_cast<unsigned int>(liExpanded + 3) & ~3u;
        }

        // KeyIndex: the home bucket of luKey: the key rotated left by luKeyShift (the low word of
        // `(u32)(key << s) | (u32)(key >> (64 - s))`, ARTIST's slw / srd / or at 0x82804740..0x8280474C),
        // reduced by the table size with divwu.
        static unsigned int KeyIndex(u64 luKey, unsigned int luTableSize, unsigned int luKeyShift)
        {
            const u32 luHash = static_cast<u32>(luKey << luKeyShift) | static_cast<u32>(luKey >> (64 - luKeyShift));
            return luHash % luTableSize;
        }

        // WrapIndex: the next probe slot, folded back into the table.
        static unsigned int WrapIndex(unsigned int luIndex, unsigned int luTableSize, unsigned int /*luKeyShift*/)
        {
            return luIndex % luTableSize;
        }

    private:
        // ARTIST code addresses the two counters through a single base at 0x83011BF8.
        struct Census
        {
            u32 muPeakMemory;
            u32 muCurrentMemory;
        };
        static Census smCensus;
        friend void Free(void* lpBlock, size_t lnSize, const char* lpcTag);
        friend void AllocationAccounting(size_t lnBytes, bool lbAdd);
    };
}
