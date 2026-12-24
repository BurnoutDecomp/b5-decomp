#include "GameShared/GameClasses/Memory/DataStream/CgsDataStreamResultPoster.h"

#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"  // CgsCore::MemCpy

namespace CgsMemory
{
    // X360 0x82867FF0.
    // Binds this poster to lpReader and registers it as a user of the reader's
    // stream. numUsers is packed into bits 48-51 of the reader's mEncodedStatus
    // (KU_NUM_USERS_BIT/MASK); this atomically increments just that nibble via a
    // compare-and-swap retry loop, preserving the numResults (bits 0-23) and
    // dataBufferUsed (bits 24-47) fields untouched.
    //
    // Same CAS idiom as AddResults / DataStreamCommandReader::Construct, using
    // the committed Futex::AtomicUint64 (GetValue/SetValueConditional) rather
    // than the raw ldarx/stdcx the X360 asm inlines.
    void DataStreamResultPoster::Construct(DataStreamResultReader* lpReader)
    {
        mpReader = lpReader;

        bool lbSet;
        do
        {
            const u64 luCurrent = mpReader->mEncodedStatus.GetValue();
            u8 lucNumUsers;
            u32 luCount;
            u32 luBufferUsed;
            DataStreamResultReader::DecodeStatus(luCurrent, &lucNumUsers, &luCount, &luBufferUsed);
            const u64 luNext = DataStreamResultReader::EncodeStatus(static_cast<u8>(lucNumUsers + 1),
                                                                  luCount, luBufferUsed);
            lbSet = mpReader->mEncodedStatus.SetValueConditional(luNext, luCurrent);
        } while (!lbSet);
    }

    // X360 0x82868070.
    // Unregisters this poster as a user of its bound reader's stream: atomically
    // decrements the reader's packed numUsers nibble via the same compare-and-
    // swap retry loop as Construct, preserving numResults and dataBufferUsed.
    void DataStreamResultPoster::Destruct()
    {
        bool lbSet;
        do
        {
            const u64 luCurrent = mpReader->mEncodedStatus.GetValue();
            u8 lucNumUsers;
            u32 luCount;
            u32 luBufferUsed;
            DataStreamResultReader::DecodeStatus(luCurrent, &lucNumUsers, &luCount, &luBufferUsed);
            const u64 luNext = DataStreamResultReader::EncodeStatus(static_cast<u8>(lucNumUsers - 1),
                                                                  luCount, luBufferUsed);
            lbSet = mpReader->mEncodedStatus.SetValueConditional(luNext, luCurrent);
        } while (!lbSet);
    }

    // X360 0x828680F0.
    // Atomically reserves liResultCount slots at the end of the reader's result
    // stream, then block-copies the records in. The reader's packed status word
    // (mEncodedStatus) carries numResults[bits 0-23], dataBufferUsed[bits 24-47]
    // and numUsers[bits 48-51]; this only advances the numResults field while
    // preserving the rest, via a compare-and-swap retry loop.
    //
    // Returns the index of the first reserved slot (the pre-increment numResults),
    // or -1 if there is no room (numResults + count would exceed miMaxResults).
    //
    // Asm member accesses (through this->mpReader):
    //   *(reader+0)  = mEncodedStatus    (64-bit packed status; ldarx/stdcx CAS)
    //   *(reader+20) = miMaxResults      (capacity check)
    //   *(reader+16) = miResultSize      (stride; copy skipped when 0)
    //   *(reader+8)  = mpcResultBuffer   (copy destination base)
    // XMemCpy(dest = miResultSize*firstSlot + mpcResultBuffer, src = lpResults,
    //         count = miResultSize*liResultCount).
    s32 DataStreamResultPoster::AddResults(void* lpResults, s32 liResultCount)
    {
        u64 luCurrEncodedValue;
        u8  luCurrNumUsers;
        u32 luCurrNumResults;
        u32 luCurrDataBufferUsed;
        u64 luNewEncodedValue;
        bool lbSetResult;

        do
        {
            luCurrEncodedValue = GetReaderEncodedStatus();
            DataStreamResultReader::DecodeStatus(luCurrEncodedValue, &luCurrNumUsers, &luCurrNumResults, &luCurrDataBufferUsed);
            if (luCurrNumResults + liResultCount > static_cast<u32>(mpReader->miMaxResults))
            {
                return -1;
            }

            luNewEncodedValue = DataStreamResultReader::EncodeStatus(luCurrNumUsers, luCurrNumResults + liResultCount,
                                                                     luCurrDataBufferUsed);
            lbSetResult = SetReaderEncodedStatusConditional(luNewEncodedValue, luCurrEncodedValue);
        } while (!lbSetResult);

        if (GetResultSize() > 0)
        {
            char* lpcDest = mpReader->mpcResultBuffer + luCurrNumResults * GetResultSize();
            CgsCore::MemCpy(lpcDest, lpResults, GetResultSize() * liResultCount);
        }

        return static_cast<s32>(luCurrNumResults);
    }
}
