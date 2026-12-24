#include "GameShared/GameClasses/Memory/DataStream/CgsDataStreamResultReader.h"
#define CGS_ARTIST_FILE "d:\\p4\\b5_main\\burnout\\main\\code\\gameshared\\gameclasses\\memory\\DataStream/CgsDataStreamResultReader.cpp"
#include "GameShared/GameClasses/Core/CgsAssert.h"
#include "GameShared/GameClasses/Development/CgsStrStream.h"  // CgsDev::StrStream (End's users-connected assert)

#include <xtl.h>  // native lwsync
#include "GameShared/GameClasses/Core/X360/CgsCoreX360.h"  // CgsCore::MemCpy

namespace CgsMemory
{
    // ARTIST 8286A120..12C and 8286A180..18C use signed 32-bit remainders for
    // the result and data buffer pointer checks.
    void DataStreamResultReader::Construct(void* lpResultBuffer, s32 liResultBufferSize,
                                           s32 liResultSize, void* lpDataBuffer,
                                           s32 liDataBufferSize)
    {
        if (liResultSize != 0)
        {
            CGS_ASSERT_STREAM_AT((reinterpret_cast<intptr_t>(lpResultBuffer) % 128) == 0,
                       "Result buffer MUST be on a 128 byte boundary\n", CGS_ARTIST_FILE, 46);
        }
        CGS_ASSERT_STREAM_AT((reinterpret_cast<intptr_t>(lpDataBuffer) % 128) == 0,
                   "Data buffer MUST be on a 128 byte boundary\n", CGS_ARTIST_FILE, 47);
        CGS_ASSERT_STREAM_AT((liResultBufferSize % 128) == 0,
                   "Result buffer MUST be a multiple of 128 bytes\n", CGS_ARTIST_FILE, 48);
        CGS_ASSERT_STREAM_AT((liDataBufferSize % 128) == 0,
                   "Data buffer MUST be a multiple of 128 bytes\n", CGS_ARTIST_FILE, 49);
        CGS_ASSERT_STREAM_AT((liResultSize % 128) == 0,
                   "Result size MUST be a multiple of 128 bytes\n", CGS_ARTIST_FILE, 50);

        mbStreaming = false;
        mEncodedStatus.SetValue(0);

        miNextResult = 0;
        miNumResultsAtEnd = 0;

        mpcResultBuffer = static_cast<char*>(lpResultBuffer);
        miResultBufferSize = liResultBufferSize;
        miResultSize = liResultSize;
        if (liResultSize > 0)
            miMaxResults = liResultBufferSize / liResultSize;
        else
            miMaxResults = -1879048193;  // ARTIST 8286A394..0x8286A3A4: 0x8FFFFFFF.

        mpcDataBuffer = static_cast<char*>(lpDataBuffer);
        miDataBufferSize = liDataBufferSize;
    }

    // X360 0x828681D8.
    // Opens a read pass: must not already be streaming; resets the read cursor and
    // count, marks streaming, and lock-free clears the packed status word.
    void DataStreamResultReader::Begin()
    {
        __lwsync();
        CGS_ASSERT_STREAM_AT(!mbStreaming, "Already streaming\n", CGS_ARTIST_FILE, 104);

        miNextResult      = 0;   // this[9]
        miNumResultsAtEnd = 0;   // this[10]
        mbStreaming       = true; // *(this+32) = 1

        // Retry when a producer changes the status between the load and CAS.
        while (!mEncodedStatus.SetValueConditional(0, mEncodedStatus.GetValue())) {}
    }

    // X360 0x82868418.
    // Copies the next fixed-stride result record into lpBuffer. Must NOT be called
    // while streaming. Returns E_READ_FINISHED once the cursor reaches the latched
    // count, else E_READ_SUCCESS (advancing the cursor).
    DataStreamResultReader::EReadResultStatus DataStreamResultReader::ReadResult(void* lpBuffer)
    {
        CGS_ASSERT_STREAM_AT(!mbStreaming, "Can't read while streaming\n", CGS_ARTIST_FILE, 166);

        const s32 liCursor = miNextResult;
        if (liCursor < miNumResultsAtEnd)
        {
            const s32 liResultSize = miResultSize;
            if (liResultSize > 0)
                CgsCore::MemCpy(lpBuffer, mpcResultBuffer + liResultSize * liCursor, liResultSize);
            ++miNextResult;
            return E_READ_SUCCESS;
        }
        return E_READ_FINISHED;
    }

    // Closes the read pass: must be streaming, and every producer user must have
    // disconnected. Latches the packed result count (low 24 bits of the status word)
    // as the readable record count, clears the streaming flag, then fences so the
    // reader's ReadResult pass observes the latched state.
    void DataStreamResultReader::End()
    {
        CGS_ASSERT_STREAM_AT(mbStreaming, "Not streaming\n", CGS_ARTIST_FILE, 137);

        const u64 luStatus = mEncodedStatus.GetValue();
        u8 lucNumUsers;
        u32 luNumResults;
        u32 luDataBufferUsed;
        DecodeStatus(luStatus, &lucNumUsers, &luNumResults, &luDataBufferUsed);
        lucNumUsers &= KU_NUM_USERS_MAX;
        CGS_ASSERT_STREAM_AT(lucNumUsers == 0,
                             "Attempted to end stream while " << static_cast<s32>(lucNumUsers) << " users connected\n",
                            CGS_ARTIST_FILE, 143);

        miNumResultsAtEnd = static_cast<s32>(luNumResults);
        mbStreaming = false;
        __lwsync();
    }

    // Nothing to release: the buffers belong to the owner. ARTIST folds the empty body to 0x8284CB38, the target of
    // DebugRenderStreamReader::Destruct's tail branch (0x822A9750).
    void DataStreamResultReader::Destruct()
    {
    }
}

#undef CGS_ARTIST_FILE
