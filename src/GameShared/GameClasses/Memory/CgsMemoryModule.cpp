#include "GameShared/GameClasses/Memory/CgsMemoryModule.h"
#include "GameShared/GameClasses/Memory/CgsMemoryModuleIO.h"   // MemoryIO request/response types (dispatch)
#include "GameShared/GameClasses/Memory/CgsHeapMalloc.h"       // CgsMemory::HeapMalloc::Destruct (destroy-allocator)
#include "GameShared/GameClasses/Core/CgsAssert.h"   // CGS_ASSERT
#include "GameShared/GameClasses/Development/CgsStrStream.h"
#include "rw/rwcore_general_alloc.h"
#include "GameShared/GameClasses/Development/Log/CgsLog.h"
#include "GameShared/GameClasses/Core/CgsStringUtils.h"
#include <cstring>
#include "rw/rwcore_structs.h"                        // rw::Resource / ResourceDescriptor / IResourceAllocator_vtbl
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\CgsMemoryModule.cpp"
#define CGS_ARTIST_MEMORY_MODULE_HEADER "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\CgsMemoryModule.h"
// CgsMemory::MemoryModule -- see the header. This pass reconstructs the two pure stage-machine lifecycle
// bodies (Prepare 0x8286BF18 / Release 0x82866FF0); both are faithful ports of the X360 (single call
// chains the stages via fall-through, resuming at the current stage if a sub-step is not yet complete).
// Construct + the bank/block bring-up + the allocation/request handlers land in the next pass (they need
// the MemoryBank/MemoryBlock runtime record layouts, which are being recovered from the X360).

namespace CgsMemory
{
    // @ 0x82866F48 - resolve a bank index to its record. (X360 returns 84*index + mpBanks; here it's
    // the named array index. Asserts the sentinel index 255 is never passed.)
    MemoryBank* MemoryModule::GetBank(u8 lu8BankId)
    {
        CGS_ASSERT_STREAM_AT(lu8BankId < MemoryBank::KU_INVALID_BANK, "Bank index out of range\n",
            CGS_ARTIST_MEMORY_MODULE_HEADER, 377);
        return &mpBanks[lu8BankId];
    }

    // ARTIST 82866E84..94 uses signed bank IDs before reading the byte-sized index.
    u8 MemoryModule::GetBankIndexFromId(s32 liBankId)
    {
        CGS_ASSERT_STREAM_AT(liBankId >= 0 && liBankId <= static_cast<s32>(muHighestId),
                             "Id out of range: " << liBankId << "\n",
                             CGS_ARTIST_MEMORY_MODULE_HEADER,
                             346);
        return mpu8IdMap[liBankId];
    }

    // @ 0x828670D0 - reset every bank record to "unused" + clear its id-map slot and name buffer.
    void MemoryModule::InitBanks()
    {
        for (u32 lb = 0; lb < muMaxBanks; ++lb)
        {
            mpBanks[lb].Clear();
            mpu8IdMap[lb]    = static_cast<u8>(MemoryBank::KU_INVALID_BANK);   // 0xFF
            mppcNames[lb][0] = 0;
        }
    }

    // @ 0x82869398 - thread every block into one doubly-linked free list (block i: prev=i-1, next=i+1;
    // ends terminated with KU_INVALID_BLOCK) and reset each block's bank/type/status fields.
    // Statement lines from the PS3 line table (CgsMemoryModule.cpp:901..:920; the export names the
    // locals luBlockIndex and lBlock). The two end terminators carry no muMaxBlocks guard in ARTIST
    // (the loop's skip branch lands straight on them).
    void MemoryModule::InitBlocks()
    {
        muNumFreeBlocks  = muMaxBlocks;
        muFirstFreeBlock = 0;
        for (u32 luBlockIndex = 0; luBlockIndex < muMaxBlocks; ++luBlockIndex)
        {
            MemoryBlock& lBlock = mpBlocks[luBlockIndex];
            lBlock.mu8ChildBank  = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            lBlock.mu8ParentBank = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            lBlock.mu8Type       = 0;
            lBlock.muNextBlock   = luBlockIndex + 1;
            lBlock.muPrevBlock   = luBlockIndex - 1;      // wraps to KU_INVALID_BLOCK for block 0
            lBlock.mxStatus.Clear();
        }
        mpBlocks[0].muPrevBlock               = MemoryBlock::KU_INVALID_BLOCK;
        mpBlocks[muMaxBlocks - 1].muNextBlock = MemoryBlock::KU_INVALID_BLOCK;
    }

    // ARTIST 0x8286AF68. Root blocks come directly from the module's free list.
    void MemoryModule::CreateRootBank()
    {
        MemoryBank& lrRoot = mpBanks[0];
        lrRoot.SetParent(static_cast<u8>(MemoryBank::KU_INVALID_BANK));
        lrRoot.SetID(0);
        lrRoot.SetAllowFragmentation(true);
        lrRoot.SetIsLeaf(false);

        CgsCore::StrCpy(mppcNames[0], MemoryBank::KI_NAME_SIZE, "ROOT");
        mpu8IdMap[0] = 0;

        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
        {
            const RootResourceSet& lrRegion = maRootSets[lt];
            CGS_ASSERT_STREAM_AT(lrRegion.muNumBlocks < 0xFFFFu,
                "ERROR: Can not have more than 65534 blocks in a bank\n",
                CGS_ARTIST_FILE, 975);
            CGS_ASSERT_STREAM_AT(lrRegion.muNumBlocks == 0 || lrRegion.muDataSize % lrRegion.muNumBlocks == 0,
                "ERROR: Data size must be divisble by num blocks\n",
                CGS_ARTIST_FILE, 976);

            const u32 luBlockSizeBytes = lrRegion.muNumBlocks != 0
                ? lrRegion.muDataSize / lrRegion.muNumBlocks : 0;
            CGS_ASSERT_STREAM_AT((luBlockSizeBytes & 0x3FFu) == 0,
                "ERROR: Block size must be a multiple of 1024 bytes\n",
                CGS_ARTIST_FILE, 989);
            CGS_ASSERT_STREAM_AT((luBlockSizeBytes & 0xFFF00000u) <= 0x4000000u,
                "ERROR: A single block can't be bigger than 64mb - you doin something very wrong!!!\n",
                CGS_ARTIST_FILE, 990);
            CGS_ASSERT_STREAM_AT(lrRegion.muNumBlocks == 0 || lrRegion.muDataSize % lrRegion.muNumBlocks == 0,
                "Root bank size is not divisble by number of blocks\n",
                CGS_ARTIST_FILE, 991);

            lrRoot.SetNumBlocks(lt, lrRegion.muNumBlocks);
            lrRoot.SetBlockSize(lt, static_cast<u16>(luBlockSizeBytes >> 10));

            if (luBlockSizeBytes != 0)
            {
                u32 luFirstBlock;
                u32 luLastBlock;
                if (!AllocateBlocks(lrRegion.muNumBlocks, 0, static_cast<u16>(lt), false,
                                    &luFirstBlock, &luLastBlock))
                {
                    CGS_FAIL_STREAM_AT("Failed to allocate blocks for root bank\n",
                        CGS_ARTIST_FILE, 1007);

                    return;
                }
                CGS_ASSERT_STREAM_AT(lrRegion.mpDataStart != 0,
                    "NULL pointer found for none-zero-length bank section\n",
                    CGS_ARTIST_FILE, 1011);
                lrRoot.SetFirstBlock(lt, luFirstBlock);
                lrRoot.SetLastBlock(lt, luLastBlock);
                lrRoot.SetData(lt, lrRegion.mpDataStart);
            }
            else
            {
                lrRoot.SetFirstBlock(lt, MemoryBlock::KU_INVALID_BLOCK);
                lrRoot.SetLastBlock(lt, MemoryBlock::KU_INVALID_BLOCK);
                lrRoot.SetData(lt, 0);
            }
        }
    }

