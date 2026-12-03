#include "GameShared/GameClasses/Network/Packeting/BitStream/CgsBitStream.h"
#include "GameShared/GameClasses/Core/CgsAssertMessageAt.h"   // CGS_ASSERT at ARTIST locations
#include "GameShared/GameClasses/Core/CgsAssert.h"

#define CGS_ARTIST_FILE "..\\..\\..\\GameShared\\GameClasses\\Network\\Packeting\\BitStream\\CgsBitStream.cpp"

namespace CgsNetwork
{
    bool BitStream::Prepare(u8* lpu8Buffer, s32 liBufferReadOffsetInBits,
                            s32 liBufferWriteOffsetInBits, s32 liBufferLengthInBits)
    {
        PrepareCursors(lpu8Buffer, liBufferReadOffsetInBits,
                       liBufferWriteOffsetInBits, liBufferLengthInBits);
        return true;
    }

    bool BitStream::AddBits(u64 luValue, s32 liNumBits)
    {
        CGS_ASSERT_AT(liNumBits > 0 && liNumBits <= KI_MAX_BITS,
                      "liNumBits > 0 && liNumBits <= KI_MAX_BITS", CGS_ARTIST_FILE, 107);

        // A full-width field shifts the all-ones mask by zero.
        const u64 luMask = (1ull << liNumBits) - 1;
        const u64 luMaskedValue = luValue & luMask;
        const s32 liEndPosition = miBitWritePosition + liNumBits;
        if (liEndPosition > miBufferSizeInBits)
        {
            return false;
        }

        const s32 liWordNum = miBitWritePosition >> 6;
        const s32 liBitOffset = miBitWritePosition & 63;
        miBitWritePosition = liEndPosition;

        const s32 liBitsInFirstWord = 64 - liBitOffset;
        const s32 liBitsInSecondWord = liNumBits - liBitsInFirstWord;
        if (liBitsInSecondWord > 0)
        {
            mpuBuffer[liWordNum] &= ~((1ull << liBitsInFirstWord) - 1);
            mpuBuffer[liWordNum] |= luMaskedValue >> liBitsInSecondWord;
            mpuBuffer[liWordNum + 1] = luMaskedValue << (64 - liBitsInSecondWord);
        }
        else
        {
            const s32 liShift = liBitsInFirstWord - liNumBits;
            mpuBuffer[liWordNum] &= ~(luMask << liShift);
            mpuBuffer[liWordNum] |= luMaskedValue << liShift;
        }
        return true;
    }

    u64 BitStream::GetBits(s32 liNumBits)
    {
        // Locals as DWARF CgsBitStream.cpp:154-157 / :165-166 declares them.
        u64 luFirstValue;
        u64 luSecondValue;
        s32 liBitsInFirstWord;
        s32 liBitsInSecondWord;

        CGS_ASSERT_AT(liNumBits > 0 && liNumBits <= KI_MAX_BITS,
                      "liNumBits > 0 && liNumBits <= KI_MAX_BITS", CGS_ARTIST_FILE, 160);
        CGS_ASSERT_AT(miBitReadPosition + liNumBits <= miBufferSizeInBits,
                      "miBitReadPosition + liNumBits <= miBufferSizeInBits", CGS_ARTIST_FILE, 163);
        CGS_ASSERT_AT(miBitReadPosition + liNumBits <= miBitWritePosition,
                      "miBitReadPosition + liNumBits <= miBitWritePosition", CGS_ARTIST_FILE, 164);

        s32 liBitOffset = miBitReadPosition & 63;
        s32 liWordNum = miBitReadPosition >> 6;
        const s32 liEndPosition = miBitReadPosition + liNumBits;
        liBitsInFirstWord = 64 - liBitOffset;
        liBitsInSecondWord = liNumBits - liBitsInFirstWord;
        miBitReadPosition = liEndPosition;

        if (liBitsInSecondWord > 0)
        {
            luFirstValue = mpuBuffer[liWordNum] & ((1ull << liBitsInFirstWord) - 1);
            luSecondValue = mpuBuffer[liWordNum + 1] >> (64 - liBitsInSecondWord);
            return (luFirstValue << liBitsInSecondWord) + luSecondValue;
        }
        const u64 luMask = (1ull << liNumBits) - 1;
        return (mpuBuffer[liWordNum] >> (liBitsInFirstWord - liNumBits)) & luMask;
    }
}
