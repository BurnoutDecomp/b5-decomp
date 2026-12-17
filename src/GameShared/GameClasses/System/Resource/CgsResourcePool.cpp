#include "GameShared/GameClasses/System/Resource/CgsResourcePool.h"
#include "GameShared/GameClasses/System/Resource/CgsResourcePerformanceUtils.h"
#include "GameShared/GameClasses/Memory/CgsLinearMalloc.h"   // overhead / per-pool allocators (InitPool)
#include "GameShared/GameClasses/Core/CgsAssertStreamMessageAt.h"           // CGS_ASSERT
#include "GameShared/GameClasses/Core/CgsStringUtils.h"                     // CgsCore::StrCpy (InitPool name copy)
#include "GameShared/GameClasses/Development/Log/CgsLog.h"   // gpDebugPrint (the null-type boot gate)
#include "GameShared/Jobs/Relocator/CgsRelocator.h"          // Relocator / RelocationParams / RelocateOp
#include "GameShared/GameClasses/System/Resource/CgsResourcePtr.h"
#include "GameShared/GameClasses/System/Resource/CgsResourceScratchPool.h"
#include <cstring>
#include "GameShared/GameClasses/System/Resource/CgsResourceTypeIds.h"
#include "types.hpp"   // uintptr_t (the Heap allocation owner is the slot index)
#include <cstddef>
//
// The console frees GPU-VISIBLE memory in FreeMemoryForResource: the bundle's
// IndexBuffer/VertexBuffer bytes ARE what the Xenos fetches from, so handing the
// block back is the whole of the teardown. PC Direct3D 9 cannot fetch from host
// memory, so the world draw path keeps device-buffer MIRRORS of those same bytes --
// and a mirror must die with the memory it was built from, or the next track unit
// streamed over that block would be drawn with the previous one's geometry.
namespace renderengine { void WorldGeometry_OnResourceMemoryFreed(const void* lpBase, size_t luSize); }
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourcePool.cpp"
// CgsResource::Pool method bodies, decompiled from the X360 ARTIST IDA (addresses noted
// per method). This file is built up incrementally: the lookup + reference/accessor slice
// first, then the create/allocate/fixup load path, with the defrag/scratch/relocator
// machinery reconstructed last. Methods not yet bodied here are simply absent (the per-TU
// gate is cl /c; the link milestone is where the remaining bodies / trap-stubs are needed).
//
// The X360 Entry stride is 88 bytes. The owning BaseResourcePtr begins at +0x28,
// followed by the heap-node indices and debug information pointer. Native layout checks
// in CgsResourceBasePool.h pin those offsets and the array stride. Pool uses this Entry
// layout for both management storage sizing and indexed access. InitManagementData
// binds each initialized resource pointer's handle to its owning entry.

#define CGS_ARTIST_POOL_FILE \
    "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\system\\resource\\CgsResourcePool.cpp"

namespace CgsResource
{
    s32 Pool::_miPoolModuleStatePerfMon = -1;
    s32 Pool::_miPoolModuleIdle = -1;
    s32 Pool::_miPoolModuleAllocating = -1;
    s32 Pool::_miPoolModuleDeallocating = -1;
    s32 Pool::_miPoolModuleLiveupdate = -1;
    s32 Pool::_miPoolModuleIntellifrag = -1;
    s32 Pool::_miPoolModuleEmergencyFrag = -1;
    s32 Pool::_miPoolUpdatePerfMon = -1;
    s32 Pool::_miPoolDeleteHashEntryPerfMon = -1;
    s32 Pool::_miPoolDeleteMemoryPerfMon = -1;
    s32 Pool::_miPoolDeleteResourcePerfMon = -1;
    s32 Pool::_miPoolAllocateResourceListPerfMon = -1;
    // ARTIST 82F34068-82F34070: disabled allocation-phase monitor IDs.
    s32 Pool::_miPoolAllocatePerfMon = -1;
    s32 Pool::_miPoolMergeAllocatePerfMon = -1;
    s32 Pool::_miPoolCreateEntriesPerfMon = -1;
    s32 Pool::_miPoolFixupPerfMon = -1;
    s32 Pool::_miPoolFindByIndexPerfMon = -1;
    s32 Pool::_miPoolFixupResourcePerfMon = -1;
    s32 Pool::_miPoolFindTypePerfMon = -1;
    s32 Pool::_miPoolDefragPerfMon = -1;
    s32 Pool::_miPoolDefragWFInitialDeathsPerfMon = -1;
    s32 Pool::_miPoolDefragMakeTempPerfMon = -1;
    s32 Pool::_miPoolDefragMoveToTempPerfMon = -1;
    s32 Pool::_miPoolDefragResolveTempPerfMon = -1;
    s32 Pool::_miPoolDefragWFSourceDeathsPerfMon = -1;
    s32 Pool::_miPoolDefragMakeDestPerfMon = -1;
    s32 Pool::_miPoolDefragMoveToDestPerfMon = -1;
    s32 Pool::_miPoolDefragMoveDestRebasePerfMon = -1;
    s32 Pool::_miPoolDefragResolveDestPerfMon = -1;
    s32 Pool::_miPoolDefragWFTempDeathsPerfMon = -1;
    s32 Pool::_miPoolDefragWFDonePerfMon = -1;
    s32 Pool::_miPoolAddTempTrace = -1;
    s32 Pool::_miResolveAllTrace = -1;
    s32 Pool::_miFixupTrace = -1;

    // DWARF CgsSmallResourcePS3.h:36 `const int32_t[3] CgsResource::kaiResourceToRWResourceMap` (the PS3 Pool code indexes it
    // by name, DecFIGS 0xCE06F4). Its X360 home is the platform small-resource header, not in this tree yet (lead): ARTIST 820F7024
    // holds exactly the two populated X360 mappings {0, 2} (820F702C is already the next table). The three users index it
    // directly with no bounds check (0x828ED678..0x828ED688, 0x828ED94C.., 0x828FED28..).
    const s32 kaiResourceToRWResourceMap[] = { 0, 2 };

    // DWARF CgsSmallResourcePS3.h:60 `const char* const[3] CgsResource::SMALL_RESOURCE_TYPE_NAMES`: ARTIST 820F702C holds
    // {0x82001718 "MAIN", 0x8200170C "PHYSICAL", 0x82001704 "DUMMY"}, read by AllocateMemoryForResource (0x828FDD50) and
    // DebugPrintAllocListSet (0x828DA6D8..).
    const char* const SMALL_RESOURCE_TYPE_NAMES[3] = { "MAIN", "PHYSICAL", "DUMMY" };

    namespace
    {
        bool sabLoggedPoolFull[64] = { false };

        u32 GetManagementHashLength(u32 luMaxResources)
        {
            const u32 luRequiredEntries = 3u * luMaxResources;
            u32 luLength = 1;
            while (luLength < luRequiredEntries)
                luLength *= 2;
            return luLength;
        }

        struct PoolManagementStorageLayout
        {
            size_t mSize;
            size_t mAlignment;
        };

        void ReservePoolManagementStorage(size_t& luOffset, size_t luAlignment, size_t luSize)
        {
            luOffset = (luOffset + luAlignment - 1u) & ~(luAlignment - 1u);
            luOffset += luSize;
        }

        PoolManagementStorageLayout CalculatePoolManagementStorageLayout(const Pool::InitOptions& lrOptions)
        {
            size_t luOffset = 0;
            size_t luAlignment = __alignof(s16);
            if (__alignof(Entry) > luAlignment) luAlignment = __alignof(Entry);
            if (__alignof(u8) > luAlignment) luAlignment = __alignof(u8);
            if (__alignof(s32) > luAlignment) luAlignment = __alignof(s32);
            if (__alignof(HashTable::HashEntry) > luAlignment) luAlignment = __alignof(HashTable::HashEntry);
            if (__alignof(Heap::HeapEntryNode) > luAlignment) luAlignment = __alignof(Heap::HeapEntryNode);

            const size_t luMaxResources = lrOptions.muMaxResources;
            const size_t luHashLength = GetManagementHashLength(lrOptions.muMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(s16), sizeof(s16) * luMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(Entry), sizeof(Entry) * luMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(u8), sizeof(u8) * luMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(s16), sizeof(s16) * luMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(s32), sizeof(s32) * luMaxResources);
            ReservePoolManagementStorage(luOffset, __alignof(HashTable::HashEntry),
                                         sizeof(HashTable::HashEntry) * luHashLength);
            for (s32 liMemType = 0; liMemType < Pool::KI_NUM_TYPES; ++liMemType)
            {
                if (lrOptions.maHeapInfo[liMemType].muHeapMemorySize != 0)
                    ReservePoolManagementStorage(luOffset, __alignof(Heap::HeapEntryNode),
                        sizeof(Heap::HeapEntryNode) * lrOptions.maHeapInfo[liMemType].muMaxNodes);
            }
            PoolManagementStorageLayout lLayout = { luOffset, luAlignment };
            return lLayout;
        }
    }

    // ---- lookup -------------------------------------------------------------------

