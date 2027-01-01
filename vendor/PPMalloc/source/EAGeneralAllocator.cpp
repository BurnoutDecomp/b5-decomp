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
    void MutexDestroy(void* pStorage) // 82AD5078: RtlDeleteCriticalSection is a no-op in the actual XDK
    {
        RtlDeleteCriticalSection(&static_cast<PPMMutex*>(pStorage)->mCriticalSection);
    }
    int MutexUnlock(void* pStorage) // 82B4D7D8
    {
        PPMMutex* pMutex = static_cast<PPMMutex*>(pStorage);
        const int nCount = --pMutex->mnLockCount;
        RtlLeaveCriticalSection(&pMutex->mCriticalSection);
        return nCount;
    }
    // Every check of the ARTIST validators adds the inverse of a materialised bool (CheckState 0x82B4E8D4..0x82B4E8F0,
    // CheckChunk, CheckFreeChunk): a small inline that takes a bool. No build has its name.
    int CheckFailed(bool bCondition)
    {
        if (bCondition)
            return 0;
        return 1;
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

GeneralAllocator::Chunk* GeneralAllocator::GetBin(int i) const
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<char*>(const_cast<Chunk**>(&mpBinArray[2 * i])) - 8);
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

void GeneralAllocator::SetChunkIsInternal(Chunk* pChunk) { pChunk->mnSize |= 4; }
void GeneralAllocator::ClearChunkIsFastBin(Chunk* pChunk) { pChunk->mnSize &= ~0x80000004; }
void GeneralAllocator::SetChunkIsFastBin(Chunk* pChunk) { pChunk->mnSize |= 0x80000004; }
int GeneralAllocator::GetChunkIsFastBin(const Chunk* pChunk) { return pChunk->mnSize & 0x80000000; }
void GeneralAllocator::SetChunkIsInUse(Chunk* pChunk) { GetNextChunk(pChunk)->mnSize |= 1; }
int GeneralAllocator::GetChunkInUseOffset(const Chunk* pChunk, int nOffset) { return GetChunkAtOffset(pChunk, nOffset)->mnSize & 1; }
void GeneralAllocator::SetChunkInUseOffset(Chunk* pChunk, int nOffset) { GetChunkAtOffset(pChunk, nOffset)->mnSize |= 1; }
void GeneralAllocator::ClearChunkInUseOffset(Chunk* pChunk, int nOffset) { GetChunkAtOffset(pChunk, nOffset)->mnSize &= ~1u; }
void GeneralAllocator::SetChunkSize(Chunk* pChunk, unsigned int nChunkSize) { pChunk->mnSize = nChunkSize; }
void GeneralAllocator::SetChunkSizePreserveFlags(Chunk* pChunk, unsigned int nChunkSize)
{
    pChunk->mnSize = (pChunk->mnSize & 0x80000007) | nChunkSize;
}
void GeneralAllocator::SetNextChunkPrevSize(Chunk* pChunk, unsigned int nPrevSize)
{
    GetChunkAtOffset(pChunk, nPrevSize)->mnPriorSize = nPrevSize;
}
GeneralAllocator::Chunk* GeneralAllocator::GetFenceChunk(const CoreBlock* pCoreBlock)
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<char*>(const_cast<CoreBlock*>(pCoreBlock)) + pCoreBlock->mnSize - 16);
}
GeneralAllocator::Chunk* GeneralAllocator::GetFirstChunkInBin(const Chunk* pBin) { return pBin->mpNextChunk; }
GeneralAllocator::Chunk* GeneralAllocator::GetLastChunkInBin(const Chunk* pBin) { return pBin->mpPrevChunk; }
GeneralAllocator::Chunk* GeneralAllocator::GetNextBin(Chunk* pBin)
{
    return reinterpret_cast<Chunk*>(reinterpret_cast<char*>(pBin) + 8);
}
bool GeneralAllocator::SizeIsWithinSmallBinRange(unsigned int nChunkSize) { return nChunkSize < 0x200; }
int GeneralAllocator::GetSmallBinIndexFromChunkSize(unsigned int nChunkSize) { return static_cast<int>(nChunkSize >> 3); }
int GeneralAllocator::GetBinIndexFromChunkSize(unsigned int nChunkSize)
{
    if (SizeIsWithinSmallBinRange(nChunkSize))
        return GetSmallBinIndexFromChunkSize(nChunkSize);
    return GetLargeBinIndexFromChunkSize(nChunkSize);
}
int GeneralAllocator::GetBinBitmapWordFromBinIndex(int nIndex) { return nIndex >> 5; }
int GeneralAllocator::GetBinBitmapBitFromBinIndex(int nIndex) { return 1 << (nIndex & 31); }
void GeneralAllocator::MarkBinBitmapBit(int nIndex)
{
    mBinBitmap[GetBinBitmapWordFromBinIndex(nIndex)] |= GetBinBitmapBitFromBinIndex(nIndex);
}
int GeneralAllocator::GetBinBitmapBit(int nIndex) const
{
    return static_cast<int>(mBinBitmap[GetBinBitmapWordFromBinIndex(nIndex)] & GetBinBitmapBitFromBinIndex(nIndex));
}
void GeneralAllocator::SetFastBinChunksExist(bool bExist)
{
    if (bExist)
        mnMaxFastBinChunkSize |= 1;
    else
        mnMaxFastBinChunkSize &= ~1u;
}
unsigned int GeneralAllocator::GetMaxFastBinChunkSize() const { return mnMaxFastBinChunkSize & ~1u; }
unsigned int GeneralAllocator::GetFastBinIndexFromChunkSize(unsigned int nChunkSize) { return (nChunkSize >> 3) - 2; }
bool GeneralAllocator::ChunkMatchesLowHigh(int nBlockType, const Chunk* pChunk, unsigned int nChunkSize) const
{
    if (mpHighFence)
    {
        if (nBlockType)
            return reinterpret_cast<const char*>(pChunk) + nChunkSize >= static_cast<const char*>(mpHighFence);
        return pChunk < mpHighFence;
    }
    return true;
}
inline void GeneralAllocator::AdjustTopChunk(Chunk* pChunk, unsigned int nChunkSize)
{
    mpTopChunk = pChunk;
    pChunk->mpNextChunk = pChunk;
    pChunk->mpPrevChunk = pChunk;
    SetChunkSize(pChunk, nChunkSize | 1);
    SetNextChunkPrevSize(pChunk, nChunkSize);
    AdjustHighFence();
}
GeneralAllocator::Chunk* GeneralAllocator::GetChunkPtrFromDataPtr(const void* pData)
{
    return reinterpret_cast<Chunk*>(static_cast<char*>(const_cast<void*>(pData)) - 8);
}
void* GeneralAllocator::GetPostHeaderPtrFromChunkPtr(const Chunk* pChunk)
{
    return reinterpret_cast<char*>(const_cast<Chunk*>(pChunk)) + 16;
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
        if (pCore)
            nFlags = 3;
    }
    if (pCore)
    {
        CoreBlock* const pBlock = static_cast<CoreBlock*>(pCore);

        pBlock->mnSize = nSize;
        pBlock->mnReservedSize = nSize;
        pBlock->mpCore = reinterpret_cast<char*>(AlignUp(reinterpret_cast<size_t>(pBlock) + sizeof(CoreBlock), 8));
        pBlock->mbMMappedMemory = (nFlags & 2) != 0;
        pBlock->mbShouldFree = mHeadCoreBlock.mpNextCoreBlock != &mHeadCoreBlock;
        pBlock->mbShouldFreeOnShutdown = true;
        pBlock->mbShouldTrim = pBlock->mbShouldFree;
        pBlock->mpCoreFreeFunction = 0;
        pBlock->mpCoreFreeFunctionContext = 0;
        LinkCoreBlock(pBlock, &mHeadCoreBlock);

        if (mpHighFence && mHeadCoreBlock.mpNextCoreBlock != mHeadCoreBlock.mpPrevCoreBlock)
        {
            mpHighFence = 0;
            mbHighFenceInternallyDisabled = true;
        }
        return MakeChunkFromCore(pBlock->mpCore, reinterpret_cast<char*>(pBlock) + nSize - pBlock->mpCore, nFlags);
    }
    return 0;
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
        void* const pMMap = MMapAllocInternal(nMMapSize, &nMMapSize);

        if (pMMap)
        {
            ++mnMMapCount;
            mnMMapMallocTotal += nMMapSize;

            unsigned int nChunkSize = nMMapSize - 16;
            unsigned int nOffset    = reinterpret_cast<size_t>(pMMap) & 7;
            Chunk*       pChunk;

            if (nOffset)
            {
                nOffset     = 8 - nOffset;
                nChunkSize -= nOffset;
                pChunk      = reinterpret_cast<Chunk*>(static_cast<char*>(pMMap) + nOffset);
                SetChunkSize(pChunk, (nChunkSize - nOffset) | 2);
            }
            else
            {
                pChunk = static_cast<Chunk*>(pMMap);
                SetChunkSize(pChunk, nChunkSize | 2);
                nOffset = 0;
            }
            pChunk->mnPriorSize = nOffset;

            Chunk* const pListChunk = GetChunkAtOffset(pChunk, nChunkSize);

            pListChunk->mnPriorSize = nChunkSize;
            SetChunkSize(pListChunk, 16 | 2 | 1);
            LinkChunk(pListChunk, &mHeadMMapChunk, mHeadMMapChunk.mpNextChunk);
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
    if (pData)
    {
        Chunk*       pChunk     = GetChunkPtrFromDataPtr(pData);
        unsigned int nChunkSize = GetChunkSize(pChunk);

        if (nChunkSize <= mnMaxFastBinChunkSize && ChunkMatchesLowHigh(0, pChunk, nChunkSize))
        {
            SetFastBinChunksExist(true);
            pChunk->mpNextChunk = mpFastBinArray[GetFastBinIndexFromChunkSize(nChunkSize)];
            SetChunkIsFastBin(pChunk);
            mpFastBinArray[GetFastBinIndexFromChunkSize(nChunkSize)] = pChunk;
        }
        else if (!GetChunkIsMMapped(pChunk))
        {
            Chunk* const       pNextChunk     = GetChunkAtOffset(pChunk, nChunkSize);
            const unsigned int nNextChunkSize = GetChunkSize(pNextChunk);

            if (!GetPrevChunkIsInUse(pChunk))
            {
                nChunkSize += pChunk->mnPriorSize;
                pChunk      = GetPrevChunk(pChunk);
                SetChunkSize(pChunk, nChunkSize | 1);
                pNextChunk->mnPriorSize = nChunkSize;
                UnlinkChunk(pChunk);
            }

            if (GetChunkInUseOffset(pNextChunk, nNextChunkSize))
            {
                pNextChunk->mnPriorSize = nChunkSize;
                pNextChunk->mnSize &= ~1u;
            }
            else
            {
                nChunkSize += nNextChunkSize;
                UnlinkChunk(pNextChunk);
                SetChunkSize(pChunk, nChunkSize | 1);
                SetNextChunkPrevSize(pChunk, nChunkSize);
            }

            if (pChunk == mpTopChunk || pNextChunk == mpTopChunk)
                AdjustTopChunk(pChunk, nChunkSize);
            else
            {
                Chunk* const pUnsortedBin = GetUnsortedBin();

                LinkChunk(pChunk, pUnsortedBin, pUnsortedBin->mpNextChunk);
            }

            if (nChunkSize >= 0x10000 && GetChunkIsFenceChunk(GetChunkAtOffset(pChunk, nChunkSize)) &&
                nChunkSize >= mnTrimThreshold)
                TrimCore(mnTopPad);
        }
        else
        {
            Chunk* const       pListChunk = GetChunkAtOffset(pChunk, nChunkSize);
            void* const        pMMap      = GetPrevChunk(pChunk);
            const unsigned int nMMapSize  = nChunkSize + pChunk->mnPriorSize + 16;

            UnlinkChunk(pListChunk);
            mnMMapMallocTotal -= nMMapSize;
            --mnMMapCount;
            VirtualFree(pMMap, 0, MEM_RELEASE);
        }
    }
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

// ARTIST 0x82B500F8 is not optimised: every local is stored and read again (0x82B50104, 0x82B50130, 0x82B501E8) and the one-line
// helpers are called, in an object that is /Os everywhere else.
#pragma optimize("", off)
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
            const Chunk* const pChunk = GetMMapChunk(mHeadMMapChunk.mpNextChunk);
            FreeInternal(GetDataPtrFromChunkPtr(pChunk));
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
        MutexDestroy(pMutex);
    }
    return true;
}
#pragma optimize("", on)
GeneralAllocator::~GeneralAllocator() { Shutdown(); }

