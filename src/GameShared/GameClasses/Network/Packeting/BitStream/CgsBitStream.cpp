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
        // Locals as DWARF CgsBitStream.cpp:102-104 / :118-119 declares them.
        s32 liBitsInFirstWord;
        s32 liBitsInSecondWord;
        u64 luMask;

        CGS_ASSERT_AT(liNumBits > 0 && liNumBits <= KI_MAX_BITS,
                      "liNumBits > 0 && liNumBits <= KI_MAX_BITS", CGS_ARTIST_FILE, 107);

        // A full-width field shifts the all-ones mask by zero.
        luMask = (1ull << liNumBits) - 1;
        luValue &= luMask;
        if (miBitWritePosition + liNumBits > miBufferSizeInBits)
        {
            return false;
        }

        s32 liWordNum = miBitWritePosition >> 6;
        s32 liBitOffset = miBitWritePosition & 63;
        miBitWritePosition += liNumBits;

        liBitsInFirstWord = 64 - liBitOffset;
        liBitsInSecondWord = liNumBits - liBitsInFirstWord;
        if (liBitsInSecondWord > 0)
        {
            mpuBuffer[liWordNum] &= ~((1ull << liBitsInFirstWord) - 1);
            mpuBuffer[liWordNum] |= luValue >> liBitsInSecondWord;
            mpuBuffer[liWordNum + 1] = luValue << (64 - liBitsInSecondWord);
        }
        else
        {
            // A write that starts on a word boundary has liBitsInFirstWord == 64: the PowerPC sld
            // returns 0 for a 64-bit shift, as ARTIST relies on at 0x828713E8. X360-only form (x64 shl differs).
            luMask = (1ull << liBitsInFirstWord) - (1ull << (liBitsInFirstWord - liNumBits));
            mpuBuffer[liWordNum] &= ~luMask;
            mpuBuffer[liWordNum] |= luValue << (liBitsInFirstWord - liNumBits);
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

        s32 liWordNum = miBitReadPosition >> 6;
        s32 liBitOffset = miBitReadPosition & 63;
        miBitReadPosition += liNumBits;
        liBitsInFirstWord = 64 - liBitOffset;
        liBitsInSecondWord = liNumBits - liBitsInFirstWord;

        if (liBitsInSecondWord > 0)
        {
            luFirstValue = mpuBuffer[liWordNum] & ((1ull << liBitsInFirstWord) - 1);
            luSecondValue = mpuBuffer[liWordNum + 1] >> (64 - liBitsInSecondWord);
            return (luFirstValue << liBitsInSecondWord) + luSecondValue;
        }
        return (mpuBuffer[liWordNum] >> (liBitsInFirstWord - liNumBits)) & ((1ull << liNumBits) - 1);
    }
}
