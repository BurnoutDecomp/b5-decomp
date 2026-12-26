#include "PPMalloc/EAGeneralAllocator.h"
#include <xtl.h>
#include <new>   // its "bad allocation" stands first in the unit's strings (ARTIST 0x821483F8)
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

// Native PPMalloc engine. ARTIST 82B4D730..82B51848 is authoritative;
// export holes D810, E1E8, F2C8 and 50A28 were read from the image.
// Chunk sizes include the eight-byte boundary tag. Free-list links occupy
// user storage, and the next chunk's prior-size word is usable while allocated.
namespace EA { namespace Allocator {
namespace {
    struct PPMMutex
    {
        RTL_CRITICAL_SECTION mCriticalSection;
        int mnLockCount;
    };
    CGS_STATIC_ASSERT(sizeof(PPMMutex) == 32, "ARTIST PPM mutex size");
    CGS_STATIC_ASSERT(offsetof(PPMMutex, mnLockCount) == 28, "ARTIST PPM lock count");

    PPMMutex* MutexCreate(void* pStorage) // 82B4D758
    {
        PPMMutex* pMutex = static_cast<PPMMutex*>(pStorage);
        if (pMutex)
        {
            pMutex->mnLockCount = 0;
            RtlInitializeCriticalSection(&pMutex->mCriticalSection);
            return pMutex;
        }
        return 0;
    }
    int MutexLock(void* pStorage) // 82B4D7A0
    {
        PPMMutex* pMutex = static_cast<PPMMutex*>(pStorage);
        RtlEnterCriticalSection(&pMutex->mCriticalSection);
        return ++pMutex->mnLockCount;
    }
    int MutexUnlock(void* pStorage) // 82B4D7D8
    {
        PPMMutex* pMutex = static_cast<PPMMutex*>(pStorage);
        const int nCount = --pMutex->mnLockCount;
        RtlLeaveCriticalSection(&pMutex->mCriticalSection);
        return nCount;
    }
}

volatile GeneralAllocator::InitCallbackNode* GeneralAllocator::mpInitCallbackNode = 0;

void GeneralAllocator::_AssertLayout()
{
    CGS_STATIC_ASSERT(sizeof(GeneralAllocator) == 0x518, "ARTIST allocator size");
    CGS_STATIC_ASSERT(sizeof(Chunk) == 16, "ARTIST chunk size");
    CGS_STATIC_ASSERT(sizeof(CoreBlock) == 32, "ARTIST core record size");
    CGS_STATIC_ASSERT(sizeof(BlockInfo) == 24, "ARTIST report block size");
    CGS_STATIC_ASSERT(sizeof(Snapshot) == 60, "ARTIST snapshot header and first block");
    CGS_STATIC_ASSERT(offsetof(Snapshot, mBlockInfo) == 36, "ARTIST snapshot blocks");
    CGS_STATIC_ASSERT(offsetof(BlockInfo, mBlockType) == 20, "ARTIST report block type");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mpTopChunk) == 0x440, "ARTIST top chunk");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mHeadCoreBlock) == 0x448, "ARTIST core head");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mpMallocFailureFunction) == 0x4ac, "ARTIST failure callback");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mpMutex) == 0x4e4, "ARTIST mutex");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mpMutexData) == 0x4e8, "ARTIST mutex storage");
    CGS_STATIC_ASSERT(offsetof(GeneralAllocator, mNotifyInitState) == 0x514, "ARTIST init notification");
}

GeneralAllocator::PPMAutoMutex::PPMAutoMutex(void* pMutex) : mpMutex(pMutex)
{
    if (mpMutex)
        MutexLock(mpMutex);
}
GeneralAllocator::PPMAutoMutex::~PPMAutoMutex()
{
    if (mpMutex)
        MutexUnlock(mpMutex);
}

void GeneralAllocator::TraceFunctionDefault(const char* pMessage, void*)
{
    OutputDebugStringA(pMessage);
}
void GeneralAllocator::AssertionFailureFunctionDefault(const char* pMessage, void*)
{
    OutputDebugStringA(pMessage);
    __debugbreak();
}

GeneralAllocator::GeneralAllocator(void* pInitialCore, size_t nInitialCoreSize,
    bool bShouldFreeInitialCore, bool bShouldTrim,
    unsigned int (*pCoreFreeFunction)(GeneralAllocator*, void*, unsigned int, void*),
    void* pCoreFreeFunctionContext) // 82B4FF58
{
    mbInitialized = false;
    mnMaxFastBinChunkSize = 0;
    memset(mpFastBinArray, 0, sizeof(mpFastBinArray));
    memset(mpBinArray, 0, sizeof(mpBinArray));
    memset(mBinBitmap, 0, sizeof(mBinBitmap));
    mpTopChunk = 0;
    mpLastRemainderChunk = 0;
    memset(&mHeadCoreBlock, 0, sizeof(mHeadCoreBlock));
    mpHighFence = 0;
    mbHighFenceInternallyDisabled = false;
    mbSystemAllocEnabled = true;
    mnCheckChunkReentrancyCount = 0;
    mcTraceFieldDelimiter = 9;
    mcTraceRecordDelimiter = 10;
    mAutoHeapValidationLevel = kHeapValidationLevelNone;
    mnAutoHeapValidationFrequency = 0;
    mnAutoHeapValidationEventCount = 0;
    mbHeapValidationActive = false;
    mnMMapCount = 0;
    mnMMapMallocTotal = 0;
    mnMMapMaxAllowed = 0;
    mnMMapThreshold = 0;
    mbMMapTopDown = false;
    memset(&mHeadMMapChunk, 0, sizeof(mHeadMMapChunk));
    mnMaxMallocFailureCount = 256;
    mpMallocFailureFunction = 0;
    mpMallocFailureFunctionContext = 0;
    mnTrimThreshold = 0;
    mnTopPad = 0;
    mpInitialTopChunk = 0;
    mnPageSize = 4096;
    mnNewCoreSize = 0x1000000;
    mnCoreIncrementSize = 0x400000;
    mbTraceInternalMemory = false;
    mpMutex = 0;
    memset(mpMutexData, 0, sizeof(mpMutexData));
    mnFillFree = 0xdd;
    mnFillDelayedFree = 0xde;
    mnFillNew = 0xcd;
    mnFillGuard = 0xab;
    mnFillUnusedCore = 0xfe;
    mpName = 0;
    mNotifyInitState = 0;
    mpAssertionFailureFunction = AssertionFailureFunctionDefault;
    mpAssertionFailureFunctionContext = this;
    mpTraceFunction = TraceFunctionDefault;
    mpTraceFunctionContext = this;
    Init(pInitialCore, nInitialCoreSize, bShouldFreeInitialCore, bShouldTrim,
         pCoreFreeFunction, pCoreFreeFunctionContext);
}

bool GeneralAllocator::Init(void* pInitialCore, size_t nInitialCoreSize,
    bool bShouldFreeInitialCore, bool bShouldTrim,
    unsigned int (*pCoreFreeFunction)(GeneralAllocator*, void*, unsigned int, void*),
    void* pCoreFreeFunctionContext) // 82B4FA30
{
    if (!mbInitialized)
    {
        mbInitialized = true;
        SetOption(kOptionEnableThreadSafety, 1);
        PPMAutoMutex lock(mpMutex);
        mnMaxFastBinChunkSize = 64;
        memset(mpFastBinArray, 0, sizeof(mpFastBinArray));
        memset(mpBinArray, 0, sizeof(mpBinArray));
        for (int i = 1; i != 128; ++i)
        {
            Chunk* pBin = GetBin(i);
            pBin->mpPrevChunk = pBin;
            pBin->mpNextChunk = pBin;
        }
        memset(mBinBitmap, 0, sizeof(mBinBitmap));
        mpTopChunk = GetInitialTopChunk();
        mpLastRemainderChunk = 0;
        memset(&mHeadCoreBlock, 0, sizeof(mHeadCoreBlock));
        mHeadCoreBlock.mpPrevCoreBlock = &mHeadCoreBlock;
        mHeadCoreBlock.mpNextCoreBlock = &mHeadCoreBlock;
        mpHighFence = 0;
        mbHighFenceInternallyDisabled = false;
        mnMMapCount = 0;
        mnMMapMallocTotal = 0;
        mnMMapMaxAllowed = 0x10000;
        mnMMapThreshold = 0x20000;
        SetMaxFastBinDataSize(64);   // kFastBinDefaultMaxDataSize: chunk size 0x48 | flag, ARTIST 0x82B4FAFC..0x82B4FB3C
        mbMMapTopDown = false;
        memset(&mHeadMMapChunk, 0, sizeof(mHeadMMapChunk));
        mHeadMMapChunk.mpPrevChunk = &mHeadMMapChunk;
        mHeadMMapChunk.mpNextChunk = &mHeadMMapChunk;
        mnTrimThreshold = 0x40000;
        mnTopPad = 0x10000;
        mpInitialTopChunk = reinterpret_cast<char*>(mpTopChunk);
        mnPageSize = 4096;
    }
    if (pInitialCore || nInitialCoreSize)
        AddCore(pInitialCore, nInitialCoreSize, bShouldFreeInitialCore, bShouldTrim,
                pCoreFreeFunction, pCoreFreeFunctionContext);
    if (!mNotifyInitState)
    {
        mNotifyInitState = 1;
        for (const volatile InitCallbackNode* pNode = mpInitCallbackNode; pNode; pNode = pNode->mpNext)
            pNode->mpInitCallbackFunction(this, true, pNode->mpContext);
    }
    return true;
}

void GeneralAllocator::SetOption(int option, int nValue) // 82B4DF60, table 82148460
{
    switch (option)
    {
    case kOptionEnableThreadSafety:
        if (nValue)
        {
            if (!mpMutex)
                mpMutex = MutexCreate(mpMutexData);
        }
        else if (mpMutex)
        {
            MutexLock(mpMutex);
            void* pMutex = mpMutex;
            mpMutex = 0;
            MutexUnlock(pMutex);
        }
        break;
    case kOptionEnableHighAllocation:
        {
            PPMAutoMutex lock(mpMutex);
            if (nValue)
            {
                if (!mbHighFenceInternallyDisabled)
                {
                    if (!mpHighFence)
                        mpHighFence = reinterpret_cast<void*>(1);
                    AdjustHighFence();
                }
            }
            else
                mpHighFence = 0;
        }
        break;
    // The case groups follow the option numbers (the header's enumeration order): ARTIST's jump-table bytes at
    // 0x82148460 (00 19 36 3B 49 5D 74 76 78 7A 7C 81 86, x4 from 0x82B4DFB0) put options 1..13 at ascending
    // addresses 0x82B4DFB0, E014, E088, E09C, E0D4, E124, E180, E188, E190, E198, E1A0, E1B4, E1C8.
    case kOptionEnableSystemAlloc: mbSystemAllocEnabled = nValue != 0; break;
    case kOptionNewCoreSize:
        if (!nValue) mnNewCoreSize = 0x1000000;
        else mnNewCoreSize = AlignUp(static_cast<unsigned int>(nValue) > mnPageSize ? nValue : mnPageSize, mnPageSize);
        break;
    case kOptionCoreIncrementSize:
        if (!nValue) mnCoreIncrementSize = 0x400000;
        else
        {
            // The clamped value is stored (0x82B4E104) before the aligned one (0x82B4E114).
            mnCoreIncrementSize = static_cast<unsigned int>(nValue) > mnPageSize ? nValue : mnPageSize;
            mnCoreIncrementSize = AlignUp(mnCoreIncrementSize, mnPageSize);
            if (mnCoreIncrementSize > mnNewCoreSize) mnCoreIncrementSize = mnNewCoreSize;
        }
        break;
    case kOptionMaxFastBinRequestSize:
        {
            PPMAutoMutex lock(mpMutex);
            ClearFastBins();
            SetMaxFastBinDataSize(static_cast<unsigned int>(nValue));
        }
        break;
    case kOptionTrimThreshold: mnTrimThreshold = nValue; break;
    case kOptionTopPad: mnTopPad = nValue; break;
    case kOptionMMapThreshold: mnMMapThreshold = nValue; break;
    case kOptionMMapMaxAllowed: mnMMapMaxAllowed = nValue; break;
    case kOptionMMapTopDown: mbMMapTopDown = nValue != 0; break;
    case kOptionTraceInternalMemory:
        mbTraceInternalMemory = nValue != 0; break;
    case kOptionMaxMallocFailureCount: mnMaxMallocFailureCount = nValue; break;
    }
}

