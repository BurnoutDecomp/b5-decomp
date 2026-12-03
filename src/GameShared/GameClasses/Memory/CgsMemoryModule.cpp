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
    void MemoryModule::InitBlocks()
    {
        muFirstFreeBlock = 0;
        muNumFreeBlocks  = muMaxBlocks;
        for (u32 li = 0; li < muMaxBlocks; ++li)
        {
            mpBlocks[li].muPrevBlock   = li - 1;          // wraps to KU_INVALID_BLOCK for li == 0
            mpBlocks[li].muNextBlock   = li + 1;
            mpBlocks[li].mu8ParentBank = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            mpBlocks[li].mu8ChildBank  = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            mpBlocks[li].mu8Type       = 0;
            mpBlocks[li].mxStatus.Clear();
        }
        if (muMaxBlocks > 0)
        {
            mpBlocks[0].muPrevBlock                = MemoryBlock::KU_INVALID_BLOCK;
            mpBlocks[muMaxBlocks - 1].muNextBlock  = MemoryBlock::KU_INVALID_BLOCK;
        }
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
    // parent (AllocateIntoBank), then write the new bank record + id-map slot + name. (a2 is a
    // MemoryBank::Params*; field offsets + the Params-pointer shape were confirmed from the X360 asm.)
    int MemoryModule::CreateBank(const MemoryBank::Params* lpParams)
    {
        const s32 liBankId   = lpParams->mnBankId;
        const s32 liParentId = lpParams->mnParentBankId;
        if (liBankId   < 0 || liBankId   >= static_cast<s32>(muMaxBanks) ||
            liParentId < 0 || liParentId >= static_cast<s32>(muMaxBanks))
            return 1;
        if (GetBankIndexFromId(liParentId) == MemoryBank::KU_INVALID_BANK)
            return 3;   // parent bank does not exist
        if (GetBankIndexFromId(liBankId) != MemoryBank::KU_INVALID_BANK)
            return 2;   // a bank with this id already exists

        // find a free bank slot
        u8 lu8Slot = 0;
        for (; lu8Slot < muMaxBanks; ++lu8Slot)
            if (mpBanks[lu8Slot].mId == -1)
                break;
        CGS_ASSERT(lu8Slot < muMaxBanks, "No free bank slots");

        const u8    lu8ParentIndex = GetBankIndexFromId(liParentId);
        MemoryBank& lrParent       = mpBanks[lu8ParentIndex];

        // Build the per-type sub-allocation request. [VERIFY granularity when this first runs: the X360
        // stores block sizes in 1KB units (the <<10/>>10 below) -- counts = bytes / (parentBlockSize*1024),
        // new block size = (bytes/blockCount)/1024.]
        BankAllocRequest lRequest;
        lRequest.mu8NewBankSlot     = lu8Slot;
        lRequest.mu8ParentBankIndex = lu8ParentIndex;
        lRequest.mu8Flag            = lpParams->mbIsLeaf ? 1u : 0u;   // [VERIFY: AllocateBlocks mark-used flag]
        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
        {
            const u32 luSize       = lpParams->mauBankSize[lt];
            const u32 luBlockCount = lpParams->mauBankBlocks[lt];
            if (luSize != 0)
            {
                if (luBlockCount == 0 || luSize % luBlockCount != 0)
                    return 7;   // bank size is not a multiple of the block count
                // FLAG: ARTIST 0x8286C038 returns 4 when the parent has no blocks of this type
                // (asm @0x8286C5xx: assert "Parent has no free blocks of type" then result=4; goto exit).
                // Previously this only asserted and fell through to a divide-by-zero on luParentGranule.
                if (lrParent.GetBlockSize(lt) == 0)
                {
                    CGS_FAIL("Parent has no free blocks of this type");
                    return 4;
                }
                const u32 luNewBlockSize  = luSize / luBlockCount;                          // bytes per new block
                const u32 luParentGranule = static_cast<u32>(lrParent.GetBlockSize(lt)) << 10;
                // FLAG: ARTIST 0x8286C038 returns 7 when the bank size is not a multiple of the parent
                // block granule (asm: assert "Bank size for resource X is not multiple of parent block
                // size" then result=7; goto exit). Was previously a silent truncating divide.
                if (luSize % luParentGranule != 0)
                {
                    CGS_FAIL("Bank size is not a multiple of parent block size");
                    return 7;
                }
                lRequest.mau16Counts[lt]  = static_cast<u16>(luSize / luParentGranule);     // parent blocks needed
                lRequest.mau16Sizes[lt]   = static_cast<u16>(luNewBlockSize >> 10);         // new block size (1KB units)
            }
            else
            {
                lRequest.mau16Counts[lt] = 0;
                lRequest.mau16Sizes[lt]  = 0;
            }
        }

        const int liResult = AllocateIntoBank(&lRequest);
        if (liResult != 0)
            return liResult;

        CGS_ASSERT(liBankId >= 0 && static_cast<u32>(liBankId) <= muHighestId, "Bank id out of range");

        // commit the new bank record + publish it in the id map + copy its name
        MemoryBank& lrNew = mpBanks[lu8Slot];
        lrNew.SetID(static_cast<s16>(liBankId));
        lrNew.SetParent(lu8ParentIndex);
        lrNew.SetAllowFragmentation(lpParams->mbAllowFragmentation);
        lrNew.SetIsLeaf(lpParams->mbIsLeaf);
        mpu8IdMap[liBankId] = lu8Slot;

        char* lpcName = mppcNames[liBankId];
        s32 li = 0;
        for (; li < MemoryBank::KI_NAME_SIZE - 1 && lpParams->macName[li] != 0; ++li)
            lpcName[li] = lpParams->macName[li];
        lpcName[li] = 0;
        return 0;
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
        case MemoryIO::E_EVENT_TYPE_CREATE_RESOURCE:             ProcessCreateResourceRequest(lpRequest, lpOutput);         break;
        case MemoryIO::E_EVENT_TYPE_CREATE_RW_LINEAR_ALLOCATOR:  ProcessCreateLinearAllocatorRequest(static_cast<const MemoryIO::CreateLinearAllocatorRequest*>(lpRequest), lpOutput);  break;
        case MemoryIO::E_EVENT_TYPE_CREATE_RW_GENERAL_ALLOCATOR: ProcessCreateGeneralAllocatorRequest(static_cast<const MemoryIO::CreateGeneralAllocatorRequest*>(lpRequest), lpOutput); break;
        case MemoryIO::E_EVENT_TYPE_DESTROY_BANK:
            ProcessDestroyBankRequest(static_cast<const MemoryIO::DestroyBankRequest*>(lpRequest), lpOutput);
            break;
        case MemoryIO::E_EVENT_TYPE_CREATE_ALLOCATOR:            ProcessCreateAllocatorRequest(lpRequest, lpOutput);        break;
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
    // the allocator object). Field accessors + the round-up-to-parent-granule sizing are from the X360.
    void MemoryModule::ProcessCreateAllocatorRequest(const MemoryIO::MemoryRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        const MemoryIO::CreateAllocatorRequest* lpReq = static_cast<const MemoryIO::CreateAllocatorRequest*>(lpRequest);
        MemoryIO::CreateAllocatorResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());

        const s32 liBankId   = lpReq->GetBankId();
        const s32 liParentId = lpReq->GetParentBankId();
        const s32 liType     = lpReq->GetResourceType();
        const s32 liSize     = lpReq->GetSize();

        MemoryIO::ResultCodes leResult;
        if (liParentId < 0 || liParentId >= static_cast<s32>(muMaxBanks))
        {
            CGS_FAIL_AT("Parent bank id out of range", CGS_ARTIST_FILE, 764);
            leResult = MemoryIO::E_RESULT_BANK_OUT_OF_RANGE;
        }
        else if (GetBankIndexFromId(liParentId) == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL_STREAM_AT("Parent bank does not exist\n", CGS_ARTIST_FILE, 770);
            leResult = MemoryIO::E_RESULT_BANK_ID_NOT_FOUND;
        }
        else
        {
            const MemoryBank& lrParent = mpBanks[GetBankIndexFromId(liParentId)];
            // round the requested size up to the parent's block granularity (1KB units -> <<10). [VERIFY]
            const u32 luGranule  = static_cast<u32>(lrParent.GetBlockSize(liType)) << 10;
            const u32 luBankSize = luGranule != 0 ? (((static_cast<u32>(liSize) - 1) / luGranule + 1) * luGranule)
                                                  : static_cast<u32>(liSize);

            // build a one-type leaf bank for the allocator and create it
            MemoryBank::Params lParams;
            for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt) { lParams.mauBankSize[lt] = 0; lParams.mauBankBlocks[lt] = 0; }
            const char* lpcName = lpReq->GetBankName();
            s32 li = 0;
            for (; li < MemoryBank::KI_NAME_SIZE - 1 && lpcName[li] != 0; ++li) lParams.macName[li] = lpcName[li];
            lParams.macName[li]            = 0;
            lParams.mnBankId               = liBankId;
            lParams.mnParentBankId         = liParentId;
            lParams.mauBankSize[liType]    = luBankSize;
            lParams.mauBankBlocks[liType]  = 1;
            lParams.mbIsLeaf               = true;
            lParams.mbAllowFragmentation   = false;

            leResult = static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams));
            if (leResult == MemoryIO::E_RESULT_OK)
            {
                void* lpData = mpBanks[GetBankIndexFromId(liBankId)].GetData(liType);
                if (lpReq->GetHeapAllocator() != 0)
                {
                    lpReq->GetHeapAllocator()->Construct(lpData, liSize);
                }
                else if (lpReq->GetLinearAllocator() != 0)
                {
                    lpReq->GetLinearAllocator()->Construct();
                    lpReq->GetLinearAllocator()->Create(lpData, static_cast<size_t>(liSize));
                }
                else
                {
                    CGS_FAIL_AT("Allocator not set", CGS_ARTIST_FILE, 813);
                    leResult = MemoryIO::E_RESULT_ALLOCATOR_NOT_SET;
                }
            }
        }

        lResponse.SetResult(leResult);
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lResponse.GetEventType(),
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
    // gather the created bank's GetData(type) into the response's rw::Resource. This is the
    // async/message-driven resource-bank path. The sizing and field accessors are faithful to the X360;
    // the canonical request and native rw allocator descriptor both carry five lanes, matching the
    // original reader traversal.
    void MemoryModule::ProcessCreateResourceRequest(const MemoryIO::MemoryRequest* lpRequest, MemoryIO::OutputBuffer* lpOutput)
    {
        const MemoryIO::CreateResourceRequest* lpReq = static_cast<const MemoryIO::CreateResourceRequest*>(lpRequest);
        MemoryIO::CreateResourceResponse lResponse;
        lResponse.Construct(lpRequest->GetUser(), lpRequest->GetEventId());

        const s32 liBankId   = lpReq->GetBankId();
        const s32 liParentId = lpReq->GetParentBankId();
        const rw::ResourceDescriptor* lpDesc = lpReq->GetDescriptor();
        lResponse.SetDescriptor(lpDesc);

        MemoryBank::Params lParams;
        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt) { lParams.mauBankSize[lt] = 0; lParams.mauBankBlocks[lt] = 0; }

        const s32 kiNumTypes = static_cast<s32>(rw::KU_RESOURCE_LANE_COUNT);
        MemoryIO::ResultCodes leResult = MemoryIO::E_RESULT_OK;

        const u32 luParentIdx = GetBankIndexFromId(liParentId);
        if (liParentId < 0 || liParentId >= static_cast<s32>(muMaxBanks))
        {
            CGS_FAIL("Parent bank id out of range");
            leResult = MemoryIO::E_RESULT_BANK_OUT_OF_RANGE;
        }
        else if (luParentIdx == MemoryBank::KU_INVALID_BANK)
        {
            CGS_FAIL("Parent bank does not exist");
            leResult = MemoryIO::E_RESULT_BANK_ID_NOT_FOUND;
        }
        else
        {
            const MemoryBank& lrParent = mpBanks[luParentIdx];
            for (s32 lt = 0; lt < kiNumTypes; ++lt)
            {
                const u32 luReqSize  = lpDesc->m_baseResourceDescriptors[lt].m_size;
                const u32 luReqAlign = lpDesc->m_baseResourceDescriptors[lt].m_alignment;
                const u32 luGranule  = static_cast<u32>(lrParent.GetBlockSize(lt)) << 10;   // 1KB units
                if (luReqSize != 0)
                {
                    if (luGranule == 0)   // parent bank has no blocks for this memory type (X360 traps here)
                    {
                        CGS_FAIL("Parent bank has no blocks for the requested resource memory type");
                        leResult = MemoryIO::E_RESULT_BLOCK_SIZES_DONT_MATCH;
                        break;
                    }
                    if (luGranule < luReqAlign)   // parent granule cannot satisfy the requested alignment
                    {
                        CGS_FAIL("Parent bank granule too small for requested resource alignment");
                        leResult = MemoryIO::E_RESULT_INVALID_ALIGNMENT;
                        break;
                    }
                    const u32 luBankSize = ((luReqSize - 1) / luGranule + 1) * luGranule;   // round up to granule
                    lParams.mauBankSize[lt]   = luBankSize;
                    lParams.mauBankBlocks[lt] = luBankSize / luGranule;
                }
                else
                {
                    lParams.mauBankSize[lt]   = 0;
                    lParams.mauBankBlocks[lt] = 0;
                }
            }

            if (leResult == MemoryIO::E_RESULT_OK)
            {
                const char* lpcName = lpReq->GetBankName();
                s32 li = 0;
                for (; li < MemoryBank::KI_NAME_SIZE - 1 && lpcName[li] != 0; ++li) lParams.macName[li] = lpcName[li];
                lParams.macName[li]          = 0;
                lParams.mnBankId             = liBankId;
                lParams.mnParentBankId       = liParentId;
                lParams.mbIsLeaf             = true;    // a pool owns its internal sub-allocation
                lParams.mbAllowFragmentation = false;

                leResult = static_cast<MemoryIO::ResultCodes>(CreateBank(&lParams));
                if (leResult == MemoryIO::E_RESULT_OK)
                {
                    MemoryBank& lrNew = mpBanks[GetBankIndexFromId(liBankId)];
                    for (s32 lt = 0; lt < kiNumTypes; ++lt)
                        lResponse.SetResourceData(lt, lrNew.GetData(lt));
                }
            }
        }

        lResponse.SetResult(leResult);
        lpOutput->GetMemoryResponseQueue()->AddEvent(&lResponse, lResponse.GetEventType(),
                                                     static_cast<s32>(sizeof(lResponse)));
    }

    // @ 0x8286ACA8 - one-time construction: carve a single backing block from the resource allocator,
    // lay a bump-allocator (mScratchSpace) over it, and sub-allocate the bank / block / id-map / name
    // tables. The actual bank/block records are zeroed later by InitBanks/InitBlocks (in Prepare).
    // Zero-init so unused root resource sets read muNumBlocks=0 (skipped by CreateRootBank, not the
    // 0xFFFF "not initialised" marker). The caller fills the active counts + regions.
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
        ModuleSingleBuffered::Construct();
        meReleaseStage = E_RELEASE_DONE;
        mePrepareStage = E_PREPARE_START;

        CGS_ASSERT_STREAM_AT(lpInitOptions->muMaxBanks <= 0xFFu,
            "For memory foot print reasons you can't have more than 255 simultaneous banks\n", CGS_ARTIST_FILE, 57);
        CGS_ASSERT_AT(lpInitOptions->muHighestId <= 0x800u,
                   "You have more than 2048 potential bank ids - this is possible but INSANE!", CGS_ARTIST_FILE, 58);

        const u32 luMaxBanks  = lpInitOptions->muMaxBanks;
        const u32 luMaxBlocks = lpInitOptions->muMaxBlocks;
        const u32 luHighestId = lpInitOptions->muHighestId;

        // Total the bump-allocator must hold: the bank + block + id-map + name-pointer arrays, plus a
        // 32-byte name buffer per bank. (X360 packs the same sum with its 32-bit struct sizes; here the
        // x64 sizeofs are used so the tables fit our layout.)
        const u32 luTotalSize = static_cast<u32>(sizeof(MemoryBank))  * luMaxBanks
                              + static_cast<u32>(sizeof(MemoryBlock)) * luMaxBlocks
                              + luHighestId
                              + static_cast<u32>(sizeof(char*))       * luMaxBanks
                              + 32u * luMaxBanks;

        // ARTIST8286ADDC..8286AE00 resets the embedded allocator before Create.
        mScratchSpace.Construct();

        // Carve the backing block from the resource allocator via its virtual DoAllocate (the engine
        // holds the abstract rw::IResourceAllocator*; the game supplies a concrete one). Descriptor =
        // {m_size = total, m_alignment = 16} on pool 0; the returned Resource's main-memory pointer is
        // the backing block.
        rw::ResourceDescriptor lDescriptor;
        for (u32 li = 0; li < rw::KU_RESOURCE_LANE_COUNT; ++li)
        {
            lDescriptor.m_baseResourceDescriptors[li].m_size      = 0;
            lDescriptor.m_baseResourceDescriptors[li].m_alignment = 1;
        }
        lDescriptor.m_baseResourceDescriptors[0].m_size      = luTotalSize;
        lDescriptor.m_baseResourceDescriptors[0].m_alignment = 16;

        rw::Resource lBacking = lpAllocator->DoAllocate(lDescriptor, 0);

        mScratchSpace.Create(lBacking.m_baseResources[0], luTotalSize);
        mpBanks   = static_cast<MemoryBank*>(mScratchSpace.Malloc(sizeof(MemoryBank)  * luMaxBanks));
        mpBlocks  = static_cast<MemoryBlock*>(mScratchSpace.Malloc(sizeof(MemoryBlock) * luMaxBlocks));
        mpu8IdMap = static_cast<u8*>(mScratchSpace.Malloc(luHighestId));
        mppcNames = static_cast<char**>(mScratchSpace.Malloc(sizeof(char*) * luMaxBanks));
        for (u32 lb = 0; lb < luMaxBanks; ++lb)
            mppcNames[lb] = static_cast<char*>(mScratchSpace.Malloc(32));

        muMaxBanks  = luMaxBanks;
        muMaxBlocks = luMaxBlocks;
        muHighestId = luHighestId;

        // ARTIST8286AF0C..8286AF58: copy the five 12-byte root resource sets.
        for (u32 ls = 0; ls < MemoryBank::KI_NUM_TYPES; ++ls)
            maRootSets[ls] = lpInitOptions->maResourceSets[ls];
        // ARTIST8286AF58, after the complete root-set copy.
        mbIsNewModule = true;
    }

    // @ 0x8286B3B8 - sub-allocate a new bank's block ranges out of its parent. Two passes over the 5
    // resource types: (1) for each requested type, compute how many new-bank blocks the request needs
    // (parentBlockSize * count / newBlockSize) and find a contiguous run of `count` free parent blocks;
    // (2) once everything fits, mark each parent run as owned by the child and allocate the new bank's
    // blocks, filling the child's resource set (block size / count / first+last block / data pointer).
    // Search start, counts, and the allowFrag flag were pinned from the X360 asm (the pseudocode elides
    // the FindContiguousFreeBlocks out-pointers). Returns 0 on success or an error code.
    int MemoryModule::AllocateIntoBank(BankAllocRequest* lpRequest)
    {
        CGS_ASSERT(lpRequest != 0, "Invalid bank allocation request");

        const u8 lu8Parent  = lpRequest->mu8ParentBankIndex;
        CGS_ASSERT(lu8Parent < muMaxBanks && mpBanks[lu8Parent].mId != -1, "Parent bank must be valid");
        const u8 lu8NewSlot = lpRequest->mu8NewBankSlot;
        CGS_ASSERT(lu8NewSlot < muMaxBanks && mpBanks[lu8NewSlot].mId == -1, "New bank slot must be free");

        MemoryBank& lrParent  = mpBanks[lu8Parent];
        const bool  lbAllowFrag = (lrParent.mu8Flags & MemoryBank::KU_FLAG_ALLOW_FRAGMENTATION) != 0;

        // Per-type results carried from pass 1 to pass 2.
        u32 lauRunStartIndex[MemoryBank::KI_NUM_TYPES];
        u32 lauRunStartBlock[MemoryBank::KI_NUM_TYPES];
        u32 lauScanIndex[MemoryBank::KI_NUM_TYPES];
        u32 lauRunEndBlock[MemoryBank::KI_NUM_TYPES];
        u32 lauNumBlocksNeeded[MemoryBank::KI_NUM_TYPES];
        u32 luTotalBlocksNeeded = 0;

        // Pass 1: size each type + locate a free run in the parent.
        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
        {
            lauRunStartBlock[lt]   = MemoryBlock::KU_INVALID_BLOCK;
            lauRunStartIndex[lt]   = 0;
            lauScanIndex[lt]       = 0;
            lauRunEndBlock[lt]     = MemoryBlock::KU_INVALID_BLOCK;
            lauNumBlocksNeeded[lt] = 0;

            const u16 lu16Count = lpRequest->mau16Counts[lt];
            if (lu16Count == 0)
                continue;

            const u16 lu16NewBlockSize = lpRequest->mau16Sizes[lt];
            if (lu16NewBlockSize == 0)
                return 7;   // a requested type with zero block size

            const u32 luParentBlockSize = lrParent.GetBlockSize(lt);
            const u32 luBytes           = luParentBlockSize * lu16Count;
            if (luBytes % lu16NewBlockSize != 0)
                return 5;   // the parent allocation does not divide evenly into new-bank blocks

            lauNumBlocksNeeded[lt] = luBytes / lu16NewBlockSize;
            luTotalBlocksNeeded   += lauNumBlocksNeeded[lt];

            // Search the parent's block range (from its first block of this type) for `count` contiguous
            // free parent blocks. (asm: numWanted = count, start = parent.GetFirstBlock, frag = parent flag&1)
            if (!FindContiguousFreeBlocks(lu16Count, lrParent.GetFirstBlock(lt), lbAllowFrag,
                                          &lauRunStartIndex[lt], &lauRunStartBlock[lt],
                                          &lauScanIndex[lt], &lauRunEndBlock[lt]))
                return 4;   // no contiguous run available
        }

        if (luTotalBlocksNeeded > muNumFreeBlocks)
            return 6;

        // Pass 2: commit each type -- reserve the parent run for the child, allocate the child's blocks,
        // and populate the child bank's resource set.
        MemoryBank& lrNew = mpBanks[lu8NewSlot];
        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
        {
            const u16 lu16Count = lpRequest->mau16Counts[lt];
            if (lu16Count == 0)
                continue;

            MarkRangeAsUsed(lu8NewSlot, lauRunStartBlock[lt], lu16Count);

            u32 luFirstBlock = 0;
            u32 luLastBlock  = 0;
            const u32 luNumBlocks = lauNumBlocksNeeded[lt];
            if (!AllocateBlocks(static_cast<u16>(luNumBlocks), lu8NewSlot, static_cast<u16>(lt),
                                lpRequest->mu8Flag != 0, &luFirstBlock, &luLastBlock))
                return 6;

            lrNew.SetBlockSize(lt, lpRequest->mau16Sizes[lt]);
            lrNew.SetNumBlocks(lt, static_cast<u16>(luNumBlocks));
            lrNew.SetFirstBlock(lt, luFirstBlock);
            lrNew.SetLastBlock(lt, luLastBlock);
            // Child data = the parent's data offset by where the run starts. [VERIFY vs asm when this first
            // runs: the X360 computes (runStartIndex * parentBlockSize) << 10 + parent data; the <<10 is the
            // parent's block-size granularity and the exact run-output used is inferred.]
            void* lpParentData = lrParent.GetData(lt);
            const u32 luOffset = (lauRunStartIndex[lt] * lrParent.GetBlockSize(lt)) << 10;
            lrNew.SetData(lt, static_cast<char*>(lpParentData) + luOffset);
        }

        return 0;
    }

    // @ 0x82869880 - allocate luCount blocks off the FRONT of the global free list: tag each block with
    // its parent bank + type, optionally mark it used, then unlink the run and return its first/last
    // index. Fails (false, outputs = invalid) if there aren't enough free blocks.
    bool MemoryModule::AllocateBlocks(u16 lu16Count, u16 lu16BankId, u16 lu16Type, bool lbMarkUsed,
                                      u32* lpuOutFirstBlock, u32* lpuOutLastBlock)
    {
        CGS_ASSERT_STREAM_AT(lpuOutFirstBlock != 0 && lpuOutLastBlock != 0, "Invalid First/Last block output pointers\n", CGS_ARTIST_FILE, 1355);
        CGS_ASSERT_AT(lu16BankId < 0xFFu, "Invalid bank index", CGS_ARTIST_FILE, 1356);

        if (lu16Count > muNumFreeBlocks)
        {
            *lpuOutFirstBlock = MemoryBlock::KU_INVALID_BLOCK;
            *lpuOutLastBlock  = MemoryBlock::KU_INVALID_BLOCK;
            return false;
        }

        u32 luBlock = muFirstFreeBlock;
        u32 luFirst = luBlock;
        u32 luLast  = luBlock;
        for (u16 lu = 0; lu < lu16Count; ++lu)
        {
            CGS_ASSERT_STREAM_AT(luBlock != MemoryBlock::KU_INVALID_BLOCK,
                "Block layout has become corrupt - free list does not match free count\n", CGS_ARTIST_FILE, 1383);
            MemoryBlock& lrBlock  = mpBlocks[luBlock];
            lrBlock.mu8ChildBank  = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
            lrBlock.mu8ParentBank = static_cast<u8>(lu16BankId);
            lrBlock.mu8Type       = static_cast<u8>(lu16Type);
            lrBlock.mxStatus.Clear();
            if (lbMarkUsed)
                lrBlock.mxStatus.SetBit(1);
            luLast  = luBlock;
            luBlock = lrBlock.muNextBlock;
        }

        // luBlock is now the next free block after the run; detach [luFirst..luLast] from the free list.
        muFirstFreeBlock              = luBlock;
        mpBlocks[luFirst].muPrevBlock = MemoryBlock::KU_INVALID_BLOCK;
        mpBlocks[luLast].muNextBlock  = MemoryBlock::KU_INVALID_BLOCK;
        // Keep the safe full-width terminator check; ARTIST compares against 255.
        if (luBlock != MemoryBlock::KU_INVALID_BLOCK)
            mpBlocks[luBlock].muPrevBlock = MemoryBlock::KU_INVALID_BLOCK;

        muNumFreeBlocks -= lu16Count;
        *lpuOutFirstBlock = luFirst;
        *lpuOutLastBlock  = luLast;
        return true;
    }

    // @ 0x82869428 - destroy a bank. lbLeafMode asserts the bank is a leaf; otherwise it must be a
    // non-leaf and is first verified to hold no live allocations. Then (both modes) each type's block run
    // is returned to the free list and the parent's child-markings for those blocks are restored (a freed
    // block becomes fully free when the whole parent run is now free, else fragmentation-locked). Finally
    // the bank record is cleared. Field offsets + the all-clear/frag rule were verified from the X360 asm.
    int MemoryModule::DestroyBank(s32 liBankId, bool lbLeafMode)
    {
        if (liBankId < 0 || liBankId >= static_cast<s32>(muMaxBanks))
        {
            CGS_FAIL_AT("Bank id out of range", CGS_ARTIST_FILE, 1190);
            return 1;
        }
        const u8    lu8Index  = GetBankIndexFromId(liBankId);
        MemoryBank& lrBank    = mpBanks[lu8Index];
        const u8    lu8Parent = lrBank.GetParent();
        if (lu8Parent == static_cast<u8>(MemoryBank::KU_INVALID_BANK))
        {
            CGS_FAIL_AT("Cannot destroy a bank with no parent (the root)", CGS_ARTIST_FILE, 1208);
            return 8;
        }

        if (lbLeafMode)
        {
            if (!lrBank.GetIsLeaf()) { CGS_FAIL_STREAM_AT("Bank is not a leaf bank\n", CGS_ARTIST_FILE, 1215); return 12; }
        }
        else
        {
            if (lrBank.GetIsLeaf()) { CGS_FAIL_STREAM_AT("Bank is a leaf bank\n", CGS_ARTIST_FILE, 1222); return 11; }

            // non-leaf: it must hold no live allocations (its children must already be destroyed)
            for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
            {
                if (lrBank.GetNumBlocks(lt) == 0)
                    continue;
                u32 luBlock = lrBank.GetFirstBlock(lt);
                while (luBlock != MemoryBlock::KU_INVALID_BLOCK)
                {
                    if (mpBlocks[luBlock].mxStatus.IsBitSet(1))
                    {
                        CGS_FAIL_STREAM_AT("Can not destroy non-empty bank\n", CGS_ARTIST_FILE, 1248);
                        return 9;
                    }
                    luBlock = mpBlocks[luBlock].muNextBlock;
                }
            }
        }

        MemoryBank& lrParent = mpBanks[lu8Parent];
        for (s32 lt = 0; lt < MemoryBank::KI_NUM_TYPES; ++lt)
        {
            if (lrBank.GetNumBlocks(lt) == 0)
                continue;

            // Restore the parent's blocks for this type: walk them (from the parent's last block, backward
            // via muPrevBlock) clearing this bank's child ownership. A block freed by us becomes fully free
            // only while the whole run so far is free (lbAllClear); once another child's block is seen the
            // remaining freed blocks are fragmentation-locked (status bit 2).
            bool lbAllClear = true;
            u32  luBlock    = lrParent.GetLastBlock(lt);
            while (luBlock != MemoryBlock::KU_INVALID_BLOCK)
            {
                MemoryBlock& lrBlk = mpBlocks[luBlock];
                if (lrBlk.mu8ChildBank == lu8Index)
                {
                    lrBlk.mu8ChildBank = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
                    lrBlk.mxStatus.Clear();
                    if (!lbAllClear)
                        lrBlk.mxStatus.SetBit(2);   // fragmentation-locked
                }
                else if (lrBlk.mu8ChildBank == static_cast<u8>(MemoryBank::KU_INVALID_BANK))
                {
                    if (lbAllClear)
                        lrBlk.mxStatus.Clear();
                }
                else
                {
                    lbAllClear = false;   // owned by another child -> the run is fragmented
                }
                luBlock = lrBlk.muPrevBlock;
            }

            // Splice this bank's [first..last] run onto the front of the free list.
            const u32 luFirst = lrBank.GetFirstBlock(lt);
            const u32 luLast  = lrBank.GetLastBlock(lt);
            mpBlocks[luLast].muNextBlock = muFirstFreeBlock;
            if (muFirstFreeBlock != MemoryBlock::KU_INVALID_BLOCK)   // (X360 writes unconditionally; guarded here)
                mpBlocks[muFirstFreeBlock].muPrevBlock = luLast;
            muFirstFreeBlock = luFirst;
            muNumFreeBlocks += lrBank.GetNumBlocks(lt);
        }

        mpu8IdMap[liBankId] = static_cast<u8>(MemoryBank::KU_INVALID_BANK);
        lrBank.Clear();
        return 0;
    }

    // @ 0x82869B48 - walk the free list from luStartBlock looking for a run of luNumWanted contiguous
    // blocks that are free (status bit 1 = allocated, bit 2 = fragmentation-locked; a frag-locked block
    // counts as available only when lbAllowFragmented). A used block resets the run, restarting it at the
    // following block. Returns true with the run's start/end (and the scan counters the caller carries on
    // with) once a long enough run is found.
    bool MemoryModule::FindContiguousFreeBlocks(u32 luNumWanted, u32 luStartBlock, bool lbAllowFragmented,
                                                u32* lpuOutRunStartIndex, u32* lpuOutRunStartBlock,
                                                u32* lpuOutScanIndex, u32* lpuOutRunEndBlock)
    {
        u32 luBlock = luStartBlock;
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
                    (lrBlock.mxStatus.IsBitSet(2) && !lbAllowFragmented))
                {
                    luBlock = lrBlock.muNextBlock;
                    ++luScanIndex;
                    luContiguous = 0;
                    luRunStartIndex = luScanIndex;
                    luRunStartBlock = luBlock;
                }
                else
                {
                    if (++luContiguous == luNumWanted)
                    {
                        *lpuOutRunStartIndex = luRunStartIndex;
                        *lpuOutRunStartBlock = luRunStartBlock;
                        *lpuOutScanIndex = luScanIndex;
                        *lpuOutRunEndBlock = luBlock;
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

    // @ 0x82869C00 - mark luCount already-linked blocks (from luStartBlock, following muNextBlock) as
    // allocated to a child bank: stamp each block's child-bank id and set its allocated status bit.
    void MemoryModule::MarkRangeAsUsed(u8 lu8ChildBankId, u32 luStartBlock, u32 luCount)
    {
        CGS_ASSERT_AT(lu8ChildBankId < 0xFFu, "Invalid bank index", CGS_ARTIST_FILE, 1662);
        u32 luBlock = luStartBlock;
        while (luCount != 0)
        {
            CGS_ASSERT_STREAM_AT(luBlock != MemoryBlock::KU_INVALID_BLOCK, "Can't mark invalid block as allocated\n", CGS_ARTIST_FILE, 1671);
            CGS_ASSERT_STREAM_AT(!mpBlocks[luBlock].mxStatus.IsBitSet(1), "Block is already allocated\n", CGS_ARTIST_FILE, 1672);
            --luCount;
            mpBlocks[luBlock].mu8ChildBank = lu8ChildBankId;
            mpBlocks[luBlock].mxStatus.Clear();
            mpBlocks[luBlock].mxStatus.SetBit(1);
            luBlock = mpBlocks[luBlock].muNextBlock;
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