void* GeneralAllocator::MallocInternal(size_t nSize, int nAllocationFlags) // 82B502C0
{
    unsigned int nMallocFailureCount = 0;
    void*        pData = 0;
    unsigned int nChunkSize;
    int          nBinIndex;
    Chunk*       pChunk;
    Chunk*       pBin;

    if (nAllocationFlags & 8)
        return MMapMalloc(nSize);

Retry:
    nChunkSize = GetChunkSizeFromDataSize(nSize);

    if (nChunkSize <= mnMaxFastBinChunkSize)
    {
        Chunk** const ppFastBin = &mpFastBinArray[GetFastBinIndexFromChunkSize(nChunkSize)];

        pChunk = *ppFastBin;
        if (pChunk)
        {
            ClearChunkIsFastBin(pChunk);
            *ppFastBin = pChunk->mpNextChunk;
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }

    const int nHigh = nAllocationFlags & 1;

    if (SizeIsWithinSmallBinRange(nChunkSize))
    {
        nBinIndex = GetSmallBinIndexFromChunkSize(nChunkSize);
        pBin      = GetBin(nBinIndex);
        pChunk    = GetLastChunkInBin(pBin);

        if (pChunk != pBin && ChunkMatchesLowHigh(nHigh, pChunk, nChunkSize))
        {
            SetChunkInUseOffset(pChunk, nChunkSize);
            UnlinkChunk(pChunk);
            return GetDataPtrFromChunkPtr(pChunk);
        }
    }
    else
    {
        nBinIndex = GetLargeBinIndexFromChunkSize(nChunkSize);
        if (GetFastBinChunksExist())
            ClearFastBins();
    }

    Chunk* const pUnsortedBin = GetUnsortedBin();

    for (;;)
    {
        while ((pChunk = GetLastChunkInBin(pUnsortedBin)) != pUnsortedBin)
        {
            Chunk* const       pChunkPrev     = pChunk->mpPrevChunk;
            const unsigned int nSizeAvailable = GetChunkSize(pChunk);
            const bool         bMatches       = ChunkMatchesLowHigh(nHigh, pChunk, nSizeAvailable);

            if (SizeIsWithinSmallBinRange(nChunkSize) && pChunk == mpLastRemainderChunk &&
                pChunkPrev == pUnsortedBin && nSizeAvailable > nChunkSize + 16 && bMatches)
            {
                const unsigned int nRemainderSize = nSizeAvailable - nChunkSize;
                Chunk* const       pRemainder     = GetChunkAtOffset(pChunk, nChunkSize);

                pUnsortedBin->mpNextChunk = pRemainder;
                pUnsortedBin->mpPrevChunk = pRemainder;
                mpLastRemainderChunk = pRemainder;
                pRemainder->mpNextChunk = pUnsortedBin;
                pRemainder->mpPrevChunk = pUnsortedBin;
                SetChunkSize(pChunk, nChunkSize | 1);
                SetChunkSize(pRemainder, nRemainderSize | 1);
                SetNextChunkPrevSize(pRemainder, nRemainderSize);
                return GetDataPtrFromChunkPtr(pChunk);
            }

            pUnsortedBin->mpPrevChunk = pChunkPrev;
            pChunkPrev->mpNextChunk = pUnsortedBin;

            if (nSizeAvailable == nChunkSize && bMatches)
            {
                SetChunkInUseOffset(pChunk, nSizeAvailable);
                return GetDataPtrFromChunkPtr(pChunk);
            }

            int    nIndex;
            Chunk* pBefore;
            Chunk* pAfter;

            if (SizeIsWithinSmallBinRange(nSizeAvailable))
            {
                nIndex  = GetSmallBinIndexFromChunkSize(nSizeAvailable);
                pBefore = GetBin(nIndex);
                pAfter  = GetFirstChunkInBin(pBefore);
            }
            else
            {
                nIndex  = GetLargeBinIndexFromChunkSize(nSizeAvailable);
                pBefore = GetBin(nIndex);
                pAfter  = GetFirstChunkInBin(pBefore);

                if (pBefore != pAfter)
                {
                    if (nSizeAvailable < pBefore->mpPrevChunk->mnSize)
                    {
                        pAfter  = pBefore;
                        pBefore = pBefore->mpPrevChunk;
                    }
                    else
                    {
                        while (nSizeAvailable < GetChunkSize(pAfter))
                            pAfter = pAfter->mpNextChunk;
                        pBefore = pAfter->mpPrevChunk;
                    }
                }
            }

            MarkBinBitmapBit(nIndex);
            pChunk->mpPrevChunk = pBefore;
            pChunk->mpNextChunk = pAfter;
            pAfter->mpPrevChunk = pChunk;   // the next chunk first, 0x82B50508
            pBefore->mpNextChunk = pChunk;
        }

        if (!SizeIsWithinSmallBinRange(nChunkSize))
        {
            pBin = GetBin(nBinIndex);

            for (pChunk = GetLastChunkInBin(pBin); pChunk != pBin; pChunk = pChunk->mpPrevChunk)
            {
                const unsigned int nSizeAvailable = GetChunkSize(pChunk);

                if (nSizeAvailable >= nChunkSize && ChunkMatchesLowHigh(nHigh, pChunk, nSizeAvailable))
                {
                    const unsigned int nRemainderSize = nSizeAvailable - nChunkSize;

                    UnlinkChunk(pChunk);
                    if (nRemainderSize < 16)
                    {
                        SetChunkInUseOffset(pChunk, nSizeAvailable);
                        return GetDataPtrFromChunkPtr(pChunk);
                    }
                    else
                    {
                        Chunk* const pRemainder = GetChunkAtOffset(pChunk, nChunkSize);

                        pUnsortedBin->mpNextChunk = pRemainder;
                        pUnsortedBin->mpPrevChunk = pRemainder;
                        pRemainder->mpNextChunk = pUnsortedBin;
                        pRemainder->mpPrevChunk = pUnsortedBin;
                        SetChunkSize(pChunk, nChunkSize | 1);
                        SetChunkSize(pRemainder, nRemainderSize | 1);
                        SetNextChunkPrevSize(pRemainder, nRemainderSize);
                        return GetDataPtrFromChunkPtr(pChunk);
                    }
                }
            }
        }

        ++nBinIndex;
        pBin = GetBin(nBinIndex);
        unsigned int nWordIndex = GetBinBitmapWordFromBinIndex(nBinIndex);
        unsigned int nMap = mBinBitmap[nWordIndex];
        unsigned int nBit = GetBinBitmapBitFromBinIndex(nBinIndex);

        for (;;)
        {
            if (nBit > nMap || nBit == 0)
            {
                do
                {
                    if (++nWordIndex >= 4)
                        goto UseTopChunk;
                } while ((nMap = mBinBitmap[nWordIndex]) == 0);

                pBin = GetBin(nWordIndex << 5);
                nBit = 1;
            }

            while ((nBit & nMap) == 0)
            {
                pBin = GetNextBin(pBin);
                nBit <<= 1;
            }

            pChunk = GetLastChunkInBin(pBin);

            if (pChunk == pBin)
            {
                nMap &= ~nBit;
                mBinBitmap[nWordIndex] = nMap;
                pBin = GetNextBin(pBin);
                nBit <<= 1;
            }
            else
            {
                unsigned int nSizeAvailable = GetChunkSize(pChunk);

                if (mpHighFence)
                {
                    while (pChunk != pBin && !ChunkMatchesLowHigh(nHigh, pChunk, nSizeAvailable))
                    {
                        pChunk         = pChunk->mpPrevChunk;
                        nSizeAvailable = GetChunkSize(pChunk);
                    }
                    if (pChunk == pBin)
                    {
                        pBin = GetNextBin(pBin);
                        nBit <<= 1;
                        continue;
                    }
                }

                const unsigned int nRemainderSize = nSizeAvailable - nChunkSize;

                UnlinkChunk(pChunk);
                if (nRemainderSize < 16)
                {
                    SetChunkInUseOffset(pChunk, nSizeAvailable);
                    return GetDataPtrFromChunkPtr(pChunk);
                }
                else
                {
                    Chunk* const pRemainder = GetChunkAtOffset(pChunk, nChunkSize);

                    pUnsortedBin->mpNextChunk = pRemainder;
                    pUnsortedBin->mpPrevChunk = pRemainder;
                    pRemainder->mpNextChunk = pUnsortedBin;
                    pRemainder->mpPrevChunk = pUnsortedBin;
                    if (SizeIsWithinSmallBinRange(nChunkSize))
                        mpLastRemainderChunk = pRemainder;
                    SetChunkSize(pChunk, nChunkSize | 1);
                    SetChunkSize(pRemainder, nRemainderSize | 1);
                    SetNextChunkPrevSize(pRemainder, nRemainderSize);
                    return GetDataPtrFromChunkPtr(pChunk);
                }
            }
        }

    UseTopChunk:
        pChunk = mpTopChunk;
        const unsigned int nTopSize = GetChunkSize(pChunk);

        if (nTopSize >= nChunkSize + 16)
        {
            Chunk*       pNewTop;
            unsigned int nRemainderSize = nTopSize - nChunkSize;

            if (mpHighFence && nHigh)
            {
                pNewTop = pChunk;
                pChunk = GetChunkAtOffset(pNewTop, nTopSize - nChunkSize);
                if (!(reinterpret_cast<size_t>(pChunk) & 7))
                    nRemainderSize = nTopSize - nChunkSize;
                else
                {
                    pChunk         = reinterpret_cast<Chunk*>(reinterpret_cast<size_t>(pChunk) & ~7u);
                    nRemainderSize = reinterpret_cast<char*>(pChunk) - reinterpret_cast<char*>(pNewTop);
                    nChunkSize     = nTopSize - nRemainderSize;
                }
                SetChunkSize(pChunk, nChunkSize);

                Chunk* const pNextChunk = GetChunkAtOffset(pChunk, nChunkSize);

                pNextChunk->mnPriorSize = nChunkSize;
                pNextChunk->mnSize |= 1;
            }
            else
            {
                nRemainderSize = nTopSize - nChunkSize;
                pNewTop = GetChunkAtOffset(pChunk, nChunkSize);
                SetChunkSize(pChunk, nChunkSize | 1);
                SetChunkSize(pNewTop, nRemainderSize | 1);
            }

            AdjustTopChunk(pNewTop, nRemainderSize);
            return GetDataPtrFromChunkPtr(pChunk);
        }

        if (!GetFastBinChunksExist())
            break;

        ClearFastBins();
        nBinIndex = GetSmallBinIndexFromChunkSize(nChunkSize);
    }

    if (mbSystemAllocEnabled && nChunkSize >= mnMMapThreshold && mnMMapCount < mnMMapMaxAllowed)
    {
        pData = MMapMalloc(nSize);
        if (pData)
            return pData;
    }

    // The other side of the high fence is tried once (0x82B50820 clears both counters again: a call of itself).
    if (mpHighFence && !(nAllocationFlags & 0x40000000))
    {
        nAllocationFlags |= 0x40000000;
        if (nHigh)
            nAllocationFlags &= ~3;
        else
            nAllocationFlags |= 1;
        return MallocInternal(nSize, nAllocationFlags);
    }

    if (mbSystemAllocEnabled)
    {
        pChunk = ExtendCoreInternal(nChunkSize);
        if (pChunk)
        {
            pData = GetDataPtrFromChunkPtr(pChunk);
            SetChunkIsInUse(pChunk);
        }
    }

    if (!pData && mpMallocFailureFunction && ++nMallocFailureCount < mnMaxMallocFailureCount)
    {
        // Every recursive acquisition is released before the callback (0x82B507A0).
        const int nLockCount = static_cast<PPMMutex*>(mpMutex)->mnLockCount;

        for (int i = 0; i < nLockCount; ++i)
            MutexUnlock(mpMutex);
        const bool bRetry = mpMallocFailureFunction(this, nSize, nSize + 64, mpMallocFailureFunctionContext);
        for (int j = 0; j < nLockCount; ++j)
            MutexLock(mpMutex);
        if (bRetry)
            goto Retry;
    }

    return pData;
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
        Chunk*       pChunk = GetUnsortedBin();
        const Chunk* pBin   = pChunk;

        while ((pChunk = pChunk->mpNextChunk) != pBin)
        {
            if (GetChunkSize(pChunk) == nChunkSize &&
                (!nAlignment || !((reinterpret_cast<size_t>(GetDataPtrFromChunkPtr(pChunk)) + nAlignmentOffset) & (nAlignment - 1))))
            {
                SetChunkInUseOffset(pChunk, nChunkSize);
                UnlinkChunk(pChunk);
                return GetDataPtrFromChunkPtr(pChunk);
            }
        }

        // The second walk starts at the stored pointer, not at the bin's head (0x82B50B58..0x82B50B64).
        pChunk = mpBinArray[GetBinIndexFromChunkSize(nChunkSize)];
        pBin   = pChunk;

        while ((pChunk = pChunk->mpNextChunk) != pBin)
        {
            if (GetChunkSize(pChunk) == nChunkSize &&
                (!nAlignment || !((reinterpret_cast<size_t>(GetDataPtrFromChunkPtr(pChunk)) + nAlignmentOffset) & (nAlignment - 1))))
            {
                SetChunkInUseOffset(pChunk, nChunkSize);
                UnlinkChunk(pChunk);
                return GetDataPtrFromChunkPtr(pChunk);
            }
        }
    }

    void* const pData = MallocInternal(nChunkSize + nAlignment + nAlignmentOffset + 16, nAllocationFlags);

    if (pData)
    {
        Chunk* pChunk = GetChunkPtrFromDataPtr(pData);

        if ((reinterpret_cast<size_t>(pData) + nAlignmentOffset) % nAlignment)
        {
            Chunk* pChunkAligned = GetChunkPtrFromDataPtr(reinterpret_cast<void*>(
                ((reinterpret_cast<size_t>(pData) + nAlignment + nAlignmentOffset - 1) & -nAlignment) - nAlignmentOffset));

            if (reinterpret_cast<size_t>(pChunkAligned) - reinterpret_cast<size_t>(pChunk) < 16)
                pChunkAligned = GetChunkAtOffset(pChunkAligned, nAlignment);

            const unsigned int nPrefixSize       = reinterpret_cast<char*>(pChunkAligned) - reinterpret_cast<char*>(pChunk);
            const unsigned int nChunkSizeAligned = GetChunkSize(pChunk) - nPrefixSize;

            if (GetChunkIsMMapped(pChunk))
            {
                pChunkAligned->mnPriorSize = pChunk->mnPriorSize + nPrefixSize;
                SetChunkSize(pChunkAligned, nChunkSizeAligned | 2);
                SetNextChunkPrevSize(pChunkAligned, nChunkSizeAligned);
                return GetDataPtrFromChunkPtr(pChunkAligned);
            }

            SetChunkSize(pChunkAligned, nChunkSizeAligned | 1);
            SetNextChunkPrevSize(pChunkAligned, nChunkSizeAligned);
            SetChunkInUseOffset(pChunkAligned, nChunkSizeAligned);
            SetChunkSizePreserveFlags(pChunk, nPrefixSize);
            pChunkAligned->mnPriorSize = nPrefixSize;

            const HeapValidationLevel nSavedLevel = mAutoHeapValidationLevel;

            mAutoHeapValidationLevel = kHeapValidationLevelNone;
            FreeInternal(GetDataPtrFromChunkPtr(pChunk));
            mAutoHeapValidationLevel = nSavedLevel;
            pChunk = pChunkAligned;
        }

        if (!GetChunkIsMMapped(pChunk) && GetChunkSize(pChunk) > nChunkSize + 16)
        {
            unsigned int nRemainderSize = GetChunkSize(pChunk) - nChunkSize;
            Chunk* const pRemainder     = GetChunkAtOffset(pChunk, nChunkSize);
            Chunk* const pNextChunk     = GetChunkAtOffset(pRemainder, nRemainderSize);

            SetChunkSize(pRemainder, nRemainderSize | 1);
            SetChunkSizePreserveFlags(pChunk, nChunkSize);

            const unsigned int nNextChunkSize = GetChunkSize(pNextChunk);

            if (GetChunkInUseOffset(pNextChunk, nNextChunkSize))
            {
                const HeapValidationLevel nSavedLevel = mAutoHeapValidationLevel;

                mAutoHeapValidationLevel = kHeapValidationLevelNone;
                FreeInternal(GetDataPtrFromChunkPtr(pRemainder));
                mAutoHeapValidationLevel = nSavedLevel;
            }
            else
            {
                UnlinkChunk(pNextChunk);
                nRemainderSize += nNextChunkSize;
                SetChunkSize(pRemainder, nRemainderSize | 1);
                SetNextChunkPrevSize(pRemainder, nRemainderSize);

                if (pRemainder == mpTopChunk || pNextChunk == mpTopChunk)
                    AdjustTopChunk(pRemainder, nRemainderSize);
                else
                {
                    Chunk* const pUnsortedBin = GetUnsortedBin();

                    LinkChunk(pRemainder, pUnsortedBin, pUnsortedBin->mpNextChunk);
                }
            }
        }
        return GetDataPtrFromChunkPtr(pChunk);
    }
    return 0;
}