    // 0x828ED190 - resolve an ID to its entry index via the hash table, then gate on the
    // refcount and the status mask. Returns -1 if absent or filtered out.
    // Polarity note (from the binary): lbCheckRefCount == true ACCEPTS an unreferenced
    // entry; == false requires refcount > 0.
    s32 Pool::FindResourceIndex(ID lID, bool lbCheckRefCount, u16 luStatusMask)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 805);
        const s32 liIndex = mHashTable.FindEntry(lID);
        if (liIndex >= 0
            && (lbCheckRefCount || mpiResourceRefCounts[liIndex] > 0)
            && (mpx8ResourceStatuses[liIndex] & luStatusMask) != 0)
        {
            return liIndex;
        }
        return -1;
    }

    // 0x828F5D58 - FindResourceIndex, then return the Entry* (and the index via lpiOutIndex).
    Entry* Pool::FindResource(ID lID, bool lbCheckRefCount, u16 luStatusMask, s32* lpiOutIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 770);
        s32 liIndex = FindResourceIndex(lID, lbCheckRefCount, luStatusMask);
        if (liIndex >= 0)
        {
            if (lpiOutIndex)
                *lpiOutIndex = liIndex;
            return &mpResourceEntries[liIndex];
        }
        return 0;
    }

    // 0x828F5E48 - FindResource here, else across each dependency pool; reports which pool the
    // resource was found in via lppOutPool.
    Entry* Pool::FindResourceWithDependencies(ID lID, Pool** lppOutPool, bool lbCheckRefCount, u16 luStatusMask, s32* lpiOutIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_FILE, 848);   // :848

        Entry* lpEntry = FindResource(lID, lbCheckRefCount, luStatusMask, lpiOutIndex);
        if (lpEntry != 0)
        {
            *lppOutPool = this;
            return lpEntry;
        }

        for (s32 liDep = 0; liDep < miNumDependencies; ++liDep)
        {
            lpEntry = mapDependencies[liDep]->FindResource(lID, lbCheckRefCount, luStatusMask, lpiOutIndex);
            if (lpEntry != 0)
            {
                *lppOutPool = mapDependencies[liDep];
                return lpEntry;
            }
        }

        *lppOutPool = 0;
        return 0;
    }

    // Index form of the above (this pool, then dependencies).
    s32 Pool::FindResourceIndexWithDependencies(ID lID, Pool** lppOutPool, bool lbCheckRefCount, u16 luStatusMask)
    {
        s32    liIndex = -1;
        Entry* lpEntry = FindResourceWithDependencies(lID, lppOutPool, lbCheckRefCount, luStatusMask, &liIndex);
        return lpEntry != 0 ? liIndex : -1;
    }

    // PC bring-up convenience: scan the in-use entries (status != 0) for the first whose handler
    // reports luTypeId. Used to pick the Font out of a freshly-loaded single-font bundle without
    // knowing its resource id. (Not an X360 method; the X360 resolves the font by its known id.)
    Entry* Pool::FindFirstResourceOfType(u32 luTypeId, s32* lpiOutIndex)
    {
        for (u16 luIndex = 0; luIndex < muMaxResources; ++luIndex)
        {
            if (mpx8ResourceStatuses[luIndex] == 0)
                continue;
            Entry* lpEntry = &mpResourceEntries[luIndex];
            if (lpEntry->mpResourceType != 0 && lpEntry->mpResourceType->GetTypeID() == luTypeId)
            {
                if (lpiOutIndex != 0)
                    *lpiOutIndex = static_cast<s32>(luIndex);
                return lpEntry;
            }
        }
        if (lpiOutIndex != 0)
            *lpiOutIndex = -1;
        return 0;
    }

    // 0x828D8A18 - Entry* by index (bounds-checked), gated on refcount + status as above.
    Entry* Pool::GetResource(s32 liIndex, bool lbCheckRefCount, u16 luStatusMask)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 737);
        CGS_ASSERT_STREAM_AT(liIndex >= 0 && liIndex < muMaxResources, "Invalid id\n", CGS_ARTIST_POOL_FILE, 738);
        if ((lbCheckRefCount || mpiResourceRefCounts[liIndex] > 0)
            && (mpx8ResourceStatuses[liIndex] & luStatusMask) != 0)
        {
            return &mpResourceEntries[liIndex];
        }
        return 0;
    }

    // ---- trivial accessors --------------------------------------------------------
    // These are inlined in the X360 (no out-of-line body), so they are reconstructed from
    // their unambiguous semantics: each is a direct member or parallel-array access.

    // @ 0x828ED058 - bring the pool to its clean empty/invalid state (the per-pool init the
    // PoolModule runs for all 128 pools before they are InitPool'd with real memory).
    //
    // [SEMANTIC RECONSTRUCTION] The X360 body is raw-offset writes (264..272/304/308/416/452 plus a
    // 3x stride-64 loop over the heaps) emitted from a decomp whose local-variable allocation failed,
    // and our Pool is compiler-laid-out (named members, NOT byte-matched), so this reproduces the
    // OBSERVABLE effect by named member rather than transcribing offsets: construct the 3 heaps and
    // zero the management state, with the id/bank sentinels set to -1 (the X360's two -1 stores) and
    // the stages at their start/idle values.
    // The X360 store of 1 to +308 is RESOLVED by the PS3 DecFIGS build (same source):
    // CgsResource::Pool::Construct sets +304 (mePrepareStage) = 0 = START and +308 (meReleaseStage)
    // = 1 = DONE -- i.e. +308 is meReleaseStage, NOT mbAllowDefragmentation as previously guessed.
    // Construct thus arms the pool to its "released" baseline (the matching Prepare flips
    // releaseStage back to START); reproduced below. mResource/mDescriptor/mHashTable are built by
    // InitPool (the X360 Construct only zeroes them, which static-init already guarantees).
    // ARTIST 0x828ED058 (188 bytes) stores only: mbIsValid +0xE4, mpResourceEntries +0xE8, mpHash +0xF8, mpTracker +0xFC,
    // mpnBatchIndices +0x100, muMaxResources/muNumFreeResources +0x104/+0x106, miRefCountThreshold +0x108, miId +0x10C (-1),
    // macName[0] +0x110, mePrepareStage +0x130, meReleaseStage +0x134 (1), miBankId +0x1A0 (-1) and
    // mbAllowDefragmentation +0x1C4, after (here: around) the three-heap loop. The status/refcount/import-count
    // arrays, the dependency table, the hash entries, the defrag stage and the relocation state are not touched.
    void Pool::Construct()
    {
        // Statement order of the PS3 line table (CgsResourcePool.cpp:102..122, DecFIGS 0xCC5F90).
        miId                    = -1;   // X360 -1 sentinel: no id until InitPool assigns one
        miRefCountThreshold     = 0;
        macName[0]              = 0;
        mpnBatchIndices         = 0;
        mpResourceEntries       = 0;
        muMaxResources          = 0;
        muNumFreeResources      = 0;
        mePrepareStage          = E_PREPARESTAGE_START;   // X360/PS3 +304 = 0 (START)
        meReleaseStage          = E_RELEASESTAGE_DONE;    // X360/PS3 +308 = 1 (DONE), per PS3 Pool::Construct
        mbAllowDefragmentation  = false;
        miBankId                = -1;   // X360 -1 sentinel: no bank until InitPool assigns one
        mbIsValid               = false;
        mpHash                  = 0;
        mpTracker               = 0;
        for (s32 li = 0; li < 3; ++li)
            maHeaps[li].Construct();
    }

    // @ 0x828D8580 - one-shot prepare stage flip (asserts the stage is start/done, then
    // arms release-start and marks prepared). The PoolModule drives this for all 128 pools.
    bool Pool::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARESTAGE_START:
            mePrepareStage = E_PREPARESTAGE_START;
            // fall through
        case E_PREPARESTAGE_DONE:
            meReleaseStage = E_RELEASESTAGE_START;
            mePrepareStage = E_PREPARESTAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Should never get here!\n", CGS_ARTIST_POOL_FILE, 173);
            return false;
        }
    }

    // @ 0x828D8600 - one-shot release stage flip (mirror of Prepare).
    bool Pool::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASESTAGE_START:
            meReleaseStage = E_RELEASESTAGE_START;
            // fall through
        case E_RELEASESTAGE_DONE:
            mePrepareStage = E_PREPARESTAGE_START;
            meReleaseStage = E_RELEASESTAGE_DONE;
            return true;
        default:
            CGS_FAIL_AT("Should never get here!\n", CGS_ARTIST_POOL_FILE, 210);
            return false;
        }
    }


    // Return the pool to its unbuilt state: no entries, no id or name, not valid, and every heap
    // released.
    void Pool::ResetPool()
    {
        miRefCountThreshold = 0;
        miId                = -1;
        macName[0]          = '\0';
        mpnBatchIndices     = 0;
        mpResourceEntries   = 0;
        muMaxResources      = 0;
        muNumFreeResources  = 0;
        mbIsValid           = false;
        for (s32 liHeap = 0; liHeap < 3; ++liHeap)
            maHeaps[liHeap].Release();
    }

    // Asserts. Invalidate only when no resource slot is live: hand back the pool's backing
    // memory and descriptor, mark the pool invalid and return true; otherwise leave it as it is
    // and return false.
    bool Pool::Invalidate(SmallResource* lpResource, Entry::ResourceDescriptor* lpDescriptor)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is already invalid\n", CGS_ARTIST_POOL_FILE, 424);

        for (u16 luIndex = 0; luIndex < muMaxResources; ++luIndex)
        {
            if (mpx8ResourceStatuses[luIndex] != 0)
                return false;
        }

        *lpResource   = mResource;
        *lpDescriptor = mDescriptor;
        mbIsValid     = false;
        return true;
    }

    // Asserts. Rebuild the management data and every heap over the pool's existing memory,
    // then mark the pool valid.
    bool Pool::Validate()
    {
        CGS_ASSERT_STREAM_AT(!mbIsValid, "Pool is not invalid\n", CGS_ARTIST_FILE, 456);

        InitManagementData();
        for (s32 liHeap = 0; liHeap < 3; ++liHeap)
            maHeaps[liHeap].Reprepare();

        mbIsValid = true;
        return true;
    }
    // GetName .. SetAllowDefragmentation, GetDependency, GenerateLinearHeap and
    // ExecuteBatchAddressedAllocation are header-inline (CgsResourcePool.h): the DecFIGS DWARF has
    // no CgsResourcePool.cpp definition of any of them.
    s32  Pool::GetDefragMemType() const            { return miDefragMemType; }


    // ---- create / allocate --------------------------------------------------------

    // 0x828FDAC8 - carve Heap memory for an entry, one allocation per memory pool. Pools
    // whose descriptor size is 0 get a null pointer (not a failure). Defraggable resource
    // types (Type::GetCachedCanDefrag) allocate from the top of the heap, others from the
    // bottom. On any Malloc failure the already-allocated pools are freed and false is
    // returned (the X360 also fires a formatted "heap out of space" assert).
    bool Pool::AllocateMemoryForResource(Entry* lpEntry, const char* lpcName, void* lpOwner, const Type* lpResourceType)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 573);   // CgsResourcePool.cpp:573

        const bool lbAllocTop = lpResourceType->GetCachedCanDefrag() != 0;   // Type+4 flag, read without a null test (0x828FDB70)

        for (u32 luType = 0; luType < BasePool::KI_NUM_TYPES; ++luType)
        {
            const rw::BaseResourceDescriptor* lpBaseDescriptor = &lpEntry->mResourceDescriptor.m_baseResourceDescriptors[luType];
            if (lpBaseDescriptor->m_size != 0)
            {
                u16 luStartIndex = CgsContainers::IndexedLinkedList<HeapEntry, u16>::KI_LIST_INVALID;
                lpEntry->mPtr.mResourceMemory.m_baseResources[luType] =
                    maHeaps[luType].Malloc(lpBaseDescriptor->m_size, lpcName, lpOwner,
                                              0xFFFF, &luStartIndex, false, lbAllocTop, 0);
                lpEntry->mauHeapIndices[luType] = luStartIndex;

                // ARTIST re-reads the stored pointer for the test (0x828FDBE0).
                if (lpEntry->mPtr.mResourceMemory.m_baseResources[luType] == 0)
                {
                    // Out of space: hand back the pools allocated so far for this resource.
                    for (u32 luFreeType = 0; luFreeType < luType; ++luFreeType)
                    {
                        if (lpEntry->mPtr.mResourceMemory.m_baseResources[luFreeType] != 0)
                            maHeaps[luFreeType].Free(lpEntry->mPtr.mResourceMemory.m_baseResources[luFreeType]);
                    }
                    // ARTIST 0x828FDC28..0x828FDDA4 (li r5,0x276 = line 630): the unconditional streamed assert.
                    CGS_FAIL_STREAM_AT("Heap in pool [" << miId << "," << macName << "] has run out of space for memory type "
                                       << SMALL_RESOURCE_TYPE_NAMES[luType] << ". Specify a larger size when creating the pool\n",
                                       CGS_ARTIST_POOL_FILE, 630);
                    return false;
                }
            }
            else
            {
                // Nothing in this pool for this resource.
                lpEntry->mPtr.mResourceMemory.m_baseResources[luType] = 0;
            }
        }
        return true;
    }

    // 0x828FDDB8 - populate the entry at liSlot from lpNewResource, (optionally) allocate its
    // memory, then mark it live (status=1, refcount=1, importCount=numImports) and register it
    // in the ID->index hash. Returns CREATERESULT_OUTOFMEMORY (and frees the slot) if the
    // allocation fails, else CREATERESULT_OK with *lppOutEntry set.
    Pool::ECreateResult Pool::CreateEntryInSlot(const NewResource* lpNewResource, Entry** lppOutEntry, s32 liSlot, bool lbAllocateMemory)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1045);

        Entry* lpEntry = &mpResourceEntries[liSlot];
        lpEntry->mID = lpNewResource->mID;
        lpEntry->mpResourceType = lpNewResource->mpResourceType;
        lpEntry->mResourceDescriptor = lpNewResource->mResourceDescriptor;
        lpEntry->muImportTableOffset = lpNewResource->muImportTableOffset;
        lpEntry->mpDebugInfo = 0;

        if (lbAllocateMemory)
        {
            if (!AllocateMemoryForResource(lpEntry, "", reinterpret_cast<void*>(static_cast<uintptr_t>(liSlot)),
                                           lpNewResource->mpResourceType))
            {
                CgsDev::Assert::BeginAssert();
                CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
                lStrStream << "Could not allocate memory for resource - SYSTEM ERROR: should have been picked up earlier\n";
                CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_FILE, 1067));
                CgsDev::Assert::EndAssert();
                FreeResourceEntry(static_cast<s16>(liSlot));
                return CREATERESULT_OUTOFMEMORY;
            }
        }
        else
        {
            lpEntry->mPtr.mResourceMemory.m_baseResources[0] = 0;
            lpEntry->mPtr.mResourceMemory.m_baseResources[1] = 0;
            lpEntry->mPtr.mResourceMemory.m_baseResources[2] = 0;
        }

        mpx8ResourceStatuses[liSlot] = 1;
        mpiResourceRefCounts[liSlot] = 1;
        mpiResourceImportCounts[liSlot] = lpNewResource->miNumImports;
        mHashTable.AddEntry(lpEntry->mID, liSlot);

        *lppOutEntry = lpEntry;
        return CREATERESULT_OK;
    }

    // 0x828D87B0 - reserve the first free entry slot (status == 0). Returns false when the
    // pool is full; otherwise decrements the free count and hands back the entry + index.
    bool Pool::AllocateResourceEntry(Entry** lppOutEntry, s32* lpiOutIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 522);
        if (muNumFreeResources == 0)
            return false;

        const u16 luMaxResources = muMaxResources;
        u16 luSlot = 0;
        for (; luSlot < muMaxResources; ++luSlot)
        {
            if (mpx8ResourceStatuses[luSlot] == 0)
                break;
        }
        CGS_ASSERT_STREAM_AT(luSlot != luMaxResources, "No room for more resources\n", CGS_ARTIST_POOL_FILE, 538);

        --muNumFreeResources;
        *lppOutEntry = &mpResourceEntries[luSlot];
        *lpiOutIndex = luSlot;
        return true;
    }

    // 0x828D8938 - release an entry slot (mark free, bump the free count).
    // The original resource deletion monitor measures clearing the slot status.
    void Pool::FreeResourceEntry(s16 liIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 662);
        if (_miPoolDeleteResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolDeleteResourcePerfMon);
        mpx8ResourceStatuses[liIndex] = 0;
        if (_miPoolDeleteResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolDeleteResourcePerfMon);

        ++muNumFreeResources;
    }

    // 0x828F5C08 - free the resource's per-memory-type heap allocations (Heap::Free each) and clear its
    // memory state. The three heap lanes release the allocated nodes and publish empty memory
    // through the existing resource pointer and its aliases.
    void Pool::FreeMemoryForResource(Entry* lpEntry)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 687);
        SmallResource lResource = lpEntry->mPtr.mResourceMemory;
        for (s32 liMemType = 0; liMemType < E_MEMTYPE_NUMTYPES; ++liMemType)
        {
            if (lResource.m_baseResources[liMemType])
            {
                if (_miPoolDeleteMemoryPerfMon > -1)
                    CgsDev::PerfMonCpu::StartMonitor(_miPoolDeleteMemoryPerfMon);
                maHeaps[liMemType].Free(lpEntry->mauHeapIndices[liMemType]);
                if (_miPoolDeleteMemoryPerfMon > -1)
                    CgsDev::PerfMonCpu::StopMonitor(_miPoolDeleteMemoryPerfMon);
            }
            lResource.m_baseResources[liMemType] = 0;
        }
        lpEntry->mPtr.mResourceMemory = lResource;
        lpEntry->mPtr.Propogate();
        lpEntry->mPtr.Propogate();
    }

    // Ref-counted acquire: bump the entry's ref count and return it. (The X360 AddReference/RemoveReference
    // are the live-update ref-counting around a resource's lifetime; CreateEntry seeds the count at 1.)
    Entry* Pool::AddReference(u32 luIndex)
    {
        CGS_ASSERT(mbIsValid, "Pool is not valid\n");
        IncEntryRefCount(static_cast<s32>(luIndex));
        return &mpResourceEntries[luIndex];
    }

    // Ref-counted release: decrement the entry's ref count; when it hits zero, remove the resource from
    // the id hash, free its heap memory, and release its slot. Returns true iff the resource was freed.
    bool Pool::RemoveReference(u32 luIndex)
    {
        CGS_ASSERT(mbIsValid, "Pool is not valid\n");
        DecEntryRefCount(static_cast<s32>(luIndex));
        if (GetEntryRefCount(static_cast<s32>(luIndex)) <= 0)
        {
            Entry* lpEntry = &mpResourceEntries[luIndex];
            mHashTable.RemoveEntry(lpEntry->mID);
            FreeMemoryForResource(lpEntry);
            FreeResourceEntry(static_cast<s16>(luIndex));
            return true;
        }
        return false;
    }

    // 0x82902388 - reserve a free slot then fill it (CreateEntryInSlot). Returns
    // CREATERESULT_OUTOFENTRIES if the pool has no free slots.
    Pool::ECreateResult Pool::CreateEntry(const NewResource* lpNewResource, Entry** lppOutEntry, s32* lpiOutIndex, bool lbAllocateMemory)
    {
        if (!mbIsValid)
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Pool is not valid\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_FILE, 1008));
            CgsDev::Assert::EndAssert();
        }

        Entry* lpEntry;
        s32 liEntryIndex;
        if (!AllocateResourceEntry(&lpEntry, &liEntryIndex))
        {
            CgsDev::Assert::BeginAssert();
            CgsDev::StrStream lStrStream(CgsDev::Assert::gpcMessageBuffer, CgsDev::Assert::giMessageBufferSize);
            lStrStream << "Could not create resource - out of entries. Try allocating pool with a larger possible entry count (see muMaxResources in request event)\n";
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer, CGS_ASSERT_LOCATION(CGS_ARTIST_POOL_FILE, 1016));
            CgsDev::Assert::EndAssert();
            return CREATERESULT_OUTOFENTRIES;
        }

        *lpiOutIndex = liEntryIndex;
        return CreateEntryInSlot(lpNewResource, lppOutEntry, liEntryIndex, lbAllocateMemory);
    }

    // 0x828F5B28 - bring the management data up: size + initialise the id->index hash, then
    // mark every entry free and reset its ResourcePtr owner ring.
    void Pool::InitManagementData()
    {
        const s32 liNumHashEntries = mHashTable.CalculateRequiredSize(muMaxResources);
        mHashTable.Initialize(mpHashEntries, liNumHashEntries);

        for (u32 luIndex = 0; luIndex < muNumFreeResources; ++luIndex)
        {
            mpx8ResourceStatuses[luIndex] = 0;
            BaseResourcePtr& lrPtr = mpResourceEntries[luIndex].mPtr;
            lrPtr.Reset();
            Entry& lrEntry = mpResourceEntries[luIndex];
            lrEntry.mPtr.mHandle.mpSourceEntry = &lrEntry;
        }

        miNumResourcesInPurgatory = 0;
    }

    // Calculate exactly the typed management region consumed by InitPool, including every
    // LinearMalloc alignment transition and only the heap-node arrays Heap::Prepare allocates.
    u32 Pool::GetOverheadMemoryRequired(const InitOptions* lpOptions)
    {
        const PoolManagementStorageLayout lLayout = CalculatePoolManagementStorageLayout(*lpOptions);
        const size_t luHeapEnd = lpOptions->maHeapInfo[E_MEMTYPE_MAINMEMORY].muHeapMemorySize;
        const size_t luStorageStart = (luHeapEnd + lLayout.mAlignment - 1u) & ~(lLayout.mAlignment - 1u);
        return static_cast<u32>((luStorageStart - luHeapEnd) + lLayout.mSize);
    }

    // 0x828E0BB8 - report the original X360 management estimate and its three heap-node
    // contributions. Keep its signed-extension and low-word arithmetic explicit: this is the
    // console diagnostic consumed by the original InitPool path, not the NativePC host-layout
    // requirement returned above.
    u32 Pool::PrintOverheadMemoryRequired(const InitOptions* lpOptions)
    {
        HashTable lHashTable;
        const u32 luResources = lpOptions->muMaxResources;
        const u32 luHashSlots = static_cast<u32>(lHashTable.CalculateRequiredSize(static_cast<s32>(luResources)));
        u32 luTotalOverhead = 16u * luHashSlots + 100u * luResources;

        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            *CgsDev::Log::gpDebugPrint << "    Entry management overhead: " << luTotalOverhead << "\n";

        for (u32 luMemType = 0; luMemType < KI_NUM_TYPES; ++luMemType)
        {
            const u32 luHeapNodeOverhead = 16u * lpOptions->maHeapInfo[luMemType].muMaxNodes;
            if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
            {
                CgsDev::StrStreamBase& lrStream = *CgsDev::Log::gpDebugPrint;
                lrStream << "Heap [";
                lrStream << luMemType;
                lrStream << "] overhead: ";
                lrStream << luHeapNodeOverhead;
                lrStream << "\n";
            }
            luTotalOverhead += luHeapNodeOverhead;
        }

        if ((CgsDev::Message::gxMessageFilterFlags & 1u) != 0)
        {
            *CgsDev::Log::gpDebugPrint << "    Total: " << luTotalOverhead << "\n";
        }

        return luTotalOverhead;
    }

    // 0x82901BC0 - stand the pool up from InitOptions: build a LinearMalloc over each memory
    // pool's backing memory, carve each heap's managed region, reserve one overhead block for
    // the management arrays / hash / heap-node arrays, prepare the three Heaps, copy the deps,
    // then InitManagementData + mark valid.
    //
    // NativePC management storage is sized from actual host sizeof/alignof values. The estimator
    // and this carver share one ordered layout calculation. The original console diagnostic is
    // recovered above but is not called here: its estimate uses console sizes, not host types;
    // the original per-heap formatted-name lifetime remains unresolved.
    void Pool::InitPool(const InitOptions* lpInitOptions)
    {
        miId = lpInitOptions->miId;

        // One allocator per memory pool, over the caller-supplied backing memory; the heap's
        // managed region is carved from it.
        CgsMemory::LinearMalloc lAllocators[KI_NUM_TYPES];
        void* lapHeapAddresses[KI_NUM_TYPES] = { 0, 0, 0 };
        // ARTIST 0x82901C48..0x82901DFC: the memory-type counter is signed (cmpwi r26,3) and both asserts are streamed
        // (lines 270 / 281 = li r5,0x10e / 0x119, the type read through the s32 insertion: inline at 0x82901CBC, call
        // 0x821F0E50 at 0x82901DB4).
        for (s32 liIndex = 0; liIndex < static_cast<s32>(KI_NUM_TYPES); ++liIndex)
        {
            const u32 luPoolSize = lpInitOptions->mDescriptor.m_baseResourceDescriptors[liIndex].m_size;
            if (luPoolSize == 0)
                continue;

            CGS_ASSERT_STREAM_AT(lpInitOptions->mResource.m_baseResources[liIndex] != 0,
                                 "Memory not allocated for memory type " << liIndex
                                 << " - probably ran out of memory when allocating for pool\n", CGS_ARTIST_POOL_FILE, 270);
            lAllocators[liIndex].Construct();
            lAllocators[liIndex].Create(lpInitOptions->mResource.m_baseResources[liIndex], luPoolSize);
            lAllocators[liIndex].SetAlignment(4);

            const u32 luHeapMemorySize = lpInitOptions->maHeapInfo[liIndex].muHeapMemorySize;
            if (luHeapMemorySize != 0)
            {
                lapHeapAddresses[liIndex] = lAllocators[liIndex].Malloc(luHeapMemorySize);
                CGS_ASSERT_STREAM_AT(lapHeapAddresses[liIndex] != 0,
                                     "Failed to allocate for memory type " << liIndex
                                     << " - this is system bug as it should have been picked up earlier\n", CGS_ARTIST_POOL_FILE, 281);
            }
        }

        const u32 luMax = lpInitOptions->muMaxResources;

        const u32 luHashLength = GetManagementHashLength(luMax);
        const PoolManagementStorageLayout lStorageLayout = CalculatePoolManagementStorageLayout(*lpInitOptions);
        const size_t luOverheadSize = lStorageLayout.mSize;

        // The heap starts at the caller's descriptor-aligned base. Align the following management
        // block to the same maximum type alignment used by the shared requirement calculator.
        lAllocators[E_MEMTYPE_MAINMEMORY].SetAlignment(lStorageLayout.mAlignment);
        void* lpOverhead = lAllocators[E_MEMTYPE_MAINMEMORY].Malloc(luOverheadSize);
        CGS_ASSERT_STREAM_AT(lpOverhead != 0, "Failed to allocate overhead memory for pool\n", CGS_ARTIST_POOL_FILE, 289);   // :289

        // ARTIST 0x82901EF0..0x829020C4: CgsCore::StrCpy (CgsStringUtils.h:65, its strlen test against 0x20 at 0x82901F18 and the
        // streamed "String ... is too long" assert at 0x82901F20) into the pool name.
        CgsCore::StrCpy(macName, sizeof(macName), lpInitOptions->mpcName);

        CgsMemory::LinearMalloc lOverheadAlloc;
        lOverheadAlloc.Construct();
        lOverheadAlloc.Create(lpOverhead, luOverheadSize);
        lOverheadAlloc.SetAlignment(lStorageLayout.mAlignment);

        lOverheadAlloc.SetAlignment(__alignof(s16));
        mpnBatchIndices         = static_cast<s16*>(lOverheadAlloc.Malloc(sizeof(s16) * luMax));
        lOverheadAlloc.SetAlignment(__alignof(Entry));
        mpResourceEntries       = static_cast<Entry*>(lOverheadAlloc.Malloc(sizeof(Entry) * luMax));
        lOverheadAlloc.SetAlignment(__alignof(u8));
        mpx8ResourceStatuses    = static_cast<u8*>(lOverheadAlloc.Malloc(sizeof(u8) * luMax));
        lOverheadAlloc.SetAlignment(__alignof(s16));
        mpiResourceRefCounts    = static_cast<s16*>(lOverheadAlloc.Malloc(sizeof(s16) * luMax));
        lOverheadAlloc.SetAlignment(__alignof(s32));
        mpiResourceImportCounts = static_cast<s32*>(lOverheadAlloc.Malloc(sizeof(s32) * luMax));
        lOverheadAlloc.SetAlignment(__alignof(HashTable::HashEntry));
        mpHashEntries           = static_cast<HashTable::HashEntry*>(
            lOverheadAlloc.Malloc(sizeof(HashTable::HashEntry) * luHashLength));

        muMaxResources         = static_cast<u16>(luMax);
        muNumFreeResources     = static_cast<u16>(luMax);
        miRefCountThreshold    = lpInitOptions->miRefCountThreshold;
        miBankId               = lpInitOptions->miBankId;
        mbAllowDefragmentation = lpInitOptions->mbAllowDefragmentation;
        miDefragFrame          = -1; // ARTIST 82902204: no relocation in progress
        mpCurrentScratchPool   = 0; // ARTIST 8290220C
        meDefragStage          = DEFRAGSTAGE_IDLE;   // (defrag-state init; the full machinery is deferred.
                                                     //  âš  when it lands: a defrag MOVE relocates a resource
                                                     //  without FreeMemoryForResource, so it must also notify
                                                     //  renderengine::WorldGeometry_OnResourceMemoryFreed for
                                                     //  the OLD range -- see WorldGeometry.h.)

        mResource   = lpInitOptions->mResource;
        mDescriptor = lpInitOptions->mDescriptor;

        // prepare each heap over its carved memory region (heap name = pool name; X360 SPrintf'd "%sH%d")
        for (u32 luMemType = 0; luMemType < KI_NUM_TYPES; ++luMemType)
        {
            const HeapInfo& lHeapInfo = lpInitOptions->maHeapInfo[luMemType];
            if (lHeapInfo.muHeapMemorySize == 0)
                continue;
            CGS_ASSERT_STREAM_AT(lHeapInfo.muHeapAlignment >= 16, "For performance reasons heaps must have a minimum alignment of 16 bytes!\n", CGS_ARTIST_POOL_FILE, 353);   // :353
            lOverheadAlloc.SetAlignment(__alignof(Heap::HeapEntryNode));
            maHeaps[luMemType].Prepare(lHeapInfo.muMaxNodes, &lOverheadAlloc, lapHeapAddresses[luMemType],
                                       lHeapInfo.muHeapMemorySize, lHeapInfo.muHeapAlignment, macName);
        }

        miNumDependencies = lpInitOptions->miNumDependencies;
        for (s32 liDep = 0; liDep < miNumDependencies; ++liDep)
            mapDependencies[liDep] = lpInitOptions->mapDependencies[liDep];

        InitManagementData();
        mbIsValid = true;
    }

    // ---- fixup / imports ----------------------------------------------------------

    // 0x828EB860 - rebase a freshly-loaded resource's internal pointers (Type::FixUp over the
    // rw::Resource view of its per-pool memory) then deserialise it (Type::DeSerialise).
    void Pool::FixUpEntry(Entry* lpEntry)
    {
        if (_miPoolFixupResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolFixupResourcePerfMon);

        rw::Resource lrwResource;
        lpEntry->mPtr.mResourceMemory.ConvertToRWResource(lrwResource);
        lpEntry->mpResourceType->FixUp(lrwResource.GetMemoryResource(), lrwResource);
        lpEntry->mpResourceType->DeSerialise(lrwResource.GetMemoryResource());

        if (_miPoolFixupResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolFixupResourcePerfMon);
    }

    // 0x828EB920 - the post-fixup pass (Type::PostFixUp), run after imports are resolved.
    void Pool::PostFixUpEntry(Entry* lpEntry)
    {
        if (_miPoolFixupResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolFixupResourcePerfMon);

        rw::Resource lrwResource;
        lpEntry->mPtr.mResourceMemory.ConvertToRWResource(lrwResource);
        lpEntry->mpResourceType->PostFixUp(lrwResource.GetMemoryResource(), lrwResource);

        if (_miPoolFixupResourcePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolFixupResourcePerfMon);
    }

    // 0x828F6068 - resolve one cross-resource import: find the imported resource by id (across
    // this pool and its dependencies) and write its main-memory pointer into the importing
    // resource at the import's byte offset. Returns false (and writes null) if unresolved.
    bool Pool::ResolveImportForEntry(Entry* lpEntry, BundleV2::ImportEntry* lpImport)
    {
        CGS_ASSERT_STREAM_AT(lpImport->muOffset < lpEntry->mResourceDescriptor.m_baseResourceDescriptors[0].m_size,
                             "Import offset out of range\n", CGS_ARTIST_POOL_FILE, 1730);

        Pool* lpContainingPool;
        Entry* lpFound = FindResourceWithDependencies(lpImport->mResourceId, &lpContainingPool, true, 3, 0);
        if (lpFound != 0)
        {
            void** lppResolved = reinterpret_cast<void**>(
                static_cast<char*>(lpEntry->mPtr.mResourceMemory.m_baseResources[0]) + lpImport->muOffset);
            CGS_ASSERT_STREAM_AT(lpFound->mPtr.mResourceMemory.m_baseResources[0] != 0,
                                 "Entry to import is NULL - this is insane!\n", CGS_ARTIST_POOL_FILE, 1766);
            *lppResolved = lpFound->mPtr.mResourceMemory.m_baseResources[0];
            return true;
        }

        void** lppResolved = reinterpret_cast<void**>(
            static_cast<char*>(lpEntry->mPtr.mResourceMemory.m_baseResources[0]) + lpImport->muOffset);
        *lppResolved = 0;
        CGS_FAIL_STREAM_AT("Failed to resolve import for resource " << lpEntry->mID
                           << ", import " << lpImport->mResourceId
                           << ", resource type " << lpEntry->mpResourceType->GetCachedId()
                           << ", pool '" << GetName() << "'\n", CGS_ARTIST_POOL_FILE, 1780);
        return false;
    }

    // 0x828FAEA0 - resolve every import of the resource at liEntryIndex. The import table lives at
    // (main memory + muImportTableOffset) as a run of 16-byte ImportEntry records.
    bool Pool::ResolveImportsForEntry(s32 liEntryIndex)
    {
        // DWARF CgsResourcePool.h:1120..1129 (lbSuccess, lpImports, liNumImports, liImportIndex). ARTIST 0x828FAEB0..0x828FAEE8
        // takes the import table through the u16 accessor only when the count is positive (else null), then re-reads the
        // count at 0x828FAEEC and, with a positive count, ANDs every ResolveImportForEntry result into lbSuccess
        // (0x828FAF10..0x828FAF38: the call is made first, then lbSuccess is tested).
        bool lbSuccess = true;
        BundleV2::ImportEntry* lpImports = GetEntryImportCount(liEntryIndex) > 0 ? GetResourceEntryImports(liEntryIndex) : 0;
        const s32 liNumImports = GetEntryImportCount(liEntryIndex);
        if (liNumImports > 0)
        {
            for (s32 liImportIndex = 0; liImportIndex < liNumImports; ++liImportIndex, ++lpImports)
                lbSuccess = ResolveImportForEntry(&mpResourceEntries[liEntryIndex], lpImports) && lbSuccess;
        }
        return lbSuccess;
    }

    // ARTIST 828FE2D0. Streaming can fix up successive ranges before the final
    // publication pass. Only status-1 entries belong to this load; shared loaded
    // resources must not be fixed up a second time.
    void Pool::FixUpAndResolveResourceList(const ID* lpIDs, s32 liNumIDs, s32 liFirstIndex,
                                         s32 liCount, bool lbFinalFixup, bool lbFixUpDependencies)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1806);
        if (_miPoolFixupPerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolFixupPerfMon);

        s32 liResourceIndex;
        Pool* lpOwner;
        bool lbUnresolved = false;
        if (lbFixUpDependencies)
        {
            for (s32 li = liFirstIndex; li < liFirstIndex + liCount; ++li)
            {
                Entry* lpEntry = FindResourceWithDependencies(lpIDs[li], &lpOwner, false, 1, &liResourceIndex);
                if (lpEntry)
                {
                    lpOwner->FixUpEntry(lpEntry);
                    lbUnresolved = !lpOwner->ResolveImportsForEntry(liResourceIndex) || lbUnresolved;
                }
            }
        }
        else
        {
            for (s32 li = liFirstIndex; li < liFirstIndex + liCount; ++li)
            {
                Entry* lpEntry = FindResource(lpIDs[li], false, 1, &liResourceIndex);
                if (lpEntry)
                {
                    FixUpEntry(lpEntry);
                    lbUnresolved = !ResolveImportsForEntry(liResourceIndex) || lbUnresolved;
                }
            }
        }
        CGS_ASSERT_STREAM_AT(!lbUnresolved, "Some resources were not found", CGS_ARTIST_POOL_FILE, 1863);

        if (lbFinalFixup)
        {
            if (lbFixUpDependencies)
            {
                for (s32 li = 0; li < liNumIDs; ++li)
                {
                    Entry* lpEntry = FindResourceWithDependencies(lpIDs[li], &lpOwner, false, 1, &liResourceIndex);
                    if (lpEntry)
                    {
                        lpOwner->SetEntryStatus(liResourceIndex, 2);
                        lpOwner->PostFixUpEntry(lpEntry);
                        CGS_ASSERT_STREAM_AT(
                            lpEntry->mpResourceType->DebugValidate(
                                lpEntry->mPtr.mResourceMemory.m_baseResources[E_MEMTYPE_MAINMEMORY]),
                            "Failed to validate resource " << lpEntry->mID << "\n", CGS_ARTIST_POOL_FILE, 1922);
                    }
                }
            }
            else
            {
                for (s32 li = 0; li < liNumIDs; ++li)
                {
                    Entry* lpEntry = FindResource(lpIDs[li], false, 1, &liResourceIndex);
                    if (lpEntry)
                    {
                        SetEntryStatus(liResourceIndex, 2);
                        PostFixUpEntry(lpEntry);
                        CGS_ASSERT_STREAM_AT(
                            lpEntry->mpResourceType->DebugValidate(
                                lpEntry->mPtr.mResourceMemory.m_baseResources[E_MEMTYPE_MAINMEMORY]),
                            "Failed to validate resource " << lpEntry->mID << "\n", CGS_ARTIST_POOL_FILE, 1956);
                    }
                }
            }
        }

        if (_miPoolFixupPerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolFixupPerfMon);
    }

    // ---- batch allocation / heap flattening (the defragmenter's pool-side surface) --------

    // 828EDD38: resource-slot occupancy and the three heaps' node/byte statistics.
    void Pool::DebugReport(FPoolReportCallback lpfnCallback, void* lpUserData)
    {
        PoolStats lStats;
        lStats.mpcPoolName = macName;
        lStats.miPoolMaxResources = muMaxResources;
        lStats.miPoolFreeResources = muNumFreeResources;
        lStats.miPoolUsedResources = muMaxResources - muNumFreeResources;
        for (s32 t = 0; t < 3; ++t)
        {
            s32 liUsedNodes, liUnusedNodes, liAllocatedNodes, liFreeNodes, liUsedBytes, liFreeBytes, liLargest;
            maHeaps[t].GetNodeUsageStatistics(&liUsedNodes, &liUnusedNodes, &liAllocatedNodes,
                &liFreeNodes, &liUsedBytes, &liFreeBytes, &liLargest);
            lStats.maiHeapSize[t] = liUsedBytes + liFreeBytes;
            lStats.maiHeapFree[t] = liFreeBytes;
            lStats.maiHeapUsed[t] = liUsedBytes;
            lStats.maiHeapMaxResources[t] = maHeaps[t].GetMaxNodes() / 2;
            lStats.maiHeapUsedResources[t] = liUsedNodes;
            lStats.maiHeapFreeResources[t] = lStats.maiHeapMaxResources[t] - liUsedNodes;
            lStats.maiHeapLargestBlock[t] = liLargest;
        }
        lpfnCallback(lStats, lpUserData);
    }

    // 828FE0F8: unconditional deletion (the caller already owns the lifetime decision).
    void Pool::DeleteEntry(s16 liEntryIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1339);
        if (_miPoolDeleteHashEntryPerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolDeleteHashEntryPerfMon);
        mHashTable.RemoveEntry(mpResourceEntries[liEntryIndex].mID);
        if (_miPoolDeleteHashEntryPerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolDeleteHashEntryPerfMon);
        FreeMemoryForResource(&mpResourceEntries[liEntryIndex]);
        FreeResourceEntry(liEntryIndex);
    }

    // 828FE1F0: live updates re-resolve only fully loaded resources.
    void Pool::ResolveAllResources()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1583);
        for (u16 luUsedIndex = 0; luUsedIndex < muMaxResources; ++luUsedIndex)
            if (mpx8ResourceStatuses[luUsedIndex] & 2u)
                ResolveImportsForEntry(luUsedIndex);
    }

    // 828FEE68: keep the entry and its intrusive pointer ring during live replacement.
    void Pool::DeleteMemoryForEntry(ID lId)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 3124);
        s32 liSlot;
        Entry* lpEntry = FindResource(lId, false, 2, &liSlot);
        CGS_ASSERT_STREAM_AT(lpEntry != 0, "Failed to find entry to delete memory for\n", CGS_ARTIST_POOL_FILE, 3132);
        const SmallResource lEntryResource = lpEntry->GetResourceMemory();
        void* const* lppMemory = lEntryResource.m_baseResources;
        Heap* lpHeap = maHeaps;
        const rw::BaseResourceDescriptor* lpDescriptor = lpEntry->mResourceDescriptor.m_baseResourceDescriptors;
        for (u32 luLanes = KI_NUM_TYPES; luLanes != 0; --luLanes, ++lpHeap, ++lpDescriptor, ++lppMemory)
        {
            if (void* lpMemory = *lppMemory)
            {
                lpHeap->Free(lpMemory);
                std::memset(lpMemory, 0xCD, lpDescriptor->m_size);
            }
        }
    }

    // 828F6880. DWARF CgsResourcePool.cpp:3167..:3183 lists lpResource, lEntryResource (the SmallResource ARTIST zeroes
    // at 0x828F6938..0x828F6944, before FindResource), liResourceIndex, luResourceIndex, lpNewAddress, luFoundIndex,
    // lExtendedDescriptor (the SmallResourceDescriptor seed, three {0, 1} pairs at 0x828F6930..0x828F6960) and liMemType
    // (:3183), and the calls SmallResource::SmallResource, SmallResourceDescriptor::SmallResourceDescriptor,
    // BaseResourceDescriptors<3>::GetBaseResourceDescriptor, SetEntryImportCount and SetEntryStatus. r6 is the
    // replacement import count; Malloc uses best-fit and top allocation.
    bool Pool::ReAllocateMemoryForEntry(ID lResourceId, Entry::ResourceDescriptor* lpNewDescriptor,
                                        s32 liNewNumImports, SmallResource* lpOutNewResource)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 3165);
        SmallResource lEntryResource;
        Entry::ResourceDescriptor lExtendedDescriptor;
        s32 liResourceIndex;
        Entry* lpResource = FindResource(lResourceId, false, 2, &liResourceIndex);
        CGS_ASSERT_STREAM_AT(lpResource != 0, "Failed to find entry to delete memory for\n", CGS_ARTIST_POOL_FILE, 3177);
        uintptr_t luResourceIndex = liResourceIndex;
        for (s32 liMemType = 0; liMemType < 3; ++liMemType)
        {
            if (lpNewDescriptor->GetBaseResourceDescriptor(liMemType).GetSize())
            {
                u16 luFoundIndex;
                // Heap::Malloc's owner parameter is a pointer slot; ARTIST passes the entry index in it (r6 = the index
                // word at 0x828F69E4, 0x828F6A20), as BuildAllocRequestForEntry's mpOwner does (DWARF luResourceIndex
                // is a uintptr_t).
                void* lpNewAddress = maHeaps[liMemType].Malloc(lpNewDescriptor->GetBaseResourceDescriptor(liMemType).GetSize(),
                    "", reinterpret_cast<void*>(luResourceIndex),
                    0xFFFF, &luFoundIndex, true, true, 0);
                CGS_ASSERT_STREAM_AT(lpNewAddress != 0, "Failed to re-allocate memory\n", CGS_ARTIST_POOL_FILE, 3196);
                lEntryResource.m_baseResources[liMemType] = lpNewAddress;
                lpResource->mauHeapIndices[liMemType] = luFoundIndex;
            }
        }
        lpResource->mPtr.mResourceMemory = lEntryResource;
        if (liNewNumImports != mpiResourceImportCounts[liResourceIndex] && (CgsDev::Message::gxMessageFilterFlags & 1))
            *CgsDev::Log::gpDebugPrint << "New entry has different number of imports\n";
        SetEntryImportCount(liResourceIndex, liNewNumImports);
        SetEntryStatus(liResourceIndex, 1);
        lpResource->mPtr.Propogate();
        *lpOutNewResource = lEntryResource;
        return true;
    }

    // 828D8B88: reserve the free slots in one sweep. CreateEntryInSlot will mark them
    // loading; this step only records their indices and accounts for the reservation.
    const s16* Pool::CreateBatchEntrySlots(s16 liNumEntries)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 955);

        u16 luCurrentIndex = 0;
        const u16 luNumEntries = static_cast<u16>(liNumEntries);
        if (muNumFreeResources < luNumEntries)
            return 0;

        u16 luCurrentEntry = 0;
        while (luCurrentIndex < luNumEntries)
        {
            CGS_ASSERT_STREAM_AT(luCurrentEntry < muMaxResources,
                "Somehow gone past end of resources array even though the number free is definately big enough\n",
                CGS_ARTIST_POOL_FILE, 971);
            if (mpx8ResourceStatuses[luCurrentEntry] == 0)
                mpnBatchIndices[luCurrentIndex++] = static_cast<s16>(luCurrentEntry);
            ++luCurrentEntry;
        }
        muNumFreeResources -= luNumEntries;
        return mpnBatchIndices;
    }

    // 828E0E50..828E0F68, recovered directly from the ARTIST image (export hole).
    // The heap owner is the entry index, not an Entry pointer; retain it at native width.
    void Pool::BuildAllocRequestForEntry(AllocListSet* lpSet, u16 luIndex, Entry* lpEntry)
    {
        for (s32 t = 0; t < 3; ++t)
        {
            const rw::BaseResourceDescriptor& lrDescriptor = lpEntry->mResourceDescriptor.m_baseResourceDescriptors[t];
            if (lrDescriptor.m_size == 0) continue;
            AllocRequest& lrRequest = lpSet->mapAllocRequests[t][lpSet->manAllocRequestCounts[t]++];
            lrRequest.muSize = lrDescriptor.m_size;
            lrRequest.muAlignment = lrDescriptor.m_alignment;
            lrRequest.mbAllocateTop = lpEntry->mpResourceType->GetCachedCanDefrag();
            lrRequest.mpOwner = reinterpret_cast<void*>(static_cast<uintptr_t>(luIndex));
        }
    }

    // 828FDFA0. On a purgatory retry, successful memory types already own their
    // allocations and must not be allocated again. No-room takes precedence over defrag.
    Pool::ECreateResult Pool::ExecuteBatchAllocations(AllocListSet* lpSet, bool lbRetryFailedOnly)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1110);
        bool lbNoRoom = false;
        bool lbNeedDefrag = false;
        for (s32 t = 0; t < 3; ++t)
        {
            if (lpSet->manAllocRequestCounts[t] > 0)
            {
                if (!lbRetryFailedOnly || lpSet->maeAllocRequestResults[t] != E_BATCHALLOCRESULT_SUCCESS)
                {
                    const EBatchAllocResult leResult = ExecuteBatchAllocation(lpSet, t);
                    if (leResult == E_BATCHALLOCRESULT_FAIL_NO_ROOM)
                        lbNoRoom = true;
                    else if (leResult == E_BATCHALLOCRESULT_FAIL_NEED_DEFRAG)
                        lbNeedDefrag = true;
                    lpSet->maeAllocRequestResults[t] = leResult;
                }
            }
            else
                lpSet->maeAllocRequestResults[t] = E_BATCHALLOCRESULT_SUCCESS;
        }
        static s32 _liForceFailMemType = -1;
        _liForceFailMemType = -1;

        if (lbNoRoom)
            return CREATERESULT_OUTOFMEMORY;
        return lbNeedDefrag ? CREATERESULT_NEEDDEFRAGGING : CREATERESULT_OK;
    }

    // 828E31D0: graphics allocations must be installed before main memory publishes
    // each complete three-pointer resource to the streaming destination array.
    Pool::ECreateResult Pool::MergeBatchAllocations(AllocListSet* lpSet,
        const BundleV2::ResourceEntry* lpEntries, SmallResource* lpResources)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1241);
        for (u32 luMemType = 1; luMemType < KI_NUM_TYPES; ++luMemType)
        {
            const u32 luAllocCount = lpSet->manAllocRequestCounts[luMemType];
            const AllocRequest* lpRequests = lpSet->mapAllocRequests[luMemType];
            const AllocResult* lpResults = lpSet->mapAllocResults[luMemType];
            for (u32 luAllocation = 0; luAllocation < luAllocCount; ++luAllocation)
            {
                const u16 luEntryIndex = static_cast<u16>(reinterpret_cast<uintptr_t>(lpRequests[luAllocation].mpOwner));
                Entry* lpResource = &mpResourceEntries[luEntryIndex];
                lpResource->mPtr.mResourceMemory.m_baseResources[luMemType] = lpResults[luAllocation].mpData;
                lpResource->mauHeapIndices[luMemType] = lpResults[luAllocation].muIndex;
            }
        }

        const u32 luAllocCount = lpSet->manAllocRequestCounts[0];
        const AllocRequest* lpRequests = lpSet->mapAllocRequests[0];
        const AllocResult* lpResults = lpSet->mapAllocResults[0];
        for (u32 luAllocation = 0; luAllocation < luAllocCount; ++luAllocation)
        {
            const u16 luEntryIndex = static_cast<u16>(reinterpret_cast<uintptr_t>(lpRequests[luAllocation].mpOwner));
            Entry* lpResource = &mpResourceEntries[luEntryIndex];
            lpResource->mPtr.mResourceMemory.m_baseResources[0] = lpResults[luAllocation].mpData;
            lpResource->mauHeapIndices[0] = lpResults[luAllocation].muIndex;

            const s32 liBundleIndex = mpiResourceImportCounts[luEntryIndex];
            if (liBundleIndex != -1)
            {
                mpiResourceImportCounts[luEntryIndex] = lpEntries[liBundleIndex].muImportCount;
                lpResources[liBundleIndex] = lpResource->mPtr.mResourceMemory;
            }
            else
            {
                mpiResourceImportCounts[luEntryIndex] = 0;
            }
        }
        return CREATERESULT_OK;
    }
    //
    // All three are thin per-memory-type forwarders onto the matching Heap. The console asserts
    // first (the pool must be valid / the memory type must be one of the three) and then indexes
    // maHeaps.


    // The per-memory-type slice of the caller's AllocListSet (its request array, its
    // result array and its request count) goes straight to the heap, always freeing on failure.
    EBatchAllocResult Pool::ExecuteBatchAllocation(AllocListSet* lpAllocListSet, s32 liMemType)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1216);
        return maHeaps[liMemType].ExecuteBatchAllocation(lpAllocListSet->mapAllocRequests[liMemType],
                                                        lpAllocListSet->mapAllocResults[liMemType],
                                                        lpAllocListSet->manAllocRequestCounts[liMemType],
                                                        true);
    }


    // Arm the relocating defragmentation pass the pool module's IntelliFrag strategy planned: latch
    // the staging pool and the plan (the relocate requests and their sources), reset the per-pass
    // frame counter and the relocation cursor, move the stage on, and re-seat the heap's nodes for
    // the whole plan in one go. The byte moves themselves are driven afterwards, one slice per
    // UpdateDefrag call, out of the staging pool.
    void Pool::BeginDefragmentation(ScratchPool* lpScratchPool, RelocateRequest* lpRequests,
                                    RelocateSource* lpSources, u32 luNum, s32 liMemType)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1986);
        CGS_ASSERT_STREAM_AT(mbAllowDefragmentation, "This pool does not have defragmentation enabled\n", CGS_ARTIST_POOL_FILE, 1987);

        meDefragStage        = DEFRAGSTAGE_WAIT_FOR_INITIAL_DEATHS;
        mpCurrentScratchPool = lpScratchPool;
        mpCurrentRelocator   = 0;          // this is the staging-pool route, not the relocator one
        miDefragFrame        = 0;
        miDefragMemType      = liMemType;
        mpRelocateRequests   = lpRequests;
        mpRelocateSources    = lpSources;
        muNextRelocation     = 0;
        muNumRelocations     = luNum;

        maHeaps[liMemType].ExecuteBatchRelocation(lpRequests, luNum);
    }

    // Arm the emergency defragmentation pass. Same latching as BeginDefragmentation, with two
    // differences: there is no staging pool (the Relocator moves the bytes directly), and the
    // stage starts at MAKE_DEST_COPIES because the emergency route skips the temp-copy stages
    // entirely. After the heap's nodes are re-seated for the whole plan, the plan's offsets are
    // translated into the absolute source/destination addresses the Relocator works in and the
    // whole op list is fired in one go rather than a slice per frame.
    void Pool::BeginEmergencyDefragmentation(CgsMemory::Relocator* lpRelocator,
                                             CgsMemory::RelocationParams* lpParams,
                                             RelocateRequest* lpRequests, RelocateSource* lpSources,
                                             u32 luNum, s32 liMemType)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2027);
        CGS_ASSERT_STREAM_AT(mbAllowDefragmentation, "This pool does not have defragmentation enabled\n", CGS_ARTIST_POOL_FILE, 2028);

        mpCurrentRelocator = lpRelocator;
        miDefragFrame      = 0;
        miDefragMemType    = liMemType;
        mpRelocateRequests = lpRequests;
        mpRelocateSources  = lpSources;
        muNextRelocation   = 0;
        muNumRelocations   = luNum;
        meDefragStage      = DEFRAGSTAGE_MAKE_DEST_COPIES;

        maHeaps[liMemType].ExecuteBatchRelocation(lpRequests, luNum);

        char* lpcHeapBase = maHeaps[liMemType].GetBaseAddress();

        // The relocator uses memory space 0 for main memory and 3 for graphics memory.
        u32 luMemorySpace = 0;
        if (liMemType != 0)
            luMemorySpace = 3;

        for (s32 liRelocation = 0; liRelocation < static_cast<s32>(muNumRelocations); ++liRelocation)
        {
            CgsMemory::RelocateOp& lrOp = lpParams->mpOps[liRelocation];
            lrOp.mpDest        = lpcHeapBase + lpRequests[liRelocation].muDestOffset;
            lrOp.mpSource      = lpcHeapBase + lpSources[liRelocation].muSourceOffset;
            lrOp.muSize        = lpSources[liRelocation].muSize;
            lrOp.muMemorySpace = luMemorySpace;
        }

        lpParams->miNumOps = muNumRelocations;

        mpCurrentRelocator->Execute(lpParams);
    }

    // ARTIST 829024D8: retire only loaded resources after their original signed
    // reference countdown, then progress this pool's active relocation.
    void Pool::Update()
    {
        if (!mbIsValid)
            return;

        const u16 luMax = muMaxResources;
        miNumResourcesInPurgatory = 0;
        for (u32 luIndex = 0; luIndex < luMax; ++luIndex)
        {
            if ((mpx8ResourceStatuses[luIndex] & 2u) != 0)
            {
                const s16 liReferences = mpiResourceRefCounts[luIndex];
                if (liReferences <= -miRefCountThreshold)
                    DeleteEntry(static_cast<s16>(luIndex));
                else if (liReferences <= 0)
                {
                    --mpiResourceRefCounts[luIndex];
                    ++miNumResourcesInPurgatory;
                }
            }
        }

        if (IsDefragmenting())
        {
            if (mpCurrentRelocator != 0)
                UpdateEmergencyDefrag();
            else if (mpCurrentScratchPool != 0)
                UpdateDefrag();
            else
                CGS_FAIL_STREAM_AT("Invalid defragmentation mode - don't have a relocator (for emergency frag) or scratch pool (for silent frag)\n",
                                     CGS_ARTIST_POOL_FILE, 1556);
        }
    }

    // ARTIST 828F6628: the relocation source owner is the original pool slot;
    // ExecuteBatchRelocation has already assigned the request's destination node.
    // ARTIST 0x828F6628; DWARF locals lpEntry :2360, lpTempLocation :2361, liEntryIndex :2363 (the
    // relocation source's owner word holds the entry index).
    bool Pool::AddResourceToScratchPool(u32 luRelocationIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2358);
        Entry* lpEntry = &mpResourceEntries[reinterpret_cast<uintptr_t>(mpRelocateSources[luRelocationIndex].mpOwner)];
        void* lpTempLocation = maHeaps[miDefragMemType].GetBaseAddress() + mpRelocateRequests[luRelocationIndex].muDestOffset;
        s32 liEntryIndex = static_cast<s32>(reinterpret_cast<uintptr_t>(mpRelocateSources[luRelocationIndex].mpOwner));
        if (mpCurrentScratchPool->AddEntry(lpEntry, liEntryIndex, miDefragMemType, lpTempLocation) == 0)
            return false;
        lpEntry->mauHeapIndices[miDefragMemType] = mpRelocateRequests[luRelocationIndex].muNode;
        return true;
    }

    // ARTIST 828F6748: staging can stop at capacity and continue with another
    // batch. The sorted ID list has one spare sentinel element.
    bool Pool::AddResourcesToScratchPool()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2626);
        const s32 liMonitor = _miPoolDefragMoveToTempPerfMon;
        if (liMonitor > -1)
            CgsDev::PerfMonCpu::StartMonitor(liMonitor);

        u32 luCurrentRelocation = muNextRelocation;
        while (luCurrentRelocation < muNumRelocations)
        {
            if (!AddResourceToScratchPool(luCurrentRelocation))
                break;
            ++luCurrentRelocation;
        }
        muNextRelocation = luCurrentRelocation;
        mpCurrentScratchPool->SortIdList();

        if (liMonitor > -1)
            CgsDev::PerfMonCpu::StopMonitor(liMonitor);
        return true;
    }

    // ARTIST 828ED558. Publish the temporary resource to aliases before the
    // type's rebasing callback, matching the original observable ordering.
    bool Pool::RebaseResourceToScratchPool(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2403);
        ScratchEntry* lpScratch = mpCurrentScratchPool->GetEntry(liIndex);
        Entry* lpEntry = &mpResourceEntries[lpScratch->miEntryId];
        rw::Resource lSource, lDest; // Native default constructor clears all five lanes.
        ResourceDescriptor lDescriptor;
        lpEntry->mPtr.mResourceMemory.ConvertToRWResource(lSource);
        lDest = lSource;
        lpEntry->mResourceDescriptor.ConvertToRWDescriptor(lDescriptor);
        const s32 liRWMemType = kaiResourceToRWResourceMap[miDefragMemType];
        lDest.m_baseResources[liRWMemType] = lpScratch->mpTempLocation;
        lpEntry->mPtr.mResourceMemory.CreateFromRWResource(lDest);
        lpEntry->mPtr.Propogate();
        // ARTIST 0x828ED718..0x828ED768 (and 0x828ED938..0x828ED988): the ReBase call is timed with _miPoolDefragMoveDestRebasePerfMon
        // (0x82F340A4, "      Dest rebase", registered by ResourceModule::Construct at 0x82906254).
        if (_miPoolDefragMoveDestRebasePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolDefragMoveDestRebasePerfMon);
        lpEntry->mpResourceType->ReBase(lDest.m_baseResources[0], lSource, lDest, lDescriptor, liRWMemType);
        if (_miPoolDefragMoveDestRebasePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolDefragMoveDestRebasePerfMon);
        return true;
    }

    // ARTIST 828ED778: the same publication order when leaving scratch space.
    bool Pool::RebaseResourceFromScratchPool(s32 liIndex)
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2473);
        ScratchEntry* lpScratch = mpCurrentScratchPool->GetEntry(liIndex);
        Entry* lpEntry = &mpResourceEntries[lpScratch->miEntryId];
        rw::Resource lSource, lDest; // Native default constructor clears all five lanes.
        ResourceDescriptor lDescriptor;
        lpEntry->mPtr.mResourceMemory.ConvertToRWResource(lSource);
        lDest = lSource;
        lpEntry->mResourceDescriptor.ConvertToRWDescriptor(lDescriptor);
        const s32 liRWMemType = kaiResourceToRWResourceMap[miDefragMemType];
        lDest.m_baseResources[liRWMemType] = lpScratch->mpDestLocation;
        lpEntry->mPtr.mResourceMemory.CreateFromRWResource(lDest);
        lpEntry->mPtr.Propogate();
        // ARTIST 0x828ED718..0x828ED768 (and 0x828ED938..0x828ED988): the ReBase call is timed with _miPoolDefragMoveDestRebasePerfMon
        // (0x82F340A4, "      Dest rebase", registered by ResourceModule::Construct at 0x82906254).
        if (_miPoolDefragMoveDestRebasePerfMon > -1)
            CgsDev::PerfMonCpu::StartMonitor(_miPoolDefragMoveDestRebasePerfMon);
        lpEntry->mpResourceType->ReBase(lDest.m_baseResources[0], lSource, lDest, lDescriptor, liRWMemType);
        if (_miPoolDefragMoveDestRebasePerfMon > -1)
            CgsDev::PerfMonCpu::StopMonitor(_miPoolDefragMoveDestRebasePerfMon);
        return true;
    }

    // ARTIST 828ED998 / 828EDB68. Keep processing the rest of the batch if a
    // resource-specific assertion is continued by the original assert system.
    bool Pool::RebaseResourcesToScratchPool()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2672);
        PoolPerfMonHelper lHelper(_miPoolDefragMoveToTempPerfMon);

        const u32 luNumEntries = mpCurrentScratchPool->GetNumEntries();
        for (u32 luCurrentEntry = 0; luCurrentEntry < luNumEntries; ++luCurrentEntry)
        {
            CGS_ASSERT_STREAM_AT(RebaseResourceToScratchPool(luCurrentEntry),
                                 "Defragmentation failiure for scratch entry " << luCurrentEntry << "\n",
                                 CGS_ARTIST_POOL_FILE, 2689);
        }

        return true;
    }

    bool Pool::RebaseResourcesFromScratchPool()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2713);
        PoolPerfMonHelper lHelper(_miPoolDefragMoveToDestPerfMon);

        const u32 luNumEntries = mpCurrentScratchPool->GetNumEntries();
        for (u32 luCurrentEntry = 0; luCurrentEntry < luNumEntries; ++luCurrentEntry)
        {
            CGS_ASSERT_STREAM_AT(RebaseResourceFromScratchPool(luCurrentEntry),
                                 "Defragmentation failure for scratch entry " << luCurrentEntry << "\n",
                                 CGS_ARTIST_POOL_FILE, 2730);
        }

        return true;
    }

    // ARTIST 828ED298 / 828ED3F8: change only imports that participate in the
    // current scratch batch. Already loaded unrelated imports remain untouched.
    inline BundleV2::ImportEntry* Pool::GetResourceEntryImports(u16 luIndex)
    {
        Entry& lrEntry = mpResourceEntries[luIndex];
        return reinterpret_cast<BundleV2::ImportEntry*>(
            reinterpret_cast<uintptr_t>(lrEntry.mPtr.mResourceMemory.m_baseResources[E_MEMTYPE_MAINMEMORY])
            + lrEntry.muImportTableOffset);
    }

    void Pool::ResolveAllTempScratchResources()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1616);
        for (u16 luUsedIndex = 0; luUsedIndex < muMaxResources; ++luUsedIndex)
        {
            if ((mpx8ResourceStatuses[luUsedIndex] & 2u) == 0 || GetEntryImportCount(luUsedIndex) <= 0)
                continue;

            BundleV2::ImportEntry* lpImport = GetResourceEntryImports(luUsedIndex);
            if (!lpImport)
                continue;
            const s32 liNumImports = GetEntryImportCount(luUsedIndex);
            for (s32 liImportIndex = 0; liImportIndex < liNumImports; ++liImportIndex, ++lpImport)
            {
                void* lpImportAddress = mpCurrentScratchPool->GetTempAddress(lpImport->mResourceId);
                if (lpImportAddress)
                {
                    void** lpResolve = reinterpret_cast<void**>(
                        reinterpret_cast<uintptr_t>(mpResourceEntries[luUsedIndex].mPtr.mResourceMemory.m_baseResources[E_MEMTYPE_MAINMEMORY])
                        + lpImport->muOffset);
                    *lpResolve = lpImportAddress;
                }
            }
        }
    }

    void Pool::ResolveAllDestScratchResources()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 1670);
        for (u16 luUsedIndex = 0; luUsedIndex < muMaxResources; ++luUsedIndex)
        {
            if ((mpx8ResourceStatuses[luUsedIndex] & 2u) == 0 || GetEntryImportCount(luUsedIndex) <= 0)
                continue;

            BundleV2::ImportEntry* lpImport = GetResourceEntryImports(luUsedIndex);
            if (!lpImport)
                continue;
            const s32 liNumImports = GetEntryImportCount(luUsedIndex);
            for (s32 liImportIndex = 0; liImportIndex < liNumImports; ++liImportIndex, ++lpImport)
            {
                void* lpImportAddress = mpCurrentScratchPool->GetDestAddress(lpImport->mResourceId);
                if (lpImportAddress)
                {
                    void** lpResolve = reinterpret_cast<void**>(
                        reinterpret_cast<uintptr_t>(mpResourceEntries[luUsedIndex].mPtr.mResourceMemory.m_baseResources[E_MEMTYPE_MAINMEMORY])
                        + lpImport->muOffset);
                    *lpResolve = lpImportAddress;
                }
            }
        }
    }

    // ARTIST 828D8D10: the completion latch is the frame counter. Only the
    // silent path also clears the memory-type selector when all batches finish.
    void Pool::BeginDefragNextSetOfRelocations()
    {
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2088);
        if (muNextRelocation >= muNumRelocations)
        {
            meDefragStage = DEFRAGSTAGE_IDLE;
            miDefragFrame = -1;
            miDefragMemType = -1;
            return;
        }
        miDefragFrame = 0;
        meDefragStage = DEFRAGSTAGE_WAIT_FOR_INITIAL_DEATHS;
    }

    // ARTIST 828FE758: gather -> publish scratch -> wait for old frames ->
    // scatter -> publish destination -> wait before reusing temporary memory.
    // Deliberate fallthrough lets ready stages advance in the same update.
    void Pool::UpdateDefrag()
    {
        PoolPerfMonHelper lDefragMonitor(_miPoolDefragPerfMon);
        static s32 siDefragDebugFrame = 0;
        CGS_ASSERT_STREAM_AT(mbIsValid, "Pool is not valid\n", CGS_ARTIST_POOL_FILE, 2122);
        CGS_ASSERT_STREAM_AT(miNumResourcesInPurgatory == 0,
                             "Can not defragment while resource in purgatory - defrag trigger should have picked this up\n",
                             CGS_ARTIST_POOL_FILE, 2123);
        switch (meDefragStage)
        {
        case DEFRAGSTAGE_WAIT_FOR_INITIAL_DEATHS:
        {
            meDefragStage = DEFRAGSTAGE_WAIT_FOR_INITIAL_DEATHS;
            PoolPerfMonHelper lMonitor(_miPoolDefragWFInitialDeathsPerfMon);
            siDefragDebugFrame = 0;
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "Start defragmenting on defrag frame " << siDefragDebugFrame << "\n";
            mpCurrentScratchPool->Clear();
            AddResourcesToScratchPool();
            mpCurrentScratchPool->BeginDistribution(miDefragMemType);
        }
            // fall through
        case DEFRAGSTAGE_MAKE_TEMP_COPIES:
        {
            meDefragStage = DEFRAGSTAGE_MAKE_TEMP_COPIES;
            PoolPerfMonHelper lMonitor(_miPoolDefragMakeTempPerfMon);
            if (!mpCurrentScratchPool->UpdateGather())
                break;
            RebaseResourcesToScratchPool();
            if (miDefragMemType == E_MEMTYPE_MAINMEMORY)
            {
                if (_miPoolDefragResolveTempPerfMon > -1)
                    CgsDev::PerfMonCpu::StartMonitor(_miPoolDefragResolveTempPerfMon);
                ResolveAllTempScratchResources();
                if (_miPoolDefragResolveTempPerfMon > -1)
                    CgsDev::PerfMonCpu::StopMonitor(_miPoolDefragResolveTempPerfMon);
            }
            miDefragFrame = -1;
        }
            // fall through
        case DEFRAGSTAGE_WAIT_FOR_SOURCE_DEATH:
        {
            meDefragStage = DEFRAGSTAGE_WAIT_FOR_SOURCE_DEATH;
            PoolPerfMonHelper lMonitor(_miPoolDefragWFSourceDeathsPerfMon);
            if (miDefragFrame <= miRefCountThreshold)
                break;
        }
            // fall through
        case DEFRAGSTAGE_MAKE_DEST_COPIES:
        {
            meDefragStage = DEFRAGSTAGE_MAKE_DEST_COPIES;
            PoolPerfMonHelper lMonitor(_miPoolDefragMakeDestPerfMon);
            if (!mpCurrentScratchPool->UpdateScatter())
                break;
            RebaseResourcesFromScratchPool();
            if (miDefragMemType == E_MEMTYPE_MAINMEMORY)
            {
                if (_miPoolDefragResolveDestPerfMon > -1)
                    CgsDev::PerfMonCpu::StartMonitor(_miPoolDefragResolveDestPerfMon);
                ResolveAllDestScratchResources();
                if (_miPoolDefragResolveDestPerfMon > -1)
                    CgsDev::PerfMonCpu::StopMonitor(_miPoolDefragResolveDestPerfMon);
            }
            miDefragFrame = -1;
        }
            // fall through
        case DEFRAGSTAGE_WAIT_FOR_TEMP_DEATH:
        {
            meDefragStage = DEFRAGSTAGE_WAIT_FOR_TEMP_DEATH;
            PoolPerfMonHelper lMonitor(_miPoolDefragWFTempDeathsPerfMon);
            if (miDefragFrame <= miRefCountThreshold)
                break;
        }
            // fall through
        case DEFRAGSTAGE_DONE:
        {
            meDefragStage = DEFRAGSTAGE_DONE;
            PoolPerfMonHelper lMonitor(_miPoolDefragWFDonePerfMon);
            mpCurrentScratchPool->Clear();
            BeginDefragNextSetOfRelocations();
            if (CgsDev::Message::gxMessageFilterFlags & 1)
                *CgsDev::Log::gpDebugPrint << "End defragmenting on defrag frame " << siDefragDebugFrame << "\n";
            return;
        }
        default:
            CGS_FAIL_STREAM_AT("Invalid defrag stage\n", CGS_ARTIST_POOL_FILE, 2262);
            break;
        }
        ++siDefragDebugFrame;
        ++miDefragFrame;
    }

    // ARTIST 828FEC28: emergency copies finish before rebasing. Unlike silent
    // defrag, each type callback precedes alias publication on this path.
    void Pool::UpdateEmergencyDefrag()
    {
        if (miDefragFrame < 1)
        {
            ++miDefragFrame;
            return;
        }
        mpCurrentRelocator->Update(true, true);
        u8* lpBase = reinterpret_cast<u8*>(maHeaps[miDefragMemType].GetBaseAddress());
        const s32 liRWMemType = kaiResourceToRWResourceMap[miDefragMemType];
        for (u32 lu = 0; lu < muNumRelocations; ++lu)
        {
            const s32 liEntryId = static_cast<s32>(reinterpret_cast<uintptr_t>(mpRelocateSources[lu].mpOwner));
            Entry* lpEntry = &mpResourceEntries[liEntryId];
            rw::Resource lSource, lDest; // Native default constructor clears all five lanes.
            ResourceDescriptor lDescriptor;
            lpEntry->mPtr.mResourceMemory.ConvertToRWResource(lSource);
            lDest = lSource;
            lpEntry->mResourceDescriptor.ConvertToRWDescriptor(lDescriptor);
            void* lpDestination = lpBase + mpRelocateRequests[lu].muDestOffset;
            lDest.m_baseResources[liRWMemType] = lpDestination;
            // ARTIST 0x828FEDB4..0x828FEDF8: the same Dest rebase monitor (0x82F340A4) times this ReBase call.
            if (_miPoolDefragMoveDestRebasePerfMon > -1)
                CgsDev::PerfMonCpu::StartMonitor(_miPoolDefragMoveDestRebasePerfMon);
            lpEntry->mpResourceType->ReBase(lDest.m_baseResources[0], lSource, lDest, lDescriptor, liRWMemType);
            if (_miPoolDefragMoveDestRebasePerfMon > -1)
                CgsDev::PerfMonCpu::StopMonitor(_miPoolDefragMoveDestRebasePerfMon);
            lpEntry->mPtr.mResourceMemory.CreateFromRWResource(lDest);
            lpEntry->mPtr.Propogate();
            lpEntry->mauHeapIndices[miDefragMemType] = mpRelocateRequests[lu].muNode;
        }
        if (miDefragMemType == 0)
            ResolveAllResources();
        meDefragStage = DEFRAGSTAGE_IDLE;
        miDefragFrame = -1;
    }

}

#undef CGS_ARTIST_FILE

#undef CGS_ARTIST_POOL_FILE