GeneralAllocator::Chunk* GeneralAllocator::GetBin(int i)
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<char*>(&mpBinArray[2 * i]) - 8);
}
GeneralAllocator::Chunk* GeneralAllocator::GetInitialTopChunk() const
{
    return reinterpret_cast<Chunk*>(const_cast<Chunk**>(mpBinArray));
}
GeneralAllocator::Chunk* GeneralAllocator::GetUnsortedBin() const { return GetInitialTopChunk(); }
unsigned int GeneralAllocator::GetChunkSize(const Chunk* pChunk) { return pChunk->mnSize & 0x7ffffff8; }
GeneralAllocator::Chunk* GeneralAllocator::GetMMapChunk(const Chunk* pMMapListChunk) // ARTIST 82B4D730
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<size_t>(pMMapListChunk) - pMMapListChunk->mnPriorSize);
}

int GeneralAllocator::GetChunkIsInternal(const Chunk* pChunk)
{
    return pChunk->mnSize & 4;
}
int GeneralAllocator::GetChunkIsMMapped(const Chunk* pChunk)
{
    return pChunk->mnSize & 2;
}
int GeneralAllocator::GetPrevChunkIsInUse(const Chunk* pChunk)
{
    return pChunk->mnSize & 1;
}

GeneralAllocator::Chunk* GeneralAllocator::GetChunkAtOffset(const Chunk* pChunk, int nOffset)
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<char*>(const_cast<Chunk*>(pChunk)) + nOffset);
}
int GeneralAllocator::GetChunkIsInUse(const Chunk* pChunk)
{
    return GetChunkAtOffset(pChunk, GetChunkSize(pChunk))->mnSize & 1;
}
GeneralAllocator::Chunk* GeneralAllocator::GetNextChunk(const Chunk* pChunk)
{
    return GetChunkAtOffset(pChunk, GetChunkSize(pChunk));
}
GeneralAllocator::Chunk* GeneralAllocator::GetPrevChunk(const Chunk* pChunk)
{
    return GetChunkAtOffset(pChunk, -static_cast<int>(pChunk->mnPriorSize));
}

GeneralAllocator::Chunk* GeneralAllocator::GetChunkPtrFromDataPtr(const void* pData)
{
    return reinterpret_cast<Chunk*>(static_cast<char*>(const_cast<void*>(pData)) - 8);
}
void* GeneralAllocator::GetDataPtrFromChunkPtr(const Chunk* pChunk)
{
    return reinterpret_cast<char*>(const_cast<Chunk*>(pChunk)) + 8;
}
unsigned int GeneralAllocator::GetChunkSizeFromDataSize(unsigned int nDataSize)
{
    const unsigned int nSize = nDataSize + 11;
    return nSize > 16 ? nSize & ~7u : 16;
}
size_t GeneralAllocator::AlignUp(size_t nValue, size_t nAlignment)
{
    return (nValue + nAlignment - 1) & ~(nAlignment - 1);
}
void GeneralAllocator::UnlinkChunk(const Chunk* pChunk)
{
    pChunk->mpPrevChunk->mpNextChunk = pChunk->mpNextChunk;
    pChunk->mpNextChunk->mpPrevChunk = pChunk->mpPrevChunk;
}
void GeneralAllocator::LinkChunk(Chunk* pChunk, Chunk* pChunkPrev, Chunk* pChunkNext)
{
    pChunk->mpPrevChunk = pChunkPrev;
    pChunk->mpNextChunk = pChunkNext;
    pChunkPrev->mpNextChunk = pChunk;   // prev's link before next's (ARTIST TrimCore 0x82B4F18C/190;
    pChunkNext->mpPrevChunk = pChunk;   // the PPMalloc LinkChunk order)
}
int GeneralAllocator::GetFastBinChunksExist() const { return mnMaxFastBinChunkSize & 1; }
// Inline in the SDK (no out-of-line copy in ARTIST): the flag bit is kept, the size is clamped to kFastBinMaxDataSize
// (80) and stored as its chunk size (SetOption 0x82B4E138..0x82B4E178).
void GeneralAllocator::SetMaxFastBinDataSize(unsigned int nSize)
{
    const unsigned int nExistingFlags = (mnMaxFastBinChunkSize & 1);
    if (nSize)
    {
        if (nSize > 80)
            nSize = 80;
        mnMaxFastBinChunkSize = GetChunkSizeFromDataSize(nSize) | nExistingFlags;
    }
    else
        mnMaxFastBinChunkSize = nExistingFlags;
}
int GeneralAllocator::GetLargeBinIndexFromChunkSize(unsigned int nSize) // 82B4D810, static
{
    if ((nSize >> 6) <= 32) return 56 + (nSize >> 6);
    if ((nSize >> 9) <= 20) return 91 + (nSize >> 9);
    if ((nSize >> 12) <= 10) return 110 + (nSize >> 12);
    if ((nSize >> 15) <= 4) return 119 + (nSize >> 15);
    if ((nSize >> 18) <= 2) return 124 + (nSize >> 18);
    return 126;
}
void GeneralAllocator::AdjustHighFence()
{
    if (mpHighFence && mpTopChunk)
        mpHighFence = reinterpret_cast<char*>(mpTopChunk) + ((mpTopChunk->mnSize >> 1) & 0x3ffffffc);
}
void GeneralAllocator::SetNewTopChunk(Chunk* pChunk, bool bChunkIsNew) // 82B4D948
{
    Chunk* pOldTop = mpTopChunk;
    mpTopChunk = pChunk;
    pChunk->mpNextChunk = pChunk;
    mpTopChunk->mpPrevChunk = mpTopChunk->mpNextChunk;
    if (pOldTop != GetInitialTopChunk() && bChunkIsNew)
    {
        Chunk* pUnsortedBin = GetUnsortedBin();
        LinkChunk(pOldTop, pUnsortedBin, pUnsortedBin->mpNextChunk);
    }
    if (!mbHighFenceInternallyDisabled)
        AdjustHighFence();
}
void GeneralAllocator::LinkCoreBlock(CoreBlock* pCoreBlock, CoreBlock* pCoreBlockPrev)
{
    pCoreBlock->mpNextCoreBlock = pCoreBlockPrev;
    pCoreBlock->mpPrevCoreBlock = pCoreBlockPrev->mpPrevCoreBlock;
    pCoreBlockPrev->mpPrevCoreBlock = pCoreBlock;
    pCoreBlock->mpPrevCoreBlock->mpNextCoreBlock = pCoreBlock;
}
void GeneralAllocator::UnlinkCoreBlock(CoreBlock* pCoreBlock) // 82B4DE08
{
    pCoreBlock->mpPrevCoreBlock->mpNextCoreBlock = pCoreBlock->mpNextCoreBlock;
    pCoreBlock->mpNextCoreBlock->mpPrevCoreBlock = pCoreBlock->mpPrevCoreBlock;
}
GeneralAllocator::Chunk* GeneralAllocator::MakeChunkFromCore(void* pCore, size_t nCoreSize, int nFlags)
{
    Chunk* pChunk = reinterpret_cast<Chunk*>(pCore);
    pChunk->mnPriorSize = 0;
    pChunk->mnSize = nCoreSize | nFlags;
    const unsigned int nSize = ((GetChunkSize(pChunk) - 9) & ~7u);
    pChunk->mnSize = (pChunk->mnSize & 0x80000007) | nSize;
    Chunk* pFence = GetChunkAtOffset(pChunk, nSize);
    pFence->mnPriorSize = nSize;
    pFence->mnSize = 8;
    Chunk* pSecondFence = GetChunkAtOffset(pFence, 8);
    pSecondFence->mnPriorSize = 8;
    pSecondFence->mnSize = 9;
    return pChunk;
}
bool GeneralAllocator::AddCore(void* pCore, size_t nSize, bool bShouldFree, bool bShouldTrim,
    unsigned int (*pCoreFreeFunction)(GeneralAllocator*, void*, unsigned int, void*), void* pContext) // 82B4F800
{
    PPMAutoMutex lock(mpMutex);
    if (pCore)
    {
        if (nSize >= 64)
        {
            if (nSize % mnPageSize) nSize &= ~(mnPageSize - 1);
            if (nSize & 15) nSize &= ~15u;
            CoreBlock* pBlock = static_cast<CoreBlock*>(pCore);
            pBlock->mnSize = nSize;
            pBlock->mnReservedSize = nSize;
            pBlock->mbShouldFree = bShouldFree;
            pBlock->mbShouldFreeOnShutdown = bShouldFree;
            pBlock->mbShouldTrim = bShouldTrim;
            pBlock->mpCoreFreeFunction = pCoreFreeFunction;
            pBlock->mpCore = reinterpret_cast<char*>(AlignUp(reinterpret_cast<size_t>(pBlock) + sizeof(CoreBlock), 8));
            pBlock->mbMMappedMemory = false;
            pBlock->mpCoreFreeFunctionContext = pContext;
            LinkCoreBlock(pBlock, &mHeadCoreBlock);
            Chunk* pChunk = MakeChunkFromCore(pBlock->mpCore,
                reinterpret_cast<char*>(pBlock) + nSize - pBlock->mpCore, 1);
            SetNewTopChunk(pChunk, mpTopChunk != GetInitialTopChunk());
            return true;
        }
    }
    else if (nSize)
    {
        Chunk* pChunk = AddCoreInternal(AlignUp(nSize, mnPageSize));
        if (pChunk)
        {
            SetNewTopChunk(pChunk, true);
            return true;
        }
    }
    return false;
}