void* GeneralAllocator::MallocAligned(size_t nSize, size_t nAlignment,
    size_t nAlignmentOffset, int nAllocationFlags) // 82B515B0
{
    PPMAutoMutex lock(mpMutex);
    return MallocAlignedInternal(nSize, nAlignment, nAlignmentOffset, nAllocationFlags);
}

void* GeneralAllocator::ReallocInternal(void* pData, size_t nNewSize, int nAllocationFlags) // 82B50DB0
{
    if (!pData)
        return MallocInternal(nNewSize, nAllocationFlags);

    const unsigned int nChunkSizeNew = GetChunkSizeFromDataSize(nNewSize);
    Chunk* const       pChunk        = GetChunkPtrFromDataPtr(pData);
    const unsigned int nChunkSize    = GetChunkSize(pChunk);
    void*              pReturnValue;

    if (!GetChunkIsMMapped(pChunk))
    {
        unsigned int nSizeAvailable;

        if (nChunkSizeNew <= nChunkSize)
            nSizeAvailable = nChunkSize;
        else
        {
            Chunk* const pNextChunk = GetChunkAtOffset(pChunk, nChunkSize);

            if (pNextChunk == mpTopChunk)
            {
                const unsigned int nTopSize = nChunkSize + GetChunkSize(pNextChunk);

                if (nTopSize >= nChunkSizeNew + 16)
                {
                    SetChunkSizePreserveFlags(pChunk, nChunkSizeNew);
                    AdjustTopChunk(GetChunkAtOffset(pChunk, nChunkSizeNew), nTopSize - nChunkSizeNew);
                    return GetDataPtrFromChunkPtr(pChunk);
                }
            }

            if (pNextChunk != mpTopChunk && !GetChunkIsInUse(pNextChunk) &&
                (nSizeAvailable = nChunkSize + GetChunkSize(pNextChunk)) >= nChunkSizeNew)
            {
                UnlinkChunk(pNextChunk);
            }
            else
            {
                void* const pNewData = MallocInternal(nChunkSizeNew - 7, nAllocationFlags);

                if (pNewData)
                {
                    Chunk* const pNewChunk = GetChunkPtrFromDataPtr(pNewData);

                    if (pNewChunk == pNextChunk)
                        nSizeAvailable = nChunkSize + GetChunkSize(pNewChunk);
                    else
                    {
                        const unsigned int nCopySize = nChunkSize - 4;

                        if (nCopySize > 32)
                            memcpy(pNewData, pData, nCopySize);
                        else
                        {
                            unsigned int*       pDest   = static_cast<unsigned int*>(pNewData);
                            const unsigned int* pSource = static_cast<const unsigned int*>(pData);

                            switch (nCopySize >> 2)
                            {
                            case 8: *pDest++ = *pSource++; // fall through
                            case 7: *pDest++ = *pSource++; // fall through
                            case 6: *pDest++ = *pSource++; // fall through
                            case 5: *pDest++ = *pSource++; // fall through
                            case 4: *pDest++ = *pSource++; // fall through
                            case 3: *pDest++ = *pSource++; // fall through
                            case 2: *pDest++ = *pSource++; // fall through
                            case 1: *pDest = *pSource;
                            }
                        }
                        FreeInternal(pData);
                        return GetDataPtrFromChunkPtr(pNewChunk);
                    }
                }
                else
                    return 0;
            }
        }

        const unsigned int nRemainderSize = nSizeAvailable - nChunkSizeNew;


        if (nRemainderSize < 16)
        {
            SetChunkSizePreserveFlags(pChunk, nSizeAvailable);
            SetChunkInUseOffset(pChunk, nSizeAvailable);
        }
        else
        {
            Chunk* const pRemainder = GetChunkAtOffset(pChunk, nChunkSizeNew);

            SetChunkSizePreserveFlags(pChunk, nChunkSizeNew);
            SetChunkSize(pRemainder, nRemainderSize | 1);
            SetNextChunkPrevSize(pRemainder, nRemainderSize);
            SetChunkInUseOffset(pRemainder, nRemainderSize);

            const HeapValidationLevel nSavedLevel = mAutoHeapValidationLevel;

            mAutoHeapValidationLevel = kHeapValidationLevelNone;
            FreeInternal(GetDataPtrFromChunkPtr(pRemainder));
            mAutoHeapValidationLevel = nSavedLevel;
        }
        pReturnValue = GetDataPtrFromChunkPtr(pChunk);
    }
    else
    {
        if (nChunkSizeNew + 4 <= nChunkSize)
            pReturnValue = pData;
        else
        {
            pReturnValue = MallocInternal(nChunkSizeNew - 7, nAllocationFlags);
            if (pReturnValue)
            {
                memcpy(pReturnValue, pData, nChunkSize - 8);
                FreeInternal(pData);
            }
        }
    }
    return pReturnValue;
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
    int nErrorCount = 0;

    if (mnCheckChunkReentrancyCount <= 1)
    {
        ++mnCheckChunkReentrancyCount;

        const unsigned int nChunkSize = GetChunkSize(pChunk);

        nErrorCount += CheckFailed(nChunkSize < 0x40000000);

        if (GetChunkIsMMapped(pChunk))
        {
            const CoreBlock* const pCoreBlock = FindCoreBlockForAddress(pChunk);

            nErrorCount += CheckFailed(pCoreBlock == 0);
            nErrorCount += CheckFailed(((reinterpret_cast<size_t>(pChunk) - pChunk->mnPriorSize) & (mnPageSize - 1)) == 0);
            nErrorCount += CheckFailed(((reinterpret_cast<size_t>(pChunk) + nChunkSize + 16) & (mnPageSize - 1)) == 0);
            nErrorCount += CheckFailed((reinterpret_cast<size_t>(pChunk) & 7) == 0);
        }
        else
        {
            const CoreBlock* const pCoreBlock = FindCoreBlockForAddress(pChunk);
            const char* const      pChunkEnd  = reinterpret_cast<const char*>(pChunk) + nChunkSize;

            nErrorCount += CheckFailed(pCoreBlock != 0);
            nErrorCount += CheckFailed(reinterpret_cast<const char*>(pChunk) >= pCoreBlock->mpCore);
            nErrorCount += CheckFailed(reinterpret_cast<const char*>(pChunk) < pCoreBlock->mpCore + pCoreBlock->mnSize);
            nErrorCount += CheckFailed(pChunkEnd < pCoreBlock->mpCore + pCoreBlock->mnSize);

            if (pChunk == mpTopChunk)
            {
                nErrorCount += CheckFailed(GetChunkIsListHead(pChunk));
                nErrorCount += CheckFailed(nChunkSize >= 16);
                nErrorCount += CheckFailed(GetPrevChunkIsInUse(pChunk) != 0);
            }
            else if (mHeadCoreBlock.mpNextCoreBlock == mHeadCoreBlock.mpPrevCoreBlock)
            {
                nErrorCount += CheckFailed(reinterpret_cast<const char*>(pChunk) >= pCoreBlock->mpCore);
                nErrorCount += CheckFailed(pChunkEnd <= reinterpret_cast<const char*>(GetFenceChunk(pCoreBlock)));
            }
        }

        --mnCheckChunkReentrancyCount;
    }
    return nErrorCount;
}
int GeneralAllocator::CheckFreeChunk(const Chunk* pChunk) // 82B4E498
{
    PPMAutoMutex lock(mpMutex);
    const unsigned int nChunkSize  = GetChunkSize(pChunk);
    const Chunk* const pNextChunk  = GetChunkAtOffset(pChunk, nChunkSize);
    int                nErrorCount = CheckChunk(pChunk);

    nErrorCount += CheckFailed(!GetChunkIsInUse(pChunk));
    nErrorCount += CheckFailed(!GetChunkIsMMapped(pChunk));

    if (nChunkSize >= 16)
    {
        nErrorCount += CheckFailed((nChunkSize & 7) == 0);
        nErrorCount += CheckFailed((reinterpret_cast<size_t>(pChunk) & 7) == 0);
        nErrorCount += CheckFailed(pNextChunk->mnPriorSize == nChunkSize);
        nErrorCount += CheckFailed(GetPrevChunkIsInUse(pChunk) != 0);
        nErrorCount += CheckFailed(pChunk == mpTopChunk || GetChunkIsInUse(pNextChunk));
        nErrorCount += CheckFailed(pChunk->mpNextChunk->mpPrevChunk == pChunk);
        nErrorCount += CheckFailed(pChunk->mpPrevChunk->mpNextChunk == pChunk);

        if (pChunk == pChunk->mpNextChunk || pChunk == pChunk->mpPrevChunk)
        {
            nErrorCount += CheckFailed(pChunk->mpPrevChunk == pChunk->mpNextChunk);
            nErrorCount += CheckFailed(pChunk == mpTopChunk);
        }
    }
    else
        nErrorCount += CheckFailed(nChunkSize <= 4);
    return nErrorCount;
}
int GeneralAllocator::CheckUsedChunk(const Chunk* pChunk) // 82B4E630
{
    PPMAutoMutex lock(mpMutex);
    int nErrorCount = CheckChunk(pChunk);

    if (!GetChunkIsMMapped(pChunk))
    {
        nErrorCount += CheckFailed(GetChunkIsInUse(pChunk) != 0);

        const Chunk* const pNextChunk = GetNextChunk(pChunk);

        if (!GetPrevChunkIsInUse(pChunk))
            nErrorCount += CheckFailed(GetNextChunk(GetPrevChunk(pChunk)) == pChunk);

        if (pNextChunk == mpTopChunk)
        {
            nErrorCount += CheckFailed(GetPrevChunkIsInUse(pNextChunk) != 0);
            nErrorCount += CheckFailed(GetChunkSize(pNextChunk) >= 16);
        }
    }
    return nErrorCount;
}
int GeneralAllocator::CheckMMappedChunk(const Chunk* pChunk) // 82B4E720
{
    PPMAutoMutex lock(mpMutex);
    int nErrorCount = CheckChunk(pChunk);

    nErrorCount += CheckFailed(GetChunkIsMMapped(pChunk) != 0);

    const Chunk* pList = mHeadMMapChunk.mpNextChunk;

    while (pList != &mHeadMMapChunk && GetMMapChunk(pList) != pChunk)
        pList = pList->mpNextChunk;
    nErrorCount += CheckFailed(pList != &mHeadMMapChunk);
    return nErrorCount;
}
int GeneralAllocator::CheckState(HeapValidationLevel nLevel) // 82B4E7D8
{
    PPMAutoMutex lock(mpMutex);
    int nErrorCount = 0;

    if (nLevel >= kHeapValidationLevelBasic)
    {
        unsigned int nFastBinTotal = 0;

        if (!mpTopChunk || mpTopChunk == GetInitialTopChunk())
            return nErrorCount;

        nErrorCount += CheckFailed(mnMaxFastBinChunkSize < 80);

        if (nLevel >= kHeapValidationLevelDetail)
        {
            int i;

            for (i = 0; i < 10; ++i)
            {
                const Chunk* pChunk = mpFastBinArray[i];
                int          nCount = 0;

                while (pChunk && nCount < 2000000)
                {
                    nErrorCount += CheckFailed(FindCoreBlockForAddress(pChunk));
                    nErrorCount += CheckFailed(GetChunkIsFastBin(pChunk));
                    nErrorCount += CheckFailed(GetChunkIsInternal(pChunk));
                    pChunk = pChunk->mpNextChunk;
                    ++nCount;
                    nErrorCount += CheckFailed(nCount < 2000000);
                }
            }

            for (i = 0; i < 256; i += 2)
            {
                const Chunk* const pChunk = mpBinArray[i];

                if (i < 2)
                    nErrorCount += CheckFailed(pChunk == 0);
                else
                {
                    nErrorCount += CheckFailed(pChunk != 0);
                    const Chunk* pNext      = pChunk->mpNextChunk;
                    int          nHeadCount = 0;

                    if (pNext == GetChunkPtrFromDataPtr(&mpBinArray[i]))
                        ++nHeadCount;
                    // The bin is read again at each step: the PS3 reloads it behind its calls (0xDF5DDC).
                    while (pNext != mpBinArray[i])
                    {
                        if (pNext == GetChunkPtrFromDataPtr(&mpBinArray[i]))
                            ++nHeadCount;
                        else
                            nErrorCount += CheckFailed(FindCoreBlockForAddress(pNext));
                        pNext = pNext->mpNextChunk;
                    }
                    nErrorCount += CheckFailed(nHeadCount != 0);
                }
            }

            const unsigned int nMaxFastBinChunkSize = GetMaxFastBinChunkSize();

            nErrorCount += CheckFailed(mnTopPad < 100000);
            nErrorCount += CheckFailed(mpInitialTopChunk != 0);
            nErrorCount += CheckFailed((mnPageSize & (mnPageSize - 1)) == 0);
            nErrorCount += CheckFailed(nMaxFastBinChunkSize <= 88);

            const int    nMaxFastBinIndex = GetFastBinIndexFromChunkSize(nMaxFastBinChunkSize);

            for (i = 0; i < 10; ++i)
            {
                const Chunk* pChunk = mpFastBinArray[i];

                if (i > nMaxFastBinIndex)
                    nErrorCount += CheckFailed(pChunk == 0);
                while (pChunk)
                {
                    nFastBinTotal += GetChunkSize(pChunk);
                    nErrorCount += CheckFailed(static_cast<int>(GetFastBinIndexFromChunkSize(GetChunkSize(pChunk))) == i);
                    pChunk = pChunk->mpNextChunk;
                }
            }
            if (nFastBinTotal)
                nErrorCount += CheckFailed(GetFastBinChunksExist());

            for (i = 1; i < 128; ++i)
            {
                const Chunk* const pBin = GetBin(i);

                if (i >= 2)
                {
                    const bool bBinBit   = GetBinBitmapBit(i) != 0;
                    const bool bNotEmpty = pBin != GetLastChunkInBin(pBin);

                    // The bit and the bin must agree; the second test adds nothing (0x82B4EABC..0x82B4EB14).
                    if (!bBinBit)
                        nErrorCount += CheckFailed(!bNotEmpty);
                    else if (bNotEmpty)
                        nErrorCount += CheckFailed(bBinBit);
                }

                for (const Chunk* pChunk = GetLastChunkInBin(pBin); pChunk != pBin; pChunk = pChunk->mpPrevChunk)
                {
                    nErrorCount += CheckFreeChunk(pChunk);

                    const unsigned int nSize = GetChunkSize(pChunk);

                    if (i >= 2)
                    {
                        nErrorCount += CheckFailed(GetBinIndexFromChunkSize(nSize) == i);
                        if (!SizeIsWithinSmallBinRange(nSize))
                            nErrorCount += CheckFailed(pChunk->mpPrevChunk == pBin || GetChunkSize(pChunk->mpPrevChunk) >= nSize);
                    }

                    const Chunk* pNext = GetChunkAtOffset(pChunk, nSize);

                    while (!GetChunkIsFenceChunk(pNext) && GetChunkIsInUse(pNext) && GetChunkSize(pNext) >= 16)
                    {
                        nErrorCount += CheckUsedChunk(pNext);
                        pNext = GetNextChunk(pNext);
                    }
                }
            }

            for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
            {
                nErrorCount += CheckFailed(GetChunkIsMMapped(pList));
                nErrorCount += CheckFailed(GetChunkIsMMapped(GetMMapChunk(pList)));
            }
        }

        nErrorCount += CheckChunk(mpTopChunk);
        nErrorCount += CheckFailed(mnMMapCount >= 0);
        nErrorCount += CheckFailed(mnMMapCount <= mnMMapMaxAllowed);
    }

    if (nLevel >= kHeapValidationLevelFull)
    {
        for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
            nErrorCount += CheckMMappedChunk(GetMMapChunk(pList));

        for (const CoreBlock* pCoreBlock = mHeadCoreBlock.mpNextCoreBlock; pCoreBlock != &mHeadCoreBlock;
             pCoreBlock = pCoreBlock->mpNextCoreBlock)
        {
            const Chunk*       pChunk = reinterpret_cast<const Chunk*>(pCoreBlock->mpCore);
            const Chunk* const pFence = GetFenceChunk(pCoreBlock);

            while (pChunk < pFence)
            {
                const int bInUse = GetChunkIsInUse(pChunk);

                if (bInUse)
                    nErrorCount += CheckUsedChunk(pChunk);
                else
                    nErrorCount += CheckFreeChunk(pChunk);

                if (!bInUse && pChunk == pChunk->mpNextChunk)
                {
                    nErrorCount += CheckFailed(pChunk == mpTopChunk);
                    break;
                }
                pChunk = GetNextChunk(pChunk);
            }
        }
    }
    return nErrorCount;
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
void GeneralAllocator::GetBlockInfoForChunk(const Chunk* pChunk, BlockInfo* pBlockInfo, const void* pCore) const // 82B4F2C8
{
    const unsigned int nChunkSize = GetChunkSize(pChunk);
    const int          bMMapped   = GetChunkIsMMapped(pChunk);
    const int          bInUse     = GetChunkIsInUse(pChunk);

    pBlockInfo->mpCore = pCore;

    if (bInUse)
    {
        void* const  pData       = GetDataPtrFromChunkPtr(pChunk);
        const int    bInternal   = GetChunkIsInternal(pChunk);
        const size_t nUsableSize = GetUsableSize(pData);

        pBlockInfo->mpBlock    = pChunk;
        pBlockInfo->mBlockType = bInternal ? 16 : 2;
        if (bMMapped)
        {
            pBlockInfo->mnBlockSize    = pChunk->mnPriorSize + nChunkSize + 16;
            pBlockInfo->mpData         = pData;
            pBlockInfo->mnDataSize     = nUsableSize;
            pBlockInfo->mbMemoryMapped = true;
        }
        else
        {
            pBlockInfo->mnBlockSize    = nChunkSize;
            pBlockInfo->mpData         = pData;
            pBlockInfo->mnDataSize     = nUsableSize;
            pBlockInfo->mbMemoryMapped = false;
        }
    }
    else
    {
        pBlockInfo->mpBlock        = pChunk;
        pBlockInfo->mnBlockSize    = nChunkSize;
        pBlockInfo->mBlockType     = 4;
        pBlockInfo->mpData         = GetPostHeaderPtrFromChunkPtr(pChunk);
        pBlockInfo->mnDataSize     = GetChunkSize(pChunk) - 16;
        pBlockInfo->mbMemoryMapped = false;
    }
}
void GeneralAllocator::GetBlockInfoForCoreBlock(const CoreBlock* pCoreBlock, BlockInfo* pBlockInfo) const
{
    pBlockInfo->mpCore         = pCoreBlock->mpCore;
    pBlockInfo->mBlockType     = 8;
    pBlockInfo->mpBlock        = pCoreBlock->mpCore;
    pBlockInfo->mnBlockSize    = pCoreBlock->mnSize;
    pBlockInfo->mbMemoryMapped = false;
}
void* GeneralAllocator::TakeSnapshot(int nFlags, bool bMakeCopy, void* pStorage, size_t nStorageSize) // 82B511B0
{
    PPMAutoMutex lock(mpMutex);
    Snapshot* pSnapshot = 0;

    if (bMakeCopy)
    {
        if (GetFastBinChunksExist())
            ClearFastBins();

        size_t nBlockInfoCount = 0;

        // The first pass counts, the second one fills.
        for (unsigned int nPass = 0; nPass < 2; ++nPass)
        {
            size_t nCount = 0;

            if (nPass)
            {
                nBlockInfoCount += 4;

                const size_t nSnapshotSize = sizeof(Snapshot) + nBlockInfoCount * sizeof(BlockInfo);
                void*        pMemory;

                if (pStorage && nStorageSize < nSnapshotSize)
                    pStorage = 0;
                if (pStorage)
                    pMemory = pStorage;
                else
                    pMemory = MallocInternal(nSnapshotSize, 0x80000000);

                if (pMemory)
                {
                    if (!pStorage)
                        SetChunkIsInternal(GetChunkPtrFromDataPtr(pMemory));
                    memset(pMemory, 0, nSnapshotSize);
                    pSnapshot = new(pMemory) Snapshot(nSnapshotSize, nFlags);
                    pSnapshot->mnSizeOfThis     = nSnapshotSize;
                    pSnapshot->mbUserAllocated  = (pStorage != 0);
                    pSnapshot->mbDynamic        = false;
                    pSnapshot->mnBlockInfoCount = nBlockInfoCount;
                    pSnapshot->mnBlockInfoIndex = 0;
                }
                if (nBlockInfoCount == 4)
                    return pSnapshot;
            }

            for (const CoreBlock* pCoreBlock = mHeadCoreBlock.mpNextCoreBlock; pCoreBlock != &mHeadCoreBlock;
                 pCoreBlock = pCoreBlock->mpNextCoreBlock)
            {
                if (nFlags & 8)
                {
                    if (nPass && nCount < nBlockInfoCount)
                        GetBlockInfoForCoreBlock(pCoreBlock, &pSnapshot->mBlockInfo[nCount]);
                    ++nCount;
                }

                if (nFlags & (2 | 4))
                {
                    const Chunk*       pChunk = reinterpret_cast<const Chunk*>(pCoreBlock->mpCore);
                    const Chunk* const pFence = GetFenceChunk(pCoreBlock);

                    while (pChunk < pFence)
                    {
                        const int bInUse = GetChunkIsInUse(pChunk);

                        if (bInUse)
                        {
                            if ((nFlags & 2) && ((nFlags & 16) || !GetChunkIsInternal(pChunk)))
                            {
                                if (nPass && nCount < nBlockInfoCount)
                                    GetBlockInfoForChunk(pChunk, &pSnapshot->mBlockInfo[nCount], pCoreBlock->mpCore);
                                ++nCount;
                            }
                        }
                        else
                        {
                            if ((nFlags & 4) && ((nFlags & 16) || !GetChunkIsInternal(pChunk)))
                            {
                                if (nPass && nCount < nBlockInfoCount)
                                    GetBlockInfoForChunk(pChunk, &pSnapshot->mBlockInfo[nCount], pCoreBlock->mpCore);
                                ++nCount;
                            }
                        }
                        if (!bInUse && pChunk == pChunk->mpNextChunk)
                            break;
                        pChunk = GetNextChunk(pChunk);
                    }
                }
            }

            if (nFlags & 2)
            {
                for (const Chunk* pList = mHeadMMapChunk.mpNextChunk; pList != &mHeadMMapChunk; pList = pList->mpNextChunk)
                {
                    const Chunk* const pChunk = GetMMapChunk(pList);

                    if ((nFlags & 16) || !GetChunkIsInternal(pList))
                    {
                        // The list's prior size is taken off a second time for the core field (0x82B51470).
                        if (nPass && nCount < nBlockInfoCount)
                            GetBlockInfoForChunk(pChunk, &pSnapshot->mBlockInfo[nCount],
                                                 GetChunkAtOffset(pChunk, -static_cast<int>(pList->mnPriorSize)));
                        ++nCount;
                    }
                }
            }

            nBlockInfoCount = nCount;
            if (nPass)
                pSnapshot->mnBlockInfoCount = nBlockInfoCount;
        }
    }
    else
    {
        void* pMemory;

        if (pStorage && nStorageSize < sizeof(Snapshot))
            pStorage = 0;
        if (pStorage)
            pMemory = pStorage;
        else
            pMemory = MallocInternal(sizeof(Snapshot), 0x80000000);

        if (pMemory)
        {
            if (!pStorage)
                SetChunkIsInternal(GetChunkPtrFromDataPtr(pMemory));
            memset(pMemory, 0, sizeof(Snapshot));
            pSnapshot = new(pMemory) Snapshot(sizeof(Snapshot), nFlags);
            pSnapshot->mnSizeOfThis       = sizeof(Snapshot);
            pSnapshot->mbUserAllocated    = (pStorage != 0);
            pSnapshot->mbDynamic          = true;
            pSnapshot->mpCurrentCoreBlock = mHeadCoreBlock.mpNextCoreBlock;
            pSnapshot->mpCurrentChunk     = 0;
            pSnapshot->mpCurrentMChunk    = mHeadMMapChunk.mpNextChunk;
        }
    }
    return pSnapshot;
}
const GeneralAllocator::BlockInfo* GeneralAllocator::ReportNext(const void* pContext, int nFlags) // 82B4F3A8
{
    Snapshot* const pSnapshot = static_cast<Snapshot*>(const_cast<void*>(pContext));

    if (pSnapshot && pSnapshot->mnMagicNumber == 0x534e4150)
    {
        if (pSnapshot->mbDynamic)
        {
            nFlags &= pSnapshot->mnBlockTypeFlags;

            while (pSnapshot->mpCurrentCoreBlock != &mHeadCoreBlock)
            {
                const Chunk* pFence = 0;

                if (pSnapshot->mpCurrentCoreBlock->mnSize)
                {
                    pFence = GetFenceChunk(pSnapshot->mpCurrentCoreBlock);

                    if (pSnapshot->mpCurrentChunk)
                        pSnapshot->mpCurrentChunk = GetNextChunk(pSnapshot->mpCurrentChunk);
                    else
                        pSnapshot->mpCurrentChunk = reinterpret_cast<Chunk*>(pSnapshot->mpCurrentCoreBlock->mpCore);

                    while (pSnapshot->mpCurrentChunk != pFence)
                    {
                        if (ChunkMatchesBlockType(pSnapshot->mpCurrentChunk, nFlags))
                            break;
                        pSnapshot->mpCurrentChunk = GetNextChunk(pSnapshot->mpCurrentChunk);
                    }

                    if (pSnapshot->mpCurrentChunk != pFence)
                        break;
                }

                if (!pSnapshot->mpCurrentCoreBlock->mnSize || pSnapshot->mpCurrentChunk == pFence)
                {
                    do
                    {
                        pSnapshot->mpCurrentCoreBlock = pSnapshot->mpCurrentCoreBlock->mpNextCoreBlock;
                    } while (pSnapshot->mpCurrentCoreBlock != &mHeadCoreBlock && !pSnapshot->mpCurrentCoreBlock->mnSize);
                    pSnapshot->mpCurrentChunk = 0;
                }
            }

            if (pSnapshot->mpCurrentCoreBlock != &mHeadCoreBlock)
            {
                GetBlockInfoForChunk(pSnapshot->mpCurrentChunk, pSnapshot->mBlockInfo, pSnapshot->mpCurrentCoreBlock->mpCore);
                return pSnapshot->mBlockInfo;
            }

            if (nFlags & 2)
            {
                while (pSnapshot->mpCurrentMChunk != &mHeadMMapChunk)
                {
                    const Chunk* const pChunk = GetMMapChunk(pSnapshot->mpCurrentMChunk);

                    pSnapshot->mpCurrentMChunk = pSnapshot->mpCurrentMChunk->mpNextChunk;
                    if ((nFlags & 16) || !GetChunkIsInternal(pChunk))
                    {
                        GetBlockInfoForChunk(pChunk, pSnapshot->mBlockInfo, GetPrevChunk(pChunk));
                        return pSnapshot->mBlockInfo;
                    }
                }
            }
        }
        else
        {
            while (pSnapshot->mnBlockInfoIndex < pSnapshot->mnBlockInfoCount)
            {
                if (pSnapshot->mBlockInfo[pSnapshot->mnBlockInfoIndex].mBlockType & nFlags)
                    break;
                ++pSnapshot->mnBlockInfoIndex;
            }
            if (pSnapshot->mnBlockInfoIndex < pSnapshot->mnBlockInfoCount)
                return &pSnapshot->mBlockInfo[pSnapshot->mnBlockInfoIndex++];
        }
    }
    return 0;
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