    // @ 0x8286C038 - create a bank from a Params request: validate the ids, find a free bank slot, compute
    // the per-type block request from the params + the parent's block granularity, sub-allocate it from the
    // parent (AllocateIntoBank), then write the new bank record + id-map slot + name. Statement lines, the
    // locals luBankIndex / lInternalParams / liResource / luChildBlockSize / luParentBlockSize, the debug
    // prints and the streamed asserts (1046, 1053, 1060, 1077, 1105, 1112, 1120, 1126, 1140, 1144, 1145) come
    // from the PS3 export's line table; the lane name table is DWARF resourcetarget.h:55. ARTIST calls
    // GetBankIndexFromId and GetBank out of line (0x82866E70 / 0x82866F48), and the bank-name copy is
    // CgsStringUtils.h's StrCpy.
    MemoryIO::ResultCodes MemoryModule::CreateBank(const MemoryBank::Params* lpParams)
    {
        if (!(lpParams->mnBankId >= 0 && lpParams->mnBankId < static_cast<s32>(muMaxBanks) &&
              lpParams->mnParentBankId >= 0 && lpParams->mnParentBankId < static_cast<s32>(muMaxBanks)))
        {
            CGS_FAIL_STREAM_AT("Bank Id or Parent bank Id is out of range\n", CGS_ARTIST_FILE, 1046);
            return MemoryIO::E_RESULT_BANK_OUT_OF_RANGE;
        }
        if (GetBankIndexFromId(lpParams->mnParentBankId) == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Parent bank does not exist\n", CGS_ARTIST_FILE, 1053);
            return MemoryIO::E_RESULT_BANK_ID_NOT_FOUND;
        }
        if (GetBankIndexFromId(lpParams->mnBankId) != MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Child bank Id already in use\n", CGS_ARTIST_FILE, 1060);
            return MemoryIO::E_RESULT_BANK_ID_IN_USE;
        }

        // find a free bank slot
        u8 luBankIndex = 0;
        for (; luBankIndex < muMaxBanks; ++luBankIndex)
        {
            if (!GetBank(luBankIndex)->IsUsed())
                break;
        }
        CGS_ASSERT_STREAM_AT(luBankIndex < muMaxBanks, "Id map doesn't match used banks list\n", CGS_ARTIST_FILE, 1077);

        if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
            *CgsDev::Log::gpDebugPrint << "Create bank: " << lpParams->macName << "\n";

        // Per-type sub-allocation request, from the params and the parent's block granularity (block sizes
        // in 1KB units: the <<10 / >>10 below).
        InternalBankCreateParams lInternalParams;
        lInternalParams.mu8BankIndex = luBankIndex;
        lInternalParams.mu8ParentBankIndex = GetBankIndexFromId(lpParams->mnParentBankId);
        lInternalParams.mbIsLeaf = lpParams->mbIsLeaf;
        for (s32 liResource = 0; liResource < MemoryBank::KI_NUM_TYPES; ++liResource)
        {
            if ((CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                *CgsDev::Log::gpDebugPrint << "   Size for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                    << " = " << lpParams->mauBankSize[liResource] << "\n";

            if (lpParams->mauBankSize[liResource] == 0)
            {
                lInternalParams.mau16ChildBankBlockSizes[liResource] = 0;
                lInternalParams.mau16ParentBlockCounts[liResource] = 0;
            }
            else
            {
                if (lpParams->mauBankSize[liResource] % lpParams->mauBankBlocks[liResource] != 0)
                {
                    CGS_FAIL_STREAM_AT("Bank size for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << " is not multiple of number of bank blocks\n", CGS_ARTIST_FILE, 1105);
                    return MemoryIO::E_RESULT_INVALID_ALLOCATION_SIZE;
                }
                if (mpBanks[lInternalParams.mu8ParentBankIndex].GetBlockSize(liResource) == 0)
                {
                    CGS_FAIL_STREAM_AT("Parent has no free blocks of type " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << "\n", CGS_ARTIST_FILE, 1112);
                    return MemoryIO::E_RESULT_NOT_ENOUGH_SPACE;
                }
                const u32 luChildBlockSize = lpParams->mauBankSize[liResource] / lpParams->mauBankBlocks[liResource];
                const u32 luParentBlockSize = mpBanks[lInternalParams.mu8ParentBankIndex].GetBlockSize(liResource) << 10;
                CGS_ASSERT_STREAM_AT(luChildBlockSize % 1024 == 0, "ERROR: Block size must be a multiple of 1024 bytes\n",
                                     CGS_ARTIST_FILE, 1120);
                if (lpParams->mauBankSize[liResource] % luParentBlockSize != 0)
                {
                    CGS_FAIL_STREAM_AT("Bank size for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << " is not multiple of parent block size\n", CGS_ARTIST_FILE, 1126);
                    return MemoryIO::E_RESULT_INVALID_ALLOCATION_SIZE;
                }
                lInternalParams.mau16ParentBlockCounts[liResource] = lpParams->mauBankSize[liResource] / luParentBlockSize;
                lInternalParams.mau16ChildBankBlockSizes[liResource] = luChildBlockSize >> 10;
            }
        }

        const MemoryIO::ResultCodes leResult = AllocateIntoBank(&lInternalParams);
        if (leResult != MemoryIO::E_RESULT_OK)
        {
            CGS_FAIL_STREAM_AT("Allocation failed\n", CGS_ARTIST_FILE, 1140);
            return leResult;
        }

        CGS_ASSERT_STREAM_AT(strlen(lpParams->macName) <= MemoryBank::KI_NAME_SIZE - 1, "Name too long\n", CGS_ARTIST_FILE, 1144);
        CGS_ASSERT_STREAM_AT(lpParams->mnBankId >= 0 && lpParams->mnBankId <= static_cast<s32>(muHighestId),
                             "Id out of range: " << lpParams->mnBankId << "\n", CGS_ARTIST_FILE, 1145);

        // commit the new bank record + publish it in the id map + copy its name
        mpBanks[luBankIndex].SetID(static_cast<s16>(lpParams->mnBankId));
        mpBanks[luBankIndex].SetParent(lInternalParams.mu8ParentBankIndex);
        mpBanks[luBankIndex].SetAllowFragmentation(lpParams->mbAllowFragmentation);
        mpBanks[luBankIndex].SetIsLeaf(lpParams->mbIsLeaf);
        CgsCore::StrCpy(mppcNames[lpParams->mnBankId], MemoryBank::KI_NAME_SIZE, lpParams->macName);
        mpu8IdMap[lpParams->mnBankId] = luBankIndex;
        return MemoryIO::E_RESULT_OK;
    }

    // @ 0x8286DF98 - per-frame entry: write-lock the response buffer, read-lock the request buffer, drain
    // every inbound request through ProcessMemoryRequest, then unlock both.
    void MemoryModule::Update(CgsModule::IOBufferStack* /*lpInStack*/, CgsModule::IOBufferStack* /*lpOutStack*/,
                              const MemoryIO::InputBuffer* lpInput, MemoryIO::OutputBuffer* lpOutput)
    {
        lpOutput->LockForWrite();
        lpInput->LockForRead();

        const CgsModule::Event* lpEvent;
        s32 liSize;
        if (lpInput->GetMemoryRequestQueue()->GetFirstEvent(&lpEvent, &liSize) != -1)
        {
            const CgsModule::Event* lpCurrent;
            do
            {
                lpCurrent = lpEvent;
                ProcessMemoryRequest(static_cast<const MemoryIO::MemoryRequest*>(lpCurrent), lpOutput);
            } while (lpInput->GetMemoryRequestQueue()->GetNextEvent(lpCurrent, &lpEvent, &liSize) != -1);
        }

        lpInput->UnlockForRead();
        lpOutput->UnlockForWrite();
    }

    // @ 0x8286DE90 - route one inbound memory request to its handler by event type. Each handler does the
    // work and appends a response onto lpOutput's response queue.
    void MemoryModule::ProcessMemoryRequest(const MemoryIO::MemoryRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        switch (lpRequest->GetEventType())
        {
        // ARTIST's switch at 0x8286DE90 emits the handlers in this order.
        case MemoryIO::E_EVENT_TYPE_CREATE_BANK:
            ProcessCreateBankRequest(static_cast<const MemoryIO::CreateBankRequest*>(lpRequest), lpOutput);
            break;
        case MemoryIO::E_EVENT_TYPE_CREATE_RESOURCE:             ProcessCreateResourceRequest(static_cast<const MemoryIO::CreateResourceRequest*>(lpRequest), lpOutput);         break;
        case MemoryIO::E_EVENT_TYPE_CREATE_RW_LINEAR_ALLOCATOR:  ProcessCreateLinearAllocatorRequest(static_cast<const MemoryIO::CreateLinearAllocatorRequest*>(lpRequest), lpOutput);  break;
        case MemoryIO::E_EVENT_TYPE_CREATE_RW_GENERAL_ALLOCATOR: ProcessCreateGeneralAllocatorRequest(static_cast<const MemoryIO::CreateGeneralAllocatorRequest*>(lpRequest), lpOutput); break;
        case MemoryIO::E_EVENT_TYPE_DESTROY_BANK:
            ProcessDestroyBankRequest(static_cast<const MemoryIO::DestroyBankRequest*>(lpRequest), lpOutput);
            break;
        case MemoryIO::E_EVENT_TYPE_CREATE_ALLOCATOR:            ProcessCreateAllocatorRequest(static_cast<const MemoryIO::CreateAllocatorRequest*>(lpRequest), lpOutput);        break;
        case MemoryIO::E_EVENT_TYPE_DESTROY_ALLOCATOR:           ProcessDestroyAllocatorRequest(static_cast<const MemoryIO::DestroyAllocatorRequest*>(lpRequest), lpOutput);       break;
        default:
            CGS_FAIL_AT("Unkown memory request type", CGS_ARTIST_FILE, 333);
            break;
        }
    }

    // [STUB - next MemoryModule pass] the per-type request handlers. Each builds its specific request from
    // lpRequest, performs the bank/allocator/resource operation, and appends a response to lpOutput's
    // response queue. Reconstructed next (they need the remaining request/response payload types); inert
    // stubs close the link (the dispatch is not driven yet -- nothing calls Update).
    // @ 0x8286CD20 - create the requested bank and reply with the result code on the response queue.
    void MemoryModule::ProcessCreateBankRequest(const MemoryIO::CreateBankRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        MemoryIO::CreateBankResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(CreateBank(lpRequest->GetParams())));
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }

    // @ 0x8286D970 - destroy the requested bank and reply with the result code.
    void MemoryModule::ProcessDestroyBankRequest(const MemoryIO::DestroyBankRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        MemoryIO::DestroyBankResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        // X360 passes the non-leaf/validate mode (a3 = 0) here.
        lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(DestroyBank(lpRequest->GetBankId(), false)));
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }
    // ARTIST 0x8286D130: create the backing bank and construct the requested allocator.
    void MemoryModule::ProcessCreateLinearAllocatorRequest(const MemoryIO::CreateLinearAllocatorRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        rw::ResourceDescriptor lCapacity;
        rw::ResourceDescriptor lBackingDescriptor;
        rw::Resource lBacking(static_cast<void*>(0));
        lpRequest->GetDescriptor(&lCapacity);
        lBackingDescriptor = rw::LinearResourceAllocator::GetResourceDescriptor(lCapacity);

        MemoryBank::Params lParams;
        std::memset(&lParams, 0, sizeof(lParams));
        std::strncpy(lParams.macName, lpRequest->GetBankName(), sizeof(lParams.macName));
        lParams.macName[sizeof(lParams.macName) - 1] = 0;
        lParams.mnBankId = lpRequest->GetBankId();
        lParams.mnParentBankId = lpRequest->GetParentBankId();
        lParams.mbIsLeaf = true;

        MemoryIO::CreateLinearAllocatorResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        s32 liType = 0;
        for (; liType < MemoryBank::KI_NUM_TYPES; ++liType)
        {
            const MemoryBank* lpParent = GetBank(GetBankIndexFromId(lParams.mnParentBankId));
            const rw::BaseResourceDescriptor& lrDescriptor = lBackingDescriptor.m_baseResourceDescriptors[liType];
            const u32 luSize = lrDescriptor.m_size;
            const u32 luGranule = static_cast<u32>(lpParent->GetBlockSize(liType)) << 10;
            if (luSize != 0)
            {
                if (luGranule < lrDescriptor.m_alignment)
                    break;
                lParams.mauBankSize[liType] = (static_cast<s32>(luSize - 1u) / static_cast<s32>(luGranule) + 1) * luGranule;
                CGS_ASSERT_STREAM_AT(lParams.mauBankSize[liType] < 0x4000000,
                    "Allocators larger than or equal to 64mb or not currently supported\n", CGS_ARTIST_FILE, 536);
                const s32 liWaste = static_cast<s32>(lParams.mauBankSize[liType] - luSize);
                if (liWaste >= 1024 && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "WARNING : You are waisting " << liWaste
                        << " bytes when getting a linear allocator of size " << static_cast<s32>(luSize)
                        << " due to the parent bank size being " << luGranule << "\n";
                lParams.mauBankBlocks[liType] = 1;
            }
            else
            {
                lParams.mauBankSize[liType] = 0;
                lParams.mauBankBlocks[liType] = 0;
            }
        }

        if (liType == MemoryBank::KI_NUM_TYPES)
        {
            lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams)));
        }
        else
        {
            lResponse.SetResult(MemoryIO::E_RESULT_INVALID_ALIGNMENT);
        }
        if (lResponse.GetResult() == MemoryIO::E_RESULT_OK)
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lBacking.GetBaseResource(li) = GetBank(GetBankIndexFromId(lParams.mnBankId))->GetData(li);
        }
        else
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lBacking.GetBaseResource(li) = 0;
        }
        lResponse.SetLinearAllocator(rw::LinearResourceAllocator::Initialize(lBacking, lCapacity));
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }

    // ARTIST 0x8286D550: create the backing bank and construct the requested allocator.
    void MemoryModule::ProcessCreateGeneralAllocatorRequest(const MemoryIO::CreateGeneralAllocatorRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        rw::ResourceDescriptor lCapacity;
        rw::ResourceDescriptor lBackingDescriptor;
        rw::Resource lBacking(static_cast<void*>(0));
        lpRequest->GetDescriptor(&lCapacity);
        lBackingDescriptor = rw::core::GeneralResourceAllocator::GetResourceDescriptor(lCapacity);

        MemoryBank::Params lParams;
        std::memset(&lParams, 0, sizeof(lParams));
        std::strncpy(lParams.macName, lpRequest->GetBankName(), sizeof(lParams.macName));
        lParams.macName[sizeof(lParams.macName) - 1] = 0;
        lParams.mnBankId = lpRequest->GetBankId();
        lParams.mnParentBankId = lpRequest->GetParentBankId();
        lParams.mbIsLeaf = true;

        MemoryIO::CreateGeneralAllocatorResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        s32 liType = 0;
        for (; liType < MemoryBank::KI_NUM_TYPES; ++liType)
        {
            const MemoryBank* lpParent = GetBank(GetBankIndexFromId(lParams.mnParentBankId));
            const rw::BaseResourceDescriptor& lrDescriptor = lBackingDescriptor.m_baseResourceDescriptors[liType];
            const u32 luSize = lrDescriptor.m_size;
            const u32 luGranule = static_cast<u32>(lpParent->GetBlockSize(liType)) << 10;
            if (luSize != 0)
            {
                if (luGranule < lrDescriptor.m_alignment)
                    break;
                lParams.mauBankSize[liType] = (static_cast<s32>(luSize - 1u) / static_cast<s32>(luGranule) + 1) * luGranule;
                CGS_ASSERT_STREAM_AT(lParams.mauBankSize[liType] < 0x4000000,
                    "Allocators larger than or equal to 64mb or not currently supported\n", CGS_ARTIST_FILE, 656);
                const s32 liWaste = static_cast<s32>(lParams.mauBankSize[liType] - luSize);
                if (liWaste >= 1024 && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "WARNING : You are waisting " << liWaste
                        << " bytes when getting a general allocator of size " << static_cast<s32>(luSize)
                        << " due to the parent bank size being " << luGranule << "\n";
                lParams.mauBankBlocks[liType] = 1;
            }
            else
            {
                lParams.mauBankSize[liType] = 0;
                lParams.mauBankBlocks[liType] = 0;
            }
        }

        if (liType == MemoryBank::KI_NUM_TYPES)
        {
            lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams)));
        }
        else
        {
            lResponse.SetResult(MemoryIO::E_RESULT_INVALID_ALIGNMENT);
        }
        if (lResponse.GetResult() == MemoryIO::E_RESULT_OK)
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lBacking.GetBaseResource(li) = GetBank(GetBankIndexFromId(lParams.mnBankId))->GetData(li);
        }
        else
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lBacking.GetBaseResource(li) = 0;
        }
        lResponse.SetAllocator(rw::core::GeneralResourceAllocator::Initialize(lBacking, lCapacity));
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }

    // @ 0x8286D9F0 - create a bank sized for the caller's allocator, then construct that (caller-supplied)
    // heap or linear allocator over the new bank's memory. Does NOT touch the AllocatorList (the caller owns
    // the allocator object). Statement lines (:762..:813) and the streamed asserts are the PS3 export's; the
    // size test (:780) and the bank size (:784) both evaluate the round-up, and the block size stays an int
    // (ARTIST compares the product signed, `cmpw` 0x8286DB0C).
    void MemoryModule::ProcessCreateAllocatorRequest(const MemoryIO::CreateAllocatorRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        MemoryIO::CreateAllocatorResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());

        if (lpRequest->GetParentBankId() < 0 || lpRequest->GetParentBankId() >= static_cast<s32>(muMaxBanks))
        {
            CGS_FAIL_STREAM_AT("Bank Id or Parent bank Id is out of range\n", CGS_ARTIST_FILE, 764);
            lResponse.SetResult(MemoryIO::E_RESULT_BANK_OUT_OF_RANGE);
        }
        else if (GetBankIndexFromId(lpRequest->GetParentBankId()) == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Parent bank does not exist\n", CGS_ARTIST_FILE, 770);
            lResponse.SetResult(MemoryIO::E_RESULT_BANK_ID_NOT_FOUND);
        }
        else
        {
            const s32 liParentBlockSize =
                GetBank(GetBankIndexFromId(lpRequest->GetParentBankId()))->GetBlockSize(lpRequest->GetResourceType()) << 10;
            MemoryBank::Params lParams;
            std::memset(&lParams, 0, sizeof(lParams));
            CGS_ASSERT_STREAM_AT(((lpRequest->GetSize() - 1) / liParentBlockSize + 1) * liParentBlockSize < 0x4000000,
                                 "Allocators larger than or equal to 64mb or not currently supported\n", CGS_ARTIST_FILE, 780);
            std::strncpy(lParams.macName, lpRequest->GetBankName(), sizeof(lParams.macName));
            lParams.macName[sizeof(lParams.macName) - 1] = 0;
            lParams.mauBankSize[lpRequest->GetResourceType()] = ((lpRequest->GetSize() - 1) / liParentBlockSize + 1) * liParentBlockSize;
            lParams.mauBankBlocks[lpRequest->GetResourceType()] = 1;
            lParams.mnBankId = lpRequest->GetBankId();
            lParams.mnParentBankId = lpRequest->GetParentBankId();
            lParams.mbIsLeaf = true;

            lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams)));
            if (lResponse.GetResult() == MemoryIO::E_RESULT_OK)
            {
                void* lpData = GetBank(GetBankIndexFromId(lpRequest->GetBankId()))->GetData(lpRequest->GetResourceType());
                if (lpRequest->GetHeapAllocator() != 0)
                {
                    lpRequest->GetHeapAllocator()->Construct(lpData, lpRequest->GetSize());
                }
                else if (lpRequest->GetLinearAllocator() != 0)
                {
                    // D20 exception: DWARF has no body dump for this handler. ARTIST tests the accessor's value
                    // directly (signed `cmpwi r3,0`, 0x8286DC28), then runs the inlined LinearMalloc::Construct on that
                    // same register and passes it on to Create (0x8286DC4C) without reloading the request's pointer
                    // (CgsMemoryUnity compile: 92.5 with three accessor calls, exact with the pointer held once).
                    CgsMemory::LinearMalloc* lpLinearAllocator = lpRequest->GetLinearAllocator();
                    lpLinearAllocator->Construct();
                    lpLinearAllocator->Create(lpData, lpRequest->GetSize());
                }
                else
                {
                    CGS_FAIL_STREAM_AT("Allocator is not set\n", CGS_ARTIST_FILE, 813);
                    lResponse.SetResult(MemoryIO::E_RESULT_ALLOCATOR_NOT_SET);
                }
            }
        }

        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }
    // @ 0x8286DD40 - tear down an allocator: destroy its (leaf) bank, then shut down the heap or linear
    // allocator that backed it, and reply with the result.
    void MemoryModule::ProcessDestroyAllocatorRequest(const MemoryIO::DestroyAllocatorRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        MemoryIO::DestroyAllocatorResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());

        if (lpRequest->GetHeapAllocator() != 0 || lpRequest->GetLinearAllocator() != 0)
        {
            const MemoryIO::ResultCodes leResult = static_cast<MemoryIO::ResultCodes>(DestroyBank(lpRequest->GetBankId(), true));
            if (leResult == MemoryIO::E_RESULT_OK)
            {
                if (lpRequest->GetHeapAllocator() != 0)
                    // ARTIST 8286DE24 calls the embedded allocator's SDK shutdown here.
                    lpRequest->GetHeapAllocator()->GetAllocator()->Shutdown();
                else if (lpRequest->GetLinearAllocator() != 0)
                    lpRequest->GetLinearAllocator()->Destruct();
                else
                    CGS_FAIL_AT("Allorcators are NULL", CGS_ARTIST_FILE, 868);
            }
            lResponse.SetResult(leResult);
        }
        else
        {
            CGS_FAIL_STREAM_AT("Allocator is not set\n", CGS_ARTIST_FILE, 876);
            lResponse.SetResult(MemoryIO::E_RESULT_ALLOCATOR_NOT_SET);
        }

        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }
    // @ 0x8286CDB8 - create a multi-type resource bank (the backing memory for a resource Pool) and reply
    // with the new bank's per-type data pointers. For every memory type in the request's resource
    // descriptor: round the requested size up to the parent bank's block granule (block size in 1KB units
    // -> <<10) and compute the block count; build a one bank Params covering all types; CreateBank; then
    // gather the created bank's GetData(type) into the response's rw::Resource. Locals, statement lines and
    // the waste print (:422..:424) are the PS3 export's; the shape is the twin of the linear / general
    // allocator handlers, with the response carrying the resource and the descriptor (DWARF
    // CgsMemoryModuleIO.h:685: SetResource copies both).
    void MemoryModule::ProcessCreateResourceRequest(const MemoryIO::CreateResourceRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        MemoryIO::CreateResourceResponse lResponse;
        rw::ResourceDescriptor lDescriptor;
        rw::Resource lResource(static_cast<void*>(0));
        lpRequest->GetDescriptor(&lDescriptor);

        MemoryBank::Params lParams;
        std::memset(&lParams, 0, sizeof(lParams));
        std::strncpy(lParams.macName, lpRequest->GetBankName(), sizeof(lParams.macName));
        lParams.macName[sizeof(lParams.macName) - 1] = 0;
        lParams.mnBankId = lpRequest->GetBankId();
        lParams.mnParentBankId = lpRequest->GetParentBankId();
        lParams.mbIsLeaf = true;

        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());
        s32 liResourceType = 0;
        for (; liResourceType < MemoryBank::KI_NUM_TYPES; ++liResourceType)
        {
            const MemoryBank* lpParent = GetBank(GetBankIndexFromId(lParams.mnParentBankId));
            const rw::BaseResourceDescriptor& lrDescriptor = lDescriptor.m_baseResourceDescriptors[liResourceType];
            const u32 luSize = lrDescriptor.m_size;
            const u32 luGranule = static_cast<u32>(lpParent->GetBlockSize(liResourceType)) << 10;
            if (luSize != 0)
            {
                if (luGranule < lrDescriptor.m_alignment)
                    break;
                lParams.mauBankSize[liResourceType] = (static_cast<s32>(luSize - 1u) / static_cast<s32>(luGranule) + 1) * luGranule;
                const s32 liWaste = static_cast<s32>(lParams.mauBankSize[liResourceType] - luSize);
                if (liWaste >= 1024 && (CgsDev::Message::gxMessageFilterFlags & 1) != 0)
                    *CgsDev::Log::gpDebugPrint << "WARNING : You are waisting " << liWaste
                        << " bytes when requesting a resource of size " << static_cast<s32>(luSize)
                        << " due to the parent bank size being " << luGranule << "\n";
                lParams.mauBankBlocks[liResourceType] = lParams.mauBankSize[liResourceType] / luGranule;
            }
            else
            {
                lParams.mauBankSize[liResourceType] = 0;
                lParams.mauBankBlocks[liResourceType] = 0;
            }
        }

        if (liResourceType == MemoryBank::KI_NUM_TYPES)
        {
            lResponse.SetResult(static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams)));
        }
        else
        {
            lResponse.SetResult(MemoryIO::E_RESULT_INVALID_ALIGNMENT);
        }
        if (lResponse.GetResult() == MemoryIO::E_RESULT_OK)
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lResource.GetBaseResource(li) = GetBank(GetBankIndexFromId(lParams.mnBankId))->GetData(li);
        }
        else
        {
            for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
                lResource.GetBaseResource(li) = 0;
        }
        lResponse.SetResource(&lResource, &lDescriptor);
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lpRequest->GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }

    // @ 0x8286ACA8 - one-time construction: carve a single backing block from the resource allocator, lay a
    // bump-allocator (mScratchSpace) over it, and sub-allocate the bank / block / id-map / name tables. The
    // actual bank/block records are zeroed later by InitBanks/InitBlocks (in Prepare). Statement lines
    // (:49..:102) and the local luRequiredSize come from the PS3 export; the asserts' text is ARTIST's
    // (0x820E7C10 / 0x820E7BA0), and every later read goes back to lpInitOptions as the console does.
    MemoryModule::InitOptions::InitOptions()
        : muMaxBanks(0), muHighestId(0), muMaxBlocks(0)
    {
        for (s32 li = 0; li < MemoryBank::KI_NUM_TYPES; ++li)
        {
            maResourceSets[li].mpDataStart = 0;
            maResourceSets[li].muDataSize  = 0;
            maResourceSets[li].muNumBlocks = 0;
        }
    }

    void MemoryModule::Construct(InitOptions* lpInitOptions, rw::IResourceAllocator* lpAllocator)
    {
        u32 luRequiredSize;
        u32 luBankIndex;
        s32 liResourceType;

        ModuleSingleBuffered::Construct();
        mePrepareStage = E_PREPARE_START;
        meReleaseStage = E_RELEASE_DONE;

        CGS_ASSERT_STREAM_AT(lpInitOptions->muMaxBanks <= 0xFFu,
            "For memory foot print reasons you can't have more than 255 simultaneous banks\n", CGS_ARTIST_FILE, 57);
        CGS_ASSERT_STREAM_AT(lpInitOptions->muHighestId <= 0x800u,
            "You have more than 2048 potential bank ids - this is possible but INSANE! See Chris.C if you really need it\n",
            CGS_ARTIST_FILE, 58);

        luRequiredSize = GetOverheadRequired(lpInitOptions);
        mScratchSpace.Construct();
        mScratchSpace.Create(lpAllocator->AllocateMemoryResource(luRequiredSize, 16, 0), luRequiredSize);

        mpBanks   = static_cast<MemoryBank*>(mScratchSpace.Malloc(sizeof(MemoryBank) * lpInitOptions->muMaxBanks));
        mpBlocks  = static_cast<MemoryBlock*>(mScratchSpace.Malloc(sizeof(MemoryBlock) * lpInitOptions->muMaxBlocks));
        mpu8IdMap = static_cast<u8*>(mScratchSpace.Malloc(lpInitOptions->muHighestId));
        mppcNames = static_cast<char**>(mScratchSpace.Malloc(sizeof(char*) * lpInitOptions->muMaxBanks));
        for (luBankIndex = 0; luBankIndex < lpInitOptions->muMaxBanks; ++luBankIndex)
            mppcNames[luBankIndex] = static_cast<char*>(mScratchSpace.Malloc(MemoryBank::KI_NAME_SIZE));

        muMaxBanks  = lpInitOptions->muMaxBanks;
        muMaxBlocks = lpInitOptions->muMaxBlocks;
        muHighestId = lpInitOptions->muHighestId;

        for (liResourceType = 0; liResourceType < MemoryBank::KI_NUM_TYPES; ++liResourceType)
            maRootSets[liResourceType] = lpInitOptions->maResourceSets[liResourceType];
        mbIsNewModule = true;
    }

    // @ 0x8286B3B8 - sub-allocate a new bank's block ranges out of its parent. Two passes over the 5
    // resource types: (1) for each requested type, compute how many new-bank blocks the request needs
    // (parentBlockSize * count / newBlockSize) and find a contiguous run of `count` free parent blocks;
    // (2) once everything fits, mark each parent run as owned by the child and allocate the new bank's
    // blocks, filling the child's resource set (block size / count / first+last block / data pointer).
    // Returns 0 on success or an error code. The parameter is DWARF CgsMemoryModule.h:296's
    // InternalBankCreateParams; statement lines, the locals lParent / luSize / liResource and the streamed
    // asserts (1444, 1445, 1446, 1483, 1493, 1510, 1521, 1544) come from the PS3 export's line table, the
    // lane name table from the DWARF resourcetarget.h:55. The four arrays are the PS3 export's outputs of
    // FindContiguousFreeBlocks (it names them lpOutFirstCount / FirstIndex / LastCount / LastIndex); the
    // body's own locals are not named in the DWARF dump, so the array names below are this tree's.
    MemoryIO::ResultCodes MemoryModule::AllocateIntoBank(InternalBankCreateParams* lpParams)
    {
        CGS_ASSERT_STREAM_AT(lpParams != 0, "ERROR: Need allocation params\n", CGS_ARTIST_FILE, 1444);
        CGS_ASSERT_STREAM_AT(lpParams->mu8ParentBankIndex < muMaxBanks && mpBanks[lpParams->mu8ParentBankIndex].IsUsed(),
                             "Invalid parent bank\n", CGS_ARTIST_FILE, 1445);
        CGS_ASSERT_STREAM_AT(lpParams->mu8BankIndex < muMaxBanks && !mpBanks[lpParams->mu8BankIndex].IsUsed(),
                             "Invalid child bank\n", CGS_ARTIST_FILE, 1446);

        MemoryBank& lParent = mpBanks[lpParams->mu8ParentBankIndex];
        MemoryBank& lChild = mpBanks[lpParams->mu8BankIndex];

        u32 lauFirstCount[MemoryBank::KI_NUM_TYPES];
        u32 lauFirstIndex[MemoryBank::KI_NUM_TYPES];
        u32 lauLastCount[MemoryBank::KI_NUM_TYPES];
        u32 lauLastIndex[MemoryBank::KI_NUM_TYPES];
        u32 lauNumBlocks[MemoryBank::KI_NUM_TYPES];
        u32 luTotalBlocksNeeded = 0;

        s32 liResource;
        for (liResource = 0; liResource < MemoryBank::KI_NUM_TYPES; ++liResource)
        {
            lauFirstCount[liResource] = MemoryBlock::KU_INVALID_BLOCK;
            lauLastCount[liResource]  = MemoryBlock::KU_INVALID_BLOCK;
            lauFirstIndex[liResource] = MemoryBlock::KU_INVALID_BLOCK;
            lauLastIndex[liResource]  = MemoryBlock::KU_INVALID_BLOCK;
            lauNumBlocks[liResource]  = 0;

            if (lpParams->mau16ParentBlockCounts[liResource] != 0)
            {
                if (lpParams->mau16ChildBankBlockSizes[liResource] == 0)
                {
                    CGS_FAIL_STREAM_AT("Child bank block size for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << " is invalid (must be between 1kb and 64mb, and a multiple of 1kb\n", CGS_ARTIST_FILE, 1483);
                    return MemoryIO::E_RESULT_INVALID_ALLOCATION_SIZE;
                }
                const u32 luSize = lParent.GetBlockSize(liResource) * lpParams->mau16ParentBlockCounts[liResource];
                if (luSize % lpParams->mau16ChildBankBlockSizes[liResource] != 0)
                {
                    CGS_FAIL_STREAM_AT("Parent allocation size for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << " is not multiple of child block size\n", CGS_ARTIST_FILE, 1493);
                    return MemoryIO::E_RESULT_BLOCK_SIZES_DONT_MATCH;
                }
                lauNumBlocks[liResource] = luSize / lpParams->mau16ChildBankBlockSizes[liResource];
                luTotalBlocksNeeded += lauNumBlocks[liResource];
                if (!FindContiguousFreeBlocks(lpParams->mau16ParentBlockCounts[liResource], lParent.GetFirstBlock(liResource),
                                              lParent.GetAllowFragmentation(),
                                              &lauFirstCount[liResource], &lauFirstIndex[liResource],
                                              &lauLastCount[liResource], &lauLastIndex[liResource]))
                {
                    CGS_FAIL_STREAM_AT("Could not find " << lpParams->mau16ParentBlockCounts[liResource]
                        << " contigious free blocks for resource " << rw::BASERESOURCE_BASERESOURCETYPENAMES[liResource]
                        << "\n", CGS_ARTIST_FILE, 1510);
                    return MemoryIO::E_RESULT_NOT_ENOUGH_SPACE;
                }
            }
        }

        if (luTotalBlocksNeeded > muNumFreeBlocks)
        {
            CGS_FAIL_STREAM_AT("Not enough global free blocks to allocate (need " << luTotalBlocksNeeded << ", got " << muNumFreeBlocks
                << ") - increase max blocks or decrease blocks in allocation\n", CGS_ARTIST_FILE, 1521);
            return MemoryIO::E_RESULT_NOT_ENOUGH_GLOBAL_BLOCKS;
        }

        for (liResource = 0; liResource < MemoryBank::KI_NUM_TYPES; ++liResource)
        {
            if (lpParams->mau16ParentBlockCounts[liResource] != 0)
            {
                MarkRangeAsUsed(lpParams->mu8BankIndex, lauFirstIndex[liResource], lpParams->mau16ParentBlockCounts[liResource]);

                u32 luFirstBlock;
                u32 luLastBlock;
                if (!AllocateBlocks(static_cast<u16>(lauNumBlocks[liResource]), lpParams->mu8BankIndex, static_cast<u16>(liResource),
                                    lpParams->mbIsLeaf, &luFirstBlock, &luLastBlock))
                {
                    CGS_FAIL_STREAM_AT("Not enough blocks found to allocate, but earlier test implied there would be\n", CGS_ARTIST_FILE, 1544);
                    return MemoryIO::E_RESULT_NOT_ENOUGH_GLOBAL_BLOCKS;
                }
                lChild.SetBlockSize(liResource, lpParams->mau16ChildBankBlockSizes[liResource]);
                lChild.SetNumBlocks(liResource, static_cast<u16>(lauNumBlocks[liResource]));
                lChild.SetFirstBlock(liResource, luFirstBlock);
                lChild.SetLastBlock(liResource, luLastBlock);
                lChild.SetData(liResource, static_cast<u8*>(lParent.GetData(liResource))
                                           + ((lauFirstCount[liResource] * lParent.GetBlockSize(liResource)) << 10));
            }
        }

        return MemoryIO::E_RESULT_OK;
    }

    // @ 0x82869880 - allocate lu16NumBlocks blocks off the FRONT of the global free list: tag each block with
    // its bank + type, optionally mark it used, then unlink the run and return its first/last index. Fails
    // (false, outputs = invalid) if there aren't enough free blocks. The signature is DWARF
    // CgsMemoryModule.h:290 (uint16_t, uint16_t, uint16_t, bool, uint32_t*, uint32_t*); names and statement
    // lines are the PS3 export's (assert lines 1355 / 1356 / 1383, loop 1380, block 1386..1395, unlink
    // 1408..1425). Line 1415 tests the next free block against KU_INVALID_BANK (255), not KU_INVALID_BLOCK:
    // ARTIST 0x82869AF8 compares with `cmplwi 0xff`, so when the free list ends (-1) the original still
    // stores through mpBlocks[-1]; kept as the console wrote it (DEV BUG: see logs/core.md round 29).
    bool MemoryModule::AllocateBlocks(u16 lu16NumBlocks, u16 lu16BankIndex, u16 lu16ResourceType, bool lbIsLeafBank,
                                      u32* lpOutFirstBlock, u32* lpOutLastBlock)
    {
        CGS_ASSERT_STREAM_AT(lpOutFirstBlock != 0 && lpOutLastBlock != 0, "Invalid First/Last block output pointers\n", CGS_ARTIST_FILE, 1355);
        CGS_ASSERT_STREAM_AT(lu16BankIndex < MemoryBank::KU_INVALID_BANK,
                             "Invalid bank index: " << lu16BankIndex << "\n", CGS_ARTIST_FILE, 1356);

        if (lu16NumBlocks > muNumFreeBlocks)
        {
            *lpOutFirstBlock = MemoryBlock::KU_INVALID_BLOCK;
            *lpOutLastBlock  = MemoryBlock::KU_INVALID_BLOCK;
            return false;
        }

        u32 luBlockIndex = muFirstFreeBlock;
        u32 luFirstBlockIndex = luBlockIndex;
        u32 luLastBlockIndex = luBlockIndex;
        for (u16 lu16Count = 0; lu16Count < lu16NumBlocks; ++lu16Count)
        {
            CGS_ASSERT_STREAM_AT(luBlockIndex != MemoryBlock::KU_INVALID_BLOCK,
                "Block layout has become corrupt - free list does not match free count\n", CGS_ARTIST_FILE, 1383);
            MemoryBlock& lBlock = mpBlocks[luBlockIndex];
            lBlock.mu8ChildBank  = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            lBlock.mu8ParentBank = static_cast<u8>(lu16BankIndex);
            lBlock.mu8Type       = static_cast<u8>(lu16ResourceType);
            lBlock.mxStatus.Clear();
            if (lbIsLeafBank)
                lBlock.mxStatus.SetBit(1);
            luLastBlockIndex = luBlockIndex;
            luBlockIndex = lBlock.muNextBlock;
        }

        // luBlockIndex is now the next free block after the run; detach [first..last] from the free list.
        muFirstFreeBlock                       = luBlockIndex;
        mpBlocks[luFirstBlockIndex].muPrevBlock = MemoryBlock::KU_INVALID_BLOCK;
        mpBlocks[luLastBlockIndex].muNextBlock  = MemoryBlock::KU_INVALID_BLOCK;
        if (luBlockIndex != MemoryBank::KU_INVALID_BANK)
            mpBlocks[luBlockIndex].muPrevBlock = MemoryBlock::KU_INVALID_BLOCK;

        muNumFreeBlocks -= lu16NumBlocks;
        *lpOutFirstBlock = luFirstBlockIndex;
        *lpOutLastBlock  = luLastBlockIndex;
        return true;
    }

    // @ 0x82869428 - destroy a bank. lbIsLeaf asserts the bank is a leaf; otherwise it must be a
    // non-leaf and is first verified to hold no live allocations. Then (both modes) each type's block run
    // is returned to the free list and the parent's child-markings for those blocks are restored (a freed
    // block becomes fully free when the whole parent run is now free, else fragmentation-locked). Finally
    // the bank record is cleared. Statement lines, names and the streamed asserts are the PS3 export's
    // (CgsMemoryModule.cpp:1188 range check .. :1326 Clear); ARTIST calls GetBankIndexFromId out of line
    // twice (0x82869454, 0x828694A4: the id test at :1195, the index at :1202) and stores through
    // mpBlocks[muFirstFreeBlock] without a terminator test (:1318).
    MemoryIO::ResultCodes MemoryModule::DestroyBank(s32 liBankId, bool lbIsLeaf)
    {
        if (liBankId < 0 || liBankId >= static_cast<s32>(muMaxBanks))
        {
            CGS_FAIL_STREAM_AT("Bank Id out of range\n", CGS_ARTIST_FILE, 1190);
            return MemoryIO::E_RESULT_BANK_OUT_OF_RANGE;
        }
        if (GetBankIndexFromId(liBankId) == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Invalid bank Id\n", CGS_ARTIST_FILE, 1197);
            return MemoryIO::E_RESULT_BANK_OUT_OF_RANGE;
        }
        const u8 luBankIndex = GetBankIndexFromId(liBankId);
        MemoryBank* lpBank = &mpBanks[luBankIndex];
        if (lpBank->GetParent() == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Can not destroy root bank\n", CGS_ARTIST_FILE, 1208);
            return MemoryIO::E_RESULT_BANK_IS_ROOT;
        }

        if (lbIsLeaf && !lpBank->GetIsLeaf())
        {
            CGS_FAIL_STREAM_AT("Bank is not a leaf bank\n", CGS_ARTIST_FILE, 1215);
            return MemoryIO::E_RESULT_BANK_IS_NOT_LEAF;
        }
        if (!lbIsLeaf && lpBank->GetIsLeaf())
        {
            CGS_FAIL_STREAM_AT("Bank is a leaf bank\n", CGS_ARTIST_FILE, 1222);
            return MemoryIO::E_RESULT_BANK_IS_LEAF;
        }

        // non-leaf: it must hold no live allocations (its children must already be destroyed). The status
        // test is GetBit(1): its int8_t result compares signed (`cmpwi` 0x82869630) where IsBitSet compiles
        // to cmplwi (MarkRangeAsUsed 0x82869D64). The three lbIsLeaf tests ARTIST makes (0x82869514,
        // 0x82869580, 0x828695E8) are the three sequential `if`s here.
        if (!lbIsLeaf)
        {
            for (s32 liResourceType = 0; liResourceType < MemoryBank::KI_NUM_TYPES; ++liResourceType)
            {
                if (lpBank->GetNumBlocks(liResourceType) != 0)
                {
                    u32 luBlockIndex = lpBank->GetFirstBlock(liResourceType);
                    while (luBlockIndex != MemoryBlock::KU_INVALID_BLOCK)
                    {
                        MemoryBlock* mpBlock = &mpBlocks[luBlockIndex];
                        if (mpBlock->mxStatus.GetBit(1))
                        {
                            CGS_FAIL_STREAM_AT("Can not destroy non-empty bank\n", CGS_ARTIST_FILE, 1248);
                            return MemoryIO::E_RESULT_NOT_EMPTY;
                        }
                        luBlockIndex = mpBlock->muNextBlock;
                    }
                }
            }
        }

        // lpParentBank: DWARF has no body dump for DestroyBank (declaration only, CgsMemoryModule.h:281), so no
        // local list to check; ARTIST computes the parent bank's address once, before the type loop
        // (0x82869654..0x82869664, from the parent byte loaded at 0x828694B8) and indexes it with a fixed
        // offset from lpBank (`lwzx r11,r3,r6`) in every pass; written per pass the XDK reloads mpBanks and
        // the parent byte each time (81.5 -> 83.2 with the leaf tests fixed, exact with this local).
        MemoryBank* lpParentBank = &mpBanks[lpBank->GetParent()];
        for (s32 liResourceType = 0; liResourceType < MemoryBank::KI_NUM_TYPES; ++liResourceType)
        {
            // Restore the parent's blocks for this type: walk them (from the parent's last block, backward
            // via muPrevBlock) clearing this bank's child ownership. A block freed by us becomes fully free
            // only while the whole run so far is free (lbLastBank); once another child's block is seen the
            // remaining freed blocks are fragmentation-locked (status bit 2).
            bool lbLastBank = true;
            if (lpBank->GetNumBlocks(liResourceType) != 0)
            {
                u32 luLastBlock = lpParentBank->GetLastBlock(liResourceType);
                while (luLastBlock != MemoryBlock::KU_INVALID_BLOCK)
                {
                    MemoryBlock* mpBlock = &mpBlocks[luLastBlock];
                    if (mpBlock->mu8ChildBank == luBankIndex)
                    {
                        mpBlock->mu8ChildBank = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
                        mpBlock->mxStatus.Clear();
                        if (!lbLastBank)
                            mpBlock->mxStatus.SetBit(2);   // fragmentation-locked
                    }
                    else if (mpBlock->mu8ChildBank == MemoryBank::KU_INVALID_BANK)
                    {
                        if (lbLastBank)
                            mpBlock->mxStatus.Clear();
                    }
                    else
                    {
                        lbLastBank = false;   // owned by another child -> the run is fragmented
                    }
                    luLastBlock = mpBlock->muPrevBlock;
                }

                // Splice this bank's [first..last] run onto the front of the free list.
                const u32 luLastChildBlock = lpBank->GetLastBlock(liResourceType);
                const u32 luFirstChildBlock = lpBank->GetFirstBlock(liResourceType);
                mpBlocks[luLastChildBlock].muNextBlock = muFirstFreeBlock;
                mpBlocks[muFirstFreeBlock].muPrevBlock = luLastChildBlock;
                muFirstFreeBlock = luFirstChildBlock;
                muNumFreeBlocks += lpBank->GetNumBlocks(liResourceType);
            }
        }

        mpu8IdMap[liBankId] = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
        lpBank->Clear();
        return MemoryIO::E_RESULT_OK;
    }

    // @ 0x82869B48 - walk the free list from luStartBlock looking for a run of luNumWanted contiguous
    // blocks that are free (status bit 1 = allocated, bit 2 = fragmentation-locked; a frag-locked block
    // counts as available only when lbAllowFragmented). A used block resets the run, restarting it at the
    // following block. Returns true with the run's start/end (and the scan counters the caller carries on
    // with) once a long enough run is found.
    bool MemoryModule::FindContiguousFreeBlocks(u32 luNumBlocks, u32 luStartIndex, bool lbAllowFragmentation,
                                                u32* lpOutFirstCount, u32* lpOutFirstIndex,
                                                u32* lpOutLastCount, u32* lpOutLastIndex)
    {
        u32 luBlock = luStartIndex;
        u32 luRunStartIndex = 0;
        u32 luRunStartBlock = luBlock;
        u32 luScanIndex = 0;
        u32 luContiguous = 0;
        if (luBlock != MemoryBlock::KU_INVALID_BLOCK)
        {
            const MemoryBlock* lpBlocks = mpBlocks;
            do
            {
                const MemoryBlock& lrBlock = lpBlocks[luBlock];
                if (lrBlock.mxStatus.IsBitSet(1) ||
                    (lrBlock.mxStatus.IsBitSet(2) && !lbAllowFragmentation))
                {
                    luBlock = lrBlock.muNextBlock;
                    ++luScanIndex;
                    luContiguous = 0;
                    luRunStartIndex = luScanIndex;
                    luRunStartBlock = luBlock;
                }
                else
                {
                    if (++luContiguous == luNumBlocks)
                    {
                        *lpOutFirstCount = luRunStartIndex;
                        *lpOutFirstIndex = luRunStartBlock;
                        *lpOutLastCount = luScanIndex;
                        *lpOutLastIndex = luBlock;
                        return true;
                    }
                    luBlock = lrBlock.muNextBlock;
                    ++luScanIndex;
                }
            }
            while (luBlock != MemoryBlock::KU_INVALID_BLOCK);
        }
        return false;
    }

    // @ 0x82869C00 - mark luNumBlocks already-linked blocks (from luFirstIndex, following muNextBlock) as
    // allocated to a child bank: stamp each block's child-bank id and set its allocated status bit.
    // DWARF CgsMemoryModule.h:302 types the arguments (uint16_t, uint32_t, uint32_t); the PS3 export names
    // them lu16ChildBank / luFirstIndex / luNumBlocks and the loop's luCurrentCount / luCurrentIndex, and
    // its line table gives the statement lines (1662 bank assert, 1668 loop, 1671 / 1672 block asserts,
    // 1675 child bank, 1677 status, 1680 link walk). The first assert streams the bank index.
    void MemoryModule::MarkRangeAsUsed(u16 lu16ChildBank, u32 luFirstIndex, u32 luNumBlocks)
    {
        CGS_ASSERT_STREAM_AT(lu16ChildBank < MemoryBank::KU_INVALID_BANK,
                             "Invalid bank index: " << lu16ChildBank << "\n", CGS_ARTIST_FILE, 1662);
        u32 luCurrentIndex = luFirstIndex;
        for (u32 luCurrentCount = 0; luCurrentCount < luNumBlocks; ++luCurrentCount)
        {
            CGS_ASSERT_STREAM_AT(luCurrentIndex != MemoryBlock::KU_INVALID_BLOCK, "Can't mark invalid block as allocated\n", CGS_ARTIST_FILE, 1671);
            CGS_ASSERT_STREAM_AT(!mpBlocks[luCurrentIndex].mxStatus.IsBitSet(1), "Block is already allocated\n", CGS_ARTIST_FILE, 1672);
            mpBlocks[luCurrentIndex].mu8ChildBank = static_cast<u8>(lu16ChildBank);
            mpBlocks[luCurrentIndex].mxStatus.Clear();
            mpBlocks[luCurrentIndex].mxStatus.SetBit(1);
            luCurrentIndex = mpBlocks[luCurrentIndex].muNextBlock;
        }
    }

    // @ 0x8286BF18 - bring the memory manager up, stage by stage: run the base module Prepare, then
    // initialise the bank + block records and create the root bank. Chained in one call; if the base
    // Prepare is not ready it returns false with the stage parked so the next call resumes there.
    bool MemoryModule::Prepare()
    {
        switch (mePrepareStage)
        {
        case E_PREPARE_START:
            mePrepareStage = E_PREPARE_START;
            // fall through
        case E_PREPARE_MANAGER:
            mePrepareStage = E_PREPARE_MANAGER;
            if (!ModuleSingleBuffered::Prepare())
                return false;
            // fall through -- base module is prepared, initialise memory
        case E_PREPARE_INIT_MEMORY:
            mePrepareStage = E_PREPARE_INIT_MEMORY;
            InitBanks();
            InitBlocks();
            CreateRootBank();
            // fall through -- done
        case E_PREPARE_DONE:
            meReleaseStage = E_RELEASE_START;
            mePrepareStage = E_PREPARE_DONE;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            {
                CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                           CgsDev::Assert::giMessageBufferSize);
                lMessage << "Invalid stage\n";
            }
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 159));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }

    // @ 0x82866FF0 - tear the memory manager down: run the base module Release, then reset the stages.
    // Idempotent once at DONE. Resumable like Prepare.
    bool MemoryModule::Release()
    {
        switch (meReleaseStage)
        {
        case E_RELEASE_START:
            meReleaseStage = E_RELEASE_START;
            // fall through
        case E_RELEASE_MANAGER:
            meReleaseStage = E_RELEASE_MANAGER;
            if (!ModuleSingleBuffered::Release())
                return false;
            // fall through
        case E_RELEASE_DONE:
            mePrepareStage = E_PREPARE_START;
            meReleaseStage = E_RELEASE_DONE;
            return true;
        default:
            CgsDev::Assert::BeginAssert();
            {
                CgsDev::StrStream lMessage(CgsDev::Assert::gpcMessageBuffer,
                                           CgsDev::Assert::giMessageBufferSize);
                lMessage << "Invalid stage\n";
            }
            CgsDev::Assert::FireAssert(CgsDev::Assert::gpcMessageBuffer,
                CGS_ASSERT_LOCATION(CGS_ARTIST_FILE, 206));
            CgsDev::Assert::EndAssert();
            return false;
        }
    }

    // No standalone X360 export (inlined/defaulted): tear down the base module. The bank/block
    // teardown runs through Release; nothing extra to release here for the (scratch-backed) module.
    void MemoryModule::Destruct()
    {
        ModuleSingleBuffered::Destruct();
    }
}

#undef CGS_ARTIST_FILE

#undef CGS_ARTIST_MEMORY_MODULE_HEADER
