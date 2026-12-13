// cLionBlockAlloc -- Lion runtime fixed-size block allocator implementation.
//
// Vendor code (eauk_lion), reconstructed from the X360 asm/pseudocode at
//   0x8290A888 cLionBlockAlloc::Init
//   0x829082A0 cLionBlockAlloc::DeInit
//   0x82908328 cLionBlockAlloc::Alloc
// against the DWARF layout in LionBlockAlloc.h. Behaviour is store-for-store faithful to
// the X360 build; members are addressed by name.

#include "SDKs/Packages/Lion/Final/eauk_lion/Dev/LionRuntime/include/LionBlockAlloc.h"

namespace
{
// The X360 build tags every Lion allocation with a (group, file, name) TagValuePair chain.
const char* const KPC_BLOCKALLOC_FILE =
    "d:\\p4\\b5_main\\burnout\\main\\code\\sdks\\packages\\lion\\final\\eauk_lion\\dev\\lionruntime\\include/LionBlockAlloc.cpp";
const char* const KPC_BLOCKALLOC_BITS = "cLionBlockAlloc::bits::";
const char* const KPC_BLOCKALLOC_DATA = "cLionBlockAlloc::data::";
}  // namespace

void cLionBlockAlloc::Init(EA::Allocator::ITaggedAllocator* apAllocator, u32 aItemSize, u32 aItemCount)
{
    mpAllocator    = apAllocator;
    mItemSize      = static_cast<s32>(aItemSize);
    mItemCount     = static_cast<s32>(aItemCount);
    mBitBlockCount = (mItemCount + 31) / 32;
    mIndexLast     = 0;
    mAllocCount    = 0;

    // Bitmap: one 32-bit word per 32 items.
    mpBits = static_cast<u32*>(mpAllocator->Alloc(
        4u * static_cast<u32>(mBitBlockCount),
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_BLOCKALLOC_BITS)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BLOCKALLOC_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, static_cast<s32>(35))));

    // Item storage: mItemCount * mItemSize bytes.
    const s32 lDataBytes = mItemCount * mItemSize;
    mpData = static_cast<u8*>(mpAllocator->Alloc(
        lDataBytes,
        EA::TagValuePair(KU_TAG_NAME, static_cast<const void*>(KPC_BLOCKALLOC_DATA)) +
        EA::TagValuePair(KU_TAG_FILE, static_cast<const void*>(KPC_BLOCKALLOC_FILE)) +
        EA::TagValuePair(KU_TAG_LINE, static_cast<s32>(39))));

    Flush();
}

void cLionBlockAlloc::DeInit()
{
    if (mpBits)
    {
        mpAllocator->Free(mpBits, 0);
        mpBits = 0;
    }
    if (mpData)
    {
        mpAllocator->Free(mpData, 0);
        mpData = 0;
    }
}

void* cLionBlockAlloc::Alloc()
{
    s32 lLeft = mBitBlockCount;
    s32 lIndex = mIndexLast;
    while (lLeft != 0)
    {
        const u32 lBits = mpBits[lIndex];
        if (lBits != ~0u)
        {
            // Find the first clear bit in this word.
            u32 lMask = 1;
            u32 lOff = 0;
            while ((lMask & lBits) != 0)
            {
                lMask *= 2;
                ++lOff;
            }

            mpBits[lIndex] |= lMask;

            mIndexLast  = lIndex;
            mAllocCount = mAllocCount + 1;

            return mpData + (32 * lIndex + lOff) * mItemSize;
        }
        if (++lIndex >= mBitBlockCount)
        {
            lIndex = 0;
        }
        --lLeft;
    }

    return 0;
}

void cLionBlockAlloc::DeAlloc(void* apEntry)
{
    if (!apEntry)
    {
        return;
    }

    // ARTIST 0x829083D8..0x82908414 tests the offset against both ends of the pool (`cmpwi cr6, r11, 0 ; bltlr`,
    // `cmpw cr6, r11, mItemCount ; bgelr`) before it clears the bit, so a pointer outside the pool is ignored.
    s32 lOff = static_cast<s32>((static_cast<u8*>(apEntry) - mpData) / mItemSize);
    if (lOff >= 0 && lOff < mItemCount)
    {
        u32 lMask = 1u << (lOff & 31);
        mpBits[lOff >> 5] &= ~lMask;
        mAllocCount = mAllocCount - 1;
    }
}

void cLionBlockAlloc::Flush()
{
    u32* lpBits = mpBits;
    for (s32 i = 0; i < mBitBlockCount; ++i)
        *lpBits++ = 0;
    mAllocCount = 0;
    mIndexLast  = 0;
}