void* GeneralAllocator::MMapAllocInternal(size_t nSize, size_t* pSize) // 82B4DE98
{
    DWORD nAllocationType = MEM_RESERVE | MEM_COMMIT;
    if (mbMMapTopDown)
        nAllocationType |= MEM_TOP_DOWN;
    void* pCore = VirtualAlloc(0, nSize, nAllocationType, PAGE_READWRITE);
    if (pCore && pSize) *pSize = nSize;
    return pCore;
}
GeneralAllocator::Chunk* GeneralAllocator::AddCoreInternal(size_t nMinSize) // 82B4EF08
{
    int nFlags = 1;
    const size_t nMinimum = AlignUp(nMinSize, mnPageSize);
    size_t nSize = nMinimum;
    if (nSize < mnNewCoreSize) nSize = AlignUp(mnNewCoreSize, mnPageSize);
    const size_t nReserved = nSize;
    void* pCore = malloc(nSize); // Original XDK CRT core acquisition, not the allocation engine.
    // ARTIST's retry loop (0x82B4EF68..0x82B4EF84): shrink by a quarter, stop below the minimum, retry while the
    // allocation fails; the test after the loop (0x82B4EF88, cr6) is a separate `if` from the first (cr0, 0x82B4EF60).
    while (!pCore)
    {
        nSize = (3 * nSize) >> 2;
        if (nSize < nMinimum) break;
        pCore = malloc(nSize);
    }
    if (!pCore)
    {
        nSize = nReserved;
        pCore = MMapAllocInternal(nReserved, &nSize);
        if (!pCore) return 0;
        nFlags = 3;
    }
    CoreBlock* pBlock = static_cast<CoreBlock*>(pCore);
    pBlock->mnSize = nSize;
    pBlock->mnReservedSize = nSize;
    pBlock->mbMMappedMemory = (nFlags & 2) != 0;
    pBlock->mpCore = reinterpret_cast<char*>(AlignUp(reinterpret_cast<size_t>(pBlock) + sizeof(CoreBlock), 8));
    pBlock->mbShouldFreeOnShutdown = true;
    pBlock->mpCoreFreeFunction = 0;
    pBlock->mpCoreFreeFunctionContext = 0;
    pBlock->mbShouldFree = mHeadCoreBlock.mpNextCoreBlock != &mHeadCoreBlock;
    pBlock->mbShouldTrim = pBlock->mbShouldFree;
    LinkCoreBlock(pBlock, &mHeadCoreBlock);
    if (mpHighFence && mHeadCoreBlock.mpNextCoreBlock != mHeadCoreBlock.mpPrevCoreBlock)
    {
        mpHighFence = 0;
        mbHighFenceInternallyDisabled = true;
    }
    return MakeChunkFromCore(pBlock->mpCore, reinterpret_cast<char*>(pBlock) + nSize - pBlock->mpCore, nFlags);
}
GeneralAllocator::Chunk* GeneralAllocator::ExtendCoreInternal(size_t nMinSize) // 82B4F9A8
{
    Chunk* pChunk = AddCoreInternal(nMinSize);
    if (pChunk)
    {
        SetNewTopChunk(pChunk, true);
        const unsigned int nSize = GetChunkSize(pChunk);
        if (nSize > nMinSize)
        {
            Chunk* pRemainder = GetChunkAtOffset(pChunk, nMinSize);
            const unsigned int nRemainderSize = nSize - nMinSize;
            pChunk->mnSize = nMinSize | 1;
            pRemainder->mnPriorSize = nMinSize;
            pRemainder->mnSize = nRemainderSize;
            GetChunkAtOffset(pRemainder, nRemainderSize)->mnPriorSize = nRemainderSize;
            SetNewTopChunk(pRemainder, false);
        }
    }
    return pChunk;
}
bool GeneralAllocator::FreeCore(CoreBlock* pCoreBlock, bool bShouldFreeCoreBlock) // 82B4DE28
{
    bool bResult = false;
    if (pCoreBlock->mbShouldFree || (bShouldFreeCoreBlock && pCoreBlock->mbShouldFreeOnShutdown))
    {
        if (pCoreBlock->mpCoreFreeFunction)
            pCoreBlock->mpCoreFreeFunction(this, pCoreBlock, pCoreBlock->mnSize, pCoreBlock->mpCoreFreeFunctionContext);
        else
            free(pCoreBlock);
        bResult = true;
    }
    return bResult;
}
void* GeneralAllocator::MMapMalloc(size_t nSize) // 82B4F1E8
{
    const size_t nPageSizeMask = mnPageSize - 1;
    size_t       nMMapSize     = (nPageSizeMask + nSize + 31) & ~nPageSizeMask;

    if (nMMapSize >= nSize)
    {
        void* pMMap = MMapAllocInternal(nMMapSize, &nMMapSize);

        if (pMMap)
        {
            ++mnMMapCount;
            mnMMapMallocTotal += nMMapSize;

            unsigned int nChunkSize = nMMapSize - 16;
            Chunk*       pChunk;
            unsigned int nField;
            unsigned int nOffset = reinterpret_cast<size_t>(pMMap) & 7;
            if (nOffset)
            {
                nOffset = 8 - nOffset;
                nChunkSize -= nOffset;
                pChunk = reinterpret_cast<Chunk*>(static_cast<char*>(pMMap) + nOffset);
                nField = (nChunkSize - nOffset) | 2;
            }
            else
            {
                nOffset = 0;
                pChunk = static_cast<Chunk*>(pMMap);
                nField = nChunkSize | 2;
            }
            pChunk->mnSize = nField;
            pChunk->mnPriorSize = nOffset;

            Chunk* pList = GetChunkAtOffset(pChunk, nChunkSize);
            pList->mnPriorSize = nChunkSize;
            pList->mnSize = 19;
            LinkChunk(pList, &mHeadMMapChunk, mHeadMMapChunk.mpNextChunk);
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }

    return 0;
}

GeneralAllocator::CoreBlock* GeneralAllocator::FindCoreBlockForAddress(const void* pAddress) const
{
    for (CoreBlock* pBlock = mHeadCoreBlock.mpPrevCoreBlock; pBlock != &mHeadCoreBlock; pBlock = pBlock->mpPrevCoreBlock)
        if (reinterpret_cast<size_t>(pAddress) >= reinterpret_cast<size_t>(pBlock) &&
            reinterpret_cast<size_t>(pAddress) < reinterpret_cast<size_t>(pBlock) + pBlock->mnSize)
            return pBlock;
    return 0;
}
bool GeneralAllocator::GetChunkIsListHead(const Chunk* pChunk) const
{
    return pChunk->mpPrevChunk == pChunk && pChunk->mpNextChunk == pChunk;
}
bool GeneralAllocator::GetChunkIsFenceChunk(const Chunk* pChunk) const // 82B4E1E8
{
    if ((pChunk->mnSize & 0x7ffffff8) < 16)
    {
        const CoreBlock* pBlock = FindCoreBlockForAddress(pChunk);
        if (pBlock && reinterpret_cast<size_t>(pChunk) >= reinterpret_cast<size_t>(pBlock) + pBlock->mnSize - 16)
            return true;
    }
    return false;
}
GeneralAllocator::Chunk* GeneralAllocator::FindAndSetNewTopChunk() // 82B4D878
{
    Chunk* pBest = GetInitialTopChunk();
    unsigned int nLargest = 0;
    for (CoreBlock* pBlock = mHeadCoreBlock.mpPrevCoreBlock; pBlock != &mHeadCoreBlock; pBlock = pBlock->mpPrevCoreBlock)
    {
        Chunk* pFence = reinterpret_cast<Chunk*>(reinterpret_cast<char*>(pBlock) + pBlock->mnSize - 16);
        for (Chunk* pChunk = reinterpret_cast<Chunk*>(pBlock->mpCore); pChunk < pFence; )
        {
            Chunk* const pNext = GetChunkAtOffset(pChunk, GetChunkSize(pChunk));
            if (!GetChunkIsInUse(pChunk))
            {
                const unsigned int nSize = GetChunkSize(pChunk);
                if (nSize > 0x2000 || pNext == pFence)
                {
                    pBest = pChunk;
                    goto found;
                }
                if (nSize > nLargest)
                {
                    pBest = pChunk;
                    nLargest = nSize;
                }
            }
            pChunk = pNext;
        }
    }
found:
    if (pBest != GetInitialTopChunk())
    {
        UnlinkChunk(pBest);
        pBest->mpNextChunk = pBest;
        pBest->mpPrevChunk = pBest;
    }
    mpTopChunk = pBest;
    return pBest;
}
size_t GeneralAllocator::TrimCore(size_t) // 82B4F0A0: padding argument unused on X360
{
    PPMAutoMutex lock(mpMutex);
    size_t nFreed = 0;
    CoreBlock* pBlock = mHeadCoreBlock.mpPrevCoreBlock;
    while (pBlock != &mHeadCoreBlock)
    {
        if (pBlock->mbShouldFree)
        {
            Chunk* pFence = reinterpret_cast<Chunk*>(reinterpret_cast<char*>(pBlock) + pBlock->mnSize - 16);
            if (!(pFence->mnSize & 1))
            {
                Chunk* pChunk = GetChunkAtOffset(pFence, -static_cast<int>(pFence->mnPriorSize));
                if (reinterpret_cast<char*>(pChunk) < pBlock->mpCore + 16)
                {
                    Chunk* pPrev = pChunk->mpPrevChunk;
                    Chunk* pNext = pChunk->mpNextChunk;
                    CoreBlock* pOldBlock = pBlock;
                    UnlinkChunk(pChunk);
                    pBlock = pBlock->mpNextCoreBlock;
                    UnlinkCoreBlock(pOldBlock);
                    const unsigned int nSize = pOldBlock->mnSize;
                    if (FreeCore(pOldBlock, false))
                    {
                        nFreed += nSize;
                        if (pChunk == mpTopChunk)
                        {
                            mpTopChunk = GetInitialTopChunk();
                            FindAndSetNewTopChunk();
                        }
                    }
                    else
                    {
                        LinkChunk(pChunk, pPrev, pNext);
                        LinkCoreBlock(pOldBlock, pBlock);
                        pBlock = pOldBlock;
                    }
                }
            }
        }
        pBlock = pBlock->mpPrevCoreBlock;
    }
    return nFreed;
}

void GeneralAllocator::FreeInternal(void* pData) // 82B4F5D8
{
    if (!pData) return;
    Chunk* pChunk = GetChunkPtrFromDataPtr(pData);
    unsigned int nSize = GetChunkSize(pChunk);
    if (nSize <= mnMaxFastBinChunkSize && (!mpHighFence || pChunk < mpHighFence))
    {
        const unsigned int nIndex = (nSize >> 3) - 2;
        mnMaxFastBinChunkSize |= 1;
        pChunk->mpNextChunk = mpFastBinArray[nIndex];
        pChunk->mnSize |= 0x80000004;
        mpFastBinArray[nIndex] = pChunk;
        return;
    }
    Chunk* pNext = GetChunkAtOffset(pChunk, nSize);
    if (pChunk->mnSize & 2)
    {
        void* pCore = reinterpret_cast<char*>(pChunk) - pChunk->mnPriorSize;
        unsigned int nCoreSize = pChunk->mnPriorSize + nSize;
        UnlinkChunk(pNext);
        --mnMMapCount;
        mnMMapMallocTotal -= nCoreSize + 16;
        VirtualFree(pCore, 0, MEM_RELEASE);
        return;
    }
    const unsigned int nNextSize = GetChunkSize(pNext);
    if (!(pChunk->mnSize & 1))
    {
        nSize += pChunk->mnPriorSize;
        pChunk = GetChunkAtOffset(pChunk, -static_cast<int>(pChunk->mnPriorSize));
        pChunk->mnSize = nSize | 1;
        pNext->mnPriorSize = nSize;
        UnlinkChunk(pChunk);
    }
    if (GetChunkAtOffset(pNext, nNextSize)->mnSize & 1)
    {
        pNext->mnPriorSize = nSize;
        pNext->mnSize &= ~1u;
    }
    else
    {
        nSize += nNextSize;
        UnlinkChunk(pNext);
        pChunk->mnSize = nSize | 1;
        GetChunkAtOffset(pChunk, nSize)->mnPriorSize = nSize;
    }
    if (pChunk == mpTopChunk || pNext == mpTopChunk)
    {
        mpTopChunk = pChunk;
        pChunk->mpNextChunk = pChunk;
        pChunk->mpPrevChunk = pChunk;
        pChunk->mnSize = nSize | 1;
        GetChunkAtOffset(pChunk, nSize)->mnPriorSize = nSize;
        AdjustHighFence();
    }
    else
        LinkChunk(pChunk, GetUnsortedBin(), GetUnsortedBin()->mpNextChunk);
    if (nSize >= 0x10000 && GetChunkIsFenceChunk(GetChunkAtOffset(pChunk, nSize)) && nSize >= mnTrimThreshold)
        TrimCore(mnTopPad);
}
void GeneralAllocator::Free(void* pData) // 82B4FC08
{
    PPMAutoMutex lock(mpMutex);
    FreeInternal(pData);
}
void GeneralAllocator::ClearFastBins() // 82B4FC70
{
    if (mnMaxFastBinChunkSize)
    {
        Chunk** const ppLast = mpFastBinArray + ((mnMaxFastBinChunkSize >> 3) - 2);
        Chunk* const pUnsorted = GetUnsortedBin();
        Chunk** ppBin = mpFastBinArray;
        do
        {
            Chunk* pChunk = *ppBin;
            if (pChunk)
            {
                *ppBin = 0;
                do
                {
                    Chunk* pNextFast = pChunk->mpNextChunk;
                    pChunk->mnSize &= 0x7ffffffb;
                    unsigned int nSize = GetChunkSize(pChunk);
                    Chunk* pNext = GetChunkAtOffset(pChunk, nSize);
                    unsigned int nNextSize = GetChunkSize(pNext);
                    if (!(pChunk->mnSize & 1))
                    {
                        nSize += pChunk->mnPriorSize;
                        pChunk = GetChunkAtOffset(pChunk, -static_cast<int>(pChunk->mnPriorSize));
                        pChunk->mnSize = nSize | 1;
                        pNext->mnPriorSize = nSize;
                        UnlinkChunk(pChunk);
                    }
                    if (GetChunkAtOffset(pNext, nNextSize)->mnSize & 1)
                    {
                        pNext->mnPriorSize = nSize;
                        pNext->mnSize &= ~1u;
                    }
                    else
                    {
                        nSize += nNextSize;
                        UnlinkChunk(pNext);
                        pChunk->mnSize = nSize | 1;
                        GetChunkAtOffset(pChunk, nSize)->mnPriorSize = nSize;
                    }
                    if (pChunk == mpTopChunk || pNext == mpTopChunk)
                    {
                        mpTopChunk = pChunk;
                        pChunk->mpNextChunk = pChunk;
                        pChunk->mpPrevChunk = pChunk;
                        pChunk->mnSize = nSize | 1;
                        GetChunkAtOffset(pChunk, nSize)->mnPriorSize = nSize;
                        AdjustHighFence();
                    }
                    else
                        LinkChunk(pChunk, pUnsorted, pUnsorted->mpNextChunk);
                    pChunk = pNextFast;
                } while (pChunk);
            }
        } while (ppBin++ != ppLast);
        mnMaxFastBinChunkSize &= ~1u;
    }
    else
        Init(0, 0, true, false, 0, 0);
}

bool GeneralAllocator::Shutdown() // 82B500F8
{
    if (mNotifyInitState == 1)
    {
        mNotifyInitState = 0;
        for (const volatile InitCallbackNode* pNode = mpInitCallbackNode; pNode; pNode = pNode->mpNext)
            pNode->mpInitCallbackFunction(this, false, pNode->mpContext);
    }
    if (mpMutex) MutexLock(mpMutex);
    if (mbInitialized)
    {
        mbInitialized = false;
        if (GetFastBinChunksExist()) ClearFastBins();
        while (mHeadMMapChunk.mpNextChunk != &mHeadMMapChunk)
        {
            Chunk* pList = mHeadMMapChunk.mpNextChunk;
            FreeInternal(GetDataPtrFromChunkPtr(GetMMapChunk(pList)));
        }
        while (mHeadCoreBlock.mpNextCoreBlock != &mHeadCoreBlock)
        {
            CoreBlock* pCore = mHeadCoreBlock.mpNextCoreBlock;
            UnlinkCoreBlock(pCore);
            FreeCore(pCore, true);
        }
        mpTopChunk = GetInitialTopChunk();
        mpHighFence = 0;
        mbHighFenceInternallyDisabled = false;
    }
    if (mpMutex)
    {
        void* pMutex = mpMutex;
        mpMutex = 0;
        MutexUnlock(pMutex);
        // RtlDeleteCriticalSection is a no-op in the actual XDK.
        RtlDeleteCriticalSection(&static_cast<PPMMutex*>(pMutex)->mCriticalSection);
    }
    return true;
}
GeneralAllocator::~GeneralAllocator() { Shutdown(); }

void* GeneralAllocator::MallocInternal(size_t nSize, int nAllocationFlags) // 82B502C0
{
    unsigned int nFlags = nAllocationFlags;
    unsigned int nFailureCount = 0;
    const unsigned int nPaddedSize = nSize + 11;
    unsigned int nChunkSize;
    int nBinIndex;
    bool bHigh;
    Chunk* pChunk;
    Chunk* pBin;
    Chunk* pUnsorted = GetUnsortedBin();
    unsigned int nSizeAvailable;
    unsigned int nRemainderSize;
    bool bSetLastRemainder;

    if (nFlags & 8)
        return MMapMalloc(nSize);
retry:
    nChunkSize = nPaddedSize > 16 ? nPaddedSize & ~7u : 16;
    if (nChunkSize <= mnMaxFastBinChunkSize)
    {
        const unsigned int nFastIndex = (nChunkSize >> 3) - 2;
        pChunk = mpFastBinArray[nFastIndex];
        if (pChunk)
        {
            mpFastBinArray[nFastIndex] = pChunk->mpNextChunk;
            pChunk->mnSize &= 0x7ffffffb;
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }
    bHigh = (nFlags & 1) != 0;
    if (nChunkSize < 0x200)
    {
        nBinIndex = nChunkSize >> 3;
        pBin = GetBin(nBinIndex);
        pChunk = pBin->mpPrevChunk;
        if (pChunk != pBin && (!mpHighFence ||
            (bHigh ? reinterpret_cast<size_t>(pChunk) + nChunkSize >= reinterpret_cast<size_t>(mpHighFence)
                   : reinterpret_cast<size_t>(pChunk) < reinterpret_cast<size_t>(mpHighFence))))
        {
            GetChunkAtOffset(pChunk, nChunkSize)->mnSize |= 1;
            UnlinkChunk(pChunk);
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }
    else
    {
        nBinIndex = GetLargeBinIndexFromChunkSize(nChunkSize);
        if (GetFastBinChunksExist()) ClearFastBins();
    }
scan_unsorted:
    while ((pChunk = pUnsorted->mpPrevChunk) != pUnsorted)
    {
        nSizeAvailable = GetChunkSize(pChunk);
        Chunk* pPrev = pChunk->mpPrevChunk;
        const bool bMatches = !mpHighFence ||
            (bHigh ? reinterpret_cast<size_t>(pChunk) + nSizeAvailable >= reinterpret_cast<size_t>(mpHighFence)
                   : reinterpret_cast<size_t>(pChunk) < reinterpret_cast<size_t>(mpHighFence));
        if (nChunkSize < 0x200 && pChunk == mpLastRemainderChunk && pPrev == pUnsorted &&
            nSizeAvailable > nChunkSize + 16 && bMatches)
        {
            Chunk* pRemainder = GetChunkAtOffset(pChunk, nChunkSize);
            const unsigned int nRemaining = nSizeAvailable - nChunkSize;
            pUnsorted->mpNextChunk = pRemainder;
            pUnsorted->mpPrevChunk = pRemainder;
            mpLastRemainderChunk = pRemainder;
            pRemainder->mpNextChunk = pUnsorted;
            pRemainder->mpPrevChunk = pUnsorted;
            pChunk->mnSize = nChunkSize | 1;
            pRemainder->mnSize = nRemaining | 1;
            GetChunkAtOffset(pRemainder, nRemaining)->mnPriorSize = nRemaining;
            return GetDataPtrFromChunkPtr(pChunk);
        }
        pUnsorted->mpPrevChunk = pPrev;
        pPrev->mpNextChunk = pUnsorted;
        if (nSizeAvailable == nChunkSize && bMatches)
        {
            GetChunkAtOffset(pChunk, nSizeAvailable)->mnSize |= 1;
            return GetDataPtrFromChunkPtr(pChunk);
        }
        const int nIndex = nSizeAvailable < 0x200 ? nSizeAvailable >> 3 : GetLargeBinIndexFromChunkSize(nSizeAvailable);
        Chunk* pBefore = GetBin(nIndex);
        Chunk* pAfter = pBefore->mpNextChunk;
        if (nSizeAvailable >= 0x200 && pBefore != pAfter)
        {
            if (nSizeAvailable >= pBefore->mpPrevChunk->mnSize)
            {
                while (nSizeAvailable < GetChunkSize(pAfter)) pAfter = pAfter->mpNextChunk;
                pBefore = pAfter->mpPrevChunk;
            }
            else
            {
                pAfter = pBefore;
                pBefore = pBefore->mpPrevChunk;
            }
        }
        mBinBitmap[nIndex >> 5] |= 1u << (nIndex & 31);
        LinkChunk(pChunk, pBefore, pAfter);
    }
    if (nChunkSize >= 0x200)
    {
        pBin = GetBin(nBinIndex);
        for (pChunk = pBin->mpPrevChunk; pChunk != pBin; pChunk = pChunk->mpPrevChunk)
        {
            nSizeAvailable = GetChunkSize(pChunk);
            if (nSizeAvailable >= nChunkSize && (!mpHighFence ||
                (bHigh ? reinterpret_cast<size_t>(pChunk) + nSizeAvailable >= reinterpret_cast<size_t>(mpHighFence)
                       : reinterpret_cast<size_t>(pChunk) < reinterpret_cast<size_t>(mpHighFence))))
            {
                bSetLastRemainder = false;
                goto use_chunk;
            }
        }
    }
    {
        unsigned int nWordIndex = (nBinIndex + 1) >> 5;
        unsigned int nBit = 1u << ((nBinIndex + 1) & 31);
        unsigned int nMap = mBinBitmap[nWordIndex];
        pBin = GetBin(nBinIndex + 1);
        for (;;)
        {
            if (nBit > nMap || !nBit)
            {
                do
                {
                    if (++nWordIndex >= 4) goto use_top;
                    nMap = mBinBitmap[nWordIndex];
                } while (!nMap);
                nBit = 1;
                pBin = GetBin(nWordIndex << 5);
            }
            while (!(nBit & nMap))
            {
                nBit <<= 1;
                pBin = GetChunkAtOffset(pBin, 8);
            }
            pChunk = pBin->mpPrevChunk;
            if (pChunk == pBin)
            {
                nMap &= ~nBit;
                mBinBitmap[nWordIndex] = nMap;
                pBin = GetChunkAtOffset(pBin, 8);
                nBit <<= 1;
                continue;
            }
            nSizeAvailable = GetChunkSize(pChunk);
            if (mpHighFence)
            {
                do
                {
                    if (bHigh ? reinterpret_cast<size_t>(pChunk) + nSizeAvailable >= reinterpret_cast<size_t>(mpHighFence)
                              : reinterpret_cast<size_t>(pChunk) < reinterpret_cast<size_t>(mpHighFence)) break;
                    pChunk = pChunk->mpPrevChunk;
                    nSizeAvailable = GetChunkSize(pChunk);
                } while (pChunk != pBin);
                if (pChunk == pBin)
                {
                    pBin = GetChunkAtOffset(pBin, 8);
                    nBit <<= 1;
                    continue;
                }
            }
            bSetLastRemainder = nChunkSize < 0x200;
            goto use_chunk;
        }
    }
use_top:
    pChunk = mpTopChunk;
    nSizeAvailable = GetChunkSize(pChunk);
    if (nSizeAvailable >= nChunkSize + 16)
    {
        Chunk* pNewTop;
        if (mpHighFence && bHigh)
        {
            pNewTop = pChunk;
            pChunk = GetChunkAtOffset(pChunk, nSizeAvailable - nChunkSize);
            if (reinterpret_cast<size_t>(pChunk) & 7)
            {
                pChunk = reinterpret_cast<Chunk*>(reinterpret_cast<size_t>(pChunk) & ~7u);
                nRemainderSize = reinterpret_cast<char*>(pChunk) - reinterpret_cast<char*>(pNewTop);
                nChunkSize = nSizeAvailable - nRemainderSize;
            }
            else nRemainderSize = nSizeAvailable - nChunkSize;
            pChunk->mnSize = nChunkSize;
            Chunk* pNext = GetChunkAtOffset(pChunk, nChunkSize);
            pNext->mnPriorSize = nChunkSize;
            pNext->mnSize |= 1;
        }
        else
        {
            nRemainderSize = nSizeAvailable - nChunkSize;
            pNewTop = GetChunkAtOffset(pChunk, nChunkSize);
            pChunk->mnSize = nChunkSize | 1;
            pNewTop->mnSize = nRemainderSize | 1;
        }
        mpTopChunk = pNewTop;
        pNewTop->mpNextChunk = pNewTop;
        pNewTop->mpPrevChunk = pNewTop;
        pNewTop->mnSize = nRemainderSize | 1;
        GetChunkAtOffset(pNewTop, nRemainderSize)->mnPriorSize = nRemainderSize;
        AdjustHighFence();
        return GetDataPtrFromChunkPtr(pChunk);
    }
    if (GetFastBinChunksExist())
    {
        ClearFastBins();
        nBinIndex = nChunkSize >> 3;
        goto scan_unsorted;
    }
    if (mbSystemAllocEnabled && nChunkSize >= mnMMapThreshold && mnMMapCount < mnMMapMaxAllowed)
    {
        void* pData = MMapMalloc(nSize);
        if (pData) return pData;
    }
    if (mpHighFence && !(nFlags & 0x40000000))
    {
        nFlags |= 0x40000000;
        if (bHigh) nFlags &= ~3u;
        else nFlags |= 1;
        nFailureCount = 0;
        goto retry;
    }
    if (mbSystemAllocEnabled)
    {
        pChunk = ExtendCoreInternal(nChunkSize);
        if (pChunk)
        {
            GetChunkAtOffset(pChunk, GetChunkSize(pChunk))->mnSize |= 1;
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }
    if (mpMallocFailureFunction && ++nFailureCount < mnMaxMallocFailureCount)
    {
        // ARTIST releases every recursive acquisition before calling user code.
        // The callback path requires the native mutex, as does the original.
        int nLockCount = static_cast<PPMMutex*>(mpMutex)->mnLockCount;
        for (int i = 0; i < nLockCount; ++i) MutexUnlock(mpMutex);
        const bool bRetry = mpMallocFailureFunction(this, nSize, nSize + 64, mpMallocFailureFunctionContext);
        for (int i = 0; i < nLockCount; ++i) MutexLock(mpMutex);
        if (bRetry) goto retry;
    }
    return 0;
use_chunk:
    nRemainderSize = nSizeAvailable - nChunkSize;
    UnlinkChunk(pChunk);
    if (nRemainderSize < 16)
        GetChunkAtOffset(pChunk, nSizeAvailable)->mnSize |= 1;
    else
    {
        Chunk* pRemainder = GetChunkAtOffset(pChunk, nChunkSize);
        pUnsorted->mpNextChunk = pRemainder;
        pUnsorted->mpPrevChunk = pRemainder;
        pRemainder->mpNextChunk = pUnsorted;
        pRemainder->mpPrevChunk = pUnsorted;
        if (bSetLastRemainder) mpLastRemainderChunk = pRemainder;
        pChunk->mnSize = nChunkSize | 1;
        pRemainder->mnSize = nRemainderSize | 1;
        GetChunkAtOffset(pRemainder, nRemainderSize)->mnPriorSize = nRemainderSize;
    }
    return GetDataPtrFromChunkPtr(pChunk);
}

void* GeneralAllocator::MallocAlignedInternal(size_t nSize, size_t nAlignment,
    size_t nAlignmentOffset, int nAllocationFlags) // 82B50A28, raw image
{
    if (nAlignment <= 8 && !nAlignmentOffset)
        return MallocInternal(nSize, nAllocationFlags);
    if (nAlignment < 16) nAlignment = 16;
    if (nAlignment & (nAlignment - 1))
    {
        unsigned int nMask = nAlignment - 1;
        nMask |= nMask >> 1;
        nMask |= nMask >> 2;
        nMask |= nMask >> 4;
        nMask |= nMask >> 8;
        nMask |= nMask >> 16;
        nAlignment = nMask + 1;
    }
    if (nAlignmentOffset & 7) nAlignmentOffset = (nAlignmentOffset + 7) & ~7u;
    const unsigned int nChunkSize = GetChunkSizeFromDataSize(nSize);
    if (nAllocationFlags & 4)
    {
        Chunk* pHead = GetUnsortedBin();
        for (int nPass = 0; nPass != 2; ++nPass)
        {
            for (Chunk* pChunk = pHead->mpNextChunk; pChunk != pHead; pChunk = pChunk->mpNextChunk)
                if (GetChunkSize(pChunk) == nChunkSize && (!nAlignment ||
                    !((reinterpret_cast<size_t>(pChunk) + nAlignmentOffset + 8) & (nAlignment - 1))))
                {
                    GetChunkAtOffset(pChunk, nChunkSize)->mnSize |= 1;
                    UnlinkChunk(pChunk);
                    return GetDataPtrFromChunkPtr(pChunk);
                }
            const int nIndex = nChunkSize < 0x200 ? nChunkSize >> 3 : GetLargeBinIndexFromChunkSize(nChunkSize);
            // The original second scan starts at this stored pointer, rather
            // than the usual GetBin(nIndex) sentinel (82B50B58..82B50B64).
            pHead = mpBinArray[nIndex];
        }
    }
    void* pData = MallocInternal(nChunkSize + nAlignment + nAlignmentOffset + 16, nAllocationFlags);
    if (!pData) return 0;
    Chunk* pChunk = GetChunkPtrFromDataPtr(pData);
    if ((reinterpret_cast<size_t>(pData) + nAlignmentOffset) % nAlignment)
    {
        Chunk* pAligned = reinterpret_cast<Chunk*>(((reinterpret_cast<size_t>(pData) + nAlignment +
            nAlignmentOffset - 1) & -nAlignment) - nAlignmentOffset - 8);
        if (reinterpret_cast<char*>(pAligned) - reinterpret_cast<char*>(pChunk) < 16)
            pAligned = GetChunkAtOffset(pAligned, nAlignment);
        const unsigned int nPrefix = reinterpret_cast<char*>(pAligned) - reinterpret_cast<char*>(pChunk);
        const unsigned int nRemaining = GetChunkSize(pChunk) - nPrefix;
        if (pChunk->mnSize & 2)
        {
            pAligned->mnSize = nRemaining | 2;
            pAligned->mnPriorSize = pChunk->mnPriorSize + nPrefix;
            GetChunkAtOffset(pAligned, nRemaining)->mnPriorSize = nRemaining;
            return GetDataPtrFromChunkPtr(pAligned);
        }
        pAligned->mnSize = nRemaining | 1;
        Chunk* pNext = GetChunkAtOffset(pAligned, nRemaining);
        pNext->mnPriorSize = nRemaining;
        pNext->mnSize |= 1;
        pChunk->mnSize = (pChunk->mnSize & 0x80000007) | nPrefix;
        pAligned->mnPriorSize = nPrefix;
        HeapValidationLevel nSavedLevel = mAutoHeapValidationLevel;
        mAutoHeapValidationLevel = kHeapValidationLevelNone;
        FreeInternal(GetDataPtrFromChunkPtr(pChunk));
        mAutoHeapValidationLevel = nSavedLevel;
        pChunk = pAligned;
    }
    if (!(pChunk->mnSize & 2) && GetChunkSize(pChunk) > nChunkSize + 16)
    {
        unsigned int nRemaining = GetChunkSize(pChunk) - nChunkSize;
        Chunk* pRemainder = GetChunkAtOffset(pChunk, nChunkSize);
        Chunk* pNext = GetChunkAtOffset(pRemainder, nRemaining);
        pRemainder->mnSize = nRemaining | 1;
        pChunk->mnSize = (pChunk->mnSize & 0x80000007) | nChunkSize;
        const unsigned int nNextSize = GetChunkSize(pNext);
        if (GetChunkAtOffset(pNext, nNextSize)->mnSize & 1)
        {
            HeapValidationLevel nSavedLevel = mAutoHeapValidationLevel;
            mAutoHeapValidationLevel = kHeapValidationLevelNone;
            FreeInternal(GetDataPtrFromChunkPtr(pRemainder));
            mAutoHeapValidationLevel = nSavedLevel;
        }
        else
        {
            UnlinkChunk(pNext);
            nRemaining += nNextSize;
            pRemainder->mnSize = nRemaining | 1;
            GetChunkAtOffset(pRemainder, nRemaining)->mnPriorSize = nRemaining;
            if (pRemainder == mpTopChunk || pNext == mpTopChunk)
            {
                mpTopChunk = pRemainder;
                pRemainder->mpNextChunk = pRemainder;
                pRemainder->mpPrevChunk = pRemainder;
                pRemainder->mnSize = nRemaining | 1;
                GetChunkAtOffset(pRemainder, nRemaining)->mnPriorSize = nRemaining;
                AdjustHighFence();
            }
            else LinkChunk(pRemainder, GetUnsortedBin(), GetUnsortedBin()->mpNextChunk);
        }
    }
    return GetDataPtrFromChunkPtr(pChunk);
}

void* GeneralAllocator::MallocAligned(size_t nSize, size_t nAlignment,
    size_t nAlignmentOffset, int nAllocationFlags) // 82B515B0
{
    PPMAutoMutex lock(mpMutex);
    return MallocAlignedInternal(nSize, nAlignment, nAlignmentOffset, nAllocationFlags);
}

void* GeneralAllocator::ReallocInternal(void* pData, size_t nNewSize, int nAllocationFlags) // 82B50DB0
{
    if (!pData) return MallocInternal(nNewSize, nAllocationFlags);
    const unsigned int nChunkSize = GetChunkSizeFromDataSize(nNewSize);
    Chunk* pChunk = GetChunkPtrFromDataPtr(pData);
    const unsigned int nOldSize = GetChunkSize(pChunk);
    if (pChunk->mnSize & 2)
    {
        if (nChunkSize + 4 <= nOldSize) return pData;
        void* pNewData = MallocInternal(nChunkSize - 7, nAllocationFlags);
        if (pNewData)
        {
            memcpy(pNewData, pData, nOldSize - 8);
            FreeInternal(pData);
        }
        return pNewData;
    }
    unsigned int nSizeAvailable = nOldSize;
    if (nChunkSize > nOldSize)
    {
        Chunk* pNext = GetChunkAtOffset(pChunk, nOldSize);
        const unsigned int nNextSize = GetChunkSize(pNext);
        nSizeAvailable += nNextSize;
        if (pNext == mpTopChunk && nSizeAvailable >= nChunkSize + 16)
        {
            const unsigned int nRemaining = nSizeAvailable - nChunkSize;
            Chunk* pNewTop = GetChunkAtOffset(pChunk, nChunkSize);
            pChunk->mnSize = (pChunk->mnSize & 0x80000007) | nChunkSize;
            mpTopChunk = pNewTop;
            pNewTop->mpNextChunk = pNewTop;
            pNewTop->mpPrevChunk = pNewTop;
            pNewTop->mnSize = nRemaining | 1;
            GetChunkAtOffset(pNewTop, nRemaining)->mnPriorSize = nRemaining;
            AdjustHighFence();
            return pData;
        }
        if (pNext != mpTopChunk && !(GetChunkAtOffset(pNext, nNextSize)->mnSize & 1) &&
            nSizeAvailable >= nChunkSize)
            UnlinkChunk(pNext);
        else
        {
            void* pNewData = MallocInternal(nChunkSize - 7, nAllocationFlags);
            if (!pNewData) return 0;
            Chunk* pNewChunk = GetChunkPtrFromDataPtr(pNewData);
            if (pNewChunk == pNext)
                nSizeAvailable = nOldSize + GetChunkSize(pNewChunk);
            else
            {
                const unsigned int nCopySize = nOldSize - 4;
                if (nCopySize > 32) memcpy(pNewData, pData, nCopySize);
                else if ((nCopySize >> 2) - 1 <= 7)
                    for (unsigned int i = 0; i != (nCopySize >> 2); ++i)
                        static_cast<unsigned int*>(pNewData)[i] = static_cast<unsigned int*>(pData)[i];
                FreeInternal(pData);
                return pNewData;
            }
        }
    }
    const unsigned int nRemaining = nSizeAvailable - nChunkSize;
    const unsigned int nFlags = pChunk->mnSize & 0x80000007;
    if (nRemaining < 16)
    {
        pChunk->mnSize = nFlags | nSizeAvailable;
        GetChunkAtOffset(pChunk, nSizeAvailable)->mnSize |= 1;
    }
    else
    {
        Chunk* pRemainder = GetChunkAtOffset(pChunk, nChunkSize);
        pChunk->mnSize = nFlags | nChunkSize;
        pRemainder->mnSize = nRemaining | 1;
        Chunk* pNext = GetChunkAtOffset(pRemainder, nRemaining);
        pNext->mnPriorSize = nRemaining;
        pNext->mnSize |= 1;
        const HeapValidationLevel nSaved = mAutoHeapValidationLevel;
        mAutoHeapValidationLevel = kHeapValidationLevelNone;
        FreeInternal(GetDataPtrFromChunkPtr(pRemainder));
        mAutoHeapValidationLevel = nSaved;
    }
    return pData;
}

void* GeneralAllocator::CallocInternal(size_t nElementCount, size_t nElementSize, int nAllocationFlags) // 82B510C8
{
    void* pData = MallocInternal(nElementCount * nElementSize, nAllocationFlags);
    if (pData)
    {
        const unsigned int nClearSize = GetChunkSize(GetChunkPtrFromDataPtr(pData)) - 4;
        if (nClearSize > 32) memset(pData, 0, nClearSize);
        else
        {
            unsigned int* pWord = static_cast<unsigned int*>(pData);
            switch (nClearSize >> 2)
            {
            case 8: *pWord++ = 0; // fall through
            case 7: *pWord++ = 0; // fall through
            case 6: *pWord++ = 0; // fall through
            case 5: *pWord++ = 0; // fall through
            case 4: *pWord++ = 0; // fall through
            case 3: *pWord++ = 0; // fall through
            case 2: *pWord++ = 0; // fall through
            case 1: *pWord = 0;
            }
        }
    }
    return pData;
}

void* GeneralAllocator::Realloc(void* pData, size_t nNewSize, int nAllocationFlags) // 82B51620
{
    PPMAutoMutex lock(mpMutex);
    return ReallocInternal(pData, nNewSize, nAllocationFlags);
}
void* GeneralAllocator::Calloc(size_t nElementCount, size_t nElementSize, int nAllocationFlags) // 82B51688
{
    PPMAutoMutex lock(mpMutex);
    return CallocInternal(nElementCount, nElementSize, nAllocationFlags);
}
size_t GeneralAllocator::GetUsableSize(const void* pData) const // 82B4EE48
{
    PPMAutoMutex lock(mpMutex);
    if (!pData) return 0;
    GeneralAllocator* pThis = const_cast<GeneralAllocator*>(this);
    const Chunk* pChunk = pThis->GetChunkPtrFromDataPtr(pData);
    const unsigned int nChunkSize = pThis->GetChunkSize(pChunk);
    if (pThis->GetChunkIsMMapped(pChunk)) return nChunkSize - 8;
    if (pThis->GetChunkIsInUse(pChunk)) return nChunkSize - 4;
    return 0;
}
size_t GeneralAllocator::GetLargestFreeBlock(bool bClearCache) // 82B4FE28
{
    PPMAutoMutex lock(mpMutex);
    unsigned int nLargest = 0;
    if (mpTopChunk)
    {
        if (bClearCache) ClearFastBins();
        nLargest = GetChunkSize(mpTopChunk);
        for (unsigned int i = 254; i >= 2; i -= 2)
        {
            Chunk* pChunk = mpBinArray[i];
            if (pChunk->mpNextChunk != pChunk)
            {
                if (GetChunkSize(pChunk) > nLargest) nLargest = GetChunkSize(pChunk);
                break;
            }
        }
        Chunk* pHead = GetUnsortedBin();
        for (Chunk* pChunk = pHead->mpNextChunk; pChunk != pHead; pChunk = pChunk->mpNextChunk)
            if (GetChunkSize(pChunk) > nLargest) nLargest = GetChunkSize(pChunk);
        if (!bClearCache && nLargest < mnMaxFastBinChunkSize)
            for (int i = 9; i >= 0; --i)
            {
                const Chunk* pFastChunk = mpFastBinArray[i];
                if (pFastChunk)
                {
                    const unsigned int nFastSize = GetChunkSize(pFastChunk);
                    if (nFastSize > nLargest) nLargest = nFastSize;
                    break;
                }
            }
    }
    return nLargest;
}

int GeneralAllocator::CheckChunk(const Chunk* pChunk) // 82B4E258
{
    PPMAutoMutex lock(mpMutex);
    int nErrors = 0;
    if (mnCheckChunkReentrancyCount <= 1)
    {
        const int nCount = ++mnCheckChunkReentrancyCount;
        const unsigned int nSize = GetChunkSize(pChunk);
        const size_t nAddress = reinterpret_cast<size_t>(pChunk);
        nErrors += nSize >= 0x40000000;
        if (pChunk->mnSize & 2)
        {
            const CoreBlock* pCore = FindCoreBlockForAddress(pChunk);
            nErrors += pCore != 0;
            nErrors += ((nAddress - pChunk->mnPriorSize) & (mnPageSize - 1)) != 0;
            nErrors += ((nAddress + nSize + 16) & (mnPageSize - 1)) != 0;
            nErrors += (nAddress & 7) != 0;
        }
        else
        {
            const CoreBlock* pCore = FindCoreBlockForAddress(pChunk);
            nErrors += pCore == 0;
            nErrors += nAddress < reinterpret_cast<size_t>(pCore->mpCore);
            nErrors += nAddress >= reinterpret_cast<size_t>(pCore->mpCore) + pCore->mnSize;
            nErrors += nAddress + nSize >= reinterpret_cast<size_t>(pCore->mpCore) + pCore->mnSize;
            if (pChunk == mpTopChunk)
            {
                nErrors += !GetChunkIsListHead(pChunk);
                nErrors += nSize < 16;
                nErrors += !(pChunk->mnSize & 1);
            }
            else if (mHeadCoreBlock.mpNextCoreBlock == mHeadCoreBlock.mpPrevCoreBlock)
            {
                nErrors += nAddress < reinterpret_cast<size_t>(pCore->mpCore);
                nErrors += nAddress + nSize > reinterpret_cast<size_t>(pCore) + pCore->mnSize - 16;
            }
        }
        mnCheckChunkReentrancyCount = nCount - 1;
    }
    return nErrors;
}
int GeneralAllocator::CheckFreeChunk(const Chunk* pChunk) // 82B4E498
{
    PPMAutoMutex lock(mpMutex);
    const unsigned int nSize = GetChunkSize(pChunk);
    Chunk* pNext = GetChunkAtOffset(pChunk, nSize);
    int nErrors = CheckChunk(pChunk);
    nErrors += GetChunkIsInUse(pChunk);
    nErrors += GetChunkIsMMapped(pChunk) != 0;
    if (nSize >= 16)
    {
        nErrors += (nSize & 7) != 0;
        nErrors += (reinterpret_cast<size_t>(pChunk) & 7) != 0;
        nErrors += nSize != pNext->mnPriorSize;
        nErrors += !GetPrevChunkIsInUse(pChunk);
        nErrors += !(pChunk == mpTopChunk || GetChunkIsInUse(pNext));
        nErrors += pChunk->mpNextChunk->mpPrevChunk != pChunk;
        nErrors += pChunk->mpPrevChunk->mpNextChunk != pChunk;
        if (pChunk == pChunk->mpNextChunk || pChunk == pChunk->mpPrevChunk)
        {
            nErrors += pChunk->mpPrevChunk != pChunk->mpNextChunk;
            nErrors += mpTopChunk != pChunk;
        }
    }
    else
        nErrors += nSize > 4;
    return nErrors;
}
int GeneralAllocator::CheckUsedChunk(const Chunk* pChunk) // 82B4E630
{
    PPMAutoMutex lock(mpMutex);
    int nErrors = CheckChunk(pChunk);
    if (!GetChunkIsMMapped(pChunk))
    {
        nErrors += !GetChunkIsInUse(pChunk);
        const Chunk* pNext = GetNextChunk(pChunk);
        if (!GetPrevChunkIsInUse(pChunk))
            nErrors += GetNextChunk(GetPrevChunk(pChunk)) != pChunk;
        if (pNext == mpTopChunk)
        {
            nErrors += !GetPrevChunkIsInUse(pNext);
            nErrors += GetChunkSize(pNext) < 16;
        }
    }
    return nErrors;
}
int GeneralAllocator::CheckMMappedChunk(const Chunk* pChunk) // 82B4E720
{
    PPMAutoMutex lock(mpMutex);
    int nErrors = CheckChunk(pChunk);
    nErrors += (~pChunk->mnSize >> 1) & 1;
    const Chunk* pList = mHeadMMapChunk.mpNextChunk;
    while (pList != &mHeadMMapChunk && GetMMapChunk(pList) != pChunk)
        pList = pList->mpNextChunk;
    nErrors += pList == &mHeadMMapChunk;
    return nErrors;
}
int GeneralAllocator::CheckState(HeapValidationLevel nLevel) // 82B4E7D8
{
    PPMAutoMutex lock(mpMutex);
    int nErrors = 0;
    if (nLevel >= kHeapValidationLevelBasic)
    {
        if (!mpTopChunk || mpTopChunk == GetInitialTopChunk()) return 0;
        unsigned int nFastTotal = 0;
        const unsigned int nMaxFast = mnMaxFastBinChunkSize;
        unsigned int nProblems = nMaxFast >= 0x50;
        if (nLevel >= kHeapValidationLevelDetail)
        {
            for (int i = 0; i != 10; ++i)
            {
                const Chunk* pChunk = mpFastBinArray[i];
                int nCount = 0;
                while (pChunk)
                {
                    if (nCount >= 2000000) break;
                    const CoreBlock* pCore = FindCoreBlockForAddress(pChunk);
                    ++nCount;
                    nProblems += ((~pChunk->mnSize >> 2) & 1) + (static_cast<int>(pChunk->mnSize) >= 0) + (pCore == 0);
                    pChunk = pChunk->mpNextChunk;
                    nProblems += nCount >= 2000000;
                }
            }
            for (int i = 0; i < 256; i += 2)
            {
                const Chunk* pChunk = mpBinArray[i];
                if (i < 2) nProblems += pChunk != 0;
                else
                {
                    const Chunk* pHead = reinterpret_cast<const Chunk*>(&mpBinArray[i - 2]);
                    const Chunk* pNext = pChunk->mpNextChunk;
                    nProblems += pChunk == 0;
                    int nHeads = pNext == pHead;
                    while (pNext != pChunk)
                    {
                        if (pNext == pHead) ++nHeads;
                        else nProblems += FindCoreBlockForAddress(pNext) == 0;
                        pNext = pNext->mpNextChunk;
                    }
                    nProblems += nHeads == 0;
                }
            }
            nProblems += (nMaxFast & ~1u) > 0x58;
            nProblems += ((mnPageSize - 1) & mnPageSize) != 0;
            nProblems += mpInitialTopChunk == 0;
            nProblems += mnTopPad >= 100000;
            for (int i = 0; i != 10; ++i)
            {
                const Chunk* pChunk = mpFastBinArray[i];
                if (static_cast<unsigned int>(i) > (((nMaxFast & ~1u) >> 3) - 2)) nProblems += pChunk != 0;
                while (pChunk)
                {
                    const unsigned int nSize = pChunk->mnSize;
                    pChunk = pChunk->mpNextChunk;
                    nFastTotal += nSize & 0x7ffffff8;
                    nProblems += static_cast<unsigned int>(i) != (((nSize >> 3) & 0xfffffff) - 2);
                }
            }
            if (nFastTotal) nProblems += !(nMaxFast & 1);
            for (int i = 1; i < 128; ++i)
            {
                Chunk* pBin = GetBin(i);
                if (i >= 2 && !(mBinBitmap[i >> 5] & (1u << (i & 31)))) nProblems += pBin->mpPrevChunk != pBin;
                for (const Chunk* pChunk = pBin->mpPrevChunk; pChunk != pBin; pChunk = pChunk->mpPrevChunk)
                {
                    nProblems += CheckFreeChunk(pChunk);
                    const unsigned int nSize = GetChunkSize(pChunk);
                    if (i >= 2)
                    {
                        const int nIndex = nSize >= 0x200 ? GetLargeBinIndexFromChunkSize(nSize) : nSize >> 3;
                        nProblems += i != nIndex;
                        if (nSize >= 0x200)
                            nProblems += pChunk->mpPrevChunk != pBin && GetChunkSize(pChunk->mpPrevChunk) < nSize;
                    }
                    for (const Chunk* pNext = GetChunkAtOffset(pChunk, nSize); !GetChunkIsFenceChunk(pNext);
                         pNext = GetChunkAtOffset(pNext, GetChunkSize(pNext)))
                    {
                        const unsigned int nNextSize = GetChunkSize(pNext);
                        if (!(GetChunkAtOffset(pNext, nNextSize)->mnSize & 1) || nNextSize < 16) break;
                        nProblems += CheckUsedChunk(pNext);
                    }
                }
            }
            for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
            {
                const Chunk* pChunk = GetMMapChunk(pList);
                nProblems += ((~pChunk->mnSize >> 1) & 1) + ((~pList->mnSize >> 1) & 1);
            }
        }
        nErrors = (mnMMapCount > mnMMapMaxAllowed) + (static_cast<unsigned int>(mnMMapCount) >= 0x80000000) +
                  CheckChunk(mpTopChunk) + nProblems;
    }
    if (nLevel >= kHeapValidationLevelFull)
    {
        for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
            nErrors += CheckMMappedChunk(GetMMapChunk(pList));
        for (const CoreBlock* pCore = mHeadCoreBlock.mpNextCoreBlock; pCore != &mHeadCoreBlock; pCore = pCore->mpNextCoreBlock)
        {
            const Chunk* pFence = reinterpret_cast<const Chunk*>(reinterpret_cast<const char*>(pCore) + pCore->mnSize - 16);
            const Chunk* pChunk = reinterpret_cast<const Chunk*>(pCore->mpCore);
            while (pChunk < pFence)
            {
                const bool bInUse = (GetChunkAtOffset(pChunk, GetChunkSize(pChunk))->mnSize & 1) != 0;
                nErrors += bInUse ? CheckUsedChunk(pChunk) : CheckFreeChunk(pChunk);
                if (!bInUse && pChunk == pChunk->mpNextChunk)
                {
                    nErrors += mpTopChunk != pChunk;
                    break;
                }
                pChunk = GetChunkAtOffset(pChunk, GetChunkSize(pChunk));
            }
        }
    }
    return nErrors;
}
bool GeneralAllocator::ValidateHeap(HeapValidationLevel nLevel) // 82B4EDF0
{
    int nErrors = 0;
    if (!mbHeapValidationActive)
    {
        mbHeapValidationActive = true;
        nErrors = CheckState(nLevel);
        mbHeapValidationActive = false;
    }
    return nErrors == 0;
}

int GeneralAllocator::ChunkMatchesBlockType(const Chunk* pChunk, int nFlags) // 82B4D9C0, static
{
    if (!(nFlags & 16) && (pChunk->mnSize & 4)) return 0;
    if ((nFlags & 6) == 6) return 1;
    const unsigned int nSize = pChunk->mnSize & 0x7ffffff8;
    const Chunk* pNext = reinterpret_cast<const Chunk*>(reinterpret_cast<const char*>(pChunk) + nSize);
    const int nInUse = (pNext->mnSize & 1) && !(pChunk->mnSize & 0x80000000);
    if (nFlags & 2) return nInUse;
    if (nFlags & 4) return !nInUse;
    return 0;
}
void GeneralAllocator::GetBlockInfoForChunk(const Chunk* pChunk, BlockInfo* pInfo, const void* pCore) const // 82B4F2C8
{
    const unsigned int nSize = GetChunkSize(pChunk);
    const int bMMapped = GetChunkIsMMapped(pChunk);

    const int bInUse = GetChunkIsInUse(pChunk);

    pInfo->mpCore = pCore;

    if (bInUse)
    {
        const void* pData = GetDataPtrFromChunkPtr(pChunk);
        const int bInternal = GetChunkIsInternal(pChunk);
        const size_t nUsable = GetUsableSize(pData);

        pInfo->mpBlock = pChunk;
        pInfo->mBlockType = bInternal ? 16 : 2;
        if (bMMapped)
        {
            pInfo->mnBlockSize = pChunk->mnPriorSize + nSize + 16;
            pInfo->mpData = const_cast<void*>(pData);
            pInfo->mnDataSize = nUsable;
            pInfo->mbMemoryMapped = true;
        }
        else
        {
            pInfo->mnBlockSize = nSize;
            pInfo->mpData = const_cast<void*>(pData);
            pInfo->mnDataSize = nUsable;
            pInfo->mbMemoryMapped = false;
        }
    }
    else
    {
        pInfo->mpBlock = pChunk;
        pInfo->mnBlockSize = nSize;
        pInfo->mBlockType = 4;
        pInfo->mpData = const_cast<char*>(reinterpret_cast<const char*>(pChunk)) + 16;
        pInfo->mnDataSize = GetChunkSize(pChunk) - 16;
        pInfo->mbMemoryMapped = false;
    }
}
void* GeneralAllocator::TakeSnapshot(int nFlags, bool bMakeCopy, void* pStorage, size_t nStorageSize) // 82B511B0
{
    PPMAutoMutex lock(mpMutex);
    Snapshot* pSnapshot = 0;
    if (bMakeCopy)
    {
        if (GetFastBinChunksExist()) ClearFastBins();
        unsigned int nCapacity = 0;
        for (int nPass = 0; nPass != 2; ++nPass)
        {
            unsigned int nCount = 0;
            if (nPass)
            {
                nCapacity += 4;
                const size_t nBytes = 24 * nCapacity + 60;
                if (pStorage && nStorageSize < nBytes) pStorage = 0;
                pSnapshot = static_cast<Snapshot*>(pStorage ? pStorage : MallocInternal(nBytes, 0x80000000));
                if (pSnapshot)
                {
                    if (!pStorage) GetChunkPtrFromDataPtr(pSnapshot)->mnSize |= 4;
                    memset(pSnapshot, 0, nBytes);
                    pSnapshot->mnMagicNumber = 0x534e4150;
                    pSnapshot->mnSizeOfThis = nBytes;
                    pSnapshot->mnBlockTypeFlags = nFlags;
                    pSnapshot->mbUserAllocated = pStorage != 0;
                    pSnapshot->mnBlockInfoCount = nCapacity;
                }
                if (nCapacity == 4) return pSnapshot;
            }
            for (const CoreBlock* pCore = mHeadCoreBlock.mpNextCoreBlock; pCore != &mHeadCoreBlock; pCore = pCore->mpNextCoreBlock)
            {
                if (nFlags & 8)
                {
                    if (nPass && nCount < nCapacity)
                    {
                        BlockInfo* pInfo = &pSnapshot->mBlockInfo[nCount];
                        pInfo->mpCore = pCore->mpCore;
                        pInfo->mBlockType = 8;
                        pInfo->mpBlock = pCore->mpCore;
                        pInfo->mbMemoryMapped = false;
                        pInfo->mnBlockSize = pCore->mnSize;
                    }
                    ++nCount;
                }
                if (nFlags & 6)
                {
                    const Chunk* pFence = reinterpret_cast<const Chunk*>(reinterpret_cast<const char*>(pCore) + pCore->mnSize - 16);
                    const Chunk* pChunk = reinterpret_cast<const Chunk*>(pCore->mpCore);
                    while (pChunk < pFence)
                    {
                        const bool bInUse = (GetChunkAtOffset(pChunk, GetChunkSize(pChunk))->mnSize & 1) != 0;
                        const bool bMatches = (nFlags & (bInUse ? 2 : 4)) && ((nFlags & 16) || !(pChunk->mnSize & 4));
                        if (bMatches)
                        {
                            if (nPass && nCount < nCapacity) GetBlockInfoForChunk(pChunk, &pSnapshot->mBlockInfo[nCount], pCore->mpCore);
                            ++nCount;
                        }
                        if (!bInUse && pChunk == pChunk->mpNextChunk) break;
                        pChunk = GetChunkAtOffset(pChunk, GetChunkSize(pChunk));
                    }
                }
            }
            if (nFlags & 2)
                for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
                    if ((nFlags & 16) || !(pList->mnSize & 4))
                    {
                        if (nPass && nCount < nCapacity)
                        {
                            const Chunk* pChunk = GetMMapChunk(pList);
                            // ARTIST 82B51470 subtracts the list prior-size a second
                            // time for this report's core field; retain that value.
                            const void* pCore = GetChunkAtOffset(pChunk, -static_cast<int>(pList->mnPriorSize));
                            GetBlockInfoForChunk(pChunk, &pSnapshot->mBlockInfo[nCount], pCore);
                        }
                        ++nCount;
                    }
            nCapacity = nCount;
            if (nPass) pSnapshot->mnBlockInfoCount = nCount;
        }
    }
    else
    {
        if (pStorage && nStorageSize < 60) pStorage = 0;
        pSnapshot = static_cast<Snapshot*>(pStorage ? pStorage : MallocInternal(60, 0x80000000));
        if (pSnapshot)
        {
            if (!pStorage) GetChunkPtrFromDataPtr(pSnapshot)->mnSize |= 4;
            memset(pSnapshot, 0, 60);
            pSnapshot->mnMagicNumber = 0x534e4150;
            pSnapshot->mnSizeOfThis = 60;
            pSnapshot->mnBlockTypeFlags = nFlags;
            pSnapshot->mbUserAllocated = pStorage != 0;
            pSnapshot->mbDynamic = true;
            pSnapshot->mpCurrentCoreBlock = mHeadCoreBlock.mpNextCoreBlock;
            pSnapshot->mpCurrentMChunk = mHeadMMapChunk.mpNextChunk;
        }
    }
    return pSnapshot;
}
const GeneralAllocator::BlockInfo* GeneralAllocator::ReportNext(const void* pContext, int nFlags) // 82B4F3A8
{
    Snapshot* pSnapshot = static_cast<Snapshot*>(const_cast<void*>(pContext));
    if (!pSnapshot || pSnapshot->mnMagicNumber != 0x534e4150) return 0;
    if (pSnapshot->mbDynamic)
    {
        nFlags &= pSnapshot->mnBlockTypeFlags;
        CoreBlock* pCore = pSnapshot->mpCurrentCoreBlock;
        while (pCore != &mHeadCoreBlock)
        {
            Chunk* pFence = 0;
            if (pCore->mnSize)
            {
                pFence = reinterpret_cast<Chunk*>(reinterpret_cast<char*>(pCore) + pCore->mnSize - 16);
                Chunk* pChunk = pSnapshot->mpCurrentChunk ?
                    GetChunkAtOffset(pSnapshot->mpCurrentChunk, GetChunkSize(pSnapshot->mpCurrentChunk)) :
                    reinterpret_cast<Chunk*>(pCore->mpCore);
                for (;;)
                {
                    pSnapshot->mpCurrentChunk = pChunk;
                    if (pChunk == pFence || ChunkMatchesBlockType(pChunk, nFlags)) break;
                    pChunk = GetChunkAtOffset(pChunk, GetChunkSize(pChunk));
                }
                if (pSnapshot->mpCurrentChunk != pFence) break;
            }
            if (!pCore->mnSize || pSnapshot->mpCurrentChunk == pFence)
            {
                do
                {
                    pCore = pCore->mpNextCoreBlock;
                    pSnapshot->mpCurrentCoreBlock = pCore;
                } while (pCore != &mHeadCoreBlock && !pCore->mnSize);
                pSnapshot->mpCurrentChunk = 0;
            }
        }
        pCore = pSnapshot->mpCurrentCoreBlock;
        if (pCore != &mHeadCoreBlock)
        {
            GetBlockInfoForChunk(pSnapshot->mpCurrentChunk, pSnapshot->mBlockInfo, pCore->mpCore);
            return pSnapshot->mBlockInfo;
        }
        if ((nFlags & 2) && pSnapshot->mpCurrentMChunk != &mHeadMMapChunk)
        {
            Chunk* pChunk;
            for (;;)
            {
                Chunk* pList = pSnapshot->mpCurrentMChunk;
                Chunk* pNext = pList->mpNextChunk;
                pChunk = GetMMapChunk(pList);
                pSnapshot->mpCurrentMChunk = pNext;
                if ((nFlags & 16) || !(pChunk->mnSize & 4)) break;
                if (pNext == &mHeadMMapChunk) return 0;
            }
            GetBlockInfoForChunk(pChunk, pSnapshot->mBlockInfo, GetChunkAtOffset(pChunk, -static_cast<int>(pChunk->mnPriorSize)));
            return pSnapshot->mBlockInfo;
        }
        return 0;
    }
    const unsigned int nCount = pSnapshot->mnBlockInfoCount;
    if (pSnapshot->mnBlockInfoIndex < nCount)
        do
        {
            const unsigned int nIndex = pSnapshot->mnBlockInfoIndex;
            if (pSnapshot->mBlockInfo[nIndex].mBlockType & nFlags) break;
            pSnapshot->mnBlockInfoIndex = nIndex + 1;
        } while (pSnapshot->mnBlockInfoIndex < pSnapshot->mnBlockInfoCount);
    const unsigned int nIndex = pSnapshot->mnBlockInfoIndex;
    if (nIndex >= nCount) return 0;
    pSnapshot->mnBlockInfoIndex = nIndex + 1;
    return &pSnapshot->mBlockInfo[nIndex];
}
void GeneralAllocator::ReportEnd(const void* pContext) // inlined at 82B518D4 and 82B517DC
{
    Snapshot* pSnapshot = static_cast<Snapshot*>(const_cast<void*>(pContext));
    if (pSnapshot && pSnapshot->mnMagicNumber == 0x534e4150)
    {
        if (pSnapshot->mbReport)
        {
            if (!pSnapshot->mbUserAllocated) FreeInternal(pSnapshot);
        }
        else pSnapshot->mnBlockInfoIndex = 0;
    }
}
bool GeneralAllocator::ReportHeap(bool (*pReportFunction)(const BlockInfo*, void*), void* pContext,
    int nFlags, bool bMakeCopy, void* pStorage, size_t nStorageSize) // 82B51848
{
    bool bResult = false;
    if (pReportFunction)
    {
        Snapshot* pSnapshot = static_cast<Snapshot*>(TakeSnapshot(nFlags, bMakeCopy, pStorage, nStorageSize));
        if (pSnapshot)
        {
            bResult = true;
            pSnapshot->mbReport = true;
            const BlockInfo* pInfo = ReportNext(pSnapshot, nFlags);
            do
            {
                if (!pInfo) break;
                bResult = pReportFunction(pInfo, pContext);
                pInfo = ReportNext(pSnapshot, nFlags);
            } while (bResult);
            ReportEnd(pSnapshot);
        }
    }
    return bResult;
}

GeneralAllocator::DataType GeneralAllocator::GetDataPreview(const void* pData, size_t nDataSize,
    char* pBuffer, wchar_t* pBufferW, size_t nBufferLength) const // 82B4DA38
{
    if (nBufferLength < 5)
    {
        if (nBufferLength)
        {
            if (pBuffer) *pBuffer = 0;
            if (pBufferW) *pBufferW = 0;
        }
        return kDataTypeBinary;
    }

    unsigned int nCount = (nBufferLength - 2) >> 2;
    // ARTIST 0x82B4DA98 stores the sixteen digits in the local array.
    const char acDigits[16] = {
        '0', '1', '2', '3', '4', '5', '6', '7',
        '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'
    };
    if (nCount > nDataSize) nCount = nDataSize;
    if (pBuffer)
    {
        memset(pBuffer, 32, nBufferLength);
        pBuffer[nBufferLength - 1] = 0;
    }
    if (pBufferW)
    {
        memset(pBufferW, 32, nBufferLength * 2);
        pBufferW[nBufferLength - 1] = 0;
    }
    if (pBuffer) pBuffer[3 * nCount - 1] = 9;
    if (pBufferW) pBufferW[3 * nCount - 1] = 9;
    const unsigned char* pBytes = static_cast<const unsigned char*>(pData);
    const signed char* pChars = static_cast<const signed char*>(pData);
    for (unsigned int i = 0; i < nCount; ++i)
    {
        // ARTIST 0x82B4DBB0 uses the unsigned high nibble and masks the signed low nibble.
        const char cHigh = acDigits[pBytes[i] >> 4];
        const char cLow = acDigits[pChars[i] & 15];
        if (pBuffer)
        {
            pBuffer[3 * i] = cHigh;
            pBuffer[3 * i + 1] = cLow;
            const signed char nChar = pChars[i];
            if (nChar < 32 || nChar >= 127 || nChar == '"' || nChar == 39)
                pBuffer[3 * nCount + i] = '.';
            else
                pBuffer[3 * nCount + i] = nChar;
        }
        if (pBufferW)
        {
            pBufferW[3 * i] = cHigh;
            pBufferW[3 * i + 1] = cLow;
            const signed char nChar = pChars[i];
            if (nChar < 32 || nChar == '"' || nChar == 39)
                pBufferW[3 * nCount + i] = '.';
            else
                pBufferW[3 * nCount + i] = nChar;
        }
    }
    return kDataTypeBinary;
}
size_t GeneralAllocator::DescribeChunk(const Chunk* pChunk, char* pBuffer,
    size_t nBufferLength, bool bAppendLineEnd) const // 82B4DCA0
{
    char* const pBegin = pBuffer;
    unsigned int nRemaining = nBufferLength;
    const void* pData = reinterpret_cast<const char*>(pChunk) + 8;
    const unsigned int nSize = (pChunk->mnSize & 0x7ffffff8) - 8;
    if (nRemaining >= 20)
    {
        const unsigned int nWritten = _snprintf(pBuffer, nRemaining, "addr: 0x%08x%c", pData, mcTraceFieldDelimiter);
        pBuffer += nWritten;
        nRemaining -= nWritten;
    }
    if (nRemaining >= 31)
    {
        const unsigned int nWritten = _snprintf(pBuffer, nRemaining, "size: %10u (%8x)%c", nSize, nSize, mcTraceFieldDelimiter);
        pBuffer += nWritten;
        nRemaining -= nWritten;
    }
    if (nRemaining >= 266)
    {
        char pPreview[256] = { 0 };
        GetDataPreview(pData, nSize, pPreview, 0, 256);
        const unsigned int nWritten = _snprintf(pBuffer, nRemaining, "data: %s%c", pPreview, mcTraceFieldDelimiter);
        pBuffer += nWritten;
        nRemaining -= nWritten;
    }
    if ((GetChunkIsInternal(pChunk) || GetChunkIsMMapped(pChunk)) && nRemaining >= 25)
    {
        const unsigned int nWritten = _snprintf(pBuffer, nRemaining, "attr: %s %s%c", GetChunkIsInternal(pChunk) ? "internal" : "",
            GetChunkIsMMapped(pChunk) ? "mapped" : "", mcTraceFieldDelimiter);
        pBuffer += nWritten;
        nRemaining -= nWritten;
    }
    if (bAppendLineEnd)
    {
        *pBuffer++ = mcTraceRecordDelimiter;
        *pBuffer = 0;
    }
    return pBuffer - pBegin;
}
void GeneralAllocator::TraceAllocatedMemory(void (*pTraceCallback)(const char*, void*),
    void* pContext, void* pStorage, size_t nStorageSize) // 82B516F0
{
    PPMAutoMutex lock(mpMutex);
    if (GetFastBinChunksExist()) ClearFastBins();
    if (!pTraceCallback) pTraceCallback = mpTraceFunction;
    if (!pContext) pContext = mpTraceFunctionContext;
    if (pTraceCallback)
    {
        Snapshot* pSnapshot = static_cast<Snapshot*>(TakeSnapshot(2, false, pStorage, nStorageSize));
        if (pSnapshot) pSnapshot->mbReport = true;
        const BlockInfo* pInfo;
        while ((pInfo = ReportNext(pSnapshot, 31)) != 0)
        {
            const Chunk* pChunk = static_cast<const Chunk*>(pInfo->mpBlock);
            if (mbTraceInternalMemory || !(pChunk->mnSize & 4))
            {
                char pRecord[4000];
                DescribeChunk(pChunk, pRecord, 4000, true);
                pTraceCallback(pRecord, pContext);
            }
        }
        ReportEnd(pSnapshot);
    }
}

} }
